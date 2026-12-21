/* The network worker owns a copy of the request and never sees a mixer,
   device, or project. No credentials, URLs, or filenames in a saved shape. */
#include "tapesister/tessa_shape.h"
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#else
#include <spawn.h>
extern char **environ;
#endif
typedef struct {
    char address[16],token[65],ca[1024];
    unsigned port;
} NsPeer;
typedef struct {
    NsPeer peer;
    SDL_Thread *thread;
    SDL_atomic_t done,cancel,pct;
    int test;
    uint32_t result;
    char error[100];
    TsTessaShape shape;
} NsRequest;
static int ns_link_path(char *buf,size_t size,const char *name)
{
    char *dir=SDL_GetPrefPath("TapeSister","TessaLink");
    if(!dir)return 0;
    int n=snprintf(buf,size,"%s%s",dir,name);SDL_free(dir);
    if(n<0 || (size_t)n>=size)return 0;
    for(char *p=buf;*p;p++){
        if(*p=='"' || (unsigned char)*p<32)return 0;
        if(*p=='\\')*p='/';
    }
    return 1;
}
static int ns_peer_parse(const char *text,NsPeer *p)
{
    unsigned a,b,c,d;char extra,port[6];int pos=0;
    if(sscanf(text,"TESSA1 %15[0-9.] %5[0-9] %64[0-9a-f]%n",p->address,port,p->token,&pos)!=3 ||
       !pos || strlen(p->token)!=64 || (text[pos]!='\n' && text[pos]!='\r'))return 0;
    p->port=(unsigned)atoi(port);
    if(p->port<1024 || p->port>65535 || sscanf(p->address,"%u.%u.%u.%u%c",&a,&b,&c,&d,&extra)!=4 ||
       b>255 || c>255 || d>255)return 0;
    char ip[48];snprintf(ip,sizeof ip,"%u.%u.%u.%u",a,b,c,d);
    if(strcmp(ip,p->address) || !(a==10 || (a==192 && b==168) || (a==172 && b>=16 && b<=31) ||
       (a==169 && b==254) || !strcmp(ip,"127.0.0.1")))return 0;
    const char *pem=text+pos;while(*pem=='\r' || *pem=='\n')pem++;
    if(strncmp(pem,"-----BEGIN CERTIFICATE-----",27))return 0;
    const char *end=strstr(pem,"-----END CERTIFICATE-----");
    if(!end || end-pem<160)return 0;
    end+=25;return !end[strspn(end,"\r\n")];
}
static int ns_peer_save(const char *path,const char *s)
{
    SDL_RWops *f=SDL_RWFromFile(path,"wb");if(!f)return 0;
#ifndef _WIN32
    if(chmod(path,0600)){SDL_RWclose(f);return 0;}
#endif
    size_t len=strlen(s);int ok=SDL_RWwrite(f,s,1,len)==len;
    return SDL_RWclose(f)==0 && ok;
}
static int ns_peer_load(NsPeer *out,const char *import)
{
    NsPeer peer={0};char path[1024],text[8192];
    if(!ns_link_path(path,sizeof path,"Z840.tessalink"))return 0;
    SDL_RWops *f=SDL_RWFromFile(import?import:path,"rb");
    if(!f)return 0;
    size_t n=SDL_RWread(f,text,1,sizeof text);SDL_RWclose(f);
    if(!n || n>=sizeof text || memchr(text,0,n))return 0;
    text[n]=0;
    if(!ns_peer_parse(text,&peer) || !ns_link_path(peer.ca,sizeof peer.ca,"server.pem"))return 0;
    if(!ns_peer_save(peer.ca,strstr(text,"-----BEGIN")) || (import && !ns_peer_save(path,text)))return 0;
    *out=peer;return 1;
}
/* The system HTTPS client reads only a generated config on stdin. Never
   invoke a shell, put tokens in argv or consult a user's curlrc/proxy. */
#ifdef _WIN32
static FILE *ns_temp(void)
{
    wchar_t dir[MAX_PATH+1],path[MAX_PATH+1];
    DWORD n=GetTempPathW(MAX_PATH,dir);
    if(!n || n>=MAX_PATH || !GetTempFileNameW(dir,L"tsl",0,path))return NULL;
    HANDLE h=CreateFileW(path,GENERIC_READ|GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,
                         FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,NULL);
    if(h==INVALID_HANDLE_VALUE){DeleteFileW(path);return NULL;}
    int fd=_open_osfhandle((intptr_t)h,_O_BINARY|_O_RDWR);
    if(fd<0){CloseHandle(h);return NULL;}
    FILE *f=_fdopen(fd,"w+b");if(!f)_close(fd);return f;
}
static int ns_curl(FILE *in,FILE *out)
{
    wchar_t exe[MAX_PATH+16],cmd[]=L"curl.exe -q --config -";
    UINT n=GetSystemDirectoryW(exe,MAX_PATH);if(!n || n>=MAX_PATH)return -1;
    wcscpy(exe+n,L"\\curl.exe");
    STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};
    si.cb=sizeof si;si.dwFlags=STARTF_USESTDHANDLES;
    si.hStdInput=(HANDLE)_get_osfhandle(_fileno(in));
    si.hStdError=si.hStdOutput=(HANDLE)_get_osfhandle(_fileno(out));
    SetHandleInformation(si.hStdInput,HANDLE_FLAG_INHERIT,HANDLE_FLAG_INHERIT);
    SetHandleInformation(si.hStdOutput,HANDLE_FLAG_INHERIT,HANDLE_FLAG_INHERIT);
    BOOL ok=CreateProcessW(exe,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi);
    SetHandleInformation(si.hStdInput,HANDLE_FLAG_INHERIT,0);
    SetHandleInformation(si.hStdOutput,HANDLE_FLAG_INHERIT,0);
    if(!ok)return -1;
    DWORD status=1;
    if(WaitForSingleObject(pi.hProcess,9000)==WAIT_TIMEOUT)TerminateProcess(pi.hProcess,28);
    GetExitCodeProcess(pi.hProcess,&status);CloseHandle(pi.hProcess);CloseHandle(pi.hThread);
    return (int)status;
}
#else
static FILE *ns_temp(void){return tmpfile();}
static int ns_curl(FILE *in,FILE *out)
{
    char *args[]={"/usr/bin/curl","-q","--config","-",NULL};pid_t child;int status;
    posix_spawn_file_actions_t act;
    if(posix_spawn_file_actions_init(&act))return -1;
    int rc=posix_spawn_file_actions_adddup2(&act,fileno(in),0) ||
           posix_spawn_file_actions_adddup2(&act,fileno(out),1) ||
           posix_spawn(&child,args[0],&act,NULL,args,environ);
    posix_spawn_file_actions_destroy(&act);
    if(rc)return -1;
    while(waitpid(child,&status,0)<0)if(errno!=EINTR)return -1;
    return WIFEXITED(status)?WEXITSTATUS(status):-1;
}
#endif
static int ns_request(NsRequest *job,const char *verb,const char *data,char *reply)
{
    const NsPeer *p=&job->peer;FILE *in=ns_temp(),*out=ns_temp();
    const char *error="CANNOT PREPARE LOCAL REQUEST";
    int success=0;
    if(in && out){
        fprintf(in,"silent\nfail\nnoproxy = \"*\"\nproto = \"=https\"\nconnect-timeout = 3\n"
                   "max-time = 6\nmax-filesize = %d\ncacert = \"%s\"\n"
                   "header = \"Authorization: Bearer %s\"\nurl = \"https://%s:%u/v1/%s\"\ndata = \"%s\"\n",
                   TS_TESSA_BYTES+4,p->ca,p->token,p->address,p->port,verb,data);
        if(!ferror(in) && !fflush(in)){
            rewind(in);int rc=ns_curl(in,out);
            error=rc<0?"SYSTEM CURL IS MISSING":rc==22 || rc==60 || rc==77?
                "PAIR AGAIN WITH Z840.TESSALINK":"CANNOT REACH TESSA - CHECK HOST AND LOCAL / LAN";
            if(!rc){
                rewind(out);size_t n=fread(reply,1,TS_TESSA_BYTES+5,out);
                if(n==TS_TESSA_BYTES+4 && !memcmp(reply,"DONE",4)){
                    memcpy(job->shape.levels,reply+4,TS_TESSA_BYTES);reply[4]=0;success=1;
                }else if(n && n<80 && (n<4 || memcmp(reply,"DONE",4)) && !memchr(reply,0,n)){
                    reply[n]=0;success=1;
                }else error="INCOMPLETE RESPONSE - NO CHANGE";
            }
        }
    }
    if(in)fclose(in);
    if(out)fclose(out);
    if(!success)SDL_strlcpy(job->error,error,sizeof job->error);
    return success;
}
static int ns_worker(void *ptr)
{
    NsRequest *j=ptr;char *reply=malloc(TS_TESSA_BYTES+5),body[512],id[33]={0};
    size_t n=(size_t)snprintf(body,sizeof body,"%u,",j->shape.seed);
    for(int i=0;j->shape.prompt[i];i++,n+=2)
        snprintf(body+n,3,"%02x",(unsigned char)j->shape.prompt[i]);
    const char *error="UNEXPECTED RESPONSE - NO CHANGE";
    Uint32 start=SDL_GetTicks();
    if(reply && ns_request(j,j->test?"test":"start",j->test?"1":body,reply)){
        if(!j->test && !strncmp(reply,"JOB ",4) && strlen(reply)==36 &&
           strspn(reply+4,"0123456789abcdef")==32){
            memcpy(id,reply+4,33);
            for(;;){
                for(int i=0;i<15 && !SDL_AtomicGet(&j->cancel);i++)SDL_Delay(100);
                if(SDL_AtomicGet(&j->cancel) || SDL_GetTicks()-start>900000){
                    ns_request(j,"cancel",id,reply);strcpy(reply,"CANCELLED");break;
                }
                if(!ns_request(j,"next",id,reply))break;
                if(strncmp(reply,"WAIT ",5))break;
                SDL_AtomicSet(&j->pct,SDL_clamp(atoi(reply+5),0,99));
            }
        }
        if(!j->error[0] && !strcmp(reply,"DONE") && (j->test || *id) && !SDL_AtomicGet(&j->cancel)){
            j->result=ts_tessa_intern(&j->shape);error="EMPTY SHAPE OR SHAPE LIMIT REACHED";
        }else if(!strcmp(reply,"BUSY"))error="STATE STUDIO IS BUSY - TRY AGAIN WHEN IDLE";
        else if(!strcmp(reply,"SETUP"))error="CHECK THE ACE INSTALL AND GPU IN STATE STUDIO";
        else if(!strcmp(reply,"CANCELLED"))error="CANCELLED OR TIMED OUT";
        else if(!strcmp(reply,"LOST"))error="RESULT EXPIRED - GENERATE AGAIN";
        else if(!strcmp(reply,"ERROR"))error="RENDER FAILED - CHECK STATE STUDIO";
    }
    if(!j->result && !j->error[0])SDL_strlcpy(j->error,error,sizeof j->error);
    free(reply);SDL_AtomicSet(&j->done,1);return 0;
}
