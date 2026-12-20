/* Test-only bridge to the production synthesizer, listening tap and recording path.
   No audio device or network. The host supplies deterministic 20 ms input blocks. */
#define _POSIX_C_SOURCE 200809L
#include <SDL2/SDL.h>
#include <stdio.h>
#include <math.h>
#include <time.h>
#include "../src/main_sdl_duet.inc"

static DuFiles stems;
static DuListener *mic;
static unsigned seq,last,most;
static double peaks[7];
static unsigned errors;
static float raw[2*960];
static int supplied;
/* Caller provides one 20 ms dry block at a time, never the rest of a take. */
int study_input(const void *pcm,unsigned bytes){
    if(!mic||!pcm||supplied||bytes!=sizeof raw)return 0;
    memcpy(raw,pcm,sizeof raw);supplied=1;return 1;
}

int study_begin(const char *dir){
    if(mic)return 0;
    memset(&duet,0,sizeof duet);
    memset(&stems,0,sizeof stems);
    memset(peaks,0,sizeof peaks);
    supplied=0;seq=last=most=errors=0;
    if(SDL_strlcpy(duet.dir,dir,sizeof duet.dir)>=sizeof duet.dir)return 0;
    mic=du_new(48000,2);
    duet.enabled=duet.monitor=duet.armed=duet.online=1;
    duet.cap=85;
    return mic!=NULL;
}
int study_send(char *p){
    return du_response(p,1,0,seq,&last,duet.tick,48000,&most);
}
int study_hop(double hz,double level,int noisy,int inject,unsigned rec,char *obs){
    float output[2*960]={0};
    duet.record=rec;
    unsigned f=duet.tick;
    /* Also sound an internal agent. Neither the pre-existing output nor the
       agent is allowed back into the physical listening tap. */
    if(inject&&f==45*960){
        DuNote note={.id=1,.role=2,.duration=48000,.hz=11000,.peak=1300,
                     .ratio=200,.depth=54,.rise=3};
        du_play(&duet,note);
    }
    for(unsigned i=0;!supplied&&i<960;i++){
        double t=(f+i)/48000.,ph=6.283185307179586*hz*t;
        double a=level*(.76*sin(ph+.43*sin(2.01*ph))+.21*sin(ph*2.008));
        if(noisy){
            uint32_t r=(f+i+1)*0x9e3779b9u;r^=r>>15;r*=0x846ca68bu;r^=r>>16;
            a=level*(r/2147483648.-1.);
        }
        raw[2*i]=raw[2*i+1]=(float)a;
        if(inject)output[2*i]=output[2*i+1]=(float)(.5*sin(330*6.283185307179586*t));
    }
    supplied=0;
    /* A 256-frame device callback, split at the observation boundary. */
    for(int i=0;i<960;i+=256)
        du_audio(raw+2*i,2,output+2*i,2,960-i<256?960-i:256,48000,0);
    unsigned tail=duet.consumed;
    while(tail!=duet.produced){
        DuSample s=duet.samples[tail++%DU_RING];
        if(rec||stems.id)du_write(&stems,s);
        double a[]={s.left,s.tessa,s.mixl,s.part[0],s.part[1],s.part[2],s.part[3]};
        for(int j=0;j<7;j++){
            if(!isfinite(a[j])||fabs(a[j])>=.99)errors++;
            if(fabs(a[j])>peaks[j])peaks[j]=fabs(a[j]);
        }
        if(fabs(a[1]-a[3]-a[4]-a[5]-a[6])>1e-6||fabs(a[1])>.08501)errors++;
        unsigned i=(s.frame-f-1)*2;
        raw[i]=s.left;raw[i+1]=s.right;
    }
    duet.consumed=tail;
    double m[8];
    du_observe(mic,raw,960,m);
    return snprintf(obs,380,"C2 1 %u 48000 %u 1 %d %d %d %d %d %d %u %u %u %u %u",
          ++seq,duet.tick,(int)lround(m[0]*100),(int)lround(m[1]*100),
          (int)lround(m[3]*100),(int)lround(m[4]*1000),(int)m[6],(int)lround(m[2]*1000),
          duet.played,duet.played_at,atomic_load(&duet.overruns),atomic_load(&duet.missed),rec);
}
int study_finish(double *p){
    du_finish(&stems);
    du_free(mic);mic=NULL;
    memcpy(p,peaks,sizeof peaks);
    unsigned active=0;
    for(int i=0;i<DU_VOICES;i++)if(duet.voice[i].note.id)active++;
    p[7]=active;p[8]=duet.missed;
    return (int)(errors+duet.io_error+duet.overruns);
}

/* Time from a return at a different sample offset on each trial to the
   beginning of local release. The listener and network are not involved. */
int study_interruptions(unsigned *delay){
    if(mic)return 0;
    for(unsigned k=0;k<100;k++){
        memset(&duet,0,sizeof duet);
        duet.enabled=duet.online=duet.armed=1;
        duet.cap=85;
        DuNote note={.id=1,.start=0,.expire=64,.duration=60000,.hz=22000,.peak=860,
                     .ratio=201,.depth=56,.rise=3};
        duet.notes[0]=note;duet.queued=1;
        float in[512]={0},out[512]={0};
        for(int i=0;i<4;i++)du_audio(in,2,out,2,256,48000,0);
        unsigned at=(k*71)%256;
        unsigned wait=0;
        for(unsigned i=0;i<at;i++)du_audio(in,2,out,2,1,48000,0);
        in[0]=in[1]=.02f+.0018f*k;
        while(!duet.voice[0].release&&wait<2400){
            du_audio(in,2,out,2,1,48000,0);wait++;
        }
        delay[k]=wait;
        for(int n=0;n<5;n++)du_audio(in,2,out,2,256,48000,0);
        if(duet.voice[0].note.id||wait>=2400)return 0;
    }
    return 1;
}
