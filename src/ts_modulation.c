#include "tapesister/modulation.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <inttypes.h>

static float curve_value(const TsModLane *l,double phase);
static int unit(float v){return isfinite(v) && v>=0 && v<=1;}
static uint32_t random_next(uint32_t *s)
{uint32_t x=*s?*s:0x6d2b79f5u;x^=x<<13;x^=x>>17;x^=x<<5;return *s=x;}
void ts_mod_curve_changed(TsModLane *l)
{l->detail_count=0;memset(l->detail,0,sizeof(l->detail));}
void ts_mod_shape(TsModLane *l,int shape,unsigned points)
{
    if(!l)return;
    ts_mod_curve_changed(l);l->cycles=1;
    unsigned n=points<2?2:points>TS_MOD_POINTS?TS_MOD_POINTS:points;
    if(shape==0)n=17;
    if(shape==1)n=3;
    if(shape==3)n=5;
    uint32_t seed=l->seed;
    memset(l->point,0,sizeof(l->point));l->count=n;
    for(unsigned i=0;i<n;++i) {
        float x=(float)i/(n-1),v=shape==0?.5f-.5f*cosf(x*6.28318530718f):
            shape==1?1-fabsf(x*2-1):(random_next(&seed)>>8)*(1.f/16777215.f);
        l->point[i]=(TsModPoint){x,v};
    }
    /* Near-vertical editable edges preserve the existing curve file format. */
    if(shape==3){l->point[0]=(TsModPoint){0,1};l->point[1]=(TsModPoint){.49999f,1};
        l->point[2]=(TsModPoint){.5f,0};l->point[3]=(TsModPoint){.99999f,0};l->point[4]=(TsModPoint){1,l->mode==TS_MOD_LOOP?1:0};}
    if(shape==2){l->seed=seed;if(l->mode==TS_MOD_LOOP)l->point[n-1].y=l->point[0].y;}
}
/* Add points along the current shape; simplify by removing the least
   consequential interior point. Endpoints and sharp corners survive first. */
void ts_mod_resize(TsModLane *l,unsigned count)
{
    if(!l || l->count<2 || l->count>TS_MOD_POINTS)return;
    count=count<2?2:count>TS_MOD_POINTS?TS_MOD_POINTS:count;
    ts_mod_bake(l);
    if(count==l->count)return;
    if(!l->detail_count){l->detail_count=l->count;memcpy(l->detail,l->point,sizeof(l->detail));}
    l->count=l->detail_count;memcpy(l->point,l->detail,sizeof(l->point));
    while(l->count<count) {
        unsigned at=1;float span=0;
        for(unsigned i=1;i<l->count;++i)if(l->point[i].x-l->point[i-1].x>span){span=l->point[i].x-l->point[i-1].x;at=i;}
        float x=(l->point[at-1].x+l->point[at].x)*.5f,y=curve_value(l,x);
        memmove(l->point+at+1,l->point+at,(l->count-at)*sizeof(l->point[0]));l->point[at]=(TsModPoint){x,y};++l->count;
    }
    while(l->count>count) {
        unsigned at=1;float error=2;
        for(unsigned i=1;i+1<l->count;++i){TsModPoint a=l->point[i-1],b=l->point[i],c=l->point[i+1];
            float e=fabsf(b.y-(a.y+(c.y-a.y)*(b.x-a.x)/(c.x-a.x)))*(c.x-a.x);
            if(e<error){error=e;at=i;}}
        memmove(l->point+at,l->point+at+1,(l->count-at-1)*sizeof(l->point[0]));memset(l->point+--l->count,0,sizeof(l->point[0]));
    }
}
void ts_mod_lane_default(TsModLane *l,unsigned i)
{
    memset(l,0,sizeof(*l));snprintf(l->name,sizeof(l->name),"LANE %u",i+1);
    l->enabled=1;l->seconds=90;l->frequency=1.f/90;l->cycles=1;l->beats=4;l->smooth=.65f;l->seed=0x6d2b79f5u+i*0x9e3779b9u;
    ts_mod_shape(l,0,17);
}
void ts_mod_default(TsModControls *c)
{
    memset(c,0,sizeof(*c));c->initialized=1;c->count=4;
    for(unsigned i=0;i<c->count;++i)ts_mod_lane_default(&c->lane[i],i);
}
float ts_mod_corner(const TsModSurface *s,unsigned corner,unsigned lane)
{
    if(!s || corner>=4 || lane>=4)return 0;
    if(s->stored&(1u<<corner))return s->corner[corner][lane];
    /* The untouched surface plays X, Y and their inversions immediately. */
    return ((corner>>(lane&1))&1)^(lane>>1);
}
float ts_mod_blend(const TsModSurface *s,float x,float y,unsigned lane)
{
    float top=ts_mod_corner(s,0,lane)*(1-x)+ts_mod_corner(s,1,lane)*x;
    float bottom=ts_mod_corner(s,2,lane)*(1-x)+ts_mod_corner(s,3,lane)*x;
    return fminf(1,fmaxf(0,top*(1-y)+bottom*y));
}
int ts_mod_valid(const TsModControls *c)
{
    if(!c || c->initialized!=1 || !c->count || c->count>TS_MOD_LANES || c->map_count>TS_MOD_MAPS || !unit(c->audio_amount))return 0;
    const TsModSurface *s=&c->surface;
    if(s->stored>15 || s->excluded>15 || !unit(s->x) || !unit(s->y))return 0;
    for(unsigned i=0;i<4;i++){
        if(!memchr(s->title[i],0,sizeof(s->title[i])))return 0;
        for(const char *p=s->title[i];*p;p++)if(*p<32 || *p>126 || *p=='=')return 0;
        for(unsigned j=0;j<4;j++)if(!unit(s->corner[i][j]))return 0;
    }
    for(unsigned i=0;i<c->count;++i) {
        const TsModLane *l=&c->lane[i];
        if(l->driver==TS_DRIVER_KNOB && (!l->read_type || l->read_initial>32768 ||
            (l->read_field>=TS_MOD_SUNVOX)!=!!l->read_patch))return 0;
        if(l->driver>TS_DRIVER_CUES || l->last_bin>=48 || l->first_bin>l->last_bin || !unit(l->manual))return 0;
        if(l->response>1 || !unit(l->attack) || !unit(l->release) || l->restart>TS_RESTART_HOME || l->band>TS_BANDS || l->enabled>1 || l->mode>TS_MOD_ONESHOT || l->timing>TS_MOD_TEMPO ||
           l->count<2 || l->count>TS_MOD_POINTS || !unit(l->smooth) ||
           l->unlinked>1 || !isfinite(l->frequency) || l->frequency<1.f/14400 || l->frequency>20 ||
           !isfinite(l->cycles) || l->cycles<.000001f || l->cycles>288000 ||
           !isfinite(l->seconds) || l->seconds<.05f || l->seconds>14400 ||
           !isfinite(l->beats) || l->beats<.0625f || l->beats>1024 ||
           !memchr(l->name,0,sizeof(l->name)))return 0;
        for(const unsigned char *p=(const unsigned char*)l->name;*p;++p)if(*p<32 || *p>126 || *p=='=')return 0;
        if(l->detail_count && (l->detail_count<2 || l->detail_count>TS_MOD_POINTS || l->detail[0].x!=0 || l->detail[l->detail_count-1].x!=1))return 0;
        for(unsigned j=0;j<l->detail_count;++j)if(!unit(l->detail[j].x) || !unit(l->detail[j].y) || (j && l->detail[j].x<=l->detail[j-1].x))return 0;
        if(l->point[0].x!=0 || l->point[l->count-1].x!=1)return 0;
        for(unsigned j=0;j<l->count;++j)if(!unit(l->point[j].x) || !unit(l->point[j].y) ||
            (j && l->point[j].x<=l->point[j-1].x))return 0;
    }
    for(unsigned i=0;i<c->map_count;++i) {
        const TsModMap *m=&c->map[i];
        if((m->field>=TS_MOD_SUNVOX)!=!!m->patch || !unit(m->initial))return 0;
        if(!m->target || !m->type || m->type>255 || m->field>255 || m->lane>=c->count || m->enabled>1 || !unit(m->low) || !unit(m->high))return 0;
        for(unsigned j=0;j<i;++j) {
            const TsModMap *p=&c->map[j];
            if(p->target==m->target && p->child==m->child && p->type==m->type && p->field==m->field && p->patch==m->patch)return 0;
        }
    }
    return 1;
}
static float curve_value(const TsModLane *l,double phase)
{
    if(!l || l->count<2 || l->count>TS_MOD_POINTS || !isfinite(phase))return 0;
    if(phase<=0)return l->point[0].y;
    if(phase>=1)return l->point[l->count-1].y;
    unsigned lo=0,hi=l->count-1;
    while(hi-lo>1){unsigned mid=(lo+hi)/2;if(phase<l->point[mid].x)hi=mid;else lo=mid;}
    float t=(float)((phase-l->point[lo].x)/(l->point[hi].x-l->point[lo].x));
    /* Smoothstep is bounded and does not overshoot feedback/level ranges. */
    t+=(t*t*(3-2*t)-t)*l->smooth;
    return l->point[lo].y+(l->point[hi].y-l->point[lo].y)*t;
}
/* Generated templates repeat analytically; drawing bakes only the visible
   window into the editor's bounded point budget, allowing individual cycles. */
float ts_mod_value(const TsModLane *l,double phase)
{
    if(l && l->unlinked && !l->timing && l->cycles>0){
        double p=fmax(0,fmin(1,phase))*((double)l->seconds*l->frequency/l->cycles);
        phase=p-floor(p);if(phase<1e-7 && p>0 && phase>=0)phase=1;
    }
    return curve_value(l,phase);
}
void ts_mod_bake(TsModLane *l)
{
    if(!l || !l->unlinked || l->timing || fabs((double)l->seconds*l->frequency/l->cycles-1)<1e-6)return;
    TsModLane old=*l;ts_mod_curve_changed(l);l->count=TS_MOD_POINTS;
    for(unsigned i=0;i<l->count;++i){float x=i/(float)(l->count-1);l->point[i]=(TsModPoint){x,ts_mod_value(&old,x)};}
    l->cycles=l->seconds*l->frequency;
}
void ts_mod_advance(TsModState *s,const TsModControls *c,unsigned frames,unsigned rate,double quarter)
{
    if(!s || !c || !rate)return;
    if(s->retrigger!=c->retrigger){memset(s->phase,0,sizeof(s->phase));s->retrigger=c->retrigger;}
    if(!isfinite(quarter) || quarter<=0)quarter=.5;
    for(unsigned i=0;i<c->count;++i)if(c->lane[i].enabled) {
        const TsModLane *l=&c->lane[i];
        if(s->take[i]!=c->take[i]){s->phase[i]=0;s->take[i]=c->take[i];}
        double seconds=l->timing==TS_MOD_TEMPO?l->beats*quarter:l->seconds;
        double phase=s->phase[i]+frames/(seconds*rate);
        s->phase[i]=l->mode==TS_MOD_LOOP?phase-floor(phase):fmin(1,phase);
    }
}
int ts_mod_write(FILE *f,const char *prefix,const TsModControls *c)
{
    if(!ts_mod_valid(c) || fprintf(f,"%s.Header=1,%u,%u\n",prefix,c->count,c->map_count)<0)return 0;
    const TsModSurface *s=&c->surface;
    if((s->stored || s->excluded || s->x || s->y) &&
       fprintf(f,"%s.Surface=%u,%u,%.9g,%.9g\n",prefix,s->stored,s->excluded,s->x,s->y)<0)return 0;
    for(unsigned i=0;i<4;i++){
        const float *p=s->corner[i];
        if((s->stored&(1u<<i)) && fprintf(f,"%s.Corner%u=%.9g,%.9g,%.9g,%.9g\n",
                                            prefix,i,p[0],p[1],p[2],p[3])<0)return 0;
        if(*s->title[i] && fprintf(f,"%s.Title%u=%s\n",prefix,i,s->title[i])<0)return 0;
    }
    if(fprintf(f,"%s.AudioKey=%.9g\n",prefix,c->audio_amount)<0)return 0;
    for(unsigned i=0;i<c->count;++i) {
        const TsModLane *l=&c->lane[i];
        if(fprintf(f,"%s.Lane%u=%u,%u,%u,%u,%.9g,%.9g,%.9g,%" PRIu32 "\n%s.Name%u=%s\n",
            prefix,i,l->enabled,l->mode,l->timing,l->count,l->seconds,l->beats,l->smooth,l->seed,prefix,i,l->name)<0)return 0;
        if((l->driver || l->first_bin || l->last_bin || l->manual) &&
           fprintf(f,"%s.Scene%u=%u,%u,%u,%.9g\n",prefix,i,l->driver,l->first_bin,l->last_bin,l->manual)<0)return 0;
        if(l->driver==TS_DRIVER_KNOB && fprintf(f,"%s.Follow%u=%u,%u,%u,%u,%u,%u,%u\n",
            prefix,i,l->read_id,l->read_child,l->read_type,l->read_field,
            (uint32_t)(l->read_patch>>32),(uint32_t)l->read_patch,l->read_initial)<0)return 0;
        if(l->restart && fprintf(f,"%s.Restart%u=%u\n",prefix,i,l->restart)<0)return 0;
        if((l->response || l->attack || l->release) &&
           fprintf(f,"%s.Response%u=%u,%.9g,%.9g\n",prefix,i,l->response,l->attack,l->release)<0)return 0;
        if(l->band && fprintf(f,"%s.Band%u=%u\n",prefix,i,l->band)<0)return 0;
        if(fprintf(f,"%s.Timing%u=%u,%.9g,%.9g\n",prefix,i,l->unlinked,l->frequency,l->cycles)<0)return 0;
        for(unsigned j=0;j<l->count;++j)if(fprintf(f,"%s.Point%u.%u=%.9g,%.9g\n",prefix,i,j,l->point[j].x,l->point[j].y)<0)return 0;
        if(l->detail_count){if(fprintf(f,"%s.Detail%u=%u\n",prefix,i,l->detail_count)<0)return 0;
            for(unsigned j=0;j<l->detail_count;++j)if(fprintf(f,"%s.DetailPoint%u.%u=%.9g,%.9g\n",prefix,i,j,l->detail[j].x,l->detail[j].y)<0)return 0;}
    }
    for(unsigned i=0;i<c->map_count;++i) {
        const TsModMap *m=&c->map[i];
        if(fprintf(f,"%s.Map%u=%" PRIu32 ",%" PRIu32 ",%u,%u,%u,%u,%.9g,%.9g\n",prefix,i,m->target,m->child,m->type,m->field,m->lane,m->enabled,m->low,m->high)<0)return 0;
        if(m->patch && fprintf(f,"%s.Sun%u=%u,%u,%.9g\n",prefix,i,
            (unsigned)(m->patch>>32),(unsigned)m->patch,m->initial)<0)return 0;
    }
    return fprintf(f,"%s.End=1\n",prefix)>=0;
}
static int numbers(const char *p,double *x,unsigned n)
{
    for(unsigned i=0;i<n;++i){char *end;errno=0;x[i]=strtod(p,&end);if(errno || end==p || !isfinite(x[i]) || (i+1<n?*end!=',':*end!=0))return 0;p=end+(i+1<n);}
    return 1;
}
static int whole(double x,double lo,double hi){return x>=lo && x<=hi && x==floor(x);}
int ts_mod_read(TsModControls *c,const char *key,const char *v)
{
    TsModControls n=*c;unsigned i,j;int used=0;double x[8];
    if(!strcmp(key,"Header")) {
        if(!numbers(v,x,3) || x[0]!=1 || !whole(x[1],1,TS_MOD_LANES) || !whole(x[2],0,TS_MOD_MAPS))return -1;
        memset(&n,0,sizeof(n));n.initialized=2;n.count=(unsigned)x[1];n.map_count=(unsigned)x[2];
    } else {
        if(n.initialized!=2)return -1;
        if(!strcmp(key,"End")) {n.initialized=1;if(strcmp(v,"1") || !ts_mod_valid(&n))return -1;}
        else if(!strcmp(key,"AudioKey")){if(!numbers(v,x,1) || !unit(x[0]))return -1;n.audio_amount=x[0];}
        else if(!strcmp(key,"Surface")){
            if(!numbers(v,x,4) || !whole(x[0],0,15) || !whole(x[1],0,15) || !unit(x[2]) || !unit(x[3]))return -1;
            n.surface.stored=x[0];n.surface.excluded=x[1];n.surface.x=x[2];n.surface.y=x[3];
        }
        else if(sscanf(key,"Corner%u%n",&i,&used)==1 && used && !key[used] && i<4){
            if(!numbers(v,x,4))return -1;
            for(int k=0;k<4;k++){
                if(!unit(x[k]))return -1;
                n.surface.corner[i][k]=x[k];
            }
        }
        else if(sscanf(key,"Title%u%n",&i,&used)==1 && used && !key[used] && i<4){
            if(strlen(v)>=sizeof(n.surface.title[i]))return -1;
            strcpy(n.surface.title[i],v);
        }
        else if(sscanf(key,"Response%u%n",&i,&used)==1 && used && !key[used] && i<n.count){
            if(!numbers(v,x,3) || !whole(x[0],0,1) || !unit(x[1]) || !unit(x[2]))return -1;
            n.lane[i].response=(unsigned)x[0];n.lane[i].attack=x[1];n.lane[i].release=x[2];
        }
        else if(sscanf(key,"Follow%u%n",&i,&used)==1 && used && !key[used] && i<n.count){
            if(!numbers(v,x,7) || !whole(x[0],0,UINT32_MAX) || !whole(x[1],0,UINT32_MAX) ||
               !whole(x[2],1,255) || !whole(x[3],0,255) || !whole(x[4],0,UINT32_MAX) ||
               !whole(x[5],0,UINT32_MAX) || !whole(x[6],0,32768))return -1;
            TsModLane *l=n.lane+i;
            l->read_id=x[0];l->read_child=x[1];l->read_type=x[2];l->read_field=x[3];
            l->read_patch=((uint64_t)x[4]<<32)|(uint32_t)x[5];l->read_initial=x[6];
        }
        else if(sscanf(key,"Scene%u%n",&i,&used)==1 && used && !key[used] && i<n.count){
            if(!numbers(v,x,4) || !whole(x[0],0,TS_DRIVER_CUES) || !whole(x[1],0,47) ||
               !whole(x[2],x[1],47) || !unit(x[3]))return -1;
            n.lane[i].driver=x[0];n.lane[i].first_bin=x[1];n.lane[i].last_bin=x[2];n.lane[i].manual=x[3];
        }
        else if(sscanf(key,"Restart%u%n",&i,&used)==1 && used && !key[used] && i<n.count) {
            if(!numbers(v,x,1) || !whole(x[0],0,TS_RESTART_HOME))return -1;
            n.lane[i].restart=(uint8_t)x[0];
        }
        else if(sscanf(key,"Band%u%n",&i,&used)==1 && used && !key[used] && i<n.count) {
            if(!numbers(v,x,1) || !whole(x[0],0,TS_BANDS))return -1;
            n.lane[i].band=(unsigned)x[0];
        }
        else if(sscanf(key,"DetailPoint%u.%u%n",&i,&j,&used)==2 && used && !key[used] && i<n.count && j<n.lane[i].detail_count) {
            if(!numbers(v,x,2) || !unit(x[0]) || !unit(x[1]))return -1;n.lane[i].detail[j]=(TsModPoint){x[0],x[1]};
        } else if(sscanf(key,"Detail%u%n",&i,&used)==1 && used && !key[used] && i<n.count) {
            if(!numbers(v,x,1) || !whole(x[0],2,TS_MOD_POINTS))return -1;n.lane[i].detail_count=x[0];
        } else if(sscanf(key,"Timing%u%n",&i,&used)==1 && used && !key[used] && i<n.count) {
            if(!numbers(v,x,3) || !whole(x[0],0,1) || x[1]<1./14400 || x[1]>20 || x[2]<.000001 || x[2]>288000)return -1;
            n.lane[i].unlinked=x[0];n.lane[i].frequency=x[1];n.lane[i].cycles=x[2];
        } else if(sscanf(key,"Lane%u%n",&i,&used)==1 && used && !key[used] && i<n.count) {
            if(!numbers(v,x,8) || !whole(x[0],0,1) || !whole(x[1],0,1) || !whole(x[2],0,1) || !whole(x[3],2,TS_MOD_POINTS) ||
               x[4]<.05 || x[4]>14400 || x[5]<.0625 || x[5]>1024 || x[6]<0 || x[6]>1 || !whole(x[7],0,UINT32_MAX))return -1;
            TsModLane *l=&n.lane[i];l->enabled=x[0];l->mode=x[1];l->timing=x[2];l->count=x[3];l->seconds=x[4];l->frequency=1.f/l->seconds;l->cycles=1;l->beats=x[5];l->smooth=x[6];l->seed=x[7];
        } else if(sscanf(key,"Name%u%n",&i,&used)==1 && used && !key[used] && i<n.count) {
            if(strlen(v)>=sizeof(n.lane[i].name))return -1;
            for(const unsigned char *p=(const unsigned char*)v;*p;++p)if(*p<32 || *p>126 || *p=='=')return -1;
            strcpy(n.lane[i].name,v);
        } else if(sscanf(key,"Point%u.%u%n",&i,&j,&used)==2 && used && !key[used] && i<n.count && j<n.lane[i].count) {
            if(!numbers(v,x,2) || !unit(x[0]) || !unit(x[1]))return -1;
            n.lane[i].point[j]=(TsModPoint){x[0],x[1]};
        } else if(sscanf(key,"Sun%u%n",&i,&used)==1 && used && !key[used] && i<n.map_count){
            if(!numbers(v,x,3) || !whole(x[0],0,UINT32_MAX) || !whole(x[1],0,UINT32_MAX) || !unit(x[2]) ||
               n.map[i].field<TS_MOD_SUNVOX)return -1;
            n.map[i].patch=((uint64_t)x[0]<<32)|(uint32_t)x[1];
            n.map[i].initial=x[2];
        } else if(sscanf(key,"Map%u%n",&i,&used)==1 && used && !key[used] && i<n.map_count) {
            if(!numbers(v,x,8) || !whole(x[0],1,UINT32_MAX) || !whole(x[1],0,UINT32_MAX) || !whole(x[2],1,255) ||
               !whole(x[3],0,255) || !whole(x[4],0,n.count-1) || !whole(x[5],0,1) || !unit(x[6]) || !unit(x[7]))return -1;
            n.map[i]=(TsModMap){x[0],x[1],x[2],x[3],x[4],x[5],x[6],x[7],0,0};
        } else return -1;
    }
    *c=n;return 1;
}

/* UI thread. Spend the point budget where a line would lose the most motion.
   Keep the original mapping, seed and lane identity. */
int ts_mod_capture(TsModLane *l,const float *v,unsigned count,float seconds)
{
    if(!l || !v || count<2 || count>TS_BAND_HISTORY || !isfinite(seconds) ||
       seconds<.05f || seconds>14400)return 0;
    for(unsigned i=0;i<count;i++)if(!unit(v[i]))return 0;
    unsigned at[TS_MOD_POINTS]={0,count-1},n=2;
    while(n<TS_MOD_POINTS){
        unsigned split=0,index=0;
        float best=.002f;
        for(unsigned j=1;j<n;j++){
            unsigned a=at[j-1],b=at[j];
            float slope=(v[b]-v[a])/(b-a);
            for(unsigned i=a+1;i<b;i++){
                float error=fabsf(v[i]-(v[a]+(i-a)*slope));
                if(error>best){best=error;split=j;index=i;}
            }
        }
        if(!split)break;
        memmove(at+split+1,at+split,(n-split)*sizeof(*at));
        at[split]=index;n++;
    }
    ts_mod_curve_changed(l);
    l->smooth=0;l->driver=l->unlinked=l->band=0;l->cycles=1;l->count=n;
    l->seconds=seconds;l->timing=TS_MOD_FREE;l->frequency=1/seconds;
    memset(l->point,0,sizeof(l->point));
    for(unsigned j=0;j<n;j++)l->point[j]=(TsModPoint){at[j]/(float)(count-1),v[at[j]]};
    return 1;
}
int ts_mod_keep_bands(TsModControls *c,const TsBandHistory *h)
{
    if(!h || !ts_mod_valid(c) || h->count<2 || h->count>TS_BAND_HISTORY ||
       h->cursor>=TS_BAND_HISTORY || !isfinite(h->interval) || h->interval<=0)return 0;
    TsModControls copy=*c;
    int changed=0;
    for(unsigned j=0;j<c->count;j++){
        TsModLane *l=copy.lane+j;
        if(!l->enabled || l->driver!=TS_DRIVER_LANE || !l->band)continue;
        unsigned len=h->valid[j];
        if(len>h->count)return 0;
        if(len<2)continue;
        float v[TS_BAND_HISTORY];
        for(unsigned k=0;k<len;k++)
            v[k]=h->data[j][(h->cursor+TS_BAND_HISTORY-len+k)%TS_BAND_HISTORY];
        if(!ts_mod_capture(l,v,len,fmaxf(.05f,fminf(15,len*h->interval))))return 0;
        copy.take[j]++;changed++;
    }
    if(changed)*c=copy;
    return changed;
}

/* Integrate at edit time. A project holds the exact trajectory and its seed,
   so the callback can use the same bounded point reader as a hand gesture. */
int ts_mod_attractor(TsModControls *c,unsigned first,int rossler,uint32_t seed)
{
    if(!ts_mod_valid(c) || first>=c->count || first>TS_MOD_LANES-3)return 0;
    uint32_t state=seed;
    double x=.15+random_next(&state)*2.3e-10,y=1+random_next(&state)*2.3e-10,z=.3;
    float path[3][512],lo[3]={100,100,100},hi[3]={-100,-100,-100};
    int stride=rossler?9:3;
    for(int n=-1600;n<512*stride;n++){
        double dx=rossler?-y-z:10*(y-x);
        double dy=rossler?x+.2*y:x*(28-z)-y;
        double dz=rossler?.2+z*(x-5.7):x*y-8*z/3;
        double dt=rossler?.015:.005;
        x+=dt*dx;y+=dt*dy;z+=dt*dz;
        if(!isfinite(x+y+z) || fabs(x)+fabs(y)+fabs(z)>250)return 0;
        if(n<0 || n%stride)continue;
        float p[3]={(float)x,(float)y,(float)z};
        for(int i=0;i<3;i++){
            path[i][n/stride]=p[i];
            lo[i]=fminf(lo[i],p[i]);hi[i]=fmaxf(hi[i],p[i]);
        }
    }
    TsModLane lanes[3];
    const TsModLane *base=c->lane+first;
    for(int i=0;i<3;i++){
        TsModLane *l=lanes+i;
        if(first+i<c->count)*l=c->lane[first+i];else ts_mod_lane_default(l,first+i);
        if(hi[i]<=lo[i])return 0;
        for(int j=0;j<512;j++){
            float v=.04f+.92f*(path[i][j]-lo[i])/(hi[i]-lo[i]);
            if(j>=496)v+=(path[i][0]-v)*((j-495)/16.f);
            path[i][j]=j==511?path[i][0]:v;
        }
        if(!ts_mod_capture(l,path[i],512,base->seconds))return 0;
        l->mode=TS_MOD_LOOP;l->seed=seed;l->timing=base->timing;l->beats=base->beats;
    }
    memcpy(c->lane+first,lanes,sizeof lanes);
    if(c->count<first+3)c->count=first+3;
    for(unsigned i=0;i<3;i++)c->take[first+i]++;
    return 1;
}

/* Generate editable, tempo-locked events. Probability is rolled on creation,
   so an interesting accident survives save, transport changes and rendering. */
int ts_mod_rhythm(TsModLane *l,unsigned kind,unsigned steps,unsigned hits,unsigned rotation,unsigned chance)
{
    if(!l || !steps || steps>16 || hits>steps || kind>TS_RHYTHM_HOLD || chance>100)return 0;
    ts_mod_curve_changed(l);
    l->driver=l->band=l->mode=l->unlinked=0;l->cycles=1;l->timing=TS_MOD_TEMPO;
    l->count=0;l->smooth=0;
    memset(l->point,0,sizeof(l->point));
    float last=.5f;
    for(unsigned i=0;i<steps;i++){
        unsigned step=(i+steps-rotation%steps)%steps;
        int hit=(step*hits)%steps<hits && (chance==100 || random_next(&l->seed)%100<chance);
        float x=i/(float)steps;
        if(kind==TS_RHYTHM_EUCLID){
            l->point[l->count++]=(TsModPoint){x,hit?1.f:0.f};
            if(hit){
                l->point[l->count++]=(TsModPoint){x+.18f/steps,1};
                l->point[l->count++]=(TsModPoint){x+.48f/steps,0};
            }
            if(i+1<steps)l->point[l->count++]=(TsModPoint){x+.999f/steps,0};
        }else{
            if(hit){
                float r=(random_next(&l->seed)>>8)*(1.f/16777215.f);
                last=kind==TS_RHYTHM_HOLD?r:fminf(1,fmaxf(0,last+(r-.5f)*.6f));
            }
            l->point[l->count++]=(TsModPoint){x,last};
            if(kind==TS_RHYTHM_HOLD)l->point[l->count++]=(TsModPoint){x+.999f/steps,last};
        }
    }
    l->point[l->count++]=(TsModPoint){1,l->point[0].y};
    return 1;
}

float ts_mod_image(const TsModLane *l,const float *row,float *previous)
{
    if(!row || !previous || !l || l->first_bin>l->last_bin || l->last_bin>=48)return 0;
    float sum=0,lo=1,hi=0;
    for(unsigned i=l->first_bin;i<=l->last_bin;i++){
        float v=unit(row[i])?row[i]:0;
        lo=fminf(lo,v);hi=fmaxf(hi,v);sum+=v;
    }
    float mean=sum/(l->last_bin-l->first_bin+1);
    float delta=fabsf(mean-*previous);*previous=mean;
    return l->driver==TS_DRIVER_CONTRAST?hi-lo:l->driver==TS_DRIVER_CHANGE?delta:mean;
}
