#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "tapesister/media_relink.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <errno.h>
#endif

static int sep(char c) { return c=='/' || c=='\\'; }
static int drive(const char *p) { return p[0] && p[1]==':' && ((p[0]>='A' && p[0]<='Z') || (p[0]>='a' && p[0]<='z')); }
static int absolute(const char *p) { return sep(*p) || drive(p); }
static const char *base(const char *p) { const char *b=p; for(;*p;++p) if(sep(*p)) b=p+1; return b; }
static int copy(char *out,const char *p) { size_t n=strlen(p); if(n>=TS_MEDIA_PATH) return 0; memmove(out,p,n+1); return 1; }
static void native(char *p) { for(;*p;++p) if(sep(*p)) *p=
#ifdef _WIN32
    '\\';
#else
    '/';
#endif
}
static int equal_name(const char *a,const char *b)
{
    while(*a && *b) {
        unsigned char x=(unsigned char)*a++,y=(unsigned char)*b++;
        if(x>='A' && x<='Z') x+=32;
        if(y>='A' && y<='Z') y+=32;
        if(x!=y) return 0;
    }
    return !*a && !*b;
}
static int join(char *out,const char *dir,const char *name)
{
    size_t n=strlen(dir);
    int k=snprintf(out,TS_MEDIA_PATH,"%s%s%s",dir,n && !sep(dir[n-1])?"/":"",name);
    if(k<0 || k>=TS_MEDIA_PATH) return 0;
    native(out); return 1;
}
static int readable(const char *path,TsMediaCheck check,void *context)
{
#ifdef _WIN32
    struct _stat64 st;
    if(_stat64(path,&st) || (st.st_mode&_S_IFMT)!=_S_IFREG) return 0;
#else
    struct stat st;
    if(stat(path,&st) || !S_ISREG(st.st_mode)) return 0;
#endif
    FILE *f=fopen(path,"rb"); if(!f) return 0; fclose(f);
    return !check || check(path,context);
}
int ts_media_locate(TsMediaRef *r,const char *path,TsMediaCheck check,void *context)
{
    char p[TS_MEDIA_PATH];
    if(!r || !path || !*path || !copy(p,path)) return 0;
#ifndef _WIN32
    if(drive(p) || (sep(p[0]) && sep(p[1]))) return 0;
#else
    if(drive(p) && !sep(p[2])) return 0;
#endif
    native(p);
    if(!readable(p,check,context)) return 0;
    copy(r->resolved,p); r->candidate[0]=0; r->matches=0; r->state=TS_MEDIA_LINKED; return 1;
}
int ts_media_init(TsMediaRef *r,const char *project,const char *original,TsMediaCheck check,void *context)
{
    TsMediaRef next={0}; char dir[TS_MEDIA_PATH],p[TS_MEDIA_PATH];
    if(!r || !project || !*project || !original || !*original || !*base(original) ||
       !copy(next.original,original) || !copy(dir,project)) return 0;
    if(absolute(original)) { (void)ts_media_locate(&next,original,check,context); }
    else {
        char *last=NULL;
        for(char *q=dir;*q;++q) if(sep(*q)) last=q;
        if(!last) return 0; /* Require an explicit project directory. */
        last[1]=0;
        if(!join(p,dir,original)) return 0;
        (void)ts_media_locate(&next,p,check,context);
    }
    *r=next; return 1;
}
void ts_media_ignore(TsMediaRef *r)
{
    if(r) { r->resolved[0]=r->candidate[0]=0; r->matches=0; r->state=TS_MEDIA_IGNORED; }
}
typedef struct { char path[TS_MEDIA_PATH]; size_t matches; } Candidate;
typedef struct {
    const TsMediaRef *refs; Candidate *hits; size_t count,left;
    int recursive; TsMediaCheck check; TsMediaCancel cancel; void *context;
} Scan;
static int scan_dir(Scan *s,const char *folder,unsigned depth);
static int entry(Scan *s,const char *folder,const char *name,int directory,int regular,unsigned depth)
{
    char p[TS_MEDIA_PATH];
    if(!strcmp(name,".") || !strcmp(name,"..")) return 1;
    if(!s->left || (s->cancel && s->cancel(s->context))) return 0;
    --s->left;
    if(!directory && !regular) return 1;
    if(!join(p,folder,name)) return 0;
    if(directory) return !s->recursive || (depth<32 && scan_dir(s,p,depth+1));
    int valid=-1;
    for(size_t i=0;i<s->count;++i) {
        const TsMediaRef *r=&s->refs[i]; Candidate *h=&s->hits[i];
        if(r->state==TS_MEDIA_LINKED || r->state==TS_MEDIA_IGNORED || !equal_name(base(r->original),name)) continue;
        if(valid<0) valid=readable(p,s->check,s->context);
        if(!valid) continue;
        if(h->matches++==0) copy(h->path,p);
        else h->path[0]=0;
    }
    return 1;
}
static int scan_dir(Scan *s,const char *folder,unsigned depth)
{
    if(s->cancel && s->cancel(s->context)) return 0;
#ifdef _WIN32
    DWORD attrs=GetFileAttributesA(folder);
    char p[TS_MEDIA_PATH]; WIN32_FIND_DATAA d;
    if(attrs==INVALID_FILE_ATTRIBUTES || !(attrs&FILE_ATTRIBUTE_DIRECTORY) || (attrs&FILE_ATTRIBUTE_REPARSE_POINT) || !join(p,folder,"*")) return 0;
    HANDLE h=FindFirstFileA(p,&d);
    if(h==INVALID_HANDLE_VALUE) return GetLastError()==ERROR_FILE_NOT_FOUND;
    int ok=1;
    do {
        int link=(d.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)!=0,dir=(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;
        if(!entry(s,folder,d.cFileName,!link&&dir,!link&&!dir,depth)) {ok=0;break;}
    } while(FindNextFileA(h,&d));
    if(ok && GetLastError()!=ERROR_NO_MORE_FILES) ok=0;
    FindClose(h); return ok;
#else
    struct stat st;
    if(lstat(folder,&st) || !S_ISDIR(st.st_mode)) return 0;
    DIR *d=opendir(folder); if(!d) return 0;
    int ok=1;
    for(;;) {
        errno=0; struct dirent *e=readdir(d);
        if(!e) { if(errno) ok=0; break; }
        if(!strcmp(e->d_name,".") || !strcmp(e->d_name,"..")) continue;
        char p[TS_MEDIA_PATH];
        if(!join(p,folder,e->d_name) || lstat(p,&st) || !entry(s,folder,e->d_name,S_ISDIR(st.st_mode),S_ISREG(st.st_mode),depth)) {ok=0;break;}
    }
    closedir(d); return ok;
#endif
}
int ts_media_scan(TsMediaRef *refs,size_t count,const char *folder,int recursive,size_t limit,TsMediaCheck check,TsMediaCancel cancel,void *context)
{
    char path[TS_MEDIA_PATH];
    if(!refs || !count || count>SIZE_MAX/sizeof(Candidate) || !folder || !*folder || !limit || !copy(path,folder)) return 0;
#ifndef _WIN32
    if(drive(path) || (sep(path[0]) && sep(path[1]))) return 0;
#endif
    native(path);
    Candidate *hits=calloc(count,sizeof(*hits)); if(!hits) return 0;
    Scan s={refs,hits,count,limit,!!recursive,check,cancel,context};
    int ok=scan_dir(&s,path,0);
    if(ok && cancel && cancel(context)) ok=0;
    if(ok) for(size_t i=0;i<count;++i) {
        TsMediaRef *r=&refs[i]; Candidate *h=&hits[i];
        if(r->state==TS_MEDIA_LINKED || r->state==TS_MEDIA_IGNORED) continue;
        r->matches=h->matches; copy(r->candidate,h->path);
        r->state=h->matches==0?TS_MEDIA_MISSING:h->matches==1?TS_MEDIA_CANDIDATE:TS_MEDIA_AMBIGUOUS;
    }
    free(hits); return ok;
}
