/* A song can inherit one bridge and hand a different sound to its successor.
   Repositioning or replacing either card invalidates the pairing safely. */
static int memory_side_present(const TsMosaicEvent *e,const TsMemorySide *side)
{
    const TsPatternCard *p=e->source->pattern;
    if(!side->key || !side->peer || !p || p->mode!=TS_CARD_SONG || e->looping ||
       e->note_count!=1 || (side->drums&side->bass) || !side->loop_ms ||
       side->loop_ms>50000 || (p->score.channel_count<32 &&
       ((side->drums|side->bass)>>p->score.channel_count)))return 0;
    for(int i=0;i<p->asset_count;++i)if(p->assets[i].waveform==side->key)return 1;
    return 0;
}
int ts_memory_pair(const TsMosaicEvent *a,const TsMosaicEvent *b)
{
    if(!a || !b || a==b || !a->id || !b->id || !a->source || !b->source ||
       a->memory_out.peer!=b->id || b->memory_in.peer!=a->id ||
       a->memory_out.key!=b->memory_in.key || a->memory_out.loop_ms!=b->memory_in.loop_ms ||
       a->fade_out<.05 || fabs(a->fade_out-b->fade_in)>.00001 ||
       fabs(a->start+a->duration-a->fade_out-b->start)>.00001 ||
       a->memory_out.loop_ms*.006>a->fade_out+.003 ||
       a->fade_in+a->fade_out>a->duration+1e-6 || b->fade_in+b->fade_out>b->duration+1e-6)return 0;
    return memory_side_present(a,&a->memory_out) && memory_side_present(b,&b->memory_in);
}
static int memory_line(char *line,size_t n,const TsMemorySide *s)
{
    return snprintf(line,n,"MEMORY %llu %llu %u %u %u",
        (unsigned long long)s->peer,(unsigned long long)s->key,s->drums,s->bass,s->loop_ms);
}
static int memory_parse(const char *line,TsMemorySide *s)
{
    unsigned long long peer,key;char extra;
    if(sscanf(line,"MEMORY %llu %llu %u %u %u %c",&peer,&key,&s->drums,&s->bass,&s->loop_ms,&extra)!=5 ||
       (!peer!=!key) || s->loop_ms>50000 || (key && !s->loop_ms) || (s->drums&s->bass))return 0;
    s->peer=peer;s->key=key;return 1;
}
static int memory_write(FILE *file,const TsMemorySide *side)
{
    char line[120];memory_line(line,sizeof(line),side);
    return fprintf(file,"%s\n",line)>0;
}
