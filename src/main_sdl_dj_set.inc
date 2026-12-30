/* SampleSister exports a text manifest and numbered sibling modules. No
   path, command or URI from a record is interpreted. Import is all-or-none. */
#define DJ_MAX_SONGS 64
typedef struct {
    char label[64];
    double in,out,fade,tempo,start,length;
    uint32_t mute;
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
