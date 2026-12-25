#include "tapesister/performance_recorder.h"
#include <time.h>

/* One city can be open at a time. The UI owns the recorder lifetime.
   The callback sees only the SPSC producer and never the SDL window. */
static TsPerformanceRecorder take;
static SDL_Thread *take_writer;
static _Atomic unsigned device_rate,taking,producers,rate_change;
static int SDLCALL write_take(void *context)
{
    TsPerformanceRecorder *rec=context;
    while(ts_performance_recorder_pump(rec,16384)){
        if(ts_performance_recorder_state(rec)==TS_PERFORMANCE_FILE_RECORDING)SDL_Delay(6);
    }
    return 0;
}
static void capture_frame(unsigned rate,float left,float right)
{
    if(!atomic_load_explicit(&taking,memory_order_relaxed))return;
    atomic_fetch_add(&producers,1);
    if(atomic_load(&taking)){
        if(rate!=take.sample_rate)atomic_store(&rate_change,1);
        if(!atomic_load(&rate_change))
            ts_performance_recorder_push_frame(&take,(TsStereoFrame){left,right});
    }
    atomic_fetch_sub(&producers,1);
}
static void stop_take(Market *m)
{
    if(!take_writer)return;
    atomic_store(&taking,0);
    while(atomic_load(&producers))SDL_Delay(1);
    ts_performance_recorder_request_stop(&take);
    SDL_WaitThread(take_writer,NULL);take_writer=NULL;
    const char *message="WAV SAVED  /  F3 OPEN TAKES";
    if(ts_performance_recorder_state(&take)!=TS_PERFORMANCE_FILE_COMPLETED)
        message="WAV WRITE FAILED";
    else if(ts_performance_recorder_dropped(&take))message="WAV HAS DROPPED FRAMES";
    else if(atomic_load(&rate_change))message="RATE CHANGED / TAKE ENDED";
    else if(!ts_performance_recorder_frames(&take)){
        remove(take.path);message="NO AUDIO / EMPTY TAKE";
    }
    notify_source(&m->materials,message);
    ts_performance_recorder_free(&take);
}
static void start_take(Market *m)
{
    unsigned rate=m->standalone?48000:atomic_load(&device_rate);
    if(!rate){
        notify_source(&m->materials,"WAITING FOR AUDIO / TRY AGAIN");return;
    }
    char *dir=SDL_GetPrefPath("TapeSister","LowMarket");
    char path[1200],stamp[40]={0},error[160];
    time_t now=time(NULL);
    struct tm *date=localtime(&now);
    if(date)strftime(stamp,sizeof stamp,"%Y%m%d-%H%M%S",date);
    int length=dir?snprintf(path,sizeof path,"%sLowMarket-%s-%08x.wav",
                             dir,stamp,(unsigned)SDL_GetPerformanceCounter()):-1;
    SDL_free(dir);
    if(length<=0 || length>=(int)sizeof path){
        notify_source(&m->materials,"CANNOT CREATE TAKE PATH");return;
    }
    FILE *existing=fopen(path,"rb");
    if(existing){
        fclose(existing);notify_source(&m->materials,"NAME IN USE / TRY AGAIN");return;
    }
    ts_performance_recorder_init(&take);
    if(!ts_performance_recorder_start(&take,path,rate,2,rate*4u,error,sizeof error)){
        notify_source(&m->materials,"CANNOT START WAV");return;
    }
    take_writer=SDL_CreateThread(write_take,"LowMarketWavOut",&take);
    if(!take_writer){
        ts_performance_recorder_free(&take);remove(path);
        notify_source(&m->materials,"CANNOT START WRITER");return;
    }
    atomic_store(&rate_change,0);
    atomic_store(&taking,1);
}
static void open_takes(Market *m)
{
    char *dir=SDL_GetPrefPath("TapeSister","LowMarket");
    char *url=dir?SDL_malloc(strlen(dir)*3+10):NULL;
    int ok=0;
    if(url){
        char *p=url;
        memcpy(p,"file://",7);p+=7;
#ifdef _WIN32
        *p++='/';
#endif
        for(const unsigned char *q=(const unsigned char *)dir;*q;q++){
            unsigned char c=*q;
#ifdef _WIN32
            if(c=='\\')c='/';
#endif
            if((c>='a' && c<='z') || (c>='A' && c<='Z') ||
               (c>='0' && c<='9') || strchr("/:-._~",c))*p++=(char)c;
            else{snprintf(p,4,"%%%02X",(unsigned)c);p+=3;}
        }
        *p=0;
        ok=SDL_OpenURL(url)==0;
    }
    if(!ok)notify_source(&m->materials,"CANNOT OPEN TAKES FOLDER");
    SDL_free(url);SDL_free(dir);
}
