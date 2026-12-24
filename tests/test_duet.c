/* Use the actual callback path with synthetic duplex buffers. */
#define _POSIX_C_SOURCE 200809L
#ifdef _WIN32
#include <winsock2.h>
#endif
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include <assert.h>
#include "../src/main_sdl_duet.inc"
static float in[256*6],out[256*2];
int main(int argc,char **argv){
    SDL_SetMainReady();assert(SDL_Init(SDL_INIT_TIMER)==0);
    if(argc==2 && !strcmp(argv[1],"--sustain")){
        unsigned rates[]={16000,44100,48000,96000};
        for(int k=0;k<4;k++){
            unsigned rate=rates[k];
            DuVoice v={.note={.id=1,.shape=6,.duration=rate/2,.hz=22000,.peak=500,
                              .ratio=200,.depth=30,.rise=50},.noise=123};
            double sum=0;
            for(unsigned i=0;i<rate/4;i++){
                double x=du_voice(&v,rate);assert(isfinite(x));sum+=x*x;
            }
            assert(sum>1.);
            du_release(&v,rate);
            for(unsigned i=0;i<rate/50;i++)du_voice(&v,rate);
            assert(!v.note.id);
        }
        return 0;
    }
    if(argc==1){
        assert(du_private_ip("192.168.0.26") && du_private_ip("172.31.1.2"));
        assert(!du_private_ip("8.8.8.8") && !du_private_ip("10.0.0.256"));
        assert(!du_private_ip("10.1.02.3") && !du_private_ip("10.0.0.1x"));
#if defined(_WIN32) || defined(DU_OPENSSL)
        DuPair pair={0};assert(du_pair_init(&pair));du_pair_free(&pair);
#endif
        atomic_store(&duet.enabled,1);atomic_store(&duet.cap,85);atomic_store(&duet.online,1);
        atomic_store(&duet.monitor,1);atomic_store(&duet.armed,1);
        DuNote e={.id=1,.start=256,.expire=350,.duration=60000,.hz=22000,.peak=1300,.ratio=200,.depth=45,.rise=10};
        duet.notes[0]=e;atomic_store(&duet.queued,1);
        for(int i=0;i<8;i++){memset(out,0,sizeof out);du_audio(in,6,out,2,256,48000,0);}
        assert(duet.played==1&&duet.played_at==256);
        int audible=0;
        for(int i=0;i<512;i++){assert(fabsf(out[i])<=.08501f);if(fabsf(out[i])>.003)audible++;}
        assert(audible>10);
        for(int i=0;i<256;i++)in[i*6]=.2f;
        for(int j=0;j<6;j++){memset(out,0,sizeof out);du_audio(in,6,out,2,256,48000,0);}
        assert(!duet.voice[0].note.id&&out[510]>.12f&&out[511]==0);
        memset(in,0,sizeof in);
        e.role=2;e.id=2;e.start=duet.tick;e.expire=e.start+100;
        duet.notes[1]=e;atomic_store(&duet.queued,2);
        memset(out,0,sizeof out);du_audio(in,6,out,2,256,48000,0);
        DuSample last=duet.samples[duet.tick-1];
        assert(fabsf(last.part[2])>.001f && last.part[2]==last.tessa && last.part[1]==0);
        du_action(9);
        for(int j=0;j<6;j++)du_audio(in,6,out,2,256,48000,0);
        assert(!duet.voice[0].note.id && atomic_load(&duet.armed));
        /* Sustain through a loud, uninterrupted input. Exercise the real score
         * parser, same-slot renewal, independent air layer and lease expiry. */
        for(int i=0;i<256;i++)in[i*6]=.22f;
        unsigned last_seq=0,last_id=0;
        for(unsigned block=0;block<480;block++){
            if(block%15==0){
                unsigned seq=block/15+1,f=duet.tick;
                char msg[300];
                snprintf(msg,sizeof msg,"S2 1 %u %u %u 0 6 %u %u 24000 22000 500 201 40 60 %u 0 9 %u %u 24000 22000 120 200 10 80",
                         seq,f,2*seq+1,f,f+100,2*seq+2,f,f+100);
                assert(du_response(msg,1,0,seq,&last_seq,f,48000,&last_id));
            }
            memset(out,0,sizeof out);du_audio(in,6,out,2,256,48000,0);
            if(block>25){
                double power=0;
                for(int i=0;i<256;i++){
                    float a=out[2*i+1];assert(isfinite(a)&&fabsf(a)<=.08501f);power+=a*a;
                }
                assert(power>.01);
            }
            atomic_store(&duet.consumed,atomic_load(&duet.produced));
        }
        assert(duet.played==66 && !duet.missed && !duet.voice[2].note.id);
        for(int i=0;i<100;i++)du_audio(in,6,out,2,256,48000,0);
        assert(!duet.voice[0].note.id && !duet.voice[1].note.id);
        memset(in,0,sizeof in);
        du_action(12);assert(!atomic_load(&duet.hearing));
        duet.supports_audio=1;
        du_action(12);assert(atomic_load(&duet.hearing));
        du_disarm();assert(!atomic_load(&duet.armed)&&!atomic_load(&duet.hearing));
        du_action(12);assert(!atomic_load(&duet.hearing));
        DuConverter c={0};unsigned char packet[DU_WIRE];
        float tone[1920*2];int16_t mono[DU_PCM];
        unsigned rates[]={16000,44100,48000,96000};
        for(int r=0;r<4;r++){
            for(int i=0;i<1920;i++){
                tone[2*i]=.25f*sinf(i*6.2831853f*220/rates[r]);
                tone[2*i+1]=-tone[2*i];
            }
            du_mono(&c,tone,rates[r],mono);
            int peak=0;
            for(int j=0;j<DU_PCM;j++)if(abs(mono[j])>peak)peak=abs(mono[j]);
            assert(peak>7000&&peak<9200);
        }
#if defined(DU_OPENSSL) || defined(_WIN32)
        assert(du_audio_packet(packet,&c,tone,96000,41,3,12));
        assert(!memcmp(packet,"A3LE",4));
#endif
        (void)packet;
        /* The Canvas receives three pre-FX signals. Mix recording gets only
         * the actual final monitor, never a second copy of the dry return. */
        DuSample mapped={.part={.01f,.02f,.03f,.04f}};
        assert(du_return_sample(&mapped,0)==.02f && du_return_sample(&mapped,1)==.03f);
        assert(fabsf(du_return_sample(&mapped,2)-.05f)<1e-6f);
        atomic_store(&duet.mutemask,0);
        du_action(10);assert(atomic_load(&duet.mutemask)==9);du_action(10);
        du_action(8);assert(atomic_load(&duet.mutemask)==2);du_action(8);
        atomic_store(&duet.monitor,0);duet.dry=0;
        unsigned before=atomic_load(&duet.produced);
        du_render(in,6,NULL,2,256,48000,0,&du_return);
        assert(du_return.count==256 && atomic_load(&duet.produced)==before);
        du_return.frame[0].tessa=.08f;
        out[0]=.02f;out[1]=-.03f;
        du_return_finish(&du_return,out,2);
        assert(!du_return.count && out[0]==.02f && out[1]==-.03f);
        assert(duet.samples[before%DU_RING].mixl==.02f && duet.samples[before%DU_RING].mixr==-.03f);
        du_return.internal=1;du_return.feedback=1;
        du_render(NULL,0,NULL,2,256,48000,0,&du_return);
        assert(atomic_load(&duet.internal) && atomic_load(&duet.has_input) && du_return.count==256);
        du_send_frame(&du_return,0,100.f,-100.f);
        du_send_frame(&du_return,1,NAN,INFINITY);
        assert(du_return.frame[0].left==.25f && du_return.frame[0].right==-.25f);
        assert(!du_return.frame[1].left && !du_return.frame[1].right);
        du_return_finish(&du_return,out,2);
        puts("Frame timing, cap, local return and dry monitor passed");return 0;
    }
    if(argc<3)return 2;
    if(!strcmp(argv[1],"--ip")){
        assert(du_connect_ip("127.0.0.1",48722));
        for(int i=0;i<500&&!atomic_load(&duet.linked);i++)SDL_Delay(10);
        assert(atomic_load(&duet.linked) && !atomic_load(&duet.armed));
        assert(!atomic_load(&duet.online));
    }else assert(du_load(argv[1]));
    du_action(4);
    unsigned blocks=atoi(argv[2])*48000/256,start=SDL_GetTicks(),heard=0;
    int was_online=0,armed=0;
    for(unsigned n=0;n<blocks;n++){
        for(int i=0;i<256;i++){
            unsigned f=n*256+i;
            float v=f%144000 < ((f/144000==99)?73000u:((f/144000)%4==0?112000u:((f/144000)%4==1?101000u:((f/144000)%4==2?47301u:84203u))))?.24f*sinf(6.2831853f*147*(f%144000)/48000.f):0;
            in[6*i]=in[6*i+1]=v;
        }
        memset(out,0,sizeof out);du_audio(in,6,out,2,256,48000,0);
        if(n==1)du_action(7);
        if(atomic_load(&duet.online)&&!armed){du_action(1);if(duet.supports_audio)du_action(12);armed=1;}
        if(duet.played)heard=duet.played;
        was_online|=atomic_load(&duet.online);
        int delta=(int)(start+(unsigned)((uint64_t)(n+1)*256*1000/48000)-SDL_GetTicks());
        if(delta>0)SDL_Delay((unsigned)delta);
    }
    printf("online=%u armed=%u played=%u dropped=%u missed=%u writer=%d path=%s\n",
        atomic_load(&duet.online),atomic_load(&duet.armed),heard,atomic_load(&duet.overruns),
        atomic_load(&duet.missed),atomic_load(&duet.io_error),duet.dir);
    assert(was_online&&heard);
    if(argc>3){assert(!atomic_load(&duet.armed));assert(!atomic_load(&duet.online));}
    du_shutdown();SDL_Quit();return 0;
}
