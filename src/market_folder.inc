/* Native UTF-8 paths. Directory choices stay local to this window. */
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif
enum { MAX_ENTRIES=4096 };
typedef struct {
    char *path,**names;
    int count,choice;
} Entries;
typedef struct SoundBank SoundBank;
typedef struct {
    Entries folders;
    SDL_Thread *worker;
    SDL_atomic_t done,cancel;
    char *request;
    SoundBank *result;
    int picking;
    char notice[42],origin[20];
    Uint32 until;
    MarketProvider provider;
    void *owner;
} Materials;
static void clear_entries(Entries *d)
{
    for(int i=0;i<d->count;i++)SDL_free(d->names[i]);
    SDL_free(d->names);SDL_free(d->path);
    *d=(Entries){0};
}
static char *child_path(const char *base,const char *name)
{
    size_t n=strlen(base);
    char *path=NULL;
    if(SDL_asprintf(&path,"%s%s%s",base,n && base[n-1]!='/'?"/":"",name)<0)return NULL;
    return path;
}
static int wav_extension(const char *name)
{
    const char *ext=strrchr(name,'.');
    return ext && SDL_strcasecmp(ext,".wav")==0;
}
static int compare_names(const void *a,const void *b)
{
    const char *x=*(char *const *)a,*y=*(char *const *)b;
    int order=SDL_strcasecmp(x,y);
    return order?order:strcmp(x,y);
}
static void add_entry(Entries *d,const char *name)
{
    if(!name || !strcmp(name,".") || !strcmp(name,"..") || d->count>=MAX_ENTRIES)return;
    char *copy=SDL_strdup(name);
    if(copy)d->names[d->count++]=copy;
}
static int list_entries(Entries *dest,const char *path,int folders)
{
    if(!path)return 0;
    Entries d={0};
    d.path=SDL_strdup(path);
    d.names=SDL_calloc(MAX_ENTRIES,sizeof *d.names);
    if(!d.path || !d.names){clear_entries(&d);return 0;}
#ifdef _WIN32
    for(char *p=d.path;*p;p++)if(*p=='\\')*p='/';
    if(!*d.path && folders){
        DWORD mask=GetLogicalDrives();
        for(int i=0;i<26;i++)if(mask&(1u<<i)){
            char name[]="A:/";name[0]+=(char)i;add_entry(&d,name);
        }
    }else{
        if(!*d.path){clear_entries(&d);return 0;}
        char *glob=child_path(d.path,"*");
        if(!glob){clear_entries(&d);return 0;}
        wchar_t *w=(wchar_t *)SDL_iconv_string("UTF-16LE","UTF-8",glob,strlen(glob)+1);
        SDL_free(glob);
        if(!w){clear_entries(&d);return 0;}
        WIN32_FIND_DATAW entry;
        HANDLE handle=FindFirstFileW(w,&entry);
        SDL_free(w);
        if(handle==INVALID_HANDLE_VALUE){clear_entries(&d);return 0;}
        do{
            if(!!(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=folders)continue;
            char *name=SDL_iconv_string("UTF-8","UTF-16LE",(char *)entry.cFileName,
                                       (wcslen(entry.cFileName)+1)*sizeof(wchar_t));
            if(name && (folders || wav_extension(name)))add_entry(&d,name);
            SDL_free(name);
        }while(d.count<MAX_ENTRIES && FindNextFileW(handle,&entry));
        FindClose(handle);
    }
#else
    DIR *dir=opendir(path);
    if(!dir){clear_entries(&d);return 0;}
    struct dirent *item;
    while(d.count<MAX_ENTRIES && (item=readdir(dir))){
        if(!folders && !wav_extension(item->d_name))continue;
        char *full=child_path(path,item->d_name);
        struct stat st;
        if(full && stat(full,&st)==0 && (folders?S_ISDIR(st.st_mode):S_ISREG(st.st_mode)))
            add_entry(&d,item->d_name);
        SDL_free(full);
    }
    closedir(dir);
#endif
    qsort(d.names,(size_t)d.count,sizeof *d.names,compare_names);
    clear_entries(dest);*dest=d;
    return 1;
}
static char *parent_path(const char *path)
{
    char *out=SDL_strdup(path);
    if(!out)return NULL;
    size_t n=strlen(out);
    while(n>1 && out[n-1]=='/')out[--n]=0;
    char *slash=strrchr(out,'/');
    if(!slash){
#ifdef _WIN32
        out[0]=0;
#else
        SDL_free(out);return SDL_strdup("/");
#endif
    }else if(slash==out || (slash>out && slash[-1]==':'))slash[1]=0;
    else *slash=0;
    return out;
}
