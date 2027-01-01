/* All visibility work runs at simulation cadence. Clipping a source ray
   against a footprint gives a continuous thickness near building corners. */
static float soft_edge(float x)
{
    x=SDL_clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}
static int clip_span(float offset,float delta,float radius,float *start,float *end)
{
    if(fabsf(delta)<.00001f)return fabsf(offset)<radius;
    float a=(-radius-offset)/delta,b=(radius-offset)/delta;
    *start=fmaxf(*start,fminf(a,b));*end=fminf(*end,fmaxf(a,b));
    return *end>*start;
}
static float obstruction_at(const Walker *p,float dx,float dz)
{
    float len=hypotf(dx,dz);
    if(len<.5f)return 0;
    float blocked=0;
    /* Sample across the width of the speaker bank to soften pillar edges. */
    for(int ray=-2;ray<=2;ray++){
        float x=dx+.34f*ray*dz/len,z=dz-.34f*ray*dx/len;
        float depth=0;
        for(unsigned k=0;k<SDL_arraysize(blocks);k++){
            Block b=blocks[k];
            float a=0,t=1;
            if(!clip_span(p->x-b.x,x,b.w*.5f,&a,&t) ||
               !clip_span(p->z-b.z,z,b.d*.5f,&a,&t))continue;
            /* Fabric and an open counter screen less sound than masonry. */
            float density=b.h<3?.17f:b.h<=5?.66f:1;
            depth+=density*(t-a)*len;
        }
        blocked+=.2f*(1-expf(-.92f*depth));
    }
    return fminf(1,blocked);
}
static float obstruction(const Walker *p,int i)
{
    if(p->driver==i+1)return 0;
    return obstruction_at(p,p->rig[i].x-p->x,p->rig[i].z-p->z);
}
static MarketSpace measure_space(const Walker *p)
{
    MarketSpace a={0};
    if(p->room){
        const Venue *v=&venues[p->room-1];
        a.wall[0]=v->half+p->x;a.wall[1]=v->half-p->x;
        a.wall[2]=p->z;a.wall[3]=v->depth-p->z;
        for(int i=0;i<VANS;i++)a.shadow[i]=1;
        return a;
    }
    /* Deck spans both streets. Blend before the lip and release beyond it. */
    a.bridge=soft_edge((3.85f-fabsf(p->z-14))/2.25f)*soft_edge((30-p->x)/2);
    a.market=soft_edge((5.2f-fabsf(p->x))/2)*soft_edge((6.2f-fabsf(p->z-7))/2);
    a.lane=soft_edge((5-fabsf(p->x-22))/2)*soft_edge((9-fabsf(p->z-11))/3);
    /* Ringing gantry, damped plant canopy, hard service alley and an
       open central stage. Blend into the same field without new buffers. */
    a.bridge+=.78f*soft_edge((7-fabsf(p->x-66))/3)*soft_edge((9-fabsf(p->z-12))/4);
    a.market+=.93f*soft_edge((7-fabsf(p->x))/3)*soft_edge((10-fabsf(p->z-56))/4);
    a.lane+=soft_edge((5-fabsf(p->z-34.5f))/3)*soft_edge((10-fabsf(p->x-55))/4);
    a.lane+=.6f*soft_edge((11-fabsf(p->x-33))/4)*soft_edge((11-fabsf(p->z-34))/4);
    for(int i=0;i<VANS;i++)a.shadow[i]=obstruction(p,i);
    /* Probe the first surface west, east, south and north of the listener. */
    for(int i=0;i<4;i++)a.wall[i]=14;
    for(unsigned i=0;i<SDL_arraysize(blocks);i++){
        Block b=blocks[i];
        float x=b.x-p->x,z=b.z-p->z;
        if(fabsf(z)<b.d*.5f){
            int k=x>0;
            a.wall[k]=fminf(a.wall[k],fabsf(x)-b.w*.5f);
        }
        if(fabsf(x)<b.w*.5f){
            int k=2+(z>0);
            a.wall[k]=fminf(a.wall[k],fabsf(z)-b.d*.5f);
        }
    }
    return a;
}
static float wall_gain(float shadow)
{
    return 1-.82f*shadow;
}

/* Bundle the room with the three bearings in the same publication epoch.
   Read one coherent snapshot or use the previous block's targets. */
enum { ZONES, SHADOWS, WALLS, HEADING, INDOORS, KNOCK, SILENT_CITY, BOUNDARY, ROOM_WORDS };
static SDL_atomic_t space_pose[ROOM_WORDS];
static unsigned pack_bytes(const float *values,int n,float scale)
{
    unsigned word=0;
    for(int i=0;i<n;i++)
        word|=(unsigned)SDL_clamp((int)lroundf(values[i]*scale),0,255)<<(i*8);
    return word;
}
static float unpack(unsigned word,int index)
{
    return ((word>>(index*8))&255u)/255.f;
}
static unsigned location_id(const Market *m)
{
    unsigned place=m->creamery.inside?16+m->creamery.upper:
                   m->quay.inside?32+m->quay.ride:m->player.room;
    return place|(m->journey<<8);
}
static void publish_space(const Market *m,float yaw)
{
    const MarketSpace *a=&m->space;
    float zones[]={a->bridge,a->lane,a->market,(float)!m->dry};
    SDL_AtomicSet(&space_pose[ZONES],(int)pack_bytes(zones,4,255));
    SDL_AtomicSet(&space_pose[SHADOWS],(int)pack_bytes(a->shadow,VANS,255));
    SDL_AtomicSet(&space_pose[WALLS],(int)pack_bytes(a->wall,4,16));
    SDL_AtomicSet(&space_pose[HEADING],(int)lroundf(yaw*4096));
    int room=m->player.room;
    int profile=room?room+VENUES*treatment(&m->player):0;
    if(m->east.page==EAST_FLOOR)profile=2*VENUES+1+m->east.hall;
    SDL_AtomicSet(&space_pose[INDOORS],profile);
    /* Only physical crossings change this word. Never publish a camera
       position, zoom level or perspective as an acoustic change. */
    SDL_AtomicSet(&space_pose[BOUNDARY],(int)location_id(m));
    SDL_AtomicSet(&space_pose[KNOCK],(int)m->knocks);
    SDL_AtomicSet(&space_pose[SILENT_CITY],m->muted==7 && m->quiet_tiles);
}
static void room_prepare(MarketRoom *r,const unsigned *space,unsigned rate,int enabled)
{
    /* Only the diffuse/echo path is rate limited. The original source,
       filtering and FOA bus always run at the device sample rate. */
    if(r->rate!=rate){
        memset(r,0,sizeof *r);
        r->rate=rate;r->stride=(rate+23999)/24000;
        r->hz=(float)rate/r->stride;
        r->attack=1-expf(-25/r->hz);
        r->release=1-expf(-4.5f/r->hz);
        r->rolloff=1-expf(-6.2831853f*85/r->hz);
        const float times[]={.0297f,.0371f,.0463f,.0617f};
        for(int i=0;i<4;i++)r->length[i]=(unsigned)lroundf(times[i]*r->hz);
        r->ceiling=(unsigned)lroundf(7.f*r->hz/343.f);
        r->slap=(unsigned)lroundf(.071f*r->hz);
    }
    float yaw=(int)space[HEADING]/4096.f;
    r->target.sin_yaw=sinf(yaw);r->target.cos_yaw=cosf(yaw);
    r->target.roof=unpack(space[ZONES],0);
    r->target.lane=unpack(space[ZONES],1);
    r->target.market=unpack(space[ZONES],2);
    r->target.wet=enabled?1:0;
    /* Untreated / treated pairs. The same four delay lines keep their
       history across a doorway or a change of material. */
    static const struct { float decay,damping,send,early,roof; } presets[]={
        {.50f,.45f,.23f,.21f,.31f},{.902f,.83f,.44f,.334f,.77f},{.764f,.94f,.29f,.303f,.51f},
        {.23f,.21f,.102f,.08f,.084f},{.698f,.62f,.28f,.18f,.44f},{.546f,.41f,.18f,.162f,.26f},
        /* Tile cistern, copper rafters, ash and felt. */
        {.85f,.90f,.42f,.38f,.81f},{.74f,.74f,.32f,.25f,.64f},{.39f,.26f,.21f,.15f,.18f}
    };
    unsigned venue=space[INDOORS];
    r->target.inside=venue?1:0;
    r->next[4]=r->ceiling;
    if(venue && venue<=SDL_arraysize(presets)){
        unsigned i=venue-1;
        r->target.decay=presets[i].decay;
        r->target.damping=presets[i].damping;
        r->target.send=presets[i].send;
        r->target.early=presets[i].early;
        r->target.roof=presets[i].roof;
        float height=i<2*VENUES?venues[i%VENUES].height:((float[]){5.6f,8.f,3.7f})[i-2*VENUES];
        float path=2*(height-1.55f);
        r->next[4]=(unsigned)lroundf(path*r->hz/343.f);
    }
    for(int i=0;i<4;i++){
        float d=unpack(space[WALLS],i)*(255.f/16);
        r->target.bounce[i]=soft_edge((14-d)/5)/(1+.15f*d);
        r->next[i]=(unsigned)lroundf(fmaxf(.3f,d)*2*r->hz/343.f);
    }
}
/* Read-only taps crossfade between measured round-trip times. Simply
   slewing their read positions would bend sustained pitches on every turn. */
static float reflected_sample(const MarketRoom *r,unsigned age)
{
    return r->history[(r->write-age)&(MARKET_LINE-1)];
}
static void room_tick(MarketRoom *r,float input)
{
    MarketResponse *a=&r->now,*b=&r->target;
    float f=r->attack;
    a->roof+=(b->roof-a->roof)*(b->roof>a->roof?f:r->release);
    a->lane+=f*(b->lane-a->lane);
    a->market+=f*(b->market-a->market);
    a->inside+=f*(b->inside-a->inside);
    a->decay+=f*(b->decay-a->decay);
    a->damping+=f*(b->damping-a->damping);
    a->send+=f*(b->send-a->send);
    a->early+=f*(b->early-a->early);
    a->sin_yaw+=f*(b->sin_yaw-a->sin_yaw);
    a->cos_yaw+=f*(b->cos_yaw-a->cos_yaw);
    a->wet+=f*3*(b->wet-a->wet);
    if(fabsf(a->wet-b->wet)<.00005f)a->wet=b->wet;
    r->bass+=r->rolloff*(input-r->bass);
    float feed=input-r->bass;
    r->history[r->write]=feed;
    if(r->blend>=1 || !r->tap[0]){
        for(int i=0;i<5;i++){
            r->last[i]=r->tap[i]?r->tap[i]:r->next[i];
            r->tap[i]=r->next[i];
        }
        r->blend=0;
    }
    float wall[4];
    for(int i=0;i<4;i++){
        a->bounce[i]+=f*(b->bounce[i]-a->bounce[i]);
        float start=reflected_sample(r,r->last[i]),end=reflected_sample(r,r->tap[i]);
        wall[i]=(start+(end-start)*r->blend)*a->bounce[i];
    }
    float old=reflected_sample(r,r->last[4]);
    float roof=(old+(reflected_sample(r,r->tap[4])-old)*r->blend)*a->roof;
    r->blend+=50/r->hz;
    float slap=reflected_sample(r,r->slap)*a->roof;
    r->write=(r->write+1)&(MARKET_LINE-1);

    /* Four incommensurate, damped delay lines with an orthogonal Householder
       feedback matrix. Bound the loop gain even where zones overlap. */
    float decay=.39f+.184f*a->lane-.114f*a->market;
    decay+=(.835f-decay)*a->roof;
    float damping=.55f+.128f*a->lane-.21f*a->market;
    damping+=(.79f-damping)*a->roof;
    float send=.073f+.153f*a->lane+.042f*a->market+.386f*a->roof;
    decay+=(a->decay-decay)*a->inside;
    damping+=(a->damping-damping)*a->inside;
    send+=(a->send-send)*a->inside;
    float half=0;
    for(int i=0;i<4;i++){
        float sample=r->line[i][r->cursor[i]];
        r->tone[i]+=damping*(sample-r->tone[i]);
        half+=.5f*r->tone[i];
    }
    for(int i=0;i<4;i++){
        float out=feed*send*(i==1?-.5f:.5f)+decay*(r->tone[i]-half);
        r->line[i][r->cursor[i]]=fabsf(out)<1e-15f?0:out;
        if(++r->cursor[i]>=r->length[i])r->cursor[i]=0;
    }
    float early=.185f+.117f*a->lane-.082f*a->market+.155f*a->roof;
    early+=(a->early-early)*a->inside;
    float *t=r->tone;
    float front=early*(wall[3]-wall[2])+.54f*(t[3]-t[2]);
    float left=early*(wall[0]-wall[1])+.54f*(t[0]-t[1])+.21f*(roof-slap);
    float mono=early*(wall[0]+wall[1]+wall[2]+wall[3])+.41f*roof+.29f*slap+.83f*half;
    float next[]={.70710678f*mono,front*a->cos_yaw-left*a->sin_yaw,
                  front*a->sin_yaw+left*a->cos_yaw};
    for(int k=0;k<3;k++)r->delta[k]=(next[k]*a->wet-r->output[k])/r->stride;
}
static void room_process(MarketRoom *r,float field[3])
{
    r->sum+=field[0]*1.41421356f;
    if(++r->phase==r->stride){
        room_tick(r,r->sum/r->stride);
        r->phase=0;r->sum=0;
    }
    for(int j=0;j<3;j++){
        r->output[j]+=r->delta[j];
        field[j]+=r->output[j];
    }
}
