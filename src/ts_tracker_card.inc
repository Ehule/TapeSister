/* Compile the order list outside the mixer. One traversal defines the natural
   card length. Returning to a previously played position via a song jump is
   the module's repeat point. Counted E6 loops run to completion. */
static int card_pattern_index(const TsSisterTracker *score,TsPatternId id)
{
    for(int i=0;i<score->pattern_count;++i)if(score->patterns[i]->id==id)return i;
    return -1;
}

unsigned ts_tracker_card_number(const TsPatternCard *p,TsPatternId id)
{
    const unsigned char *b=p->score.embedded_data;
    if(b){
        int lanes=b[3]=='3'?32:8;
        const unsigned char *r=b+52+lanes*10+256;
        for(unsigned i=0;i<read_le(b+8,2);++i,r+=7+256*lanes*7)
            if(read_le(r+3,4)==id)return r[0];
    }
    return (unsigned)card_pattern_index(&p->score,id);
}

static int tracker_card_sequence(TsPatternCard *p)
{
    const TsSisterTracker *t=&p->score;
    int chosen=card_pattern_index(t,p->id);
    if(chosen<0 || !t->ticks_per_line || (p->mode!=TS_CARD_PATTERN && p->mode!=TS_CARD_SONG))return 0;
    p->patterns=calloc(t->pattern_count,sizeof(*p->patterns));
    if(!p->patterns)return 0;
    for(int i=0;i<t->pattern_count;++i){
        memset(p->cells,0,sizeof(p->cells));
        pattern_cells(p,t,t->patterns[i]);
        memcpy(p->patterns[i],p->cells,sizeof(p->cells));
    }
    memcpy(p->cells,p->patterns[chosen],sizeof(p->cells));
    uint8_t visited[256][32]={{0}};
    int loop_row[32]={0},remaining[32]={0};
    int order=0,row=0,speed=t->ticks_per_line,bpm=t->bpm;
    size_t capacity=0;
    double time=0;
    int order_count=p->mode==TS_CARD_PATTERN?1:t->order_count;
    while(order<order_count){
        int index=p->mode==TS_CARD_PATTERN?chosen:card_pattern_index(t,t->orders[order]);
        if(index<0)return 0;
        int rows=t->patterns[index]->rows;
        if(row>=rows)row=0;
        visited[order][row/8]|=1u<<(row%8);
        int jump=-1,brk=-1,loop=-1,delay=0,stop=0;
        for(int l=0;l<t->channel_count;++l){
            const uint8_t *cell=p->patterns[index][row][l];
            int fx=cell[3],v=cell[4];
            if(fx==15){if(!v)stop=1;else if(v<32)speed=v;else bpm=v;}
            if(fx==11){jump=v;brk=0;}
            if(fx==13){brk=(v>>4)*10+(v&15);if(brk>63)brk=0;}
            if(fx==14 && (v>>4)==14)delay=v&15;
            if(fx==14 && (v>>4)==6){
                if(!(v&15))loop_row[l]=row;
                else {
                    if(!remaining[l])remaining[l]=v&15;
                    else --remaining[l];
                    if(remaining[l])loop=loop_row[l];
                }
            }
        }
        if(p->sequence_count==capacity){
            capacity=capacity?capacity*2:64;
            TsCardRow *grown=realloc(p->sequence,capacity*sizeof(*grown));
            if(!grown)return 0;
            p->sequence=grown;
        }
        int ticks=speed*(delay+1);
        p->sequence[p->sequence_count++]=(TsCardRow){time,index,row,bpm,ticks,speed};
        time+=ticks*2.5/bpm;
        if(time>86400)return 0;
        if(stop)break;
        if(jump>=0 || brk>=0 || (loop<0 && row+1>=rows)){
            int next=jump>=0?jump:order+1;
            row=brk>=0?brk:0;
            if(next>=order_count || (jump>=0 && (visited[next][row/8]&(1u<<(row%8)))))break;
            order=next;memset(loop_row,0,sizeof(loop_row));memset(remaining,0,sizeof(remaining));
        }else row=loop>=0?loop:row+1;
    }
    p->duration=time;
    return p->sequence_count>0;
}

size_t ts_tracker_card_row_at(const TsPatternCard *p,double seconds)
{
    size_t lo=0,hi=p->sequence_count;
    while(lo+1<hi){size_t mid=lo+(hi-lo)/2;if(p->sequence[mid].start<=seconds)lo=mid;else hi=mid;}
    return lo;
}

static TsMosaicSource *tracker_card_publish(TsMosaic *m,TsPatternCard *p,char *error,size_t n)
{
    if(!ts_pattern_prepare(p))goto fail;
    TsMosaicSource *s=calloc(1,sizeof(*s));
    if(!s)goto fail;
    s->sample.data=calloc(2,sizeof(float));
    if(!s->sample.data){free(s);goto fail;}
    s->sample.frames=2;s->sample.channels=1;s->sample.sample_rate=48000;
    snprintf(s->sample.name,sizeof(s->sample.name),"%.63s",p->score.module_name[0]?p->score.module_name:"TrackSister");
    s->pattern=p;s->hash=ts_pattern_hash(p);s->next=m->sources;m->sources=s;
    return s;
fail:
    snprintf(error,n,"Cannot prepare TrackSister card or song exceeds Mosaic length");
    ts_pattern_free(p);return NULL;
}

static TsPatternCard *tracker_card_definition(const TsSisterTracker *t,int mode,TsPatternId id,char *error,size_t n)
{
    TsPatternCard *p=calloc(1,sizeof(*p));
    if(!p)return NULL;
    if(!ts_sister_tracker_clone(&p->score,t,error,n)){free(p);return NULL;}
    p->mode=mode;p->id=id;p->root=60;p->version=1;p->lineage=t->source_id;
    return p;
}

TsMosaicSource *ts_tracker_card_source(TsMosaic *m,const TsSamplePages *pages,
    const TsInstrument *active,int mode,TsPatternId id,char *error,size_t n)
{
    const TsSisterTracker *t=&pages->tracker;
    TsPatternCard *p=tracker_card_definition(t,mode,id,error,n);
    if(!p)return NULL;
    p->assets=calloc(128*17,sizeof(*p->assets));
    if(!p->assets)goto fail;
    for(int a=1;a<=128;++a){
        if(!add_asset(m,p,pages,active,t->aliases[a],error,n))goto fail;
        for(int k=0;k<t->instruments[a].sample_count;++k)
            if(!add_asset(m,p,pages,active,t->instruments[a].tiles[k],error,n))goto fail;
    }
    return tracker_card_publish(m,p,error,n);
fail:
    ts_pattern_free(p);return NULL;
}

TsMosaicSource *ts_tracker_card_mode(TsMosaic *m,const TsPatternCard *old,int mode,TsPatternId id,char *error,size_t n)
{
    TsPatternCard *p=tracker_card_definition(&old->score,mode,id,error,n);
    if(!p)return NULL;
    if(old->asset_count){
        p->assets=malloc(old->asset_count*sizeof(*p->assets));
        if(!p->assets){ts_pattern_free(p);return NULL;}
        memcpy(p->assets,old->assets,old->asset_count*sizeof(*p->assets));p->asset_count=old->asset_count;
    }
    return tracker_card_publish(m,p,error,n);
}
