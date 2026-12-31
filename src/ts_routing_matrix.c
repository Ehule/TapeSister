#include <stddef.h>
#include "tapesister/routing_matrix.h"
#include "tapesister/matrix_modulation.h"
#include "tapesister/fx_rack.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <inttypes.h>

int ts_matrix_is_processor(int n)
{ return (n>=0 && n<TS_MATRIX_NODES) || n==TS_MATRIX_COMPRESSOR || (n>=TS_MATRIX_EFFECT_BASE && n<TS_MATRIX_PROCESSOR_END); }
int ts_matrix_is_output(int n)
{ return ts_matrix_output_pair(n)>=0; }
int ts_matrix_processor(int index)
{ return index<TS_MATRIX_NODES?index:index==7?TS_MATRIX_COMPRESSOR:TS_MATRIX_EFFECT_BASE+index-8; }
static int dependency(int destination)
{ return destination==TS_MATRIX_SIDECHAIN?TS_MATRIX_COMPRESSOR:destination>=TS_MATRIX_EFFECT_SC_BASE && destination<TS_MATRIX_INSTANCE_DESTINATIONS?TS_MATRIX_EFFECT_BASE+destination-TS_MATRIX_EFFECT_SC_BASE:destination; }

int ts_matrix_effect_index(int n)
{return n>=TS_MATRIX_EFFECT_BASE && n<TS_MATRIX_PROCESSOR_END?n-TS_MATRIX_EFFECT_BASE:-1;}
int ts_matrix_sidechain_for(int n)
{return n==TS_MATRIX_COMPRESSOR?TS_MATRIX_SIDECHAIN:ts_matrix_effect_index(n)>=0?TS_MATRIX_EFFECT_SC_BASE+n-TS_MATRIX_EFFECT_BASE:-1;}
int ts_matrix_destination_active(const TsMatrixControls *c,int d)
{
    if(d<0 || d>=TS_MATRIX_DESTINATIONS)return 0;
    if(d<TS_MATRIX_SHARED_DESTINATIONS || d>=TS_MATRIX_AMBISONICS)return 1;
    int i=d<TS_MATRIX_EFFECT_SC_BASE?d-TS_MATRIX_EFFECT_BASE:d-TS_MATRIX_EFFECT_SC_BASE;
    return c->effect[i].id && (d<TS_MATRIX_EFFECT_SC_BASE?c->effect[i].type!=TS_MATRIX_FX_MODULATOR:
        ts_matrix_has_key(c->effect[i].type));
}
static int tessa_loop(const TsMatrixControls *,int *,int *);
#include "ts_fx_rack.inc"

static int tessa_present(const TsMatrixControls *c)
{
    for(int i=0;i<ts_fx_limit(c);i++)
        if(ts_matrix_effect_at(c,i)->type==TS_MATRIX_FX_TESSA_SEND)return 1;
    return 0;
}

/* A response crosses the network asynchronously. It never appears as an
   ordinary DSP cycle. Trace all returns through main, sidechains, dynamic
   cards and delayed links on graph edits, never in the sample loop. */
static int tessa_loop(const TsMatrixControls *c,int *from,int *to)
{
    if(!tessa_present(c) || !ts_matrix_tessa_patched(c))return 0;
    const TsFxRack *g=c->rack;
    int count=TS_MATRIX_ROWS+ts_rack_count(c);
    unsigned char local[TS_MATRIX_ROWS]={0};
    unsigned char *seen=g?calloc((size_t)count,1):local;
    if(!seen)return -1;
    for(int i=TS_MATRIX_TESSA;i<TS_MATRIX_ROWS;i++)seen[i]=1;
    int result=0,changed=1;
    while(changed && !result){
        changed=0;
        for(int i=0;i<count && !result;i++)if(seen[i]==1){
            seen[i]=2;
            int s=i<TS_MATRIX_ROWS?i:ts_fx_port(i-TS_MATRIX_ROWS+TS_MATRIX_EFFECT_CAPACITY);
            if(i<TS_MATRIX_ROWS)for(int d=0;d<TS_MATRIX_INSTANCE_DESTINATIONS;d++){
                if(!c->row[i].matrix_gain[d])continue;
                int dst=dependency(d);
                if(!ts_matrix_is_processor(dst))continue;
                int k=ts_matrix_effect_index(dst);
                if(k>=0 && c->effect[k].type==TS_MATRIX_FX_TESSA_SEND){
                    if(from)*from=s;
                    if(to)*to=d;
                    result=1;break;
                }
                if(!seen[dst]){seen[dst]=1;changed=1;}
            }
            if(!g || result)continue;
            for(int link=g->heads[i];link;link=g->next[link-1]){
                TsRackCable edge=g->cable[link-1];
                int k=ts_rack_find(g,edge.to),dst,d;
                if(k>=0){dst=TS_MATRIX_ROWS+k;d=ts_fx_port(TS_MATRIX_EFFECT_CAPACITY+k);}
                else {d=(int)edge.to;dst=dependency(d);if(!ts_matrix_is_processor(dst))continue;}
                const TsMatrixEffectControls *v=ts_matrix_effect_at(c,ts_fx_slot(d));
                if(v && v->type==TS_MATRIX_FX_TESSA_SEND){
                    if(from)*from=s;
                    if(to)*to=d;
                    result=1;break;
                }
                if(!seen[dst]){seen[dst]=1;changed=1;}
            }
        }
    }
    if(g)free(seen);
    return result;
}
int ts_matrix_port_add(TsMatrixControls *c,int type)
{
    if(type<=0 || type>=TS_MATRIX_FX_TYPES || c->next_effect_id==UINT32_MAX)return -1;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(!c->effect[i].id) {
        ts_matrix_effect_default(&c->effect[i],type,c->next_effect_id++);return i;
    }
    return -1;
}
void ts_matrix_effect_remove(TsMatrixControls *c,int i)
{
    if(!c || i<0)return;
    if(i>=TS_MATRIX_EFFECT_CAPACITY) {
        const TsMatrixEffectControls *v=ts_matrix_effect_at(c,i);
        if(v)ts_rack_remove(c,v->id);
        return;
    }
    if(c->rack && !rack_detach(c,TS_MATRIX_EFFECT_BASE+i,0,-1))return;
    int n=TS_MATRIX_EFFECT_BASE+i,sc=TS_MATRIX_EFFECT_SC_BASE+i;
    memset(&c->effect[i],0,sizeof(c->effect[i]));
    c->row[n]=(TsSourceRoute){.matrix_enabled=1};c->delayed[n]=0;
    for(int s=0;s<TS_MATRIX_ROWS;++s) {
        c->row[s].matrix_gain[n]=c->row[s].matrix_gain[sc]=0;
        c->delayed[s]&=~((UINT64_C(1)<<n)|(UINT64_C(1)<<sc));
    }
}
const char *ts_matrix_node_name(int n)
{
    static const char *names[]={"MAIN MIX","SISTER","PRISM","PEDALBOARD","FALLOUT","MASTER EQ","LIMITER"};
    if(n==TS_MATRIX_COMPRESSOR)return "COMPRESSOR";
    if(n==TS_MATRIX_SIDECHAIN)return "COMP SIDECHAIN";
    return n>=0 && n<TS_MATRIX_NODES?names[n]:"OUTPUT";
}
void ts_matrix_default(TsMatrixControls *c)
{
    memset(c,0,sizeof(*c));c->next_effect_id=1;
    for(int i=0;i<TS_MATRIX_ROWS;++i)c->row[i].matrix_enabled=1;
    c->row[TS_MATRIX_MAIN].matrix_gain[TS_MATRIX_EQ]=1000;
    c->row[TS_MATRIX_EQ].matrix_gain[TS_MATRIX_LIMITER]=1000;
    c->row[TS_MATRIX_LIMITER].matrix_gain[TS_MATRIX_NODES]=1000;
    for(int i=TS_MATRIX_SISTER;i<=TS_MATRIX_FALLOUT;++i)c->row[i].matrix_gain[TS_MATRIX_MAIN]=1000;
    c->row[TS_MATRIX_COMPRESSOR].matrix_gain[TS_MATRIX_MAIN]=1000;
    c->row[TS_MATRIX_FM].matrix_gain[TS_MATRIX_MAIN]=1000;
    c->row[TS_MATRIX_LINK].matrix_gain[TS_MATRIX_MAIN]=1000;
    c->row[TS_MATRIX_MOSAIC].matrix_gain[TS_MATRIX_MAIN]=1000;
    c->row[TS_MATRIX_TILES].matrix_gain[TS_MATRIX_MAIN]=1000;
    c->row[TS_MATRIX_TRACKER].matrix_gain[TS_MATRIX_MAIN]=1000;
    snprintf(c->output_name[0],TS_MATRIX_NAME,"MAIN SPEAKERS");
}
int ts_matrix_order(const TsMatrixControls *c,int *order)
{
    /* Compile dependencies once per edit. Re-scanning every source/destination
       for every candidate made a slider edit expensive inside audio exclusion.
       Bits also deduplicate a processor's ordinary and sidechain dependencies. */
    uint64_t incoming[TS_MATRIX_ROWS]={0};
    if(c->rack)memcpy(incoming,c->rack->incoming,sizeof(c->rack->incoming));
    for(int k=0;k<TS_MATRIX_PROCESSORS;++k) {
        int s=ts_matrix_processor(k);
        for(int d=0;d<TS_MATRIX_DESTINATIONS;++d) {
            int n=dependency(d);
            if(ts_matrix_is_processor(n) && c->row[s].matrix_gain[d] &&
               !(c->delayed[s]&ts_matrix_feedback_bit(d)))
                incoming[n]|=UINT64_C(1)<<s;
        }
    }
    uint64_t done=0;
    for(int pos=0;pos<TS_MATRIX_PROCESSORS;++pos) {
        int found=-1;
        for(int k=0;k<TS_MATRIX_PROCESSORS;++k) {
            int n=ts_matrix_processor(k);if(done&(UINT64_C(1)<<n))continue;
            if(!(incoming[n]&~done)){found=n;break;}
        }
        if(found<0)return 0;
        if(order)order[pos]=found;
        done|=UINT64_C(1)<<found;
    }
    return 1;
}

static int name_valid(const char *s)
{
    for(int i=0;i<TS_MATRIX_NAME;++i) {
        if(!s[i])return 1;
        if((unsigned char)s[i]<32 || (unsigned char)s[i]>126 || s[i]=='=')return 0;
    }
    return 0;
}
int ts_matrix_valid(const TsMatrixControls *c)
{
    if(!c || c->enabled<0 || c->enabled>1 || c->feedback<0 || c->feedback>1 || c->board_insert<0 || c->board_insert>1 ||
       c->main_headroom<TS_MATRIX_HEADROOM_AUTO || c->main_headroom>TS_MATRIX_HEADROOM_CLIP)return 0;
    const unsigned serial=(1u<<TS_MATRIX_MAIN)|(1u<<TS_MATRIX_PRISM)|(1u<<TS_MATRIX_BOARD)|(1u<<TS_MATRIX_FALLOUT);
    if(c->serial_mask&~serial)return 0;
    if(!c->next_effect_id || !rack_legacy_valid(c,c->rack))return 0;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i) {
        if(!ts_matrix_effect_valid(&c->effect[i]) || c->effect[i].id>=c->next_effect_id)return 0;
        for(int j=0;j<i;++j)if(c->effect[i].id && c->effect[i].id==c->effect[j].id)return 0;
    }
    for(int s=0;s<TS_MATRIX_ROWS;++s) {
        if(!ts_source_route_valid(&c->row[s],0) || c->row[s].matrix_enabled!=TS_ROUTE_MATRIX)return 0;
        for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(c->effect[i].id && c->effect[i].type==TS_MATRIX_FX_MODULATOR) {
            if(c->row[s].matrix_gain[TS_MATRIX_EFFECT_BASE+i])return 0;
            if(s==TS_MATRIX_EFFECT_BASE+i)for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)if(c->row[s].matrix_gain[d])return 0;
        }
        int slot=ts_matrix_effect_index(s);
        if(slot>=0 && ts_matrix_terminal(c->effect[slot].type))
            for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)if(c->row[s].matrix_gain[d])return 0;
        if(ts_matrix_is_processor(s)) {
            if(c->delayed[s]>>TS_MATRIX_INSTANCE_DESTINATIONS || (!c->feedback && c->delayed[s]))return 0;
            for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)if((c->delayed[s]&ts_matrix_feedback_bit(d)) &&
                (!ts_matrix_is_processor(dependency(d)) || c->row[s].matrix_gain[d]>500 || !c->row[s].matrix_gain[d]))return 0;
        } else if(c->delayed[s])return 0;
    }
    for(int i=0;i<TS_MATRIX_INPUTS;++i)if(!name_valid(c->input_name[i]))return 0;
    for(int i=0;i<TS_MATRIX_OUTPUTS;++i)if(!name_valid(c->output_name[i]))return 0;
    return ts_mod_assignments_valid(c) && ts_matrix_order(c,NULL) && (c->feedback || !tessa_loop(c,NULL,NULL));
}
int ts_matrix_connect(TsMatrixControls *c,int s,int d,int gain)
{
    if(!c || s<0 || s>=TS_MATRIX_ROWS || d<0 || d>=TS_MATRIX_DESTINATIONS || gain<0 || gain>2000)return -1;
    int si=ts_matrix_effect_index(s),di=ts_matrix_effect_index(d);
    if(gain && si>=0 && ts_matrix_terminal(c->effect[si].type))return -1;
    if(gain && ((si>=0 && c->effect[si].type==TS_MATRIX_FX_MODULATOR) || (di>=0 && c->effect[di].type==TS_MATRIX_FX_MODULATOR)))return -1;
    TsMatrixControls next=*c;next.row[s].matrix_gain[d]=gain;
    if(ts_matrix_is_processor(s)) {
        if(!gain)next.delayed[s]&=~ts_matrix_feedback_bit(d);
        if(!ts_matrix_order(&next,NULL)) {
            if(!next.feedback)return 0;
            next.delayed[s]|=ts_matrix_feedback_bit(d);
        }
        if(next.delayed[s]&ts_matrix_feedback_bit(d))next.row[s].matrix_gain[d]=gain>500?500:gain;
    }
    if(gain && !next.feedback && tessa_loop(&next,NULL,NULL))return 0;
    if(!ts_matrix_valid(&next))return -1;
    *c=next;return 1;
}
void ts_matrix_cut_feedback(TsMatrixControls *c)
{
    /* Cut the final cable into the send. Keep the audible FX chain and
       independent lead feeds intact. Keep feedback enabled during removal. */
    int source,dest;
    while(tessa_loop(c,&source,&dest)>0)
        if(ts_fx_connect(c,source,dest,0)!=1)return;
    if(c->rack && !fx_cut_delays(c))return;
    for(int s=0;s<TS_MATRIX_ROWS;++s) {
        for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)if(c->delayed[s]&ts_matrix_feedback_bit(d))c->row[s].matrix_gain[d]=0;
        c->delayed[s]=0;
    }
    c->feedback=0;
}
/* Appended source-only ports. Keep all physical pair IDs stable. */
int ts_matrix_tessa_patched(const TsMatrixControls *c)
{
    for(int s=TS_MATRIX_TESSA;s<TS_MATRIX_ROWS;++s) {
        if(ts_rack_uses(c,s))return 1;
        for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)if(c->row[s].matrix_gain[d])return 1;
    }
    return 0;
}
void ts_matrix_init(TsRoutingMatrix *m)
{
    memset(m,0,sizeof(*m));ts_matrix_default(&m->controls);
    ts_matrix_set(m,&m->controls,48000);
}
int ts_matrix_set(TsRoutingMatrix *m,const TsMatrixControls *c,unsigned rate)
{
    if(!m || !ts_matrix_valid(c))return 0;
    int activating=!m->controls.enabled && c->enabled;
    /* Route compilation and validation happen on the control thread. */
    int changed=!m->ready || m->controls.enabled!=c->enabled ||
        memcmp(m->controls.delayed,c->delayed,sizeof(c->delayed));
    if(!m->ready || activating)m->board_insert_current=(float)c->board_insert;
    if(!m->ready || activating || ts_matrix_main_clip(&m->controls)!=ts_matrix_main_clip(c)) {
        m->main_clip_current=(float)ts_matrix_main_clip(c);
        m->main_clip_remaining=0;
    }
    m->mode_follow=rate?1-expf(-1.f/(rate*.012f)):1;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(c->effect[i].id && c->effect[i].id!=m->controls.effect[i].id) {
        int n=TS_MATRIX_EFFECT_BASE+i;memset(m->history[n],0,sizeof(m->history[n]));
        m->input_peak[n]=m->output_peak[n]=m->input_peak[TS_MATRIX_EFFECT_SC_BASE+i]=0;
    }
    m->controls=*c;ts_matrix_order(c,m->order);
    for(int i=0;i<TS_MATRIX_ROWS;++i) {
        TsSourceRoute route=c->row[i];
        if(ts_matrix_is_processor(i))for(int d=0;d<TS_MATRIX_DESTINATIONS;++d)
            if(c->delayed[i]&ts_matrix_feedback_bit(d))route.matrix_gain[d]=0;
        /* The dormant graph must start at its imported gains, not crossfade
           from unrelated default routes. Subsequent edits still slew. */
        if(activating)m->voice[i].ready=0;
        ts_source_route_set(&m->voice[i],route,rate);
    }
    m->tessa_send=c->enabled && tessa_present(c);
    m->tessa_feedback=m->tessa_send && c->feedback && tessa_loop(c,NULL,NULL)!=0;
    m->tessa_patched=c->enabled && ts_matrix_tessa_patched(c);
    m->source_count=0;
    for(int s=TS_MATRIX_NODES;s<TS_MATRIX_ROWS;++s)if(!ts_matrix_is_processor(s) &&
        (m->voice[s].active_count || m->voice[s].remaining || ts_rack_uses(c,s)))m->sources[m->source_count++]=(uint16_t)s;
    m->processor_count=m->edge_count=0;
    for(int i=0;i<TS_MATRIX_PROCESSORS;++i) {
        int n=m->order[i];
        if(n<TS_MATRIX_EFFECT_BASE || c->effect[n-TS_MATRIX_EFFECT_BASE].id || m->voice[n].remaining)
            m->processors[m->processor_count++]=(uint16_t)n;
    }
    /* Preserve the old ascending source/destination accumulation order and
       separate multiplies. Combining gain and pan would change rounding. */
    for(int k=0;k<TS_MATRIX_PROCESSORS;++k) {
        int n=ts_matrix_processor(k);
        if(!c->delayed[n])continue;
        const TsSourceRoute *r=&c->row[n];
        for(int d=0;d<TS_MATRIX_INSTANCE_DESTINATIONS;++d)
            if(c->delayed[n]&(UINT64_C(1)<<d)) {
                unsigned e=m->edge_count++;
                m->edges[e].source=(uint16_t)n;m->edges[e].destination=(uint16_t)d;
                m->edges[e].gain=r->matrix_gain[d]*.001f;
                m->edges[e].left=r->pan>0?1-r->pan*.01f:1;
                m->edges[e].right=r->pan<0?1+r->pan*.01f:1;
            }
    }
    if(changed)memset(m->history,0,sizeof(m->history));
    m->decay=rate?expf(-1.f/(rate*.15f)):0;m->ready=1;return 1;
}
int ts_matrix_set_live(TsRoutingMatrix *m,const TsMatrixControls *c,unsigned rate)
{
    if(!m || !c)return 0;
    int live=m->ready && m->controls.enabled && c->enabled &&
        ts_matrix_main_clip(&m->controls)!=ts_matrix_main_clip(c);
    float previous=m->main_clip_current;
    if(!ts_matrix_set(m,c,rate))return 0;
    if(live && rate){m->main_clip_current=previous;m->main_clip_remaining=(unsigned)ceil(rate*.012);}
    return 1;
}
/* Meter operands are nonnegative magnitudes. Keep fmaxf's NaN suppression
   without a library call for every meter, on every audio sample. */
static float meter_max(float a,float b){return a>b || isnan(b)?a:b;}
static float peak(TsStereoFrame f){return meter_max(fabsf(f.l),fabsf(f.r));}
static void matrix_outputs(TsRoutingMatrix *m,const TsSourceRouteMix *sums,int sparse)
{
    static const uint64_t physical[3]={UINT64_C(0x7f80),UINT64_MAX<<2,
        (UINT64_C(1)<<(TS_MATRIX_DESTINATIONS-128))-1};
    uint64_t owned[3]={sums->graph_mask,sums->graph_mask_high,sums->graph_mask_top};
    if(!sparse || (owned[1]&physical[1])==physical[1] ||
       (owned[2]&physical[2])==physical[2]) {
        for(int p=0;p<TS_MATRIX_OUTPUTS;++p)
            m->output[p]=ts_stereo_frame_sanitize_inline(sums->graph[ts_matrix_output_destination(p)]);
        memcpy(m->output_destinations,physical,sizeof(physical));
        return;
    }
    for(unsigned word=0;word<3;++word) {
        owned[word]&=physical[word];
        uint64_t mask=owned[word]|m->output_destinations[word];
        while(mask) {
#if defined(__GNUC__) || defined(__clang__)
            unsigned bit=(unsigned)__builtin_ctzll(mask);
#else
            unsigned bit=0;uint64_t scan=mask;while(!(scan&1)){scan>>=1;++bit;}
#endif
            mask&=mask-1;
            int d=(int)(word*64+bit),pair=ts_matrix_output_pair(d);
            m->output[pair]=ts_stereo_frame_sanitize_inline(sums->graph[d]);
        }
        m->output_destinations[word]=owned[word];
    }
}
static void matrix_process(TsRoutingMatrix *m,TsSourceRouteMix *sums,
    const TsStereoFrame live[TS_MATRIX_ROWS-TS_MATRIX_NODES],TsMatrixProcess fn,void *context,int sparse)
{
    struct TsMatrixEffects *rack=m->controls.rack?m->effects:NULL;
    if(rack)ts_rack_start(rack,1,sums);
    /* Compile routed sources on edits; unused interface capacity costs no DSP. */
    for(unsigned p=0;p<m->input_pairs && p<TS_MATRIX_INPUTS;++p) {
        int row=ts_matrix_input_row(p);
        m->output_peak[row]=meter_max(peak(live[row-TS_MATRIX_NODES]),m->output_peak[row]*m->decay);
    }
    for(unsigned at=0;at<m->source_count;++at) {
        int s=m->sources[at];
        TsStereoFrame input=ts_stereo_frame_sanitize_inline(live[s-TS_MATRIX_NODES]);
        m->output_peak[s]=meter_max(peak(input),m->output_peak[s]*m->decay);
        if(rack)ts_rack_row(rack,s,&input,1);
        ts_source_route_frame(&m->voice[s],input,sums);
    }
    for(unsigned e=0;e<m->edge_count;++e) {
        int s=m->edges[e].source,d=m->edges[e].destination;
        TsStereoFrame old=m->history[s][m->position];
        float l=m->edges[e].left,rh=m->edges[e].right,g=m->edges[e].gain;
            sums->graph[d].l+=old.l*g*l;sums->graph[d].r+=old.r*g*rh;
            ts_source_route_graph_mark(sums,(unsigned)d);
            float activity=meter_max(fabsf(old.l*g*l),fabsf(old.r*g*rh));
            if(activity>m->voice[s].activity_send)m->voice[s].activity_send=activity;
    }
    if(rack)ts_rack_flush(rack,-1,sums,1);
    for(unsigned i=0;i<m->processor_count;++i) {
        int n=m->processors[i];
        if(n>=TS_MATRIX_EFFECT_BASE && !m->controls.effect[n-TS_MATRIX_EFFECT_BASE].id && !m->voice[n].remaining)continue;
        TsStereoFrame input=ts_stereo_frame_sanitize_inline(sums->graph[n]);
        m->input_peak[n]=meter_max(peak(input),m->input_peak[n]*m->decay);
        int sc=ts_matrix_sidechain_for(n);
        if(sc>=0) {
            m->sidechain=ts_stereo_frame_sanitize_inline(sums->graph[sc]);
            m->input_peak[sc]=meter_max(peak(m->sidechain),m->input_peak[sc]*m->decay);
        }
        TsStereoFrame output=ts_stereo_frame_sanitize_inline(fn(context,n,input));
        if(n>=TS_MATRIX_EFFECT_BASE)output=ts_timeline_output(sums->timeline,n,0,output);
        if(rack){ts_rack_row(rack,n,&output,1);ts_rack_flush(rack,n,sums,1);}
        m->output_peak[n]=meter_max(peak(output),m->output_peak[n]*m->decay);
        /* Only feedback edges consume this history. Enabling/changing delayed
           edges clears history in ts_matrix_set, so dormant rows need no tanh
           or stores. Forward audio and effect tails still run every sample. */
        if(m->controls.delayed[n])
            m->history[n][m->position]=(TsStereoFrame){tanhf(output.l),tanhf(output.r)};
        ts_source_route_frame(&m->voice[n],output,sums);
    }
    matrix_outputs(m,sums,sparse);
    m->spatial_input=ts_stereo_frame_sanitize_inline(sums->graph[TS_MATRIX_AMBISONICS]);
    m->input_peak[TS_MATRIX_AMBISONICS]=meter_max(peak(m->spatial_input),m->input_peak[TS_MATRIX_AMBISONICS]*m->decay);
    for(int i=0;i<TS_SOURCE_SPEAKERS;++i) {
        TsStereoFrame f=ts_stereo_frame_sanitize_inline(sums->graph[TS_MATRIX_SPEAKER_BASE+i]);
        m->speaker_output[i]=.5f*(f.l+f.r);
        m->input_peak[TS_MATRIX_SPEAKER_BASE+i]=meter_max(fabsf(m->speaker_output[i]),m->input_peak[TS_MATRIX_SPEAKER_BASE+i]*m->decay);
    }
    m->position=(m->position+1)%TS_MATRIX_DELAY;
}
void ts_matrix_process(TsRoutingMatrix *m,TsSourceRouteMix *sums,
    const TsStereoFrame live[TS_MATRIX_ROWS-TS_MATRIX_NODES],TsMatrixProcess fn,void *context)
{matrix_process(m,sums,live,fn,context,0);}
void ts_matrix_process_sparse(TsRoutingMatrix *m,TsSourceRouteMix *sums,
    const TsStereoFrame live[TS_MATRIX_ROWS-TS_MATRIX_NODES],TsMatrixProcess fn,void *context)
{matrix_process(m,sums,live,fn,context,1);}
#include "ts_matrix_span.inc"

TsSourceRoute ts_matrix_source_route(TsSourceRoute old)
{
    if(old.matrix_enabled)return old;
    TsSourceRoute r={.matrix_enabled=1,.pan=old.pan,.width=old.width};
    if(old.mode==TS_SOURCE_MAIN || old.mode==TS_SOURCE_INHERIT)r.matrix_gain[TS_MATRIX_MAIN]=1000;
    else {
        int d=ts_matrix_output_destination(old.speaker/2);
        r.matrix_gain[d]=old.mix_enabled?old.clean_level*10:1000;
        if(old.mode==TS_SOURCE_SPEAKER) {r.width=-100;r.pan=(old.speaker&1)?100:-100;}
    }
    if(old.mix_enabled) {
        r.matrix_gain[TS_MATRIX_PRISM]=old.send_level[TS_SEND_PRISM]*10;
        r.matrix_gain[TS_MATRIX_BOARD]=old.send_level[TS_SEND_PEDALBOARD]*10;
        r.matrix_gain[TS_MATRIX_FALLOUT]=old.send_level[TS_SEND_FALLOUT]*10;
    }
    return r;
}
static int matrix_write_effect(FILE *f,const char *prefix,int i,const TsMatrixEffectControls *v)
{
    const TsCompressorControls *k=&v->compressor;
    if(fprintf(f,"%sEffect%d=%" PRIu32 ",%d,%d,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%d,%d,%.9g,%.9g,%.9g,%.9g,%.9g\n",
        prefix,i,v->id,v->type,v->enabled,v->a,v->b,v->c,v->mix,v->gain_db,v->transition,
        k->enabled,k->external,k->threshold_db,k->ratio,k->attack_ms,k->release_ms,k->output_db)<0)return 0;
    if(v->type==TS_MATRIX_FX_PARTIALS || v->type==TS_MATRIX_FX_CHORD_GRAIN){
        const TsVoiceTuning *t=&v->tuning;
        if(fprintf(f,"%sTuning%d=%u",prefix,i,t->custom)<0)return 0;
        for(int j=0;j<8;j++)if(fprintf(f,",%d,%u",t->pitch[j],t->weight[j])<0)return 0;
        for(int j=0;j<4;j++)if(fprintf(f,",%.9g",t->pair[j])<0)return 0;
        if(fputc('\n',f)==EOF)return 0;
        if(v->type==TS_MATRIX_FX_PARTIALS){
            if(fprintf(f,"%sPartial%d=",prefix,i)<0)return 0;
            for(int j=0;j<8;j++)if(fprintf(f,"%s%d,%u",j?",":"",t->pan[j],t->fade[j])<0)return 0;
            if(fputc('\n',f)==EOF)return 0;
        }
    }
    int fields=ts_act_fields(v->type);
    if(v->act || fields){
        if(fprintf(f,"%sAct%d=%u",prefix,i,v->act)<0)return 0;
        for(int j=0;j<fields;j++)if(fprintf(f,",%u",v->knob[j])<0)return 0;
        if(fputc('\n',f)==EOF)return 0;
    }
    if(v->act==83 && v->note[0]){
        if(fprintf(f,"%sNote%d=",prefix,i)<0)return 0;
        for(size_t j=0;j<sizeof v->note && v->note[j];j++)
            if(fprintf(f,"%02x",(unsigned char)v->note[j])<0)return 0;
        if(fputc('\n',f)==EOF)return 0;
    }
    if(v->type==TS_MATRIX_FX_BEAUTY && fprintf(f,"%sReturns%d=%u,%u,%u,%u\n",prefix,i,
       v->line_time[0],v->line_time[1],v->line_time[2],v->line_time[3])<0)return 0;
    if(v->type==TS_MATRIX_FX_STRING && fprintf(f,"%sExcite%d=%u\n",prefix,i,v->hit_exciter)<0)return 0;
    char key[40];snprintf(key,sizeof(key),"%sTransient%d",prefix,i);
    if(!ts_transient_states_write(f,key,v->transient_power,&v->transient_states))return 0;
    if(v->type==TS_MATRIX_FX_SUNVOX){snprintf(key,sizeof(key),"%sSunVox%d",prefix,i);if(!ts_sunvox_write(f,key,&v->sunvox))return 0;}
    if(v->type==TS_MATRIX_FX_META){snprintf(key,sizeof(key),"%sMeta%d",prefix,i);if(!ts_meta_write(f,key,&v->meta))return 0;}
    if(v->type==TS_MATRIX_FX_PEDALBOARD){snprintf(key,sizeof(key),"%sBoard%d",prefix,i);if(!ts_pedalboard_write(f,key,&v->board))return 0;}
    if(v->type==TS_MATRIX_FX_MODULATOR){snprintf(key,sizeof(key),"%sMod%d",prefix,i);if(!ts_mod_write(f,key,&v->modulation))return 0;}
    if(v->type==TS_MATRIX_FX_COUNTERWEIGHT){snprintf(key,sizeof(key),"%sCounterweight%d",prefix,i);if(!ts_cw_patch_write(f,key,&v->counterweight))return 0;}
    if(v->type==TS_MATRIX_FX_NEGATIVE_SPACE){
        const TsNegativeControls *p=&v->negative;
        /* Retain the original representation at full influence. */
        int version=p->tessa?3:p->influence==100?1:2;
        if(fprintf(f,"%sNegativeSpace%d=%d,%u,%u,%u,%u,%u,%u,%u,%u",prefix,i,version,
                   p->cycle_ds,p->root_hz,p->shape,p->medium,p->exposure,p->contrast,p->freeze,p->invert)<0)return 0;
        for(int j=0;j<TS_NS_POINTS;j++)if(fprintf(f,",%u",p->erosion[j])<0)return 0;
        if(version>=2 && fprintf(f,",%u",p->influence)<0)return 0;
        if(fputc('\n',f)==EOF)return 0;
        if(p->tessa && !ts_tessa_write(f,prefix,i,p->tessa))return 0;
    }
    if(v->type==TS_MATRIX_FX_ATTRACTION){
        const TsAttractionControls *a=&v->attraction;
        if(fprintf(f,"%sAttraction%d=1,%d,%d,%d,%d,%d,%d,%d,%d\n",prefix,i,
                   a->base10,a->spread100,a->pair,a->pull,a->move,a->range,a->carve,a->interval)<0)return 0;
    }
    if(v->type==TS_MATRIX_FX_FERRITE){snprintf(key,sizeof(key),"%sFerrite%d",prefix,i);if(!ts_ferrite_write(f,key,&v->ferrite))return 0;}
    if(v->type==TS_MATRIX_FX_EQ){snprintf(key,sizeof(key),"%sEq%d",prefix,i);if(!ts_eq_curve_write(f,key,&v->eq))return 0;}
    if(v->type==TS_MATRIX_FX_ORBIT){snprintf(key,sizeof(key),"%sOrbit%d",prefix,i);if(!ts_orbit_write(f,key,&v->orbit))return 0;}
    if(v->type==TS_MATRIX_FX_AUTOPAN){snprintf(key,sizeof(key),"%sAutoPan%d",prefix,i);if(!ts_autopan_write(f,key,&v->autopan))return 0;}
    if(v->type==TS_MATRIX_FX_FILTER){snprintf(key,sizeof(key),"%sFilter%d",prefix,i);if(!ts_character_filter_write(f,key,&v->filter))return 0;}
    return 1;
}
int ts_matrix_write(FILE *f,const TsMatrixControls *c)
{
    if(!ts_matrix_valid(c))return 0;
    if(fprintf(f,"Matrix.IOVersion=%d\nMatrix.Enabled=%d\nMatrix.Feedback=%d\nMatrix.SerialMask=%u\nMatrix.BoardInsert=%d\n",c->rack?2:1,c->enabled,c->feedback,c->serial_mask,c->board_insert)<0)return 0;
    if(c->main_headroom && fprintf(f,"Matrix.MainHeadroom=%d\n",c->main_headroom)<0)return 0;
    if(fprintf(f,"Matrix.NextEffectId=%" PRIu32 "\n",c->next_effect_id)<0)return 0;
    for(int i=0;i<TS_MATRIX_EFFECT_CAPACITY;++i)if(c->effect[i].id &&
        !matrix_write_effect(f,"Matrix.",i,&c->effect[i]))return 0;
    for(int s=0;s<TS_MATRIX_ROWS;++s) {
        int extra=ts_source_route_extended(c->row[s].matrix_gain);
        if(s>=TS_MATRIX_EXTRA_INPUT_BASE) {
            int used=c->row[s].pan || c->row[s].width;
            for(int d=0;d<TS_MATRIX_DESTINATIONS && !used;++d)used=c->row[s].matrix_gain[d]!=0;
            if(!used)continue;
        }
        if(fprintf(f,"Matrix.Row%d=%d,%d,%" PRIu64,s,c->row[s].pan,c->row[s].width,ts_matrix_is_processor(s)?c->delayed[s]:UINT64_C(0))<0)return 0;
        for(int d=0;d<(extra?TS_MATRIX_DESTINATIONS:TS_MATRIX_PRE_IO_DESTINATIONS);++d)if(fprintf(f,",%d",c->row[s].matrix_gain[d])<0)return 0;
        if(fputc('\n',f)==EOF)return 0;
    }
    for(int p=0;p<TS_MATRIX_INPUTS;++p)if(fprintf(f,"Matrix.In%d=%s\n",p,c->input_name[p])<0)return 0;
    for(int p=0;p<TS_MATRIX_OUTPUTS;++p)if(fprintf(f,"Matrix.Out%d=%s\n",p,c->output_name[p])<0)return 0;
    if(c->rack) {
        const TsFxRack *g=c->rack;
        for(int i=0;i<g->count;++i) {
            if(fprintf(f,"Matrix.RackCard=%d\n",g->card[i].insert)<0 ||
               ((g->card[i].pan || g->card[i].width) &&
                fprintf(f,"Matrix.RackStereo=%d,%d\n",g->card[i].pan,g->card[i].width)<0) ||
               !matrix_write_effect(f,"Matrix.Rack.",0,g->card[i].fx))return 0;
        }
        for(int i=0;i<g->links;++i) {
            TsRackCable e=g->cable[i];
            if(fprintf(f,"Matrix.RackCable=%" PRId64 ",%" PRId64 ",%d,%d\n",e.from,e.to,e.key+2*e.delayed,e.gain)<0)return 0;
        }
        if(fprintf(f,"Matrix.RackEnd=%d,%d\n",g->count,g->links)<0)return 0;
    }
    return 1;
}
static int integer(const char **v,int *n)
{
    char *end;errno=0;long x=strtol(*v,&end,10);
    if(errno || end==*v || x<-100 || x>131071)return 0;
    *v=end;*n=(int)x;return 1;
}
static int matrix_read_effect(TsMatrixEffectControls *effects,int slots,const char *key,const char *v)
{
    int n=-1,used=0;
    if(sscanf(key,"SunVox%d.%n",&n,&used)==1 && used>0 && n>=0 && n<slots) {
        if(ts_sunvox_read(&effects[n].sunvox,key+used,v)!=1)return -1;
    } else if(sscanf(key,"Board%d.%n",&n,&used)==1 && used>0 && n>=0 && n<slots) {
        if(ts_pedalboard_read(&effects[n].board,key+used,v)!=1)return -1;
    } else if(sscanf(key,"Mod%d.%n",&n,&used)==1 && used>0 && n>=0 && n<slots) {
        if(ts_mod_read(&effects[n].modulation,key+used,v)!=1)return -1;
    } else if(sscanf(key,"Meta%d.%n",&n,&used)==1 && used>0 && n>=0 && n<slots) {
        if(ts_meta_read(&effects[n].meta,key+used,v)!=1)return -1;
    } else if(sscanf(key,"Note%d%n",&n,&used)==1 && used && !key[used] && n>=0 && n<slots){
        char note[sizeof effects[n].note]={0};
        size_t len=strlen(v);
        if(effects[n].act!=83 || (len&1) || len>=2*sizeof note)return -1;
        for(size_t j=0;j<len;j+=2){
            static const char hex[]="0123456789abcdef";
            const char *hi=strchr(hex,v[j]),*lo=strchr(hex,v[j+1]);
            if(!hi || !lo)return -1;
            int code=(int)((hi-hex)*16+(lo-hex));
            if((code<32 && code!='\n') || code>126)return -1;
            note[j/2]=(char)code;
        }
        memcpy(effects[n].note,note,sizeof note);
    } else if(sscanf(key,"Act%d%n",&n,&used)==1 && used && !key[used] && n>=0 && n<slots){
        int id,type=effects[n].type,fields=ts_act_fields(type);
        if(!effects[n].id || !integer(&v,&id) || id<0 || id>TS_ACT_COUNT || (!id && (!fields || ts_act_program(type))) ||
           (id && ts_act(id)->type!=type))return -1;
        uint8_t knob[K_COUNT]={0};
        for(int j=0;j<fields;j++){
            int t;
            if(*v++!=',' || !integer(&v,&t) || t<0 || t>ts_act_steps(type,j))return -1;
            knob[j]=(uint8_t)t;
        }
        if(*v)return -1;
        effects[n].act=(uint8_t)id;
        memcpy(effects[n].knob,knob,sizeof knob);
    } else if(sscanf(key,"Returns%d%n",&n,&used)==1 && used && !key[used] && n>=0 && n<slots){
        if(effects[n].type!=TS_MATRIX_FX_BEAUTY)return -1;
        uint8_t times[4];
        for(int j=0;j<4;j++){
            int t;
            if((j && *v++!=',') || !integer(&v,&t) || (t && (t<50 || t>124)))return -1;
            times[j]=t;
        }
        if(*v)return -1;
        memcpy(effects[n].line_time,times,sizeof times);
    } else if(sscanf(key,"Excite%d%n",&n,&used)==1 && used && !key[used] && n>=0 && n<slots){
        int on;
        if(effects[n].type!=TS_MATRIX_FX_STRING || !integer(&v,&on) || on<0 || on>1 || *v)return -1;
        effects[n].hit_exciter=on;
    } else if(sscanf(key,"Partial%d%n",&n,&used)==1 && used && !key[used] && n>=0 && n<slots){
        if(effects[n].type!=TS_MATRIX_FX_PARTIALS)return -1;
        TsVoiceTuning t=effects[n].tuning;
        for(int j=0;j<8;j++){
            int p,d;
            if((j && *v++!=',') || !integer(&v,&p) || p<-100 || p>100 ||
               *v++!=',' || !integer(&v,&d) || d<0 || d>100)return -1;
            t.pan[j]=p;t.fade[j]=d;
        }
        if(*v)return -1;
        effects[n].tuning=t;
    } else if(sscanf(key,"Tuning%d%n",&n,&used)==1 && used && !key[used] && n>=0 && n<slots){
        if(effects[n].type!=TS_MATRIX_FX_PARTIALS && effects[n].type!=TS_MATRIX_FX_CHORD_GRAIN)return -1;
        TsVoiceTuning t=effects[n].tuning;
        int mode;
        if(!integer(&v,&mode) || mode<0 || mode>1)return -1;
        t.custom=mode;
        for(int j=0;j<8;j++){
            int p,w;
            if(*v++!=',' || !integer(&v,&p) || p<-24 || p>36 ||
               *v++!=',' || !integer(&v,&w) || w<0 || w>100)return -1;
            t.pitch[j]=p;t.weight[j]=w;
        }
        for(int j=0;j<4;j++){
            if(*v++!=',')return -1;
            char *end;double x=strtod(v,&end);
            if(end==v || !isfinite(x) || x<0 || x>1)return -1;
            t.pair[j]=x;v=end;
        }
        if(*v)return -1;
        effects[n].tuning=t;
    } else if(sscanf(key,"NegativeSpace%d%n",&n,&used)==1 && used && !key[used] && n>=0 && n<slots) {
        if(effects[n].type!=TS_MATRIX_FX_NEGATIVE_SPACE)return -1;
        int x[9+TS_NS_POINTS];
        for(int j=0;j<9+TS_NS_POINTS;j++){
            if(!integer(&v,&x[j]) || x[j]<0 || x[j]>(j==1 || j==2?1200:100))return -1;
            if(j<8+TS_NS_POINTS && *v++!=',')return -1;
        }
        int influence=100;
        if(x[0]==2 || x[0]==3){
            if(*v!=',')return -1;
            ++v;
            if(!integer(&v,&influence) || influence<0 || influence>100)return -1;
        }else if(x[0]!=1)return -1;
        if(*v)return -1;
        TsNegativeControls p={x[1],x[2],x[3],x[4],x[5],x[6],x[7],x[8],{0},(uint16_t)influence,0};
        for(int j=0;j<TS_NS_POINTS;j++)p.erosion[j]=x[9+j];
        if(x[0]==3){
            /* Remain invalid until all TessaShape rows have arrived. */
            if(p.shape>TS_NS_TESSA)return -1;
            TsNegativeControls check=p;check.shape=TS_NS_INPUT;
            if(!ts_negative_valid(&check))return -1;
            p.tessa=UINT32_MAX;
        }else if(!ts_negative_valid(&p))return -1;
        effects[n].negative=p;
    } else if(!strncmp(key,"TessaShape",10)){
        if(sscanf(key,"TessaShape%d.%n",&n,&used)!=1 || !used || n<0 || n>=slots ||
           effects[n].type!=TS_MATRIX_FX_NEGATIVE_SPACE ||
           !ts_tessa_read(&effects[n].negative.tessa,key+used,v))return -1;
    } else if(sscanf(key,"Attraction%d%n",&n,&used)==1 && used && !key[used] && n>=0 && n<slots) {
        if(effects[n].type!=TS_MATRIX_FX_ATTRACTION)return -1;
        int x[9];
        const int lo[]={1,400,0,0,0,0,0,0,-12},hi[]={1,8800,2000,1,1,2,4,100,12};
        for(int i=0;i<9;i++){
            char *end;
            errno=0;long a=strtol(v,&end,10);
            if(errno || end==v || a<lo[i] || a>hi[i] || *end!=(i==8?0:','))return -1;
            x[i]=(int)a;v=end+(i<8);
        }
        effects[n].attraction=(TsAttractionControls){x[1],x[2],x[3],x[4],x[5],x[6],x[7],x[8]};
    } else if(sscanf(key,"Counterweight%d%n",&n,&used)==1 && used && !key[used] && n>=0 && n<slots) {
        if(effects[n].type!=TS_MATRIX_FX_COUNTERWEIGHT || !ts_cw_patch_read(&effects[n].counterweight,v))return -1;
    } else if(sscanf(key,"Ferrite%d%n",&n,&used)==1 && used && !key[used] && n>=0 && n<slots) {
        if(!ts_ferrite_read(&effects[n].ferrite,v))return -1;
    } else if(sscanf(key,"Eq%d%n",&n,&used)==1 && !key[used] && n>=0 && n<slots) {
        if(!ts_eq_curve_read(&effects[n].eq,v))return -1;
    } else if(sscanf(key,"Orbit%d%n",&n,&used)==1 && !key[used] && n>=0 && n<slots) {
        if(effects[n].type!=TS_MATRIX_FX_ORBIT || effects[n].orbit.preset || !ts_orbit_read(&effects[n].orbit,v))return -1;
    } else if(sscanf(key,"AutoPan%d%n",&n,&used)==1 && !key[used] && n>=0 && n<slots) {
        if(!ts_autopan_read(&effects[n].autopan,v))return -1;
    } else if(sscanf(key,"Filter%d%n",&n,&used)==1 && !key[used] && n>=0 && n<slots) {
        if(!ts_character_filter_read(&effects[n].filter,v))return -1;
    } else if(sscanf(key,"Transient%d%n",&n,&used)==1 && !key[used] && n>=0 && n<slots) {
        if(!ts_transient_states_read(v,&effects[n].transient_power,&effects[n].transient_states))return -1;
    } else if(sscanf(key,"Effect%d%n",&n,&used)==1 && !key[used] && n>=0 && n<slots) {
        /* Parse in double precision first so out-of-range integer conversions
           cannot wrap on malformed project files. */
        double x[16];const char *p=v;
        for(int i=0;i<16;++i) {
            char *end;errno=0;x[i]=strtod(p,&end);
            if(errno || end==p || !isfinite(x[i]) || (i<15?*end!=',':*end!=0))return -1;
            p=end+(i<15);
        }
        if(x[0]<1 || x[0]>=UINT32_MAX || floor(x[0])!=x[0])return -1;
        const int ints[]={1,2,9,10};
        for(int i=0;i<4;++i)if(x[ints[i]]<0 || x[ints[i]]>TS_MATRIX_FX_TYPES || floor(x[ints[i]])!=x[ints[i]])return -1;
        TsMatrixEffectControls e={0};e.id=(uint32_t)x[0];e.type=(int)x[1];e.enabled=(int)x[2];
        if(ts_act_default_id(e.type))e.act=(uint8_t)ts_act_default_id(e.type);
        if(e.type==TS_MATRIX_FX_PARTIALS || e.type==TS_MATRIX_FX_CHORD_GRAIN)e.tuning=ts_voice_tuning_default(e.type);
        e.a=x[3];e.b=x[4];e.c=x[5];e.mix=x[6];e.gain_db=x[7];e.transition=x[8];
        e.compressor=(TsCompressorControls){(int)x[9],(int)x[10],x[11],x[12],x[13],x[14],x[15]};
        e.sunvox=effects[n].sunvox;int pending_sunvox=e.type==TS_MATRIX_FX_SUNVOX && !e.sunvox.patch;
        if(pending_sunvox)ts_sunvox_default(&e.sunvox);
        e.meta=effects[n].meta;int pending_meta=e.type==TS_MATRIX_FX_META && !e.meta.initialized;
        if(pending_meta)ts_meta_default(&e.meta);
        e.board=effects[n].board;int pending_board=e.type==TS_MATRIX_FX_PEDALBOARD && !e.board.initialized;
        if(pending_board)ts_pedalboard_default(&e.board);
        e.modulation=effects[n].modulation;int pending_mod=e.type==TS_MATRIX_FX_MODULATOR && !e.modulation.initialized;
        if(pending_mod)ts_mod_default(&e.modulation);
        if(e.type==TS_MATRIX_FX_COUNTERWEIGHT)ts_cw_patch_default(&e.counterweight);
        if(e.type==TS_MATRIX_FX_NEGATIVE_SPACE)e.negative=ts_negative_default();
        if(e.type==TS_MATRIX_FX_ATTRACTION)e.attraction=ts_attraction_default();
        e.ferrite=effects[n].ferrite;if(e.type==TS_MATRIX_FX_FERRITE && !e.ferrite.initialized)ts_ferrite_default(&e.ferrite);
        e.eq=effects[n].eq;if(e.type==TS_MATRIX_FX_EQ && !ts_eq_curve_valid(&e.eq)){ts_master_eq_default(&e.eq);e.eq.enabled=1;}
        e.autopan=effects[n].autopan;if(e.type==TS_MATRIX_FX_AUTOPAN && !e.autopan.initialized)ts_autopan_settings_default(&e.autopan);
        e.filter=effects[n].filter;if(!e.filter.initialized)ts_character_filter_default(&e.filter);
        e.transient_power=effects[n].transient_power;e.transient_states=effects[n].transient_states;
        if(e.type==TS_MATRIX_FX_ORBIT)e.orbit.preset=1;
        if(!ts_matrix_effect_valid(&e))return -1;
        if(e.type==TS_MATRIX_FX_ORBIT)e.orbit.preset=0; /* Require the accompanying Orbit record. */
        if(pending_sunvox)e.sunvox.patch=0;
        if(pending_meta)e.meta.initialized=2; /* Require a complete rack before final graph validation. */
        if(pending_board)e.board.initialized=2;
        if(pending_mod)e.modulation.initialized=2;
        effects[n]=e;
    } else return 0;
    return 1;
}
#include "ts_fx_rack_read.inc"
int ts_matrix_read(TsMatrixControls *c,const char *key,const char *v)
{
    if(strncmp(key,"Matrix.",7))return 0;
    key+=7;
    if(!strncmp(key,"Rack",4))return rack_read(c,key+4,v);
    if(!strncmp(key,"TessaShape",10))
        return matrix_read_effect(c->effect,TS_MATRIX_EFFECT_CAPACITY,key,v);
    int n=-1,used=0;TsMatrixControls next=*c;
    int effect=matrix_read_effect(next.effect,TS_MATRIX_EFFECT_CAPACITY,key,v);
    if(effect){if(effect>0)*c=next;return effect;}
    if(!strcmp(key,"IOVersion")) {
        if(c->rack && !c->rack->sealed)return -1;
        if(!strcmp(v,"2")) {
            RackRecord *r=rack_copy(NULL,0,0,0);if(!r)return -1;
            rack_publish(&next,r);
        } else if(!strcmp(v,"1"))next.rack=NULL;
        else return -1;
    } else if(!strcmp(key,"NextEffectId")) {
        char *end;errno=0;unsigned long long id=strtoull(v,&end,10);
        if(*v<'0' || *v>'9' || errno || end==v || *end || !id || id>UINT32_MAX)return -1;
        next.next_effect_id=(uint32_t)id;
    } else if(!strcmp(key,"SerialMask")) {
        const unsigned serial=(1u<<TS_MATRIX_MAIN)|(1u<<TS_MATRIX_PRISM)|(1u<<TS_MATRIX_BOARD)|(1u<<TS_MATRIX_FALLOUT);
        if(!integer(&v,&n) || *v || n<0 || ((unsigned)n&~serial))return -1;
        next.serial_mask=(unsigned)n;
    } else if(!strcmp(key,"MainHeadroom")) {
        if(!integer(&v,&n) || *v || n<TS_MATRIX_HEADROOM_AUTO || n>TS_MATRIX_HEADROOM_CLIP)return -1;
        next.main_headroom=n;
    } else if(!strcmp(key,"BoardInsert")) {
        if(!integer(&v,&n) || *v || n<0 || n>1)return -1;
        next.board_insert=n;
    } else if(!strcmp(key,"Enabled") || !strcmp(key,"Feedback")) {
        if(!integer(&v,&n) || *v || n<0 || n>1)return -1;
        if(!strcmp(key,"Enabled"))next.enabled=n;else next.feedback=n;
    } else if(sscanf(key,"Row%d%n",&n,&used)==1 && !key[used] && n>=0 && n<TS_MATRIX_ROWS) {
        int pan,width;
        if(!integer(&v,&pan) || pan>100 || *v++!=',' || !integer(&v,&width) || width>100 || *v++!=',')return -1;
        if(*v<'0' || *v>'9')return -1;
        char *end;errno=0;uint64_t delay=strtoull(v,&end,10);
        if(errno || end==v || delay>>TS_MATRIX_INSTANCE_DESTINATIONS)return -1;v=end;
        next.row[n].pan=pan;next.row[n].width=width;if(ts_matrix_is_processor(n))next.delayed[n]=delay;else if(delay)return -1;
        memset(next.row[n].matrix_gain,0,sizeof(next.row[n].matrix_gain));
        for(int d=0;d<TS_MATRIX_DESTINATIONS;++d) {
            if(!*v && (d==TS_MATRIX_LEGACY_DESTINATIONS || d==TS_MATRIX_SHARED_DESTINATIONS || d==TS_MATRIX_INSTANCE_DESTINATIONS || d==TS_MATRIX_PRE_IO_DESTINATIONS))break; /* Old 15-port sessions. */
            if(*v++!=',' || !integer(&v,&next.row[n].matrix_gain[d]) || next.row[n].matrix_gain[d]<0 || next.row[n].matrix_gain[d]>2000)return -1;
        }
        if(*v)return -1;
    } else {
        int input=sscanf(key,"In%d%n",&n,&used)==1 && !key[used];
        if(!input && !(sscanf(key,"Out%d%n",&n,&used)==1 && !key[used]))return -1;
        if(n<0 || n>=(input?TS_MATRIX_INPUTS:TS_MATRIX_OUTPUTS) || strlen(v)>=TS_MATRIX_NAME || !name_valid(v))return -1;
        snprintf(input?next.input_name[n]:next.output_name[n],TS_MATRIX_NAME,"%s",v);
    }
    /* Validate the complete graph after loading: row order may temporarily
       form a cycle while replacing the default graph. */
    *c=next;return 1;
}
