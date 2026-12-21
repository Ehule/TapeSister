/* The score stores poses at changes in the instrument's control stream. It
   contains no DSP samples, pointers, solver state or project identifiers.
   All multibyte values are little endian, including on a big endian host. */
enum { CW_V1_SIZE=256, CW_CUE_SIZE=304, CW_SCORE_MAX=262144 };
typedef struct { unsigned char bytes[CW_CUE_SIZE]; } CwCue;
typedef struct {
    CwCue *cue;
    unsigned count,capacity,cursor,duration,position,rate;
    uint64_t origin;
    int recording,loop,unsaved,paired,has_bank;
    unsigned fork;
    TsCwBankRecipe bank;
    char wav[1200];
    TsCwBoard *home; /* non-null only while the score owns the display */
    char path[1200];
} CwScore;
static void cw_put(unsigned char *to,uint64_t value,int n)
{
    for(int i=0;i<n;i++){to[i]=(unsigned char)value;value>>=8;}
}
static uint64_t cw_get(const unsigned char *from,int n)
{
    uint64_t value=0;
    while(n)value=(value<<8)|from[--n];
    return value;
}
static unsigned cw_cue_time(const CwCue *cue){return (unsigned)cw_get(cue->bytes,4);}
static void cw_pack(CwCue *cue,unsigned time,const TsCwBoard *b,unsigned cleared,const TsCwAction *hit)
{
    const TsCwLayout *a=&b->board;
    unsigned char *p=cue->bytes;
    memset(p,0,CW_CUE_SIZE);
    cw_put(p,time,4);cw_put(p+4,b->puzzle_seed,4);
    cw_put(p+8,b->stage,4);cw_put(p+12,a->points,4);cw_put(p+16,cleared,4);
    cw_put(p+24,a->posts,8);cw_put(p+32,a->voids,8);
    cw_put(p+40,a->goals,8);cw_put(p+48,a->filled,8);
    for(int i=0;i<2;i++)cw_put(p+56+2*i,lroundf((16+b->tilt[i])*1000),2);
    cw_put(p+60,b->stress_ms,2);cw_put(p+62,b->slip_ms,2);
    p[64]=a->count;p[65]=b->floor;p[66]=b->campaign;p[67]=b->facing;
    p[68]=a->advanced;p[69]=a->form;p[70]=b->match;
    p[71]=8+2*a->center_x;p[72]=8+2*a->center_y;
    p[73]=a->hatch+1;p[74]=a->selected;
    if(hit && (unsigned)hit->body<(unsigned)a->count){
        cw_put(p+20,hit->cleared,4);
        p[75]=1+hit->body;p[76]=lroundf(hit->hit*200);p[77]=lroundf(hit->rub*200);
        p[78]=(!!hit->over) | (!!hit->escape<<1) | (!!hit->space<<2) | (!!hit->blast<<3) |
              (!!hit->patched<<4) | (!!hit->unlocked<<5) | (!!hit->delivered<<6) | (!!hit->peeled<<7);
        p[79]=(!!hit->slid) | (!!hit->jammed<<1) | (!!hit->restored<<2);
        p[80]=hit->dx+1;p[81]=hit->dy+1;
    }
    for(int i=0;i<a->count;i++){
        const TsCwPiece *piece=&a->piece[i];
        unsigned char *q=p+82+6*i;
        q[0]=piece->x+8*piece->y;q[1]=piece->kg;q[2]=piece->material;
        q[3]=a->extra[i];q[4]=a->upper[i][0];q[5]=a->upper[i][1];
    }
    memcpy(p+184,a->pad,64);
    p[248]=a->groups;p[249]=a->socket;p[250]=a->gate;p[251]=a->fuse;
    p[252]=a->delivery;p[253]=a->required;p[254]=b->x+8*b->y;
    /* V2 keeps the information needed for a playable continuation.
       Never import undo buffers, solver routes or live device state. */
    p[255]=1;
    memcpy(p+256,a->footprint,4);memcpy(p+260,a->labels,4);
    cw_put(p+264,b->seed,4);cw_put(p+268,b->arrivals,4);
    cw_put(p+272,b->clock_ms,4);cw_put(p+276,b->stage_start,4);
    cw_put(p+280,a->earned,4);cw_put(p+284,a->credited,4);
    cw_put(p+288,a->combo,4);
    p[292]=b->drop;p[293]=b->clock_mode;p[294]=b->push_only;
    p[295]=b->initial_count;p[296]=a->chute;p[297]=b->warehouse<0;p[298]=b->shape;
    p[299]=a->pending;p[300]=a->load_cell;cw_put(p+301,a->reload_ms,2);
    /* Free Play echoes and Shapes are mutually exclusive. Reuse the
       otherwise idle footprint fields, within the original V2 bounds.
       Older readers play the board moves without the optional phrase. */
    if(a->echo.mode){
        memcpy(p+256,a->echo.cell,4);
        p[260]=a->echo.home%8;p[261]=a->echo.home/8;
        p[262]=p[263]=0;
        p[303]=0xc0 | ((a->echo.mode-1)<<4) | a->echo.count;
    }
}
/* Validate the complete cue before touching a live board. Only replace
   performance data. Key, octave, timbre, mix and the bank stay editable. */
static int cw_unpack(const CwCue *cue,TsCwBoard *b,TsCwAction *hit)
{
    const unsigned char *p=cue->bytes;
    unsigned stage=(unsigned)cw_get(p+8,4),count=p[64];
    if(stage<1 || stage>99999999 || !count || count>CW_PIECES ||
       p[65]>=CW_PLAYER || p[66]>=CW_CAMPAIGNS || p[67]>=4 || p[68]>1 ||
       p[69]>=CW_FORMS || p[70]>1 || p[71]>16 || p[72]>16 || p[73]>64 ||
       p[74]>=count || p[75]>count || p[76]>200 || p[77]>200 ||
       p[80]>2 || p[81]>2 || p[249]>64 || p[250]>64 || p[251]>64 ||
       p[253]>=CW_MATERIALS || p[254]>=64 ||
       cw_get(p+56,2)>32000 || cw_get(p+58,2)>32000 ||
       cw_get(p+60,2)>CW_STRESS_MS || cw_get(p+62,2)>CW_SLIP_MS)return 0;
    TsCwLayout a={.count=(int)count,.selected=p[74],.points=(unsigned)cw_get(p+12,4),
        .cleared=(unsigned)cw_get(p+16,4),.posts=cw_get(p+24,8),.voids=cw_get(p+32,8),
        .goals=cw_get(p+40,8),.filled=cw_get(p+48,8),.advanced=p[68],.form=p[69],
        .center_x=.5f*(p[71]-8),.center_y=.5f*(p[72]-8),.hatch=p[73]-1,
        .groups=p[248],.socket=p[249],.gate=p[250],.fuse=p[251],.delivery=p[252],.required=p[253]};
    if((a.cleared&1u) || (a.cleared>>count))return 0;
    for(int i=0;i<a.count;i++){
        const unsigned char *q=p+82+6*i;
        if(q[0]>=64 || q[1]>200 || q[2]>=CW_MATERIALS || (!i)!=(q[2]==CW_PLAYER) ||
           q[3]>2 || (q[2]>=CW_PLAYER && q[3]) || q[4]>CW_PLAYER || q[5]>CW_PLAYER)return 0;
        a.piece[i]=(TsCwPiece){q[0]%8,q[0]/8,q[2],q[1]};
        a.extra[i]=q[3];a.upper[i][0]=q[4];a.upper[i][1]=q[5];
    }
    for(int i=0;i<64;i++){
        a.pad[i]=p[184+i];
        if(a.pad[i]>CW_PLAYER || (a.advanced && ((a.goals>>i)&1) && !a.pad[i]))return 0;
    }
    if(p[255]){
        if(p[255]!=1 || p[292]>=CW_PLAYER || p[293]>=CW_CLOCKS || p[294]>1 ||
           p[295]>CW_PIECES || p[296]>=count || p[297]>1 || p[298]>9 ||
           p[299]>=count || p[300]>=64 || cw_get(p+301,2)>CW_RELOAD_MS)return 0;
        a.pending=p[299];a.load_cell=p[300];a.reload_ms=(unsigned)cw_get(p+301,2);
        for(int i=0;i<4;i++)if(p[256+i]>=64 || p[260+i]>CW_PLAYER)return 0;
        if(p[303]){
            if(p[70] || (p[303]&0xe0)!=0xc0 || p[260]>=8 || p[261]>=8 || p[262] || p[263])return 0;
            a.echo.mode=1+((p[303]>>4)&1);
            a.echo.count=p[303]&15;
            a.echo.home=p[260]+8*p[261];
            memcpy(a.echo.cell,p+256,4);
            if(!ts_cw_echo_valid(&a))return 0;
        }else{
            memcpy(a.footprint,p+256,4);memcpy(a.labels,p+260,4);
        }
        a.earned=(unsigned)cw_get(p+280,4);a.credited=(unsigned)cw_get(p+284,4);
        a.combo=(unsigned)cw_get(p+288,4);a.chute=p[296];
    }
    if(!b)return 1;
    b->board=a;b->stage=(int)stage;b->puzzle_seed=(uint32_t)cw_get(p+4,4);
    b->warehouse=p[297]?-1:0;
    b->floor=p[65];b->campaign=p[66];b->facing=p[67];b->match=p[70];
    b->x=p[254]%8;b->y=p[254]/8;
    for(int i=0;i<2;i++)b->tilt[i]=(int)cw_get(p+56+2*i,2)*.001f-16;
    b->stress_ms=(unsigned)cw_get(p+60,2);b->slip_ms=(unsigned)cw_get(p+62,2);
    *hit=(TsCwAction){.body=p[75]-1,.hit=p[76]*.005f,.rub=p[77]*.005f,
        .cleared=(unsigned)cw_get(p+20,4),.over=p[78]&1,.escape=p[78]&2,
        .space=p[78]&4,.blast=p[78]&8,.patched=p[78]&16,.unlocked=p[78]&32,
        .delivered=p[78]&64,.peeled=p[78]&128,.slid=p[79]&1,.jammed=p[79]&2,
        .restored=p[79]&4,.dx=p[80]-1,.dy=p[81]-1};
    return 1;
}
