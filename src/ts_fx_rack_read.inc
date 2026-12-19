/* Only a pending v2 load may modify these records. Grow from actual
   records, never from a file-supplied allocation size. No graph is valid
   until RackEnd verifies the cable count, identities, ports and cycles. */
static int rack_number(const char **s,int64_t *out,int comma)
{
    const char *p=*s;char *end;
    if(*p=='-')++p;
    if(*p<'0' || *p>'9')return 0;
    errno=0;long long x=strtoll(*s,&end,10);
    if(errno || *end!=(comma?',':0))return 0;
    *s=end+comma;*out=(int64_t)x;return 1;
}
static int rack_read(TsMatrixControls *c,const char *key,const char *v)
{
    if(!c->rack || c->rack->sealed)return -1;
    RackRecord *r=(RackRecord *)((char *)c->rack - offsetof(RackRecord,graph));
    TsFxRack *g=&r->graph;
    int64_t a,b,k,gain;
    if(!strcmp(key,"Card")) {
        if(!rack_number(&v,&a,0) || a< -1 || a>=TS_MATRIX_ROWS || g->links ||
           g->count>=(INT_MAX-TS_FX_FIRST_PORT)/2 ||
           (g->count && !ts_matrix_effect_valid(&r->owned[g->count-1])))return -1;
        size_t count=(size_t)g->count+1;
        if(count>SIZE_MAX/sizeof(*r->owned))return -1;
        TsRackCard *cards=realloc(g->card,count*sizeof(*cards));if(!cards)return -1;
        g->card=cards;
        TsMatrixEffectControls *fx=realloc(r->owned,count*sizeof(*fx));if(!fx)return -1;
        r->owned=fx;memset(fx+g->count,0,sizeof(*fx));
        g->card[g->count++]=(TsRackCard){.insert=(int)a};
        return 1;
    }
    if(!g->count)return -1;
    if(!strcmp(key,"Stereo") && !g->links) {
        if(!rack_number(&v,&a,1) || !rack_number(&v,&b,0) || a< -100 || a>100 || b< -100 || b>100)return -1;
        g->card[g->count-1].pan=(int)a;g->card[g->count-1].width=(int)b;return 1;
    }
    if(key[0]=='.' && !g->links) {
        TsMatrixEffectControls *fx=r->owned+g->count-1;
        if((!strcmp(key+1,"Effect0"))==!!fx->id)return -1;
        return matrix_read_effect(fx,1,key+1,v)==1?1:-1;
    }
    if(!strcmp(key,"Cable")) {
        if(!rack_number(&v,&a,1) || !rack_number(&v,&b,1) || !rack_number(&v,&k,1) ||
           !rack_number(&v,&gain,0) || k<0 || k>3 || gain<1 || gain>2000 ||
           g->links==INT_MAX || (size_t)g->links+1>SIZE_MAX/sizeof(TsRackCable))return -1;
        TsRackCable *p=realloc(g->cable,((size_t)g->links+1)*sizeof(*p));if(!p)return -1;
        g->cable=p;p[g->links++]=(TsRackCable){a,b,(int)k&1,(int)gain,(int)(k>>1)};return 1;
    }
    if(strcmp(key,"End") || !rack_number(&v,&a,1) || !rack_number(&v,&b,0) ||
       a!=g->count || b!=g->links || g->order)return -1;
    for(int i=0;i<g->count;++i)g->card[i].fx=&r->owned[i];
    g->order=calloc((size_t)g->count,sizeof(*g->order));
    return g->order && rack_compile(c,g) && ts_matrix_order(c,NULL)?1:-1;
}
