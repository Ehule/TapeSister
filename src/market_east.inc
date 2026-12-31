/* The warehouse search is shared with Counterweight. Positions are bits on
   its 8 x 8 deck, with the first row at the top. Keep both identities even
   though either weight fits either pickup. They route to different ears. */
#include "tapesister/counterweight.h"
#include "ts_counterweight_search.inc"
enum { EAST_LINES=3, EAST_STOPS=10, EAST_COURT=9, EAST_ALL=7, EAST_HISTORY=160 };
enum { EAST_OUTSIDE, EAST_GUIDE, EAST_VISITOR, EAST_FLOOR, EAST_ERASE_LINE };
typedef struct {
    unsigned char player,cube[2];
} EastMove;
typedef struct {
    EastMove pos,undo[EAST_HISTORY];
    int count,steps,complete,hint,direction,failed;
} EastDeck;
typedef struct {
    unsigned char met,loaded,live,reverse,played;
} EastSave;
typedef struct {
    EastSave save;
    EastDeck deck[EAST_LINES];
    int page,who,hall,choice,show,failed,following;
    float flash;
    char message[68];
} East;
typedef struct {
    const char *name,*voice,*timbre;
    int pair[2],guide,keeper;
    Color color;
    const char *map[8];
} EastHall;
static const EastHall halls[EAST_LINES]={
    {"PUMP HOUSE","SALT CUT","TILED CISTERN",{0,1},1,0,0x79dfff,{
        "########","##....##","#..**..#","#......#",
        "#..ab..#","#......#","##.@..##","########"}},
    {"WIND LOFT","ARC YARDS","COPPER RAFTERS",{2,4},4,2,0x8fefb0,{
        "########","#..#...#","#.*#.*.#","#..#...#",
        "#.a.b..#","#...#..#","##.@...#","########"}},
    {"KILN NINE","BELL QUAY","ASH AND FELT",{3,5},5,3,0xff9962,{
        "########","#....#.#","#.#.*..#","#.a..b.#",
        "#...#..#","##..*.##","#..@...#","########"}}
};
/* Follow a local between every two stops, or arrive with a street cube. */
typedef struct {
    const char *name,*trade,*story,*lead;
    int line;
} EastFace;
static const EastFace east_faces[6]={
    {"NERA","LOCK KEEPER","MY FATHER BUILT THIS PUMP OUT OF AN OLD HORN.",
     "PICK WATER OR BRASS. TAKE BOTH TO PUMP HOUSE.",0},
    {"JUN","STREET TRUMPET","THE COURT USED TO SING BACK. I MISS THE LOW NOTES.",
     "FIND NERA AT SALT CUT. ASK ABOUT THE HORN IN THE PIPES.",0},
    {"NIKA","COIL WINDER","THIS WIRE HUMS EVEN WHEN I CUT THE POWER.",
     "THE WIND LOFT NEEDS COIL AND WIND. TAKE ONE AT A TIME.",1},
    {"BRAM","GLASSBLOWER","WHEN THE LAST FIRE DIED I KEPT A LITTLE IN THIS JAR.",
     "KILN NINE TAKES EMBER AND VOID. THE HUSH GOES IN TOO.",2},
    {"LARK","ROOF PIPER","ON A STILL NIGHT I PLAY THE ROOFS LIKE A FLUTE.",
     "NIKA WINDS THE WIRE AT ARC YARDS. TRY THE WIND LOFT.",1},
    {"TEV","NIGHT ARCHIVIST","I SAVED A TAPE OF THE SILENCE AFTER THE LAST FIRING.",
     "BRAM CARRIES THE OTHER HALF. MEET HIM AT BELL QUAY.",2}
};
static const float court_pad[6][2]={
    {29.6f,32.3f},{29.6f,35.7f},{31.3f,37.4f},{34.7f,37.4f},{36.4f,35.7f},{36.4f,32.3f}
};
static void east_speaker(const East *e,int n,float time,float *x,float *z)
{
    *x=court_pad[n][0];*z=court_pad[n][1];
    if(e->show){
        float angle=time*(36.f*6.28318531f/630.f)+n*1.04719755f;
        *x=33+4*cosf(angle);*z=34+4*sinf(angle);
    }
}
static const char *const east_dirs[]={"RIGHT","DOWN","LEFT","UP"};
static int hall_mask(int h){return (1<<halls[h].pair[0])|(1<<halls[h].pair[1]);}
static int east_ready(const East *e,int h){return (e->save.loaded&hall_mask(h))==hall_mask(h);}
static int east_line(int i){return i==0 || i==1?0:i==2 || i==4?1:2;}
static int east_id(int h,int k){return k==0?halls[h].guide:k==1?halls[h].keeper:6+h;}
static int east_near(const Walker *p)
{
    /* Keep every part of a shop doorway usable, even when the night
       crew is sheltering a few steps away. */
    if(p->driver || p->room || near_door(p)>=0)return -1;
    for(int i=0;i<6;i++){
        Address a=appointment(p->clock,i);
        if(hypotf(p->x-a.x,p->z-a.z)<2.68f)return i;
    }
    for(int i=0;i<EAST_LINES;i++){
        Block b=blocks[FIRST_EAST+i];
        float dz=b.z-b.d*.5f-p->z;
        if(fabsf(p->x-b.x)<2.3f && dz>0 && dz<3.35f)return 6+i;
    }
    return hypotf(p->x-33,p->z-34)<2.2f?EAST_COURT:-1;
}
static const char *east_name(int id)
{
    return id<6?east_faces[id].name:id<9?halls[id-6].name:"ECHO COURT";
}
static void east_stop(const Walker *p,int id,float *x,float *z)
{
    if(id<6){Address a=appointment(p->clock,id);*x=a.x;*z=a.z;}
    else if(id<9){Block b=blocks[FIRST_EAST+id-6];*x=b.x;*z=b.z-.5f*b.d;}
    else{*x=33;*z=34;}
}
static int east_next(const East *e,const Walker *p)
{
    if(p->held && !(e->save.loaded&(1<<(p->held-1))))return 6+east_line(p->held-1);
    for(int offset=0;offset<EAST_LINES;offset++){
        int h=(e->following+offset)%EAST_LINES;
        if(e->save.live&(1<<h))continue;
        if(east_ready(e,h))return 6+h;
        if(!(e->save.met&(1<<halls[h].guide)) && !(e->save.loaded&hall_mask(h)) &&
           !(e->save.met&(1<<halls[h].keeper)))return halls[h].guide;
        return halls[h].keeper;
    }
    return EAST_COURT;
}
static void east_dock(Walker *p,int i)
{
    int h=east_line(i);
    Block b=blocks[FIRST_EAST+h];
    p->spot[i].room=0;p->spot[i].x=b.x+(i==halls[h].pair[0]?-1.61f:1.61f);
    p->spot[i].z=b.z-b.d*.5f-.97f;
    p->tiles|=1<<i;p->placed|=1<<i;
}
/* No project material, album data or player coordinates in this file. */
static int east_valid(EastSave s)
{
    if(s.met>63 || s.loaded>63 || s.live>EAST_ALL || (s.reverse&~s.live) ||
       s.played>1 || (s.played && s.live!=EAST_ALL))return 0;
    for(int h=0;h<EAST_LINES;h++)
        if((s.live>>h&1) && (s.loaded&hall_mask(h))!=hall_mask(h))return 0;
    return 1;
}
static SDL_RWops *east_file(const char *mode)
{
#ifdef TS_SESTRA_TEST
    (void)mode;return NULL;
#else
    char *dir=SDL_GetPrefPath("TapeSister","LowMarket"),*path=NULL;
    if(dir)SDL_asprintf(&path,"%ssestra-east.sav",dir);
    SDL_free(dir);
    SDL_RWops *io=path?SDL_RWFromFile(path,mode):NULL;
    SDL_free(path);return io;
#endif
}
static int east_write(SDL_RWops *io,EastSave s)
{
    return io && SDL_WriteLE32(io,0x14014553) && SDL_RWwrite(io,&s,1,sizeof s)==sizeof s;
}
static int east_read(SDL_RWops *io,EastSave *s)
{
    EastSave check={0};
    if(!io || SDL_ReadLE32(io)!=0x14014553 || SDL_RWread(io,&check,1,sizeof check)!=sizeof check ||
       !east_valid(check))return 0;
    *s=check;return 1;
}
static void east_save(East *e)
{
    SDL_RWops *io=east_file("wb");
    e->failed=!east_write(io,e->save);
    if(io && SDL_RWclose(io))e->failed=1;
}
static void east_load(East *e,Walker *p)
{
    SDL_RWops *io=east_file("rb");
    if(east_read(io,&e->save))
        for(int i=0;i<6;i++)if(e->save.loaded&(1<<i))east_dock(p,i);
    if(io)SDL_RWclose(io);
}
static uint64_t east_bit(int n){return UINT64_C(1)<<n;}
static uint64_t east_cells(int h,char type)
{
    uint64_t mask=0;
    for(int n=0;n<64;n++)if(halls[h].map[n/8][n%8]==type)mask|=east_bit(n);
    return mask;
}
static void east_start(EastDeck *d,int h)
{
    *d=(EastDeck){.hint=-1};
    d->pos.player=(unsigned char)cw_first(east_cells(h,'@'));
    d->pos.cube[0]=(unsigned char)cw_first(east_cells(h,'a'));
    d->pos.cube[1]=(unsigned char)cw_first(east_cells(h,'b'));
}
static int east_step(EastDeck *d,int h,int dir)
{
    EastMove next=d->pos;
    uint64_t walls=east_cells(h,'#');
    uint64_t at=cw_shift(east_bit(next.player),dir);
    if(d->complete || !at || (at&walls))return 0;
    next.player=(unsigned char)cw_first(at);
    int push=0;
    for(int k=0;k<2;k++)if(next.cube[k]==next.player){
        uint64_t to=cw_shift(at,dir);
        if(!to || (to&(walls|east_bit(next.cube[1-k]))))return 0;
        next.cube[k]=(unsigned char)cw_first(to);push=1;
    }
    if(d->count==EAST_HISTORY){
        memmove(d->undo,d->undo+1,(EAST_HISTORY-1)*sizeof(EastMove));d->count--;
    }
    d->undo[d->count++]=d->pos;d->pos=next;d->steps++;
    d->complete=(east_bit(next.cube[0])|east_bit(next.cube[1]))==east_cells(h,'*');
    if(push){d->hint=-1;d->failed=0;}
    return 1+push;
}
static void east_hint(EastDeck *d,int h)
{
    unsigned char loc[CW_PUSHES],dir[CW_PUSHES];
    int n=cw_search(~east_cells(h,'#'),east_bit(d->pos.cube[0])|east_bit(d->pos.cube[1]),
        east_bit(d->pos.player),east_cells(h,'*'),(TsCwPassage){0},loc,dir,NULL);
    d->hint=n>0?loc[n-1]:-1;
    d->direction=n>0?dir[n-1]:0;
    d->failed=n<0;
}
