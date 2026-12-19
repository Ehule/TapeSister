/* Matrix controls are copied by value by project workers, Gallery snapshots,
   undo and the audio mailbox. Publish immutable records, never an editable
   realloc() buffer. The control store owns these records until shutdown.
   Live engines and render buffers have a separate, short lifetime. */
#include <stdatomic.h>
#include <limits.h>
typedef struct RackRecord {
    struct RackRecord *next;
    TsFxRack graph;
    TsMatrixEffectControls *owned;
} RackRecord;
static _Atomic(RackRecord *) rack_records;
static atomic_flag rack_lock=ATOMIC_FLAG_INIT;
static void rack_record_free(RackRecord *r)
{
    if(!r)return;
    free(r->graph.heads);free(r->graph.next);
    free(r->graph.order);free(r->graph.card);free(r->graph.cable);
    free(r->owned);free(r);
}
static void rack_store_close(void)
{
    RackRecord *r=atomic_exchange(&rack_records,NULL);
    while(r){RackRecord *next=r->next;rack_record_free(r);r=next;}
}
static void rack_publish(TsMatrixControls *c,RackRecord *r)
{
    while(atomic_flag_test_and_set(&rack_lock)) {}
    r->next=atomic_load(&rack_records);
    if(!r->next)atexit(rack_store_close);
    atomic_store(&rack_records,r);
    atomic_flag_clear(&rack_lock);
    c->rack=&r->graph;
}
static RackRecord *rack_copy(const TsFxRack *a,int count,int links,int own)
{
    if(count<0 || links<0 || own<0 || count>INT_MAX-TS_MATRIX_EFFECT_CAPACITY)return NULL;
    RackRecord *r=calloc(1,sizeof(*r));if(!r)return NULL;
    TsFxRack *g=&r->graph;
    g->count=count;g->links=links;
    if((count && (!(g->card=calloc((size_t)count,sizeof(*g->card))) ||
                  !(g->order=calloc((size_t)count,sizeof(*g->order))))) ||
       (links && !(g->cable=calloc((size_t)links,sizeof(*g->cable)))) ||
       (own && !(r->owned=calloc((size_t)own,sizeof(*r->owned))))) {
        rack_record_free(r);return NULL;
    }
    if(a && count && a->count)memcpy(g->card,a->card,(size_t)(count<a->count?count:a->count)*sizeof(*g->card));
    if(a && links && a->links)memcpy(g->cable,a->cable,(size_t)(links<a->links?links:a->links)*sizeof(*g->cable));
    return r;
}
int ts_rack_find(const TsFxRack *g,TsRackPort port)
{
    if(g && port>TS_RACK_BASE)for(int i=0;i<g->count;++i)
        if(g->card[i].fx && ts_rack_port(g->card[i].fx->id)==port)return i;
    return -1;
}
int ts_rack_source(const TsMatrixControls *c,int row)
{
    if(!c || row<0 || row>=TS_MATRIX_ROWS)return 0;
    int i=ts_matrix_effect_index(row);
    return i<0 || (c->effect[i].id && c->effect[i].type!=TS_MATRIX_FX_MODULATOR &&
                     c->effect[i].type!=TS_MATRIX_FX_RECALL);
}
int ts_rack_has(const TsMatrixControls *c,int type)
{
    for(int i=0;i<ts_rack_count(c);++i) {
        const TsMatrixEffectControls *v=c->rack->card[i].fx;
        if(v->type==type && v->enabled)return 1;
    }
    return 0;
}
int ts_rack_uses(const TsMatrixControls *c,int row)
{
    const TsFxRack *g=c->rack;if(!g)return 0;
    for(int i=0;i<g->count;++i)if(g->card[i].insert==row)return 1;
    for(int i=0;i<g->links;++i)if(g->cable[i].from==row)return 1;
    return 0;
}
int ts_matrix_effect_count(const TsMatrixControls *c)
{
    int n=ts_rack_count(c);
    if(c)for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)n+=!!c->effect[i].id;
    return n;
}
const TsMatrixEffectControls *ts_matrix_effect_at(const TsMatrixControls *c,int slot)
{
    if(!c || slot<0)return NULL;
    if(slot<TS_MATRIX_EFFECT_CAPACITY)return &c->effect[slot];
    int k=slot-TS_MATRIX_EFFECT_CAPACITY;
    return k<ts_rack_count(c)?c->rack->card[k].fx:NULL;
}
int ts_rack_gain(const TsFxRack *g,TsRackPort from,TsRackPort to,int key)
{
    if(g)for(int i=0;i<g->links;++i) {
        TsRackCable e=g->cable[i];
        if(e.from==from && e.to==to && e.key==key)return e.gain;
    }
    return 0;
}
static int rack_legacy_valid(const TsMatrixControls *c,const TsFxRack *g)
{
    if(!g)return 1;
    if(!g->sealed)return 0;
    for(int i=0;i<g->count;++i) {
        const TsRackCard *v=&g->card[i];
        if(!ts_matrix_effect_valid(v->fx) || v->fx->id>=c->next_effect_id || (v->insert>=0 && !ts_rack_source(c,v->insert)))return 0;
        for(int j=0;j<TS_MATRIX_EFFECT_CAPACITY;++j)if(c->effect[j].id==v->fx->id)return 0;
    }
    for(int i=0;i<g->links;++i) {
        TsRackCable e=g->cable[i];
        if(e.from<TS_RACK_BASE && !ts_rack_source(c,(int)e.from))return 0;
        if(e.delayed && !c->feedback)return 0;
        if(e.to<TS_RACK_BASE && !ts_matrix_destination_active(c,(int)e.to))return 0;
    }
    return 1;
}
/* Collapse paths through new processors onto the legacy dependency set.
   The original stable sort is retained, including its summation order. */
static int rack_compile(const TsMatrixControls *c,TsFxRack *g)
{
    int *pending=calloc((size_t)g->count,sizeof(*pending));
    g->heads=calloc((size_t)TS_MATRIX_ROWS+g->count,sizeof(int));
    g->next=g->links?calloc((size_t)g->links,sizeof(int)):NULL;
    if(!pending || !g->heads || (g->links && !g->next))goto bad;
    memset(g->incoming,0,sizeof(g->incoming));g->roots=0;
    for(int i=0;i<g->count;++i) {
        TsRackCard *r=&g->card[i];r->connected=0;r->needs=0;
        if(!r->fx || !r->fx->id || !ts_matrix_effect_valid(r->fx) || r->insert< -1 ||
           (r->insert>=0 && (r->fx->type==TS_MATRIX_FX_RECALL || r->fx->type==TS_MATRIX_FX_MODULATOR)))goto bad;
        for(int j=0;j<i;++j)if(r->fx->id==g->card[j].fx->id)goto bad;
    }
    for(int i=0;i<g->links;++i) {
        TsRackCable e=g->cable[i];
        int a=ts_rack_find(g,e.from),b=ts_rack_find(g,e.to);
        if(e.from<0 || e.to<0 || e.gain<1 || e.gain>2000 || (a<0 && b<0) ||
           (a<0 && e.from>=TS_MATRIX_ROWS) || (b<0 && e.to>=TS_MATRIX_DESTINATIONS) ||
           (a>=0 && (g->card[a].insert>=0 || g->card[a].fx->type==TS_MATRIX_FX_RECALL || g->card[a].fx->type==TS_MATRIX_FX_MODULATOR)) ||
           (b>=0 && (g->card[b].insert>=0 || (!e.key && g->card[b].fx->type==TS_MATRIX_FX_MODULATOR))) ||
           (e.key && (e.key!=1 || b<0 || (g->card[b].fx->type!=TS_MATRIX_FX_COMPRESSOR && g->card[b].fx->type!=TS_MATRIX_FX_MODULATOR))))goto bad;
        int source=a<0?(int)e.from:TS_MATRIX_ROWS+a;
        for(int l=g->heads[source];l;l=g->next[l-1])
            if(g->cable[l-1].to==e.to && g->cable[l-1].key==e.key)goto bad;
        g->next[i]=g->heads[source];g->heads[source]=i+1;
        if(a>=0)g->card[a].connected=1;
        if(e.delayed) {
            if(!c->feedback || e.gain>500 || (a<0 && !ts_matrix_is_processor((int)e.from)) ||
               (b<0 && !ts_matrix_is_processor(dependency((int)e.to))))goto bad;
            if(b<0){int slot=ts_matrix_effect_index(dependency((int)e.to));if(slot>=0)g->roots|=1u<<slot;}
            continue;
        }
        if(b>=0 && a>=0)++pending[b];
        if(b>=0 && a<0 && ts_matrix_is_processor((int)e.from))g->card[b].needs|=UINT64_C(1)<<e.from;
    }
    for(int p=0;p<g->count;++p) {
        int k=0;while(k<g->count && pending[k])++k;
        if(k==g->count)goto bad;
        g->order[p]=k;pending[k]=-1;
        for(int l=g->heads[TS_MATRIX_ROWS+k];l;l=g->next[l-1]) {
            TsRackCable e=g->cable[l-1];if(e.delayed)continue;
            int b=ts_rack_find(g,e.to);
            if(b>=0){--pending[b];g->card[b].needs|=g->card[k].needs;}
            else {
                int d=dependency((int)e.to);
                if(ts_matrix_is_processor(d))g->incoming[d]|=g->card[k].needs;
                int slot=ts_matrix_effect_index(d);
                if(slot>=0)g->roots|=1u<<slot;
            }
        }
    }
    g->sealed=1;free(pending);return rack_legacy_valid(c,g);
bad:
    free(pending);return 0;
}
static int rack_accept(TsMatrixControls *c,RackRecord *r)
{
    if(!r)return 0;
    const TsFxRack *prior=c->rack;c->rack=&r->graph;
    if(!rack_compile(c,&r->graph) || !ts_matrix_order(c,NULL)) {
        c->rack=prior;rack_record_free(r);return 0;
    }
    rack_publish(c,r);return 1;
}
int ts_rack_add(TsMatrixControls *c,int type,const TsSunVoxControls *patch)
{
    if(!c || !c->next_effect_id || c->next_effect_id==UINT32_MAX || ts_rack_count(c)>=(INT_MAX-TS_FX_FIRST_PORT)/2 ||
       type<1 || type>=TS_MATRIX_FX_TYPES)return -1;
    int count=ts_rack_count(c);
    RackRecord *r=rack_copy(c->rack,count+1,c->rack?c->rack->links:0,1);
    if(!r)return -1;
    ts_matrix_effect_default(r->owned,type,c->next_effect_id++);
    if(type==TS_MATRIX_FX_SUNVOX && patch)r->owned->sunvox=*patch;
    r->graph.card[count]=(TsRackCard){.fx=r->owned,.insert=-1};
    if(!rack_accept(c,r)){--c->next_effect_id;return -1;}
    return TS_MATRIX_EFFECT_CAPACITY+count;
}
int ts_matrix_effect_add(TsMatrixControls *c,int type)
{
    if(!c)return -1;
    int slot=ts_matrix_port_add(c,type);
    return slot>=0?slot:ts_rack_add(c,type,NULL);
}
int ts_rack_edit(TsMatrixControls *c,const TsMatrixEffectControls *v)
{
    if(!c || !v)return 0;
    int i=ts_rack_find(c->rack,ts_rack_port(v->id));
    if(i<0)return 0;
    RackRecord *r=rack_copy(c->rack,c->rack->count,c->rack->links,1);
    if(!r)return 0;
    *r->owned=*v;r->graph.card[i].fx=r->owned;return rack_accept(c,r);
}
static int rack_patch(TsMatrixControls *c,TsRackPort from,TsRackPort to,int key,int gain,int delayed)
{
    if(!c || !c->rack || gain<0 || gain>2000)return 0;
    const TsFxRack *g=c->rack;int at=0;
    while(at<g->links && (g->cable[at].from!=from || g->cable[at].to!=to || g->cable[at].key!=key))++at;
    if(at==g->links && (!gain || at==INT_MAX))return !gain;
    RackRecord *r=rack_copy(g,g->count,g->links+(at==g->links),0);
    if(!r)return 0;
    if(gain)r->graph.cable[at]=(TsRackCable){from,to,key,delayed && gain>500?500:gain,delayed};
    else {
        --r->graph.links;
        memmove(r->graph.cable+at,r->graph.cable+at+1,(size_t)(r->graph.links-at)*sizeof(TsRackCable));
    }
    return rack_accept(c,r);
}
static int rack_detach(TsMatrixControls *c,TsRackPort port,int remove,int insert)
{
    const TsFxRack *g=c->rack;
    int at=ts_rack_find(g,port);
    if(port>=TS_RACK_BASE && at<0)return 0;
    if(remove && at>=0 && g->count==1){c->rack=NULL;return 1;}
    RackRecord *r=rack_copy(g,g->count,g->links,0);
    if(!r)return 0;
    if(at>=0) {
        if(remove) {
            --r->graph.count;
            memmove(r->graph.card+at,r->graph.card+at+1,(size_t)(r->graph.count-at)*sizeof(TsRackCard));
        } else r->graph.card[at].insert=insert;
    } else for(int i=0;i<g->count;++i)if(g->card[i].insert==port)r->graph.card[i].insert=-1;
    int n=0,sc=at<0?ts_matrix_sidechain_for((int)port):-1;
    for(int j=0;j<g->links;++j) {
        TsRackCable e=g->cable[j];
        if(e.from!=port && e.to!=port && e.to!=sc)r->graph.cable[n++]=e;
    }
    r->graph.links=n;return rack_accept(c,r);
}
int ts_rack_insert(TsMatrixControls *c,uint32_t id,int row)
{return c && c->rack && (row==-1 || ts_rack_source(c,row)) && rack_detach(c,ts_rack_port(id),0,row);}
int ts_rack_remove(TsMatrixControls *c,uint32_t id)
{return c && c->rack && rack_detach(c,ts_rack_port(id),1,-1);}
int ts_rack_clear(TsMatrixControls *c)
{
    if(!c || !c->rack)return 1;
    RackRecord *r=rack_copy(c->rack,c->rack->count,0,0);if(!r)return 0;
    for(int i=0;i<r->graph.count;++i)r->graph.card[i].insert=-1;
    return rack_accept(c,r);
}
int ts_rack_connect(TsMatrixControls *c,TsRackPort from,TsRackPort to,int key,int gain)
{return rack_patch(c,from,to,key,gain,0);}
int ts_fx_find(const TsMatrixControls *c,uint32_t id)
{
    if(!c || !id)return -1;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(c->effect[i].id==id)return i;
    int i=ts_rack_find(c->rack,ts_rack_port(id));
    return i<0?-1:TS_MATRIX_EFFECT_CAPACITY+i;
}
int ts_fx_set(TsMatrixControls *c,int slot,const TsMatrixEffectControls *v)
{
    const TsMatrixEffectControls *old=ts_matrix_effect_at(c,slot);
    if(!old || old->id!=v->id || !ts_matrix_effect_valid(v))return 0;
    if(!memcmp(old,v,sizeof(*v)))return 1;
    if(slot>=TS_MATRIX_EFFECT_CAPACITY)return ts_rack_edit(c,v);
    c->effect[slot]=*v;return 1;
}
static const TsRackCable *fx_link(const TsMatrixControls *c,int s,int d)
{
    const TsFxRack *g=c->rack;
    if(!g || !g->heads || s<0 || d<0 || d==TS_MATRIX_DESTINATIONS || d>=ts_fx_ports(c))return NULL;
    if(s>=TS_MATRIX_ROWS && (s<TS_FX_FIRST_PORT || ts_fx_is_key(s) || s>=ts_fx_ports(c)))return NULL;
    int source=s<TS_MATRIX_ROWS?s:TS_MATRIX_ROWS+(s-TS_FX_FIRST_PORT)/2;
    TsRackPort to=ts_fx_address(c,d);
    int key=d>=TS_FX_FIRST_PORT && ts_fx_is_key(d);
    for(int l=g->heads[source];l;l=g->next[l-1]) {
        const TsRackCable *e=g->cable+l-1;
        if(e->to==to && e->key==key)return e;
    }
    return NULL;
}
int ts_fx_gain(const TsMatrixControls *c,int s,int d)
{
    if(s<0 || d<0)return 0;
    if(s<TS_MATRIX_ROWS && d<TS_MATRIX_DESTINATIONS)return c->row[s].matrix_gain[d];
    const TsRackCable *e=fx_link(c,s,d);return e?e->gain:0;
}
int ts_fx_delayed(const TsMatrixControls *c,int s,int d)
{
    if(s<0 || d<0)return 0;
    if(s<TS_MATRIX_ROWS && d<TS_MATRIX_DESTINATIONS)return !!(c->delayed[s]&ts_matrix_feedback_bit(d));
    const TsRackCable *e=fx_link(c,s,d);return e && e->delayed;
}
int ts_fx_connect(TsMatrixControls *c,int s,int d,int gain)
{
    if(s<TS_MATRIX_ROWS && d<TS_MATRIX_DESTINATIONS)return ts_matrix_connect(c,s,d,gain);
    if(!ts_fx_active(c,d) || gain<0 || gain>2000)return -1;
    TsRackPort from=ts_fx_address(c,s),to=ts_fx_address(c,d);
    if(from<0 || to<0)return -1;
    int key=d>=TS_FX_FIRST_PORT && ts_fx_is_key(d);
    int delay=ts_fx_delayed(c,s,d);
    if(rack_patch(c,from,to,key,gain,delay))return 1;
    return gain && c->feedback && !delay && rack_patch(c,from,to,key,gain,1);
}
int ts_fx_patch(TsMatrixControls *c,int s,int d,int gain,int delay)
{
    if(!delay)return ts_fx_connect(c,s,d,gain)==1 && !ts_fx_delayed(c,s,d);
    if(!c->feedback || !ts_fx_active(c,d) || gain>500 || gain<1 || s<0)return 0;
    if(s<TS_MATRIX_ROWS && d<TS_MATRIX_DESTINATIONS) {
        uint64_t bit=ts_matrix_feedback_bit(d);
        if(!bit || !ts_matrix_is_processor(s))return 0;
        c->delayed[s]|=bit;c->row[s].matrix_gain[d]=gain;
        return ts_matrix_valid(c);
    }
    return rack_patch(c,ts_fx_address(c,s),ts_fx_address(c,d),d>=TS_FX_FIRST_PORT && ts_fx_is_key(d),gain,1);
}
int ts_fx_pan(TsMatrixControls *c,int row,int pan,int width)
{
    if(row<0 || pan< -100 || pan>100 || width< -100 || width>100)return 0;
    if(row<TS_MATRIX_ROWS){c->row[row].pan=pan;c->row[row].width=width;return 1;}
    if(row<TS_FX_FIRST_PORT || row>=ts_fx_ports(c))return 0;
    RackRecord *r=rack_copy(c->rack,c->rack->count,c->rack->links,0);if(!r)return 0;
    TsRackCard *card=r->graph.card+(row-TS_FX_FIRST_PORT)/2;
    card->pan=pan;card->width=width;return rack_accept(c,r);
}
static int fx_cut_delays(TsMatrixControls *c)
{
    RackRecord *r=rack_copy(c->rack,c->rack->count,c->rack->links,0);if(!r)return 0;
    int n=0;
    for(int i=0;i<c->rack->links;++i)if(!c->rack->cable[i].delayed)r->graph.cable[n++]=c->rack->cable[i];
    r->graph.links=n;return rack_accept(c,r);
}
