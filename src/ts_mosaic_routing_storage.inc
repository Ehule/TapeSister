/* Keep hardware-only arrangements at their existing version until a routing
   edit is made. Internal addresses are valid only in the new format. */
static int mosaic_routing_used(const TsMosaicEvent *e)
{
    const TsMosaicRouting *r=&e->routing;
    return e->source->input_first>TS_AUDIO_CHANNEL_CAPACITY || r->donor ||
        r->group || r->curve || r->post || r->draw[TS_MOSAIC_DRAW_POINTS-1];
}

static int mosaic_routing_valid(unsigned first,const TsMosaicRouting *r)
{
    if(r->group>TS_MOSAIC_GROUPS || r->curve>TS_FADE_DRAW || r->post>1 ||
       (first==TS_MOSAIC_CARD)!=(r->donor!=0) || r->donor>=UINT64_MAX-1)return 0;
    if(r->draw[0] || (r->curve==TS_FADE_DRAW && r->draw[TS_MOSAIC_DRAW_POINTS-1]!=255))return 0;
    if(!first && (r->curve || r->group || r->post))return 0;
    if(!first || r->draw[TS_MOSAIC_DRAW_POINTS-1]!=255)
        for(int i=0;i<TS_MOSAIC_DRAW_POINTS;++i)if(r->draw[i])return 0;
    return 1;
}

static void mosaic_routing_line(char *line,size_t size,const TsMosaicRouting *r)
{
    static const char digits[]="0123456789abcdef";
    char draw[2*TS_MOSAIC_DRAW_POINTS+1];
    for(int i=0;i<TS_MOSAIC_DRAW_POINTS;++i){
        draw[2*i]=digits[r->draw[i]>>4];draw[2*i+1]=digits[r->draw[i]&15];
    }
    draw[sizeof(draw)-1]=0;
    snprintf(line,size,"ROUTING %llu %u %u %u %s",(unsigned long long)r->donor,r->group,r->curve,r->post,draw);
}

static int mosaic_routing_parse(const char *line,TsMosaicRouting *r)
{
    unsigned long long id;
    unsigned group,curve,post;
    int pos=0;
    if(sscanf(line,"ROUTING %20llu %3u %3u %3u %n",&id,&group,&curve,&post,&pos)!=4 ||
       group>TS_MOSAIC_GROUPS || curve>TS_FADE_DRAW || post>1 ||
       strcspn(line+pos,"\r\n")!=2*TS_MOSAIC_DRAW_POINTS)return 0;
    r->donor=id;r->group=group;r->curve=curve;r->post=post;
    const char *digits="0123456789abcdef";
    for(int i=0;i<TS_MOSAIC_DRAW_POINTS;++i){
        const char *a=strchr(digits,line[pos++]),*b=strchr(digits,line[pos++]);
        if(!a || !b)return 0;
        r->draw[i]=(uint8_t)(16*(a-digits)+(b-digits));
    }
    return 1;
}
