/* The city owns its own material. A discovered sound stays at the landmark.
   The audio thread never holds a reference to a bank between chunks. */
enum { TILE_RATE=24000, TILE_FRAMES=TILE_RATE*8 };
struct SoundBank {
    unsigned count,version,length[MARKET_TILES];
    float pcm[MARKET_TILES][TILE_FRAMES];
};
static SDL_atomic_t tile_pose[MARKET_TILES];
static SoundBank *bank;
static SDL_SpinLock bank_lock;
static void swap_bank(SoundBank *next)
{
    static unsigned serial;
    if(next)next->version=++serial;
    SDL_AtomicLock(&bank_lock);
    SoundBank *old=bank;
    bank=next;
    SDL_AtomicUnlock(&bank_lock);
    free(old);
}
static unsigned roll(unsigned *state)
{
    *state=*state*1664525u+1013904223u;
    return *state>>8;
}
/* Render two bars in D off the audio thread. Match each object's material
   with a different envelope and spectrum. N rolls new ratios and rhythms. */
static void populate(Market *m)
{
    SoundBank *b=calloc(1,sizeof *b);
    if(!b)return;
    const unsigned frames=(unsigned)lround(8.*60*TILE_RATE/92);
    for(int i=0;i<MARKET_TILES;i++){
        float ratio=((float[]){1,1.5f,2,2.25f})[roll(&m->seed)%4];
        float w=6.28318531f*73.41619f*ratio;
        unsigned subdivision=8+4*(roll(&m->seed)%3);
        unsigned hits=roll(&m->seed)|0x1111u;
        float low=0,bass=0;
        for(unsigned j=0;j<frames;j++){
            float t=j/(float)TILE_RATE,phase=t*w,beat=j*subdivision/(float)frames;
            float f=beat-floorf(beat);
            float hit=((hits>>(unsigned)beat)&1u)?1.f:.27f;
            float n=((int)roll(&m->seed)-8388608)/8388608.f;
            low+=.21f*(n-low);bass+=.013f*(low-bass);
            float sound=0;
            switch(i){
            case 0: /* Water */
                sound=hit*.24f*expf(-7*f)*sinf(phase*4-4*expf(-28*f))+.059f*low;
                break;
            case 1: /* Brass */
                sound=.132f*sinf(2*phase+.71f*sinf(phase*3))*(.6f+.4f*cosf(t*4.82f));
                break;
            case 2: /* Coil */
                sound=.19f*hit*expf(-4*f)*sinf(3*phase+3.8f*sinf(phase*4.013f));
                break;
            case 3: /* Ember */
                sound=hit*expf(-14*f)*(.14f*(n-low)+.15f*sinf(phase*1.5f));
                break;
            case 4: /* Wind */
                sound=.69f*bass+.051f*sinf(phase*1.5f+.85f*sinf(2.4f*t));
                break;
            case 5: /* Void */
                sound=.124f*sinf(phase*.5f+.47f*sinf(phase))+.048f*sinf(phase*1.503f);
                break;
            }
            b->pcm[i][j]=sound*fminf(1,SDL_min(j,frames-1-j)/360.f);
        }
        b->length[i]=frames;
    }
    b->count=MARKET_TILES;
    swap_bank(b);
    SDL_strlcpy(m->materials.origin,"GENERATED",sizeof m->materials.origin);
}
static void tile_chunk(MarketAudio *s)
{
    /* One bounded attempt per chunk. The UI only locks to exchange pointers. */
    int acquired=SDL_AtomicTryLock(&bank_lock);
    const SoundBank *b=acquired?bank:NULL;
    unsigned version=b?b->version:0;
    double step=TILE_RATE/(double)s->rate;
    for(int i=0;i<MARKET_TILES;i++){
        float *dst=s->tiles[i].pcm;
        float start=dst[MARKET_CHUNK-1];
        if(b){
            unsigned k=i%b->count,n=b->length[k];
            double pos=fmod(s->elapsed*TILE_RATE,n);
            for(int j=0;j<MARKET_CHUNK;j++){
                unsigned a=(unsigned)pos;
                float x=b->pcm[k][a],y=b->pcm[k][a+1==n?0:a+1];
                dst[j]=x+(y-x)*(float)(pos-a);
                pos+=step;
                if(pos>=n)pos-=n;
            }
        }else memset(dst,0,MARKET_CHUNK*sizeof *dst);
        if(s->version!=version)for(int j=0;j<MARKET_CHUNK;j++){
            float f=(j+1)/(float)MARKET_CHUNK;
            dst[j]=start+(dst[j]-start)*f;
        }
    }
    if(acquired)SDL_AtomicUnlock(&bank_lock);
    s->version=version;
}
static void mix_tiles(MarketAudio *s,float *field)
{
    if(!s->cursor)tile_chunk(s);
    for(int i=0;i<MARKET_TILES;i++){
        float *c=s->tiles[i].current;
        for(int j=0;j<4;j++)c[j]+=s->filter*(s->tiles[i].target[j]-c[j]);
        float raw=s->tiles[i].pcm[s->cursor];
        s->tiles[i].low+=c[3]*(raw-s->tiles[i].low);
        for(int j=0;j<3;j++)field[j]+=c[j]*s->tiles[i].low;
    }
    s->cursor=(s->cursor+1)%MARKET_CHUNK;
}
