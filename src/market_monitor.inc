/* A small read-only snapshot bridges the two hosts. The SDL thread owns
   the album. The callback can only read it while it holds this try-lock,
   and renders into private storage before releasing the lock. */
typedef struct {
    const Album *album;
    Wiring wiring;
    unsigned cue,audition;
    int board,master,playing,seek,solo,mute,tour;
} Monitor;
static Monitor control;
static SDL_SpinLock score_lock;
static SDL_atomic_t score_head,score_active;

static void publish_score(const Market *m)
{
    const Score *q=m?&m->score:NULL;
    if((!q || !q->album) && !SDL_AtomicGet(&score_active))return;
    SDL_AtomicLock(&score_lock);
    if(q && q->album){
        control=(Monitor){q->album,q->progress,q->cue,q->audition,q->page!=STREET,
            q->page==LISTEN || (q->page==STREET && complete(q) && q->playing),
            q->playing,q->seek,q->solo,(m->muted==7 && m->quiet_tiles) || m->east.page==EAST_FLOOR ||
                (m->east.page==EAST_VISITOR && m->east.who==halls[m->east.hall].keeper) ||
                ((m->east.show || (m->weather.playing && !m->weather.quiet)) && !q->page),q->tour};
    }else control=(Monitor){0};
    SDL_AtomicSet(&score_active,control.album!=NULL);
    SDL_AtomicUnlock(&score_lock);
}
static float score_sample(const Fragment *c,double sample)
{
    int i=(int)sample;
    float t=(float)(sample-i);
    int k=i+1==c->length?0:i+1;
    return (c->samples[i]+t*(c->samples[k]-c->samples[i]))*c->level;
}
/* A playable reduction. Preserve the timed events and individual masks
   even when the player routes their common source with a single cable.
   Two filters suggest the two branches. The complete stereo performance
   bypasses both filters and the city's spatial response. */
static void sketch_block(ScorePlayer *s,const Monitor *p,unsigned rate)
{
    const Album *a=p->album;
    float body[MARKET_CHUNK][2]={{0}},edge[MARKET_CHUNK][2]={{0}};
    for(int i=0;i<EVENTS;i++){
        const ScoreEvent *e=&a->events[i];
        int wire=p->wiring.leads[e->source]&e->mask&3;
        double start=s->position-e->start;
        if(!wire || start>=e->duration || start+(double)MARKET_CHUNK/rate<=0)continue;
        const Fragment *c=&a->cards[e->source];
        double speed=24000.*e->speed;
        double pos=fmod(fmax(0,start)*speed,c->length);
        for(int j=0;j<MARKET_CHUNK;j++){
            float t=(float)(start+(double)j/rate);
            if(t<0)continue;
            if(t>=e->duration)break;
            float gain=e->gain;
            if(t<e->fade_in)gain*=t/e->fade_in;
            if(e->duration-t<e->fade_out)gain*=(e->duration-t)/e->fade_out;
            if(pos>=c->length)pos-=c->length;
            float v=score_sample(c,pos)*gain;
            pos+=speed/rate;
            for(int k=0;k<2;k++){
                float pan=1+(k?e->pan:-e->pan);
                if(wire&1)body[j][k]+=pan*v;
                if(wire&2)edge[j][k]+=pan*v;
            }
        }
    }
    float b=1-expf(-8400.f/rate),h=1-expf(-1450.f/rate);
    for(int j=0;j<MARKET_CHUNK;j++)for(int k=0;k<2;k++){
        s->warm[k]+=b*(body[j][k]-s->warm[k]);
        s->high[k]+=h*(edge[j][k]-s->high[k]);
        s->chunk[j][k]=.72f*s->warm[k]+.85f*edge[j][k]-.48f*s->high[k];
    }
}
static void score_block(ScorePlayer *s,unsigned rate)
{
    const Monitor *p=&control;
    memset(s->chunk,0,sizeof s->chunk);
    if(!SDL_AtomicTryLock(&score_lock))return;
    if(!p->album){
        s->duck=0;
        SDL_AtomicUnlock(&score_lock);
        return;
    }
    if(p->cue!=s->cue || p->master!=s->master || p->audition!=s->audition ||
       p->playing!=s->playing || p->mute!=s->mute || p->tour!=s->tour || p->solo!=s->solo){
        s->old[0]=s->left;s->old[1]=s->right;s->change=MARKET_CHUNK;
        s->playing=p->playing;s->mute=p->mute;s->tour=p->tour;s->solo=p->solo;
    }
    if(p->cue!=s->cue || p->master!=s->master){
        s->cue=p->cue;s->master=p->master;s->position=p->seek;
        s->warm[0]=s->warm[1]=s->high[0]=s->high[1]=0;
    }
    if(p->audition!=s->audition){
        s->audition=p->audition;s->age=0;
    }
    const Fragment *c=p->solo>0 && !p->master?&p->album->cards[p->solo-1]:NULL;
    int solo=c && s->age<2.5;
    if(p->playing && !p->mute && !p->master)sketch_block(s,p,rate);
    for(int j=0;j<MARKET_CHUNK;j++){
        if(p->playing){
            if(p->master && !p->mute && s->position<SPAN){
                int n=SDL_min((int)(s->position*48000+.0001),SPAN*48000-1);
                for(int k=0;k<2;k++)s->chunk[j][k]=p->album->mix[p->tour][2*n+k]/32768.f;
            }
            s->position+=1./rate;
            if(s->position>=SPAN)s->position-=SPAN;
        }
        if(solo && s->age<2.5){
            float env=(float)fmin(1.,fmin(s->age*42.,(2.5-s->age)*6.));
            double offset=fmod(c->length*.17+s->age*24000.,c->length);
            float y=p->mute?0:.56f*env*score_sample(c,offset);
            for(int k=0;k<2;k++)s->chunk[j][k]=y+s->chunk[j][k]*.32f;
            s->age+=1./rate;
        }
    }
    s->duck=p->board?1.f:p->mute?0.f:p->master?.87f:solo?.9f:0.f;
    SDL_AtomicSet(&score_head,(int)(s->position*1000.));
    SDL_AtomicUnlock(&score_lock);
}
static void score_output(MarketAudio *s,float *field)
{
    ScorePlayer *v=&s->score;
    if(!v->index){
        if(!SDL_AtomicGet(&score_active)){v->duck=0;return;}
        score_block(v,s->rate);
    }
    v->blend+=s->filter*(v->duck-v->blend);
    for(int j=0;j<3;j++)field[j]*=1-v->blend;
    float *lr=v->chunk[v->index];
    float f=v->change/(float)MARKET_CHUNK;
    v->left=lr[0]+f*(v->old[0]-lr[0]);v->right=lr[1]+f*(v->old[1]-lr[1]);
    if(v->change)v->change--;
    field[0]+=(v->left+v->right)*(.5f/.94f);
    field[2]+=(v->left-v->right)*(.5f/.47f);
    v->index=(v->index+1)%MARKET_CHUNK;
}
