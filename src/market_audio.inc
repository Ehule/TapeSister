#include "tapesister/spatial_encoder.h"
#include <stdint.h>

/* Publish each bearing and distance together in the listener's frame. The
   audio thread never follows a pointer into the city or waits for the UI. */
static SDL_atomic_t source_pose[VANS],pose_epoch;
/* Cover the enlarged city diagonal of 162 m in both
   packed formats so distance cannot spill into mute or occlusion. */
enum { TILE_UNITS=24, VAN_UNITS=96 };
static SDL_atomic_t repeats[RELAYS][2],patch_pose;
static SDL_atomic_t deck_pose,deck_tile;
static unsigned point_word(const Walker *p,float yaw,float x,float z,int carried)
{
    float dx=x-p->x,dz=z-p->z;
    float theta=carried?0:remainderf(yaw-atan2f(dx,dz),6.28318531f);
    unsigned angle=(unsigned)lroundf((theta+3.14159265f)*1024);
    unsigned range=(unsigned)SDL_min(4095L,lroundf(hypotf(dx,dz)*TILE_UNITS));
    unsigned shade=p->room?0:(unsigned)lroundf(obstruction_at(p,dx,dz)*63);
    return 1|(angle<<1)|(range<<14)|(shade<<26);
}
#include "market_creamery_audio.inc"
#include "market_quay_audio.inc"
static SDL_atomic_t sky_pose[5];
static void weather_positions(const Market *m,float yaw,int silent,int concert,unsigned *pose)
{
    if(!m)return;
    const Walker *p=&m->player;
    const Weather *s=&m->weather;
    pose[1]=s->strike;
    if(silent || (m->quiet_tiles && m->muted==7) || m->score.page || s->quiet)return;
    int sky=sky_at(p->clock),wet=sky==SKY_RAIN || sky==SKY_STORM;
    pose[0]=sky | (!!p->room<<2) | (concert<<3) | (s->lead<<4);
    if(p->room){
        if(wet && p->room==WINTER_GARDEN+1)
            pose[2]=point_word(p,yaw,-.8f,6.8f,0);
        return;
    }
    for(int i=0;i<3;i++){
        /* The dry city has a morning brass call, a night coil and a
           mist drone. Rain brings out the Glasshouse roof in D. */
        int id=sky==SKY_STORM?circuit_voice[i].person:
               sky==SKY_FOG && i==0?4:sky==SKY_RAIN && i==1?3:
               wet && i==0?0:sky==SKY_FOG && i==2?5:
               night_at(p->clock) && i==1?2:
               sky==SKY_CLEAR && !night_at(p->clock) && p->clock%CITY_DAY<720 && i==0?1:-1;
        if(id<0)continue;
        Address a=appointment(p->clock,id);
        float x=concert?sky_return[i][0]:a.x,z=concert?sky_return[i][1]:a.z;
        if(hypotf(x-p->x,z-p->z)<26)pose[2+i]=point_word(p,yaw,x,z,0);
    }
}
static void publish_pose(Market *m)
{
    publish_score(m);
    int floor=m && m->east.page==EAST_FLOOR;
    int preview=m && m->east.page==EAST_VISITOR && m->east.who==halls[m->east.hall].keeper;
    int concert=m && m->east.show && !m->player.room && in_court(&m->player);
    int storm=m && m->weather.playing && !m->player.room && in_court(&m->player) &&
        !m->score.page && !m->weather.quiet && !concert && !floor && !preview;
    int isolate=floor || preview || concert || storm;
    if(floor){
        int n=m->east.deck[m->east.hall].pos.player;
        float x=n%8*1.65f,z=n/8*1.65f;
        m->space=(MarketSpace){.wall={x,11.55f-x,11.55f-z,z}};
    }else if(m)m->space=measure_space(&m->player);
    float yaw=m?listener_yaw(m):0;
    if(floor)yaw=0;
    unsigned tiles[MARKET_TILES]={0},deck=0;
    int input=0;
    unsigned relay[RELAYS][2]={{0}};
    if(m && !m->quiet_tiles && !storm){
        const Walker *p=&m->player;
        const East *e=&m->east;
        if(floor){
            /* A latched floor pickup moves its source up to the front bus.
               Free weights stay relative to the listener on the board. */
            const EastMove *pos=&e->deck[e->hall].pos;
            Walker listener={.room=1};
            for(int k=0;k<2;k++){
                int n=pos->cube[k],a=pos->player;
                int connected=!!(east_cells(e->hall,'*')&east_bit(n));
                float dx=connected?(n%8-3.5f)*.88f:(n%8-a%8)*2.8f;
                float dz=connected?1.f:(a/8-n/8)*2.8f;
                tiles[halls[e->hall].pair[k]]=point_word(&listener,0,dx,dz,0);
            }
        }else if(preview){
            tiles[halls[e->hall].pair[e->choice]]=point_word(p,0,p->x,p->z,1);
        }else for(int i=0;i<MARKET_TILES;i++){
            int h=east_line(i);
            if(!p->room && in_court(p) && (e->save.live&(1<<h))){
                int k=(halls[h].pair[1]==i)^((e->save.reverse>>h)&1);
                float x,z;east_speaker(e,2*h+k,m->time,&x,&z);
                tiles[i]=point_word(p,yaw,x,z,0);
            }else if(p->spot[i].room==p->room && (p->tiles&(1<<i)))
                tiles[i]=point_word(p,yaw,p->spot[i].x,p->spot[i].z,p->held==i+1);
        }
        if(p->room){
            Block b=furnishing(p->room-1,2);
            input=deck_source(p);
            /* A physical copy in this room already supplies the sound. */
            if(input && !tiles[input-1])deck=point_word(p,yaw,b.x,b.z-.52f,0);
        }
        for(int i=0;i<RELAYS;i++)if(!isolate && !p->room && p->patch[i]){
            Block b=blocks[FIRST_RELAY+i],r=blocks[FIRST_SPEAKER+i];
            /* The source is on the cabinet face. Aim the return inward. */
            float yaw0=stations[i].yaw;
            relay[i][0]=point_word(p,yaw,b.x-.78f*sinf(yaw0),b.z-.78f*cosf(yaw0),0);
            if(!p->solo || p->solo==i+1)
                relay[i][1]=point_word(p,yaw,r.x+(33-r.x)*.28f,r.z+(34-r.z)*.28f,0);
        }
    }
    unsigned sky[5]={0};
    weather_positions(m,yaw,floor || preview || concert,storm,sky);
    unsigned door,mix=creamery_positions(m,yaw,isolate || (m && m->quay.inside),&door);
    quay_publish(m);
    SDL_AtomicAdd(&pose_epoch,1);
    SDL_AtomicSet(&march_door,(int)door);
    SDL_AtomicSet(&march_mix,(int)mix);
    for(int i=0;i<5;i++)SDL_AtomicSet(&sky_pose[i],(int)sky[i]);
    if(m)publish_space(m,yaw);
    else SDL_AtomicSet(&space_pose[INDOORS],0);
    SDL_AtomicSet(&deck_pose,(int)deck);SDL_AtomicSet(&deck_tile,input);
    for(int i=0;i<MARKET_TILES;i++)SDL_AtomicSet(&tile_pose[i],(int)tiles[i]);
    unsigned patch=0;
    for(int i=0;i<RELAYS;i++){
        if(m && !isolate && !m->quiet_tiles && !m->player.room)patch|=(unsigned)m->player.patch[i]<<(i*8);
        for(int j=0;j<2;j++)SDL_AtomicSet(&repeats[i][j],(int)relay[i][j]);
    }
    SDL_AtomicSet(&patch_pose,(int)patch);
    for(int i=0;i<VANS;i++){
        unsigned word=0;
        if(m){
            const Walker *p=&m->player;
            /* Filter outdoor vans through the door. The local room
               coordinates have no relation to a parked van's position. */
            float dx=p->rig[i].x-p->x,dz=p->rig[i].z-p->z;
            if(p->room){
                const Venue *v=&venues[p->room-1];
                float outside=hypotf(p->rig[i].x-v->x,p->rig[i].z-v->z);
                dx=-p->x;dz=-p->z-outside;
            }
            int cabin=p->driver==i+1;
            float angle=cabin?0:remainderf(yaw-atan2f(dx,dz),6.28318531f);
            unsigned bearing=(unsigned)lroundf((angle+3.14159265f)*4096);
            unsigned range=(unsigned)SDL_min(16383L,lroundf(hypotf(dx,dz)*VAN_UNITS));
            word=1|(bearing<<1)|(range<<16)|((isolate?1u:((m->muted>>i)&1u))<<30);
            if(m->array)word|=0x80000000u;
        }
        SDL_AtomicSet(&source_pose[i],(int)word);
    }
    SDL_AtomicAdd(&pose_epoch,1);
}
static float range_gain(float distance)
{
    return 1.f/(1.f+.012f*distance*distance);
}
/* Combine bearings of simultaneous copies of one loop before processing
   its samples. Each copy has its own path gain and shares the loop clock. */
static void add_tile_point(float *t,unsigned word,int acoustics,float level,unsigned rate)
{
    float d=((word>>14)&4095u)/(float)TILE_UNITS;
    float angle=((word>>1)&8191u)/1024.f-3.14159265f;
    float shade=acoustics?(word>>26)/63.f:0;
    float gain=range_gain(d)*wall_gain(shade)*level;
    TsFoaEncoder e={0};
    ts_foa_encoder_prepare(&e,TS_RPP_ENCODER_POINT,1,angle,0,0);
    for(int j=0;j<3;j++)t[j]+=(float)e.matrix[j][0]*gain;
    t[3]=fmaxf(t[3],1-expf(-6.28318531f*(480+10000*gain*(1-shade))/rate));
}
#include "market_weather_audio.inc"
int market_audio_begin(MarketAudio *s,unsigned rate,int canvas)
{
    if(rate<8000 || rate>384000)return 0;
    int epoch=SDL_AtomicGet(&pose_epoch);
    unsigned pose[VANS],space[ROOM_WORDS];
    for(int i=0;i<VANS;i++)pose[i]=(unsigned)SDL_AtomicGet(&source_pose[i]);
    if(!pose[0] && !s->live)return 0;
    for(int i=0;i<ROOM_WORDS;i++)space[i]=(unsigned)SDL_AtomicGet(&space_pose[i]);
    unsigned tiles[MARKET_TILES];
    for(int i=0;i<MARKET_TILES;i++)tiles[i]=(unsigned)SDL_AtomicGet(&tile_pose[i]);
    unsigned relay[RELAYS][2];
    unsigned patch=(unsigned)SDL_AtomicGet(&patch_pose);
    unsigned deck=(unsigned)SDL_AtomicGet(&deck_pose);
    int input=SDL_AtomicGet(&deck_tile);
    for(int i=0;i<RELAYS;i++)for(int j=0;j<2;j++)
        relay[i][j]=(unsigned)SDL_AtomicGet(&repeats[i][j]);
    unsigned sky[5];
    for(int i=0;i<5;i++)sky[i]=(unsigned)SDL_AtomicGet(&sky_pose[i]);
    unsigned door=(unsigned)SDL_AtomicGet(&march_door);
    unsigned mix=(unsigned)SDL_AtomicGet(&march_mix);
    /* Retain the last smooth targets for one block if a publish overlapped. */
    if((epoch&1) || SDL_AtomicGet(&pose_epoch)!=epoch)return s->live;
    unsigned word=pose[0];
    if(word)atomic_store_explicit(&device_rate,rate,memory_order_relaxed);
    if(rate!=s->rate){
        s->rate=rate;s->filter=1.f-expf(-80.f/rate);
        s->crossing=1.f-expf(-10.f/rate);
    }
    /* Allow about half a second to settle after a physical cut, then
       resume the usual short smoothing for panning and performance. */
    if(s->live && word && s->boundary!=space[BOUNDARY])s->settling=rate*3/5;
    s->boundary=space[BOUNDARY];
    if(!word || space[SILENT_CITY])s->settling=0;
    if(word)s->to_array=(float)(word>>31);
    if(!s->live){
        s->random=0x5a7bde31u;s->beat=1;s->step=31;s->live=1;
        s->route=s->to_array;
    }
    int acoustics=word && unpack(space[ZONES],3)>.5f;
    int inside=word && space[INDOORS];
    int monitor=!(s->to_array && !canvas);
    creamery_prepare(&s->creamery,word?rate:0,door,mix,
                     monitor && !space[SILENT_CITY],acoustics);
    quay_prepare(&s->quay,word?rate:0,monitor && !space[SILENT_CITY]);
    int audible=weather_prepare(s,sky,monitor,acoustics);
    for(int i=0;i<VANS;i++){
        float d=((pose[i]>>16)&16383u)/(float)VAN_UNITS;
        float bearing=((pose[i]>>1)&32767u)/4096.f-3.14159265f;
        TsFoaEncoder e={0};
        ts_foa_encoder_prepare(&e,TS_RPP_ENCODER_POINT,1,bearing,0,0);
        /* The on-board rig stays centred, leaving space for passing sources. */
        float gain=d==0?.65f:range_gain(d);
        if(inside)gain*=.12f;
        if(!word || (pose[i]&(1u<<30)) || (s->to_array && !canvas))gain=0;
        if(gain>0)audible=1;
        float occlusion=acoustics?unpack(space[SHADOWS],i):0;
        gain*=wall_gain(occlusion);
        for(int k=0;k<3;k++)s->target[i][k]=(float)e.matrix[k][0]*gain;
        float cutoff=(1900+13900*gain)*(.74f+.26f*cosf(bearing));
        cutoff+=(480-cutoff)*occlusion;
        s->target[i][3]=1-expf(-6.28318531f*cutoff/rate);
    }
    s->playing=0;
    for(int i=0;i<MARKET_TILES;i++){
        float *t=s->tiles[i].target;
        int on_deck=deck && input==i+1;
        int repeated=0;
        for(int k=0;k<RELAYS;k++)if(((patch>>(8*k))&255u)==(unsigned)i+1)repeated=k+1;
        if((!tiles[i] && !on_deck && !repeated) || !monitor){
            t[0]=t[1]=t[2]=0;
            if(s->tiles[i].current[0]>.00001f)s->playing=1;
            continue;
        }
        t[0]=t[1]=t[2]=t[3]=0;
        if(tiles[i])add_tile_point(t,tiles[i],acoustics,1,rate);
        if(on_deck)add_tile_point(t,deck,acoustics,1.12f,rate);
        if(repeated)for(int j=0;j<2;j++){
            unsigned v=relay[repeated-1][j];
            if(v)add_tile_point(t,v,acoustics,1.2f,rate);
        }
        s->playing=audible=1;
    }
    /* A short, repeatable broadband tap with its own noise state. Never
       advance the percussion generator or retrigger the material bank. */
    int listen=inside && monitor && !space[SILENT_CITY];
    if(!listen){
        s->knock_left=0;
    }else if(space[KNOCK]!=s->knock_id){
        s->knock_left=rate/24;
        s->knock_random=747796405u;
        s->knock_level=.91f;s->knock_low=0;
    }
    s->knock_id=space[KNOCK];
    room_prepare(&s->room,space,rate,acoustics && (audible || listen));
    if(!word && !s->sky.active && !s->playing && s->current[0][0]+s->current[1][0]+s->current[2][0]<.00001f){
        memset(s,0,sizeof *s);return 0;
    }
    s->score.monitor=monitor;
    return 1;
}
static float osc(MarketAudio *s,int i,float hz,float mod)
{
    double a=s->phase[i]+hz*(6.283185307179586/s->rate);
    s->phase[i]=a>=6.283185307179586?a-6.283185307179586:a;
    return sinf((float)a+mod);
}
static float ring_decay(float hz,unsigned rate)
{
    return 1.f-hz/rate;
}
/* One free-running sixteenth-note clock at 92 BPM. Muting, walking and
   rotating change the mix without retriggering or seeking a source. */
static void voices(MarketAudio *s,float *v)
{
    unsigned r=s->rate;
    if(s->beat>=1){
        s->beat-=1;s->step=(s->step+1)&31;
        unsigned n=s->step;
        if((0x44410481u>>n)&1){s->kick=1;s->phase[6]=0;}
        if(n%16==4 || n%16==12)s->snare=n==20?.55f:1;
        if(n%4==2 || n==13 || n==29 || n==31)s->hat=n%4==2?.8f:.37f;
        if(n==0 || n==6 || n==11 || n==19 || n==26){
            int b=n==6 || n==19?1:n==11?2:0;
            s->bell[b]=n==26?.48f:1;
        }
    }
    s->beat+=368./(60*r);
    const float root=73.41619f;
    float slow=osc(s,0,.087f,0),tide=osc(s,1,.137f,.31f);
    float grain=osc(s,2,root*3.002f,slow);
    float bow=osc(s,3,root,grain*(.63f+.49f*slow));
    float edge=osc(s,4,root*2.008f,.6f*grain+tide);
    float fifth=osc(s,5,root*1.5f,.4f*edge);
    v[0]=(.23f*bow+.11f*edge+.13f*fifth)*(.62f+.11f*tide);
    s->random=s->random*1664525u+1013904223u;
    float noise=(s->random>>8)*(2.f/16777216.f)-1;
    s->noise_low+=.25f*(noise-s->noise_low);
    float k=s->kick;
    float kick=osc(s,6,root*.75f+122*k*k*k*k,0);
    float drum=osc(s,7,root*2.5f,1.8f*s->noise_low);
    v[1]=.58f*k*kick+s->snare*(.29f*drum+.35f*s->noise_low)
        +.13f*s->hat*(noise-s->noise_low);
    s->kick*=ring_decay(11,r);s->snare*=ring_decay(18,r);s->hat*=ring_decay(39,r);
    const float partial[]={4,6,9};
    v[2]=0;
    for(int b=0;b<3;b++){
        float f=root*partial[b],a=s->bell[b];
        float mod=osc(s,8+2*b,f*2.006f,.22f*slow);
        float tone=osc(s,9+2*b,f,(.24f+2.85f*a*a)*mod);
        v[2]+=.47f*a*(1.f-a*a*a*a*a*a)*tone;
        s->bell[b]*=ring_decay(1.05f+b*.27f,r);
    }
}
MarketFrame market_audio_frame(MarketAudio *s)
{
    float raw[3],field[3]={0};
    s->motion=s->settling?s->crossing:s->filter;
    if(s->settling)s->settling--;
    voices(s,raw);
    for(int i=0;i<3;i++){
        float *c=s->current[i];
        for(int j=0;j<4;j++)c[j]+=s->motion*(s->target[i][j]-c[j]);
        s->low[i]+=c[3]*(raw[i]-s->low[i]);
        for(int j=0;j<3;j++)field[j]+=c[j]*s->low[i];
    }
    if(s->sky.active)weather_mix(s,field);
    if(s->playing)mix_tiles(s,field);
    else s->cursor=0;
    if(s->knock_left){
        float n=(float)roll(&s->knock_random)*(2.f/16777216.f)-1;
        s->knock_low+=fminf(1,11800.f/s->rate)*(n-s->knock_low);
        float tap=s->knock_level*s->knock_low;
        field[0]+=.70710678f*tap;field[1]+=tap;
        s->knock_level*=ring_decay(149,s->rate);
        s->knock_left--;
    }
    s->elapsed+=1./s->rate;
    room_process(&s->room,field);
    creamery_output(&s->creamery,field,s->motion);
    quay_output(&s->quay,field,s->motion,s->filter);
    if(s->score.monitor)score_output(s,field);
    s->route+=s->filter*(s->to_array-s->route);
    if(fabsf(s->to_array-s->route)<.00005f)s->route=s->to_array;
    float mid=.94f*field[0]+.17f*field[1],side=.47f*field[2];
    MarketFrame out={.left=(mid+side)*(1-s->route),.right=(mid-side)*(1-s->route)};
    for(int j=0;j<3;j++)out.field[j]=field[j]*s->route;
    /* A cluster of vans under the deck can sum above full scale. Link
       the soft knee across both ears and the whole field to preserve bearing. */
    float peak=fmaxf(fabsf(out.left),fabsf(out.right));
    for(int j=0;j<3;j++)peak=fmaxf(peak,fabsf(out.field[j]));
    if(peak>.82f){
        float over=peak-.82f;
        float trim=(.82f+.16f*over/(.16f+over))/peak;
        out.left*=trim;out.right*=trim;
        for(int j=0;j<3;j++)out.field[j]*=trim;
    }
    /* Stereo monitor before the host routing split. A direct array
       performance can still make a stereo reference take. */
    if(atomic_load_explicit(&taking,memory_order_relaxed)){
        float l=mid+side,r=mid-side;
        float high=fmaxf(fabsf(l),fabsf(r));
        if(high>.82f){
            float over=high-.82f,trim=(.82f+.16f*over/(.16f+over))/high;
            l*=trim;r*=trim;
        }
        capture_frame(s->rate,l,r);
    }
    return out;
}
void market_audio_callback(void *state,Uint8 *out,int bytes)
{
    MarketAudio *s=state;
    memset(out,0,(size_t)bytes);
    if(!market_audio_begin(s,48000,0))return;
    float *samples=(float *)out;
    for(int i=0;i+1<bytes/(int)sizeof(float);i+=2){
        MarketFrame f=market_audio_frame(s);
        samples[i]=SDL_clamp(f.left,-.98f,.98f);
        samples[i+1]=SDL_clamp(f.right,-.98f,.98f);
    }
}
