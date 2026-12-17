/* Control-thread storage. Project snapshots, sounding voices and undo entries
   all hold routes by value. Share equal sets and retain them like FX patches. */
#include <stdlib.h>
#include <stdatomic.h>
static atomic_flag fx_sets_lock=ATOMIC_FLAG_INIT;
static TsSourceFxSends *fx_sets;
static void fx_sets_free(void)
{
    while(fx_sets){TsSourceFxSends *next=fx_sets->next;free(fx_sets);fx_sets=next;}
}
int ts_source_fx_load(TsSourceRoute *r,const TsSourceFxSend *s,unsigned count)
{
    if(!count){r->fx=NULL;return 1;}
    if(!s || (count && (SIZE_MAX-sizeof(TsSourceFxSends))/count<sizeof(*s)))return 0;
    for(unsigned i=0;i<count;++i){
        if(!s[i].id || s[i].gain<1 || s[i].gain>2000 || (unsigned)s[i].key>1)return 0;
        if(i && (s[i-1].id>s[i].id || (s[i-1].id==s[i].id && s[i-1].key>=s[i].key)))return 0;
    }
    size_t bytes=count*sizeof(*s);
    while(atomic_flag_test_and_set(&fx_sets_lock)){}
    TsSourceFxSends *p=fx_sets;
    while(p && (p->count!=count || memcmp(p->send,s,bytes)))p=p->next;
    if(!p){
        p=malloc(sizeof(*p)+bytes);
        if(p){
            if(!fx_sets)atexit(fx_sets_free);
            p->count=count;memcpy(p->send,s,bytes);p->next=fx_sets;fx_sets=p;
        }
    }
    atomic_flag_clear(&fx_sets_lock);
    if(!p)return 0;
    r->fx=p;return 1;
}
int ts_source_fx_gain(const TsSourceRoute *r,uint32_t id,int key)
{
    if(r && r->fx)for(unsigned i=0;i<r->fx->count;++i){
        TsSourceFxSend s=r->fx->send[i];if(s.id==id && s.key==key)return s.gain;
    }
    return 0;
}
int ts_source_fx_set(TsSourceRoute *r,uint32_t id,int key,int gain)
{
    if(!id || (unsigned)key>1 || gain<0 || gain>2000)return 0;
    if(ts_source_fx_gain(r,id,key)==gain)return 1;
    unsigned count=r->fx?r->fx->count:0,n=0;
    TsSourceFxSend *s=calloc((size_t)count+1,sizeof(*s));if(!s)return 0;
    for(unsigned i=0;i<count;++i){
        TsSourceFxSend old=r->fx->send[i];
        if(gain && (old.id>id || (old.id==id && old.key>=key))){
            s[n++]=(TsSourceFxSend){id,gain,key};gain=0;
        }
        if(old.id!=id || old.key!=key)s[n++]=old;
    }
    if(gain)s[n++]=(TsSourceFxSend){id,gain,key};
    int ok=ts_source_fx_load(r,s,n);free(s);return ok;
}

/* A mix travels through source, subgroup and graph buffers on one render
   thread. Keep common routes inline. For dense mixes use preallocated
   frame scratch, with generation checks so a stale handoff cannot play
   another frame's audio. A page counts independent sounding source groups,
   never cables or destinations. No heap work on render threads. */
enum { FX_PAGE_ITEMS=32,FX_PAGE_COUNT=8192 };
typedef struct {
    uint64_t generation,previous;
    TsFxContribution part[FX_PAGE_ITEMS];
} FxMixPage;
struct TsFxMixScratch {
    uint64_t sequence;
    FxMixPage pages[FX_PAGE_COUNT];
};
/* Only the binding is thread-local. Large static TLS prevents JACK and
   other small-stack backend threads from starting on Linux. */
static _Thread_local TsFxMixScratch *fx_scratch;
static atomic_uint fx_epoch;
TsFxMixScratch *ts_source_fx_scratch_new(void)
{
    TsFxMixScratch *p=calloc(1,sizeof(*p));
    if(p)p->sequence=((uint64_t)atomic_fetch_add(&fx_epoch,1)+1)<<32;
    return p;
}
size_t ts_source_fx_scratch_bytes(void){return sizeof(TsFxMixScratch);}
TsFxMixScratch *ts_source_fx_bind(TsFxMixScratch *next)
{
    TsFxMixScratch *previous=fx_scratch;
    fx_scratch=next;return previous;
}
static FxMixPage *fx_page(uint64_t key)
{
    if(!fx_scratch)return NULL;
    FxMixPage *page=&fx_scratch->pages[key%FX_PAGE_COUNT];
    return key && page->generation==key?page:NULL;
}
static TsFxContribution *fx_mix_part(TsSourceRouteMix *mix,unsigned i)
{
    if(i<TS_FX_MIX_INLINE)return &mix->fx[i];
    unsigned page=(mix->fx_count-1-TS_FX_MIX_INLINE)/FX_PAGE_ITEMS;
    unsigned index=i-TS_FX_MIX_INLINE;
    FxMixPage *p=fx_page(mix->fx_overflow);
    while(p && page-->index/FX_PAGE_ITEMS)p=fx_page(p->previous);
    return p?&p->part[index%FX_PAGE_ITEMS]:NULL;
}
const TsFxContribution *ts_source_fx_frame(const TsSourceRouteMix *mix,unsigned i)
{return i<mix->fx_count?fx_mix_part((TsSourceRouteMix *)mix,i):NULL;}
static void fx_accumulate(TsSourceRouteMix *mix,const TsSourceFxSends *s,TsStereoFrame x)
{
    if(!x.l && !x.r)return;
    for(unsigned i=0;i<mix->fx_count && i<TS_FX_MIX_INLINE;++i)if(mix->fx[i].sends==s){
        mix->fx[i].frame.l+=x.l;mix->fx[i].frame.r+=x.r;return;
    }
    if(mix->fx_count>=TS_FX_MIX_INLINE && !fx_scratch)return;
    unsigned i=mix->fx_count++;
    if(i>=TS_FX_MIX_INLINE && (i-TS_FX_MIX_INLINE)%FX_PAGE_ITEMS==0) {
        uint64_t key=++fx_scratch->sequence;FxMixPage *p=&fx_scratch->pages[key%FX_PAGE_COUNT];
        p->generation=key;p->previous=mix->fx_overflow;mix->fx_overflow=key;
    }
    TsFxContribution *part=fx_mix_part(mix,i);
    if(part)*part=(TsFxContribution){s,x};
}
static void fx_mix_add(TsSourceRouteMix *to,const TsSourceRouteMix *from,float gain)
{
    unsigned count=from->fx_count;
    for(unsigned i=0;i<count;++i){
        const TsFxContribution *part=ts_source_fx_frame(from,i);if(!part)break;
        fx_accumulate(to,part->sends,(TsStereoFrame){part->frame.l*gain,part->frame.r*gain});
    }
}
