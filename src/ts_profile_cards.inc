/* Audio is the only writer to each counter. The control thread publishes
   stable pages before a graph goes live. An edit never moves a page out
   from under a callback or the CPU window. Only sampled rows are published. */
#include <limits.h>
#include <stdlib.h>
typedef struct ProfileMeter {
    struct ProfileMeter *next;
    uint64_t ticks;
    unsigned epoch,queued,transition;
    TsProfileChildValue value;
    PublishedEffect published;
    atomic_uint board,published_epoch;
} ProfileMeter;
typedef struct {
    ProfileMeter card;
    ProfileMeter child[TS_PROFILE_BOARD_SLOTS];
} ProfileCard;
static _Atomic(ProfileCard *) profile_pages[sizeof(unsigned)*CHAR_BIT];
static ProfileMeter *profile_dirty;
static atomic_int profile_high;
static void profile_release_pages(void)
{
    for(size_t i=0;i<sizeof(profile_pages)/sizeof(profile_pages[0]);++i)
        free(atomic_load(&profile_pages[i]));
}
static ProfileCard *profile_card(unsigned slot)
{
    if(slot<TS_MATRIX_EFFECT_CAPACITY)return NULL;
    unsigned base=TS_MATRIX_EFFECT_CAPACITY,i=0;
    while(slot/2>=base){base*=2;++i;}
    ProfileCard *p=atomic_load_explicit(&profile_pages[i],memory_order_acquire);
    return p?p+(slot-base):NULL;
}
void ts_profile_prepare_cards(int limit)
{
    for(unsigned base=TS_MATRIX_EFFECT_CAPACITY,i=0;base<(unsigned)limit;base*=2,++i) {
        if(atomic_load(&profile_pages[i]))continue;
        ProfileCard *p=calloc(base,sizeof(*p)),*empty=NULL;
        if(!p)return; /* Meter storage must never block audio graph activation. */
        if(!atomic_compare_exchange_strong(&profile_pages[i],&empty,p))free(p);
        else if(!i)atexit(profile_release_pages);
    }
}
int ts_profile_card_count(void)
{
    int n=atomic_load(&profile_high);
    return n>TS_MATRIX_EFFECT_CAPACITY?n:TS_MATRIX_EFFECT_CAPACITY;
}
static void profile_meter_add(int slot,int child,uint32_t board,const TsProfileEffectIdentity *id,
    uint64_t ticks,uint64_t end,int transition)
{
    ProfileCard *p=profile_card((unsigned)slot);if(!p)return;
    ProfileMeter *m=child<0?&p->card:&p->child[child];
    TsProfileEffectValue *v=&m->value.effect;
    if(m->epoch!=lanes[1].epoch || v->identity.generation!=id->generation ||
       v->identity.id!=id->id || v->identity.type!=id->type || v->identity.patch!=id->patch ||
       v->identity.quantum!=id->quantum || m->value.board!=board){
        m->epoch=lanes[1].epoch;
        m->value=(TsProfileChildValue){.board=board,.effect.identity=*id};
        m->ticks=0;m->transition=0;
    }
    if(!m->queued) {
        m->queued=child<0?32:640;
        m->next=profile_dirty;profile_dirty=m;
        if(slot>=atomic_load_explicit(&profile_high,memory_order_relaxed))atomic_store(&profile_high,slot+1);
    }
    m->ticks+=ticks;m->transition|=transition!=0;v->last=end;
}
static void profile_flush_cards(int publish)
{
    while(profile_dirty){
        ProfileMeter *m=profile_dirty;profile_dirty=m->next;
        if(publish && m->epoch==lanes[1].epoch){
            TsProfileEffectValue *v=&m->value.effect;
            v->blocks.calls+=m->queued;v->blocks.ticks+=m->ticks*m->queued;
            if(v->blocks.peak<m->ticks)v->blocks.peak=m->ticks;
            ++v->samples;v->transitions+=m->transition;
#define PUT(field,x) atomic_store_explicit(&m->published.field,x,memory_order_relaxed)
            PUT(generation,v->identity.generation);PUT(patch,v->identity.patch);
            PUT(id,v->identity.id);PUT(type,v->identity.type);PUT(quantum,v->identity.quantum);
            PUT(calls,v->blocks.calls);PUT(ticks,v->blocks.ticks);PUT(peak,v->blocks.peak);
            PUT(samples,v->samples);PUT(transitions,v->transitions);PUT(last,v->last);
#undef PUT
            atomic_store_explicit(&m->board,m->value.board,memory_order_relaxed);
            atomic_store_explicit(&m->published_epoch,m->epoch,memory_order_relaxed);
        }
        m->queued=m->transition=0;m->ticks=0;
    }
}
static TsProfileChildValue profile_meter_read(const TsProfileSnapshot *s,unsigned slot,int child)
{
    ProfileCard *p=profile_card(slot);
    if(p)for(int tries=0;tries<4;++tries){
        unsigned rev=atomic_load_explicit(&lanes[1].revision,memory_order_acquire);
        if(rev&1)continue;
        ProfileMeter *m=child<0?&p->card:&p->child[child];
        if(atomic_load_explicit(&m->published_epoch,memory_order_relaxed)!=s->epoch)break;
        TsProfileChildValue result={0};TsProfileEffectValue *v=&result.effect;
        result.board=atomic_load_explicit(&m->board,memory_order_relaxed);
#define GET(field) atomic_load_explicit(&m->published.field,memory_order_relaxed)
        v->identity.generation=GET(generation);v->identity.patch=GET(patch);
        v->identity.id=(uint32_t)GET(id);v->identity.type=(uint32_t)GET(type);v->identity.quantum=(uint32_t)GET(quantum);
        v->blocks.calls=GET(calls);v->blocks.ticks=GET(ticks);v->blocks.peak=GET(peak);
        v->samples=GET(samples);v->transitions=GET(transitions);v->last=GET(last);
#undef GET
        atomic_thread_fence(memory_order_acquire);
        if(rev==atomic_load_explicit(&lanes[1].revision,memory_order_relaxed))return result;
    }
    return (TsProfileChildValue){0};
}
TsProfileEffectValue ts_profile_card_read(const TsProfileSnapshot *s,unsigned slot)
{return slot<TS_MATRIX_EFFECT_CAPACITY?s->effect[slot]:profile_meter_read(s,slot,-1).effect;}
TsProfileChildValue ts_profile_child_read(const TsProfileSnapshot *s,unsigned index)
{
    if(index<TS_PROFILE_CHILDREN)return s->child[index];
    return profile_meter_read(s,index/TS_PROFILE_BOARD_SLOTS-1,(int)(index%TS_PROFILE_BOARD_SLOTS));
}
