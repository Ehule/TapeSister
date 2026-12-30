/* SampleSister exports a text manifest and numbered sibling modules. No
   path, command or URI from a record is interpreted. Import is all-or-none. */
typedef struct {
    char label[64];
    double in,out,fade,tempo,start,length;
    uint32_t mute;
    unsigned from_inst,from_slot,to_inst,to_slot;
    TsMemorySide from,to;
} DjTrack;

static int dj_path(const char *path)
{
    const char *ext=path?strrchr(path,'.'):NULL;
    return ext && !SDL_strcasecmp(ext,".tsdj");
}

static int dj_number(char **line,unsigned ceiling,unsigned *out)
{
    char *p=*line;unsigned value=0;
    if(*p<'0'||*p>'9')return 0;
    do {
        unsigned digit=(unsigned)(*p++-'0');
        if(digit>ceiling || value>(ceiling-digit)/10)return 0;
        value=value*10+digit;
    }while(*p>='0' && *p<='9');
    if(*p!=' ')return 0;
    *out=value;*line=p+1;
    return 1;
}

static int dj_parse(char *line,DjTrack *d)
{
    unsigned in,out,ms,tempo,bpm;
    if(!dj_number(&line,86400000,&in) || !dj_number(&line,86400000,&out) ||
       !dj_number(&line,300000,&ms) || !dj_number(&line,20000,&tempo) || tempo<5000 ||
       !dj_number(&line,UINT32_MAX,&d->mute) || !dj_number(&line,15300,&bpm) || !bpm ||
       (out && out<=in))return 0;
    char *title=strchr(line,' ');
    if(!title || !title[1] || strlen(title+1)>48)return 0;
    *title++=0;
    size_t k=strlen(line);
    if(strcmp(line,"-") && ((k!=2 && k!=3) || (line[k-1]!='A' && line[k-1]!='B') ||
        line[0]<'1'||line[0]>'9'||(k==3 && (line[0]!='1'||line[1]<'0'||line[1]>'2'))))return 0;
    for(const unsigned char *c=(const unsigned char*)title;*c;++c)if(*c<32 || *c>126)return 0;
    d->in=in*.001;d->out=out*.001;d->fade=ms*.001;d->tempo=tempo/10000.0;
    snprintf(d->label,sizeof(d->label),"%u.%u %.3s %.48s",bpm/10,bpm%10,line,title);
    return 1;
}

/* In version two a MEMORY line follows its incoming song. Slot numbers
   select audio assets. Never trust a display name or an external pointer. */
static int dj_memory_parse(char *line,DjTrack *d)
{
    if(d->from_inst || !dj_number(&line,128,&d->from_inst) || !d->from_inst ||
       !dj_number(&line,16,&d->from_slot) || !d->from_slot ||
       !dj_number(&line,128,&d->to_inst) || !d->to_inst ||
       !dj_number(&line,16,&d->to_slot) || !d->to_slot ||
       !dj_number(&line,50000,&d->from.loop_ms) || d->from.loop_ms<25 ||
       !dj_number(&line,UINT32_MAX,&d->from.drums) || !dj_number(&line,UINT32_MAX,&d->from.bass) ||
       !dj_number(&line,UINT32_MAX,&d->to.drums) || !dj_number(&line,UINT32_MAX,&d->to.bass) ||
       strcmp(line,"END") || (d->from.drums&d->from.bass) || (d->to.drums&d->to.bass))return 0;
    d->to.loop_ms=d->from.loop_ms;
    return 1;
}

static int dj_memory_bind(DjTrack *d,const TsPatternCard *a,const TsPatternCard *b)
{
    const TsPatternAsset *x=ts_pattern_slot(a,d->from_inst,d->from_slot);
    const TsPatternAsset *y=ts_pattern_slot(b,d->to_inst,d->to_slot);
    if(!x || !y || !x->waveform || x->waveform!=y->waveform ||
       d->from.loop_ms*.006>d->fade+.003 ||
       (a->score.channel_count<32 && (d->from.drums|d->from.bass)>>a->score.channel_count) ||
       (b->score.channel_count<32 && (d->to.drums|d->to.bass)>>b->score.channel_count))return 0;
    const TsSample *l=&x->audio->sample,*r=&y->audio->sample;
    if(l->frames!=r->frames || l->channels!=r->channels ||
       memcmp(l->data,r->data,l->frames*l->channels*sizeof(float)))return 0;
    d->from.key=d->to.key=x->waveform;
    return 1;
}

static int dj_place(DjTrack *d,const TsPatternCard *song,int index)
{
    if(d->in>=song->duration || (d->out && d->out>song->duration+.002) ||
       (song->score.channel_count<32 && d->mute>>song->score.channel_count))return 0;
    double end=d->out?fmin(song->duration,d->out):song->duration;
    d->length=(end-d->in)/d->tempo;
    if(index){
        const DjTrack *a=d-1;
        d->fade=fmin(d->fade,fmin(d->length*.5,a->length-a->fade));
        d->start=a->start+a->length-d->fade;
    }else d->fade=d->start=0;
    return d->length>=.005 && d->start+d->length<=86400;
}

static void dj_apply(TsMosaic *m,TsMosaicEvent *e,const DjTrack *songs,int n,int count)
{
    const DjTrack *d=&songs[n];
    e->dj_in=d->in;e->dj_mute=d->mute;e->dj_tempo=d->tempo==1?0:d->tempo;
    e->duration=d->length;e->fade_in=d->fade;
    /* End an explicitly shortened final song with an editable tail. */
    e->fade_out=n+1<count?songs[n+1].fade:d->out?fmin(2,d->length*.25):0;
    e->width=185;
    snprintf(e->name,sizeof(e->name),"%s",d->label);
    if(n<TS_MOSAIC_MARKERS && !m->markers[n].stored){
        TsMosaicMarker *marker=&m->markers[n];marker->time=e->start;marker->stored=1;
        snprintf(marker->name,sizeof(marker->name),"%.31s",e->name);
    }
}
