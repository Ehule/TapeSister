#include "tapesister/counterweight.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

const char *const ts_cw_material[]={"STEEL","GLASS","WOOD","CONCRETE","WATER",
    "BRASS","COPPER","FIRE","WIND","SPACE","GOLD","SILVER","PLAYER","SPHERE"};
const char *const ts_cw_scale[]={"ROOT + 5","OCTAVES","MINOR","PHRYGIAN","DORIAN","MAJOR"};
static const int weight[]={80,20,30,100,55,85,90,15,10,5,120,60,35,25};
static const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};

/* Keep the score across rescues. Replaying lost progress cannot pay twice. */
static void award(TsCwLayout *a,unsigned amount)
{
    unsigned owed=a->credited>a->earned?a->credited-a->earned:0;
    a->earned+=amount;
    if(amount>owed){
        unsigned gain=amount-owed;
        a->points=gain>UINT_MAX-a->points?UINT_MAX:a->points+gain;
    }
}

static void save_opening(TsCwBoard *b)
{
    b->opening_floor=b->floor;
    b->custom=b->board;
    b->opening_reserved=b->reserved;
    memcpy(b->opening_route,b->route,sizeof b->route);
}
#include "ts_counterweight_warehouse.inc"
#include "ts_counterweight_adventure.inc"
static void clear_piece(TsCwLayout *a,unsigned mask);
#include "ts_counterweight_delivery.inc"
_Static_assert(sizeof warehouses/sizeof *warehouses==CW_WAREHOUSES,"Warehouse count");
_Static_assert(sizeof deliveries/sizeof *deliveries==CW_CLASSIC_WAREHOUSES,"Delivery indices");

int ts_cw_load(const TsCwLayout *a,int i)
{
    int kg=a->piece[i].kg;
    for(int k=1;k<=a->extra[i];k++){
        int mat=ts_cw_layer(a,i,k);
        kg+=mat==a->piece[i].material?a->piece[i].kg:weight[mat];
    }
    return kg;
}

static int cell(int x,int y,int rotation)
{
    for(int i=0;i<rotation;i++){int old=x;x=7-y;y=old;}
    return y*8+x;
}

unsigned ts_cw_interval(const TsCwBoard *b)
{
    switch(b->clock_mode){
    case CW_UNTIMED:return 0;
    case CW_RUSH:return 8000;
    case CW_SLOW:return 45000;
    default:return b->stage>=10?12000:32000-2000*b->stage;
    }
}

/* The silhouettes rotate with the room. Dashes are open shaft, # is a
   fixed wall. The generator works back from two completed groups, then
   proves a push-only route through the actual floor, including its locks. */
static const struct {const char *name,*row[8];} rooms[]={
    {"DECK",{"........","........","........","........","........","........","........","........"}},
    {"BAYS",{"--....--","........","...##...","........",".##.....","........","--......","---...--"}},
    {"CROSS",{"--....--","-......-","..#.....","..#..#..",".....#..","........","-.......","--....--"}},
    {"BRIDGE",{"...--...","........","...--...","##....##","...--...","........","...--...","...--..."}},
    {"ELBOW",{".....---",".......-","..##..--","......--",".##.....","........","---.....","---..#.."}},
    {"LOCKS",{"-......-","........","###..#..","--...#..","..#..###","........","........","--..----"}},
    {"RING",{"--.....-","........","..#..#..","..----..","..----..","........","...##...","-......-"}},
    {"TEETH",{"-..--..-","........","..#..#..","-.#..#.-","-.#..#.-","........","..#..#..","--....--"}},
    {"FORK",{"..----..","........","..#..#..","--#..#--","..#..#..","........","........","..----.."}},
    {"CHANNEL",{"....----",".......-","--.###..","--....#.",".....##.","........","----....","----...."}}
};
const char *ts_cw_room(const TsCwBoard *b){return rooms[b->shape].name;}

static int scramble(TsCwBoard *b,int tries);
static int pilot_uncover(TsCwBoard *b,TsCwAction *act);
static int verify_route(TsCwBoard *b,uint64_t *targets);
enum { PINK_GATE,FIRE_GATE,PATCH,DOCK };
static int add_gate(TsCwBoard *b,uint64_t targets,int kind);

static int row_width(const TsCwBoard *b)
{
    int n=ts_cw_goal(b);
    /* One single between doubles lets a full set form without a side
       pair stripping its required layers during the verified solution. */
    if(b->campaign==CW_ENDLESS)return n<5?n:n>=7?5:4;
    if(b->campaign==CW_ADVANCED && n>=7)return 5;
    return b->stage<=5?n:n>4?4:3;
}

static void arrange(TsCwBoard *b,int attempt)
{
    static const int palette[][3]={
        {CW_STEEL,CW_GLASS,CW_WATER},{CW_BRASS,CW_COPPER,CW_WOOD},
        {CW_FIRE,CW_WIND,CW_SPACE},{CW_STONE,CW_SPACE},{CW_GOLD,CW_ARGENT},
        {CW_COPPER,CW_WIND}
    };
    static const int opening[3][2]={{4,6},{2,5},{2,4}};
    int stage=b->stage,rotation=(stage-1)%4;
    TsCwLayout *a=&b->board;
    *a=(TsCwLayout){.count=1,.selected=1,.points=b->stage_start,.hatch=cell(7,6,rotation)};
    a->advanced=b->campaign==CW_ADVANCED;
    int start=stage==1?43:a->hatch;
    a->piece[0]=(TsCwPiece){start%8,start/8,CW_PLAYER,weight[CW_PLAYER]};
    int width=row_width(b),sets=(int)ts_cw_sets(b);
    int last=-1;
    for(int i=0;i<sets;i++){
        int m=stage<=6?palette[stage-1][i]:(stage*5+3*i)%CW_PLAYER;
        if(stage>=5)while(m==b->floor || m==last || m==CW_FIRE)m=(m+1)%CW_PLAYER;
        last=m;
        for(int j=0;j<width;j++){
            int x=stage==1?opening[i][j]:(8-width)/2+j,y=5-i*(sets==2?4:2);
            int pos=cell(x,y,rotation);
            int doubles=ts_cw_goal(b)-width;
            a->extra[a->count]=a->advanced?(!(j%2) && j/2<doubles):j<doubles;
            a->piece[a->count++]=(TsCwPiece){pos%8,pos/8,m,weight[m]};
        }
    }
    if(stage==1){
        const int route[]={5,3,3,1};
        a->remaining=4;
        for(int k=0;k<4;k++){b->route[k].piece=route[k];b->route[k].dir=0;}
        return;
    }
    b->shape=stage<=4 && !attempt?stage-1:1+(stage+attempt*5)%9;
    if(attempt>=12 || (stage==3 && attempt==4) || (stage==4 && attempt==5))b->shape=0;
    for(int i=0;i<64;i++){
        int pos=cell(i%8,i/8,rotation);
        char ch=rooms[b->shape].row[i/8][i%8];
        if(!ts_cw_vacant(a,pos%8,pos/8))continue;
        if(ch=='-')a->voids|=UINT64_C(1)<<pos;
        if(ch=='#')a->posts|=UINT64_C(1)<<pos;
    }
}

/* Cover a required load with materials absent from the original room.
   A two-layer load can be freed by dropping a twin on top. A third layer
   also needs an accessible neighbouring square for a side match. */
static void cover_load(TsCwBoard *b)
{
    TsCwLayout *a=&b->board;
    int used[CW_PLAYER+2]={0};
    for(int i=1;i<a->count;i++)used[a->piece[i].material]=1;
    for(int pass=0;pass<2;pass++)for(int k=0;k<a->count-1;k++){
        int i=1+(k+b->stage)%(a->count-1);
        TsCwPiece p=a->piece[i];
        if(p.material==CW_ORB)continue;
        int side=-1;
        for(int d=0;d<4;d++){
            if(ts_cw_vacant(a,p.x+dx[d],p.y+dy[d])){
                side=8*(p.y+dy[d])+p.x+dx[d];break;
            }
        }
        if((a->extra[i] || b->stage>=6) && side<0)continue;
        if(!!a->extra[i]!=pass)continue;
        int layers=b->stage>=6 && side>=0?2:1;
        if(a->extra[i])layers=2;
        if(layers==2)b->reserved|=UINT64_C(1)<<side;
        int m=(b->stage/2+3)%CW_PLAYER;
        while(a->extra[i]<layers){
            while(used[m])m=(m+1)%CW_PLAYER;
            used[m]=1;
            a->upper[i][a->extra[i]++]=m+1;
        }
        a->selected=i;return;
    }
}

static void reset_stress(TsCwBoard *b)
{
    b->stress_ms=b->slip_ms=b->under_load=0;
}

static void endless_stage(TsCwBoard *b);
static void shapes_stage(TsCwBoard *b);
static int shapes_plan(TsCwBoard *b,int *status,int *changes);
static int complete_form(TsCwBoard *b,TsCwAction *act,int on_entry);
static int verified(TsCwBoard *test);
static int rejoin_route(TsCwBoard *b);
static void setup_stage(TsCwBoard *b,int stage,unsigned points)
{
    reset_stress(b);b->trim_ms=0;
    b->stage=stage;b->stage_start=points;b->shape=b->warehouse=0;
    b->history=b->turn=b->rest=b->walking=b->steps=b->arrivals=0;
    b->clock_ms=ts_cw_interval(b);b->x=2;b->y=7;b->facing=(stage-1)%4;
    b->forecast.material=-1;
    memset(b->visits,0,sizeof b->visits);
    b->board.form=0;b->board.echo=(TsCwEcho){0};
    if(b->campaign==CW_ADVENTURE){adventure_stage(b);return;}
    if(b->campaign==CW_SHAPES){shapes_stage(b);return;}
    if(b->campaign==CW_ENDLESS){endless_stage(b);return;}
    if(b->campaign==CW_ADVANCED && stage%2){
        int n=(stage/2)%(int)(sizeof deliveries/sizeof *deliveries);
        if(warehouse_setup(b,warehouses[n].floor,warehouses[n].boxes,
                           warehouses[n].goals,warehouses[n].start,n+1)){
            delivery_load(b,deliveries[n],n);
            if(delivery_solve(b))return;
        }
        b->warehouse=0;
    }
    if(b->campaign==CW_WAREHOUSE || (b->campaign==CW_MIXED && stage>=7 && (stage-7)%3==0)){
        /* Mixed and material-specific deliveries keep their original room numbers. */
        int index=b->campaign==CW_WAREHOUSE?(stage-1)%CW_WAREHOUSES:
                  ((stage-7)/3)%CW_CLASSIC_WAREHOUSES;
        if(warehouse_setup(b,warehouses[index].floor,warehouses[index].boxes,
                           warehouses[index].goals,warehouses[index].start,index+1))return;
        b->warehouse=0;
    }
    for(int attempt=0;attempt<=13;attempt++){
        arrange(b,attempt);
        if(stage>1 && attempt<13 && !scramble(b,attempt))continue;
        if(attempt==13){
            /* A pair of short vertical returns in the roomy fallback. */
            int n=row_width(b);
            for(int i=0;i<(int)ts_cw_sets(b);i++){
                int dir=(b->facing+(i==2?1:3))%4;
                int k=1+i*n;
                b->board.piece[k].x-=dx[dir];b->board.piece[k].y-=dy[dir];
                b->route[i].piece=k;b->route[i].dir=dir;b->board.remaining++;
            }
        }
        uint64_t targets=0;
        if(!verify_route(b,&targets))continue;
        int fire=stage==3 || stage==4 || (stage>=7 && stage%4==3);
        int pink=stage==2 || stage==4 || (stage>=7 && stage%4==0);
        int patch=stage%2;
        if(b->campaign==CW_ADVANCED && stage>=10){
            fire=stage%8==6;patch=stage%4==2;
        }
        if(stage>=5 && !add_gate(b,targets,patch?PATCH:DOCK) && attempt<12)continue;
        if(fire && !add_gate(b,targets,FIRE_GATE) && (attempt<6 || (stage<=4 && attempt<13)))continue;
        if(pink && !add_gate(b,targets,PINK_GATE) && (attempt<6 || (stage<=4 && attempt<13)))continue;
        if(stage>1 && !b->shape){
            /* A late fallback may have needed the whole board while
               scrambling. Cut only unused exterior squares afterwards. */
            b->shape=1;
            for(int i=0;i<64;i++){
                if((b->reserved&(UINT64_C(1)<<i)) || !ts_cw_vacant(&b->board,i%8,i/8))continue;
                char c=rooms[1].row[i/8][i%8];
                if(c=='-')b->board.voids|=UINT64_C(1)<<i;
                if(c=='#')b->board.posts|=UINT64_C(1)<<i;
            }
        }
        if(stage>1 && !b->board.posts){
            /* Try a contiguous partition, keeping the solved route valid.
               Walks can reroute even when the sequence of pushes is fixed. */
            for(int k=0;k<64;k++){
                int n=(k*17+stage)%64,j=n+(n%8<7?1:8);
                if(j>=64 || !ts_cw_vacant(&b->board,n%8,n/8) ||
                   !ts_cw_vacant(&b->board,j%8,j/8))continue;
                b->board.posts=(UINT64_C(1)<<n)|(UINT64_C(1)<<j);
                if(verify_route(b,NULL))break;
                b->board.posts=0;
            }
            if(!b->board.posts)verify_route(b,NULL);
        }
        if(b->campaign==CW_ADVANCED)cover_load(b);
        b->initial_count=b->board.count;
        return;
    }
}

void ts_cw_stage(TsCwBoard *b,int stage,unsigned points)
{
    setup_stage(b,stage,points);
    save_opening(b);
}

void ts_cw_init(TsCwBoard *b)
{
    *b=(TsCwBoard){.root=2,.drop=CW_WOOD,.resonance=.64f,.level=.01f*CW_DEFAULT_LEVEL,.seed=1369,.puzzle_seed=0x2cd10ffu,.fm_octave=3,.octave=1,.fm_blend=.72f,.bpm=60,.fade_seconds=6};
    b->free_gravity=1;
    ts_cw_stage(b,1,0);
}

int ts_cw_at(const TsCwLayout *a,int x,int y)
{
    if((unsigned)x>=CW_SIDE || (unsigned)y>=CW_SIDE)return CW_RIM;
    int pos=8*y+x;
    if(a->voids&(UINT64_C(1)<<pos))return ts_cw_fixed_loads(a)?CW_POST:CW_RIM;
    if(a->pending && pos==a->load_cell)return CW_POST;
    if(a->socket==pos+1)return CW_SOCKET;
    if((a->posts&(UINT64_C(1)<<pos)) || a->gate==pos+1 || a->fuse==pos+1)return CW_POST;
    for(int i=0;i<a->count;i++)if(!(a->cleared&(1u<<i)) && a->piece[i].x==x && a->piece[i].y==y)return i;
    return CW_EMPTY;
}

int ts_cw_vacant(const TsCwLayout *a,int x,int y)
{
    return ts_cw_at(a,x,y)==CW_EMPTY && y*8+x!=a->hatch;
}

/* Sum moments about the pivot, including the player. Rotate into screen
   axes. Limit the combined deflection so a corner cannot sink through the mount. */
void ts_cw_balance(const TsCwLayout *a,float target[2])
{
    float x=0,y=0,load=0;
    for(int i=0;i<a->count;i++){
        if(a->cleared&(1u<<i))continue;
        TsCwPiece p=a->piece[i];
        p.kg=ts_cw_load(a,i);
        load+=p.kg;
        x+=p.kg*(p.x-p.y-a->center_x+a->center_y);
        y+=p.kg*(p.x+p.y-7-a->center_x-a->center_y);
    }
    /* The final pad in a chute room releases a hinge. Only the load
       and the player's lever along that axis now affect the balance. */
    if(ts_cw_hinged(a)){
        TsCwPiece load_piece=a->piece[a->chute],p=a->piece[0];
        int d=load_piece.x==6?0:load_piece.y==6?1:load_piece.x==1?2:3;
        float lever=(p.x-3.5f)*dx[d]+(p.y-3.5f)*dy[d];
        float angle=12.5f*tanhf((2.5f*load_piece.kg+.10f*p.kg*lever)/250.f);
        target[0]=.76604444f*angle*dx[d]-.64278761f*angle*dy[d];
        target[1]=.64278761f*angle*dx[d]+.76604444f*angle*dy[d];
        return;
    }
    float spring=a->advanced?1250.f+.8f*load+180.f*a->groups:900.f;
    float length=hypotf(x,y),gain=12.5f*tanhf(length/spring)/fmaxf(1,length);
    target[0]=x*gain;target[1]=y*gain;
}

float ts_cw_strain(const TsCwBoard *b)
{
    float x=fminf(1,fmaxf(0,(hypotf(b->tilt[0],b->tilt[1])-7.f)/4.f));
    float drive=x*x*(3-2*x);
    /* A held lean grows rougher. The two ends remain clean at 7 and
       fully driven at 11 even when the deck has just changed direction. */
    return drive+drive*(1-drive)*(.8f*b->stress_ms/CW_STRESS_MS);
}

int ts_cw_tick(TsCwBoard *b,float dt)
{
    float target[2];ts_cw_balance(&b->board,target);
    /* Stable even after a long modal dialog. Never catch up missed actions. */
    if(!(dt>0))return 0;
    dt=fminf(dt,.25f);
    int changed=0;
    while(dt>0){
        float h=fminf(dt,1.f/120);dt-=h;
        for(int i=0;i<2;i++){
            float d=target[i]-b->tilt[i];
            if(fabsf(d)+fabsf(b->speed[i])<.001f) {
                b->tilt[i]=target[i];b->speed[i]=0;continue;
            }
            b->speed[i]+=(25*d-(b->floor==CW_WATER?4.2f:6.f)*b->speed[i])*h;
            b->tilt[i]+=h*b->speed[i];changed=1;
        }
        float radius=hypotf(b->tilt[0],b->tilt[1]);
        if(radius>13.5f){
            float rad=(b->tilt[0]*b->speed[0]+b->tilt[1]*b->speed[1])/(radius*radius);
            for(int i=0;i<2;i++){
                b->speed[i]-=1.12f*fmaxf(0,rad)*b->tilt[i];
                b->tilt[i]*=13.5f/radius;
            }
        }
    }
    return changed;
}

static void remember(TsCwBoard *b)
{
    if(b->history==CW_HISTORY){
        memmove(b->undo,b->undo+1,(CW_HISTORY-1)*sizeof(*b->undo));
        b->history--;
    }
    b->undo[b->history++]=b->board;
}

int ts_cw_undo(TsCwBoard *b)
{
    if(!b->history)return 0;
    b->board=b->undo[--b->history];b->steps=0;b->forecast.material=-1;
    if(b->match)b->board.echo=(TsCwEcho){0};
    reset_stress(b);
    if(ts_cw_fixed_loads(&b->board))b->board.remaining=0;
    return 1;
}

void ts_cw_mass(TsCwBoard *b,int delta)
{
    TsCwPiece *p=&b->board.piece[b->board.selected];
    int kg=p->kg+delta;
    if(kg<5 || kg>200)return;
    remember(b);p->kg=kg;b->steps=0;
}

/* A flood fill over like-material neighbours. Diagonals do not touch. */
static unsigned match_group(const TsCwLayout *a,int first,int need)
{
    if(ts_cw_mixed(a,first))return 0;
    unsigned mask=1u<<first;
    int queue[CW_PIECES]={first},n=1;
    for(int k=0;k<n;k++){
        TsCwPiece p=a->piece[queue[k]];
        for(int j=0;j<4;j++){
            int i=ts_cw_at(a,p.x+dx[j],p.y+dy[j]);
            if(i>0 && !(mask&(1u<<i)) && a->piece[i].material==p.material && !ts_cw_mixed(a,i)){
                mask|=1u<<i;queue[n++]=i;
            }
        }
    }
    int units=0;
    for(int k=0;k<n;k++)units+=ts_cw_units(a,queue[k]);
    return units>=need?mask:0;
}

static void clear_piece(TsCwLayout *a,unsigned mask)
{
    a->cleared|=mask;
    a->selected=0;
    for(int k=1;k<a->count;k++)if(!(a->cleared&(1u<<k))){a->selected=k;break;}
}

static void reward_stack(TsCwLayout *a,TsCwAction *act,int i)
{
    /* A flat reward for upper layers, independent of the set multiplier. */
    unsigned bonus=100u*a->extra[i];
    act->stack_bonus+=bonus;
    award(a,bonus);
}

static void score_set(TsCwBoard *b,TsCwAction *act,unsigned group)
{
    TsCwLayout *a=&b->board;
    act->cleared|=group;clear_piece(a,group);
    /* One activation can finish more groups than the remaining quota. */
    if(a->groups<ts_cw_sets(b))a->groups++;
    if(a->combo<3)a->combo++;
    for(int k=1;k<a->count;k++)if(group&(1u<<k)){
        award(a,100u*a->combo*ts_cw_units(a,k));
        reward_stack(a,act,k);
    }
    b->steps=0;
}

static void open_gate(TsCwLayout *a,TsCwAction *act,unsigned group)
{
    act->unlocked=a->gate;a->gate=0;
    act->cleared|=group;clear_piece(a,group);award(a,150);
}

static void peel(TsCwLayout *a,TsCwAction *act,int i)
{
    act->peeled|=1u<<i;
    if(a->extra[i]){
        a->upper[i][--a->extra[i]]=0;
        award(a,100);act->stack_bonus+=100;
    }else{
        act->cleared|=1u<<i;clear_piece(a,1u<<i);
    }
}

/* Only an exposed face may pair. Resolve one contact and rescan, since
   two newly exposed materials can touch. Each pass consumes two layers. */
static void resolve_caps(TsCwBoard *b,TsCwAction *act,int on_entry)
{
    TsCwLayout *a=&b->board;
    for(;;){
        int first=0,other=0;
        for(int i=1;i<a->count && !first;i++){
            if((a->cleared&(1u<<i)) || !a->extra[i])continue;
            int mixed=ts_cw_mixed(a,i);
            int m=ts_cw_top(a,i);
            if(mixed && a->extra[i]==2 && ts_cw_layer(a,i,1)==m){first=other=i;break;}
            TsCwPiece p=a->piece[i];
            for(int d=0;d<4;d++){
                int j=ts_cw_at(a,p.x+dx[d],p.y+dy[d]);
                if(j>0 && (mixed || a->extra[j]) && ts_cw_top(a,j)==m){first=i;other=j;break;}
            }
        }
        if(!first)break;
        if(on_entry && !act->peeled)remember(b);
        peel(a,act,first);peel(a,act,other);
        b->steps=0;
    }
    if(!act->peeled || on_entry)return;
    for(int i=1;i<a->count && a->groups<ts_cw_sets(b);i++){
        if(!(act->peeled&(1u<<i)) || (a->cleared&(1u<<i)))continue;
        unsigned group=match_group(a,i,ts_cw_goal(b));
        if(group)score_set(b,act,group);
    }
}

TsCwAction ts_cw_match(TsCwBoard *b)
{
    TsCwAction act={0};
    TsCwLayout *a=&b->board;
    b->match^=1;b->steps=0;reset_stress(b);
    if(a->echo.mode)ts_cw_echo_start(b,CW_ECHO_OFF);
    if(!b->match || a->goals)return act;
    if(a->form){
        if(complete_form(b,&act,1))act.escape=a->piece[0].y*8+a->piece[0].x==a->hatch;
        return act;
    }

    if(a->advanced)resolve_caps(b,&act,1);
    /* The quota controls the hatch, not how many simultaneous groups
       disappear. Cleared pieces are invisible to subsequent flood fills. */
    for(int i=1;i<a->count;i++){
        if(a->cleared&(1u<<i))continue;
        int orb=a->piece[i].material==CW_ORB;
        if(orb && !a->gate)continue;
        unsigned group=match_group(a,i,orb?2:ts_cw_goal(b));
        if(!group)continue;
        if(!act.cleared && !act.peeled)remember(b);
        if(orb)open_gate(a,&act,group);
        else score_set(b,&act,group);
    }
    if(act.cleared || act.peeled){
        a->remaining=0;b->forecast.material=-1;
        act.escape=ts_cw_open(b) && a->piece[0].y*8+a->piece[0].x==a->hatch;
    }
    return act;
}

static int fits(const TsCwBoard *b,const TsCwLayout *a,int i,int x,int y)
{
    return b->match && a->socket && !ts_cw_mixed(a,i) && a->required==a->piece[i].material &&
        ts_cw_at(a,x,y)==CW_SOCKET;
}

static int space_contact(const TsCwLayout *a,int body)
{
    TsCwPiece p=a->piece[body];
    for(int k=0;k<=a->extra[body];k++)if(ts_cw_layer(a,body,k)==CW_SPACE)return 1;
    for(int d=0;d<4;d++){
        int i=ts_cw_at(a,p.x+dx[d],p.y+dy[d]);
        if(i>0 && ts_cw_top(a,i)==CW_SPACE)return 1;
    }
    return 0;
}

/* Four free choices followed by their reflection and a return to the
   starting square. Walking over a wrong return is harmless. */
static void echo_arrive(TsCwEcho *e,int cell)
{
    if(e->count<4){
        for(int i=e->count;i<4;i++)if(e->cell[i]==cell){
            e->cell[i]=e->cell[e->count];e->cell[e->count++]=(unsigned char)cell;
            return;
        }
    }else if(e->count<CW_ECHO_BEATS && ts_cw_echo_cell(e,e->count)==cell)e->count++;
}

int ts_cw_move(TsCwBoard *b,int x,int y,int mode,TsCwAction *act)
{
    if(!((x==0 && (y==1 || y==-1)) || (y==0 && (x==1 || x==-1))))return 0;
    TsCwLayout *a=&b->board;
    TsCwPiece *r=&a->piece[0];
    int i=ts_cw_at(a,r->x+x,r->y+y);
    b->facing=x>0?0:y>0?1:x<0?2:3;
    *act=(TsCwAction){.dx=x,.dy=y,.rub=.14f};
    if(mode==CW_PRESS){
        if(i<=0)return 0;
        a->selected=i;*act=(TsCwAction){.body=i,.hit=.055f,.rub=.43f,.space=space_contact(a,i)};
        return 1;
    }
    if(i<CW_EMPTY)return 0;
    /* Keep the chosen floor connected. A cube can still be struck. */
    if(a->echo.mode){
        mode=CW_STEP;
        if(i==CW_EMPTY)remember(b);
    }
    if(mode==CW_PULL){
        if((ts_cw_fixed_loads(a) && b->match) || b->push_only || i!=CW_EMPTY || r->y*8+r->x==a->hatch)return 0;
        i=ts_cw_at(a,r->x-x,r->y-y);
        if(i<=0 || ts_cw_stack_locked(b,i))return 0;
    }else if(i>0){
        int nx=r->x+2*x,ny=r->y+2*y;
        if(b->match && ts_cw_jammed(a,i)){
            a->selected=i;*act=(TsCwAction){.body=i,.hit=.32f,.jammed=1};return 1;
        }
        if(mode!=CW_PUSH || (!ts_cw_vacant(a,nx,ny) && !fits(b,a,i,nx,ny) &&
           (ts_cw_fixed_loads(a) || ts_cw_at(a,nx,ny)!=CW_RIM || a->piece[i].material==CW_ORB))){
            a->selected=i;*act=(TsCwAction){.body=i,.hit=.29f,.space=space_contact(a,i)};
            return 1;
        }
        act->over=ts_cw_at(a,nx,ny)==CW_RIM;
    }
    if(i>0){
        remember(b);
        TsCwPiece *p=&a->piece[i];
        a->selected=i;act->body=i;act->pushed=mode==CW_PUSH;
        int expected=a->remaining && b->route[a->remaining-1].piece==i &&
            b->route[a->remaining-1].dir==b->facing && mode==CW_PUSH;
        a->remaining=expected?a->remaining-1:0;
        if(act->over){
            /* Keep the last on-deck coordinates for the fall and undo. */
            clear_piece(a,1u<<i);
            unsigned cost=100u*ts_cw_units(a,i);
            act->penalty=a->points<cost?a->points:cost;
            a->points-=act->penalty;
            a->combo=0;act->hit=.12f;b->steps=0;
        }else{
            p->x+=x;p->y+=y;
            int bump=mode!=CW_PULL && ts_cw_at(a,p->x+x,p->y+y)!=CW_EMPTY;
            act->hit=bump?.78f:.18f;act->rub=.55f+.002f*p->kg;
            act->space=space_contact(a,i);
            if(a->form){
                if(b->match)complete_form(b,act,0);
                goto moved;
            }
            /* Resolve contact before counting units, just as on a drop.
               A pair can clear the moving piece or expose a new set. */
            if(!a->goals && b->match && a->advanced)resolve_caps(b,act,0);
            if(a->cleared&(1u<<i))goto moved;
            unsigned group=match_group(a,i,p->material==CW_ORB?2:ts_cw_goal(b));
            if(a->goals && a->advanced)deliver(b,act);
            else if(a->goals)warehouse_move(b,act);
            else if(fits(b,a,i,p->x,p->y)){
                act->patched=a->socket;a->socket=0;award(a,300);
                reward_stack(a,act,i);
                act->cleared=1u<<i;clear_piece(a,act->cleared);b->steps=0;
            }else if(b->match && a->gate && p->material==CW_ORB && group){
                open_gate(a,act,group);b->steps=0;
            }else if(b->match && a->fuse && p->material==CW_FIRE && !ts_cw_mixed(a,i) &&
                     abs(p->x-(a->fuse-1)%8)+abs(p->y-(a->fuse-1)/8)==1){
                act->blast=a->fuse;a->fuse=0;
                reward_stack(a,act,i);
                act->cleared=1u<<i;clear_piece(a,act->cleared);award(a,250);b->steps=0;
            }else if(group && b->match && a->groups<ts_cw_sets(b)){
                score_set(b,act,group);
            }else if(group && !b->match)a->remaining=0;
        }
    }
moved:
    r->x+=x;r->y+=y;
    if(a->echo.mode)echo_arrive(&a->echo,r->y*8+r->x);
    act->escape=ts_cw_open(b) && r->y*8+r->x==a->hatch;
    b->visits[r->y*8+r->x]=++b->turn;
    return 1;
}

int ts_cw_can_stack(const TsCwLayout *a,int i,int material)
{
    return !ts_cw_fixed_loads(a) && i>0 && i<a->count && material<CW_PLAYER && !(a->cleared&(1u<<i)) &&
        material>=0 && a->piece[i].material<CW_PLAYER && a->extra[i]<2 &&
        (a->advanced || a->piece[i].material==material);
}

static int place(TsCwBoard *b,int x,int y,int mat,TsCwAction *act)
{
    TsCwLayout *a=&b->board;
    int i=ts_cw_at(a,x,y);
    if(ts_cw_can_stack(a,i,mat)){
        remember(b);
        a->upper[i][a->extra[i]++]=mat+1;
        *act=(TsCwAction){.body=i,.hit=1,.stacked=1,.arrival=mat+1};
        if(b->match && a->advanced)resolve_caps(b,act,0);
        if(i<b->initial_count && !act->peeled)a->remaining=0;
        if(b->match && !(a->cleared&(1u<<i)) && a->groups<ts_cw_sets(b)){
            unsigned group=match_group(a,i,ts_cw_goal(b));
            if(group)score_set(b,act,group);
        }
        b->steps=0;return 1;
    }
    if(ts_cw_full(a) || !ts_cw_vacant(a,x,y))return 0;
    remember(b);
    i=a->count;int reused=i==CW_PIECES;
    if(reused){
        for(i=1;!(a->cleared&(1u<<i));i++){}
        a->cleared&=~(1u<<i);
    }else a->count++;
    a->extra[i]=a->upper[i][0]=a->upper[i][1]=0;
    a->piece[i]=(TsCwPiece){x,y,mat,weight[mat]};
    *act=(TsCwAction){.body=i,.hit=1,.reused=reused,.arrival=mat+1};
    if(b->match && a->advanced)resolve_caps(b,act,0);
    b->steps=0;return 1;
}

int ts_cw_drop(TsCwBoard *b,TsCwAction *act)
{
    if(b->board.echo.mode || ts_cw_fixed_loads(&b->board))return 0;
    if(!place(b,b->x,b->y,b->drop,act))return 0;
    if(!act->peeled && (b->reserved&(UINT64_C(1)<<(b->y*8+b->x))))b->board.remaining=0;
    if(!act->cleared)b->board.selected=act->body;
    return 1;
}

/* Announce one material and square. A player can slide a like cube under
   the drop. For a blocked landing, find a safe alternative of that type.
   Keep an intact solution free of unplanned early clears. */
int ts_cw_incoming(const TsCwBoard *b,TsCwPiece *next)
{
    const TsCwLayout *a=&b->board;
    if(ts_cw_fixed_loads(a) || ts_cw_open(b))return 0;
    int count[CW_MATERIALS]={0},need=ts_cw_goal(b);
    for(int i=1;i<a->count;i++)if(!(a->cleared&(1u<<i)))
        for(int h=0;h<=a->extra[i];h++)count[ts_cw_layer(a,i,h)]++;
    int m=(b->stage+3)%CW_PLAYER,most=0;
    for(int k=0;k<CW_PLAYER;k++){
        int j=(k+b->stage+3)%CW_PLAYER;
        if(!count[j] && !most)m=j;
        if(count[j]<need && count[j]>most){most=count[j];m=j;}
    }
    if(a->fuse && !count[CW_FIRE])m=CW_FIRE;
    if(a->socket && !count[a->required])m=a->required;
    if(a->remaining){
        /* A loose cube cannot become part of a scheduled set. */
        for(int tries=0;tries<CW_PLAYER;tries++){
            int used=0;
            for(int i=1;i<b->initial_count;i++)
                for(int h=0;h<=a->extra[i];h++)if(ts_cw_layer(a,i,h)==m)used=1;
            if(!used)break;
            m=(m+1)%CW_PLAYER;
        }
    }
    if(b->forecast.material>=0){
        m=b->forecast.material;
        int i=ts_cw_at(a,b->forecast.x,b->forecast.y);
        if(a->advanced && ts_cw_can_stack(a,i,m)){*next=b->forecast;return 1;}
    }
    int vacant=-1,stack=-1;
    for(int i=0;i<64;i++){
        int n=(b->stage*17u+b->arrivals*19u+29u*i)&63;
        if(a->remaining && (b->reserved&(UINT64_C(1)<<n)))continue;
        int j=ts_cw_at(a,n%8,n/8);
        int like=ts_cw_can_stack(a,j,m) && (!a->remaining || j>=b->initial_count);
        if(like && a->remaining && match_group(a,j,need-1))like=0;
        if(!like && (j!=CW_EMPTY || n==a->hatch || ts_cw_full(a)))continue;
        if(b->forecast.material>=0 && n==b->forecast.y*8+b->forecast.x){
            *next=b->forecast;return 1;
        }
        if(like){if(stack<0)stack=n;}
        else if(vacant<0)vacant=n;
    }
    int n=stack>=0 && (vacant<0 || b->arrivals%2)?stack:vacant;
    if(n<0)return 0;
    *next=(TsCwPiece){n%8,n/8,m,weight[m]};return 1;
}

int ts_cw_clock(TsCwBoard *b,unsigned elapsed,TsCwAction *act)
{
    if(ts_cw_fixed_loads(&b->board) || !b->match || !elapsed || b->clock_mode==CW_UNTIMED || ts_cw_open(b))return 0;
    if(b->clock_ms>elapsed){
        b->clock_ms-=elapsed;
        if(b->forecast.material<0)ts_cw_incoming(b,&b->forecast);
        return 0;
    }
    b->clock_ms=ts_cw_interval(b);
    TsCwPiece next;
    int ok=ts_cw_incoming(b,&next);
    b->forecast.material=-1;
    if(!ok)return 0;
    /* Validate on a private board once per landing, never once per audio
       block. A timed cube may not consume the last route or side slot. */
    if(b->campaign==CW_ENDLESS || (b->board.advanced && b->board.remaining)){
        TsCwBoard trial=*b;
        if(!place(&trial,next.x,next.y,next.material,act) || !verified(&trial))return 0;
    }
    if(!place(b,next.x,next.y,next.material,act))return 0;
    b->arrivals++;
    return 1;
}

/* The pilot can operate the existing 5 kg controls independently of
   walking speed. Check the actual moment before trimming a long lever,
   so a spring overshoot alone never lightens a cube. */
int ts_cw_trim(TsCwBoard *b,unsigned elapsed)
{
    TsCwLayout *a=&b->board;
    if(ts_cw_hinged(a))return 0;
    if(!a->advanced || !b->match || a->pending || ts_cw_open(b) ||
       hypotf(b->tilt[0],b->tilt[1])<10.5f){b->trim_ms=0;return 0;}
    b->trim_ms+=elapsed;
    if(b->trim_ms<80)return 0;
    b->trim_ms%=80;
    float before[2];ts_cw_balance(a,before);
    float best=hypotf(before[0],before[1]);
    if(best<10.4f)return 0;
    int chosen=0;
    for(int i=1;i<a->count;i++){
        TsCwPiece *p=&a->piece[i];
        if((a->cleared&(1u<<i)) || p->kg<=5)continue;
        float target[2];
        p->kg-=5;ts_cw_balance(a,target);p->kg+=5;
        float angle=hypotf(target[0],target[1]);
        if(angle<best){best=angle;chosen=i;}
    }
    if(!chosen)return 0;
    a->selected=chosen;ts_cw_mass(b,-5);
    return 1;
}

/* After a split the upper material may no longer be deliverable from
   the original bay. Only move the reload there if the remaining cargo
   still has a route. Otherwise reserve the exact pre-spill square. */
static int reload_cell(const TsCwBoard *b,int i)
{
    const TsCwLayout *a=&b->board;
    int bay=b->loading[i],old=a->piece[i].y*8+a->piece[i].x;
    if(bay==old || !ts_cw_vacant(a,bay%8,bay/8))return old;
    TsCwBoard test={.board=*a};
    test.board.cleared&=~(1u<<i);
    test.board.piece[i].x=bay%8;
    test.board.piece[i].y=bay/8;
    return delivery_solve(&test)>0?bay:old;
}

/* Stress is elapsed playback time, independent of rendering cadence. Use
   the inverse of the 40 degree camera rotation to find the downhill axis. */
static int gravity_step(TsCwBoard *b,unsigned elapsed,TsCwAction *act)
{
    TsCwLayout *a=&b->board;
    if(!elapsed)return 0;
    if(!ts_cw_gravity_active(b) || ts_cw_open(b)){
        reset_stress(b);return 0;
    }
    if(a->pending){
        if(a->reload_ms>elapsed){a->reload_ms-=elapsed;return 0;}
        a->reload_ms=0;
        int i=a->pending,n=a->load_cell;
        a->piece[i].x=n%8;a->piece[i].y=n/8;
        a->cleared&=~(1u<<i);a->pending=0;a->selected=i;
        b->steps=0;
        *act=(TsCwAction){.body=i,.returned=1,.hit=1};
        return 1;
    }
    float tx=b->tilt[0],ty=b->tilt[1],angle=hypotf(tx,ty);
    /* Stress colors the voice at 9 degrees, but only continuous severe
       tilt can slip a load. A long warning never spends the grace period. */
    if(angle>=9){
        b->stress_ms+=elapsed<CW_STRESS_MS-b->stress_ms?elapsed:CW_STRESS_MS-b->stress_ms;
        if(b->stress_ms>=1000)b->under_load=1;
    }else{
        b->stress_ms=angle<=7 || elapsed>=b->stress_ms?0:b->stress_ms-elapsed;
    }
    if(angle<11){
        b->slip_ms=0;
        if(b->under_load && angle<=7){
            b->under_load=0;
            *act=(TsCwAction){.restored=1};return 1;
        }
        return 0;
    }
    if(elapsed<CW_SLIP_MS-b->slip_ms){b->slip_ms+=elapsed;return 0;}
    b->slip_ms=0;
    float x=.76604444f*tx+.64278761f*ty,y=-.64278761f*tx+.76604444f*ty;
    int dir=fabsf(x)>fabsf(y)?(x<0?2:0):(y<0?3:1);
    int chosen=0,over=0;
    float best=0;
    for(int i=1;i<a->count;i++){
        if(a->cleared&(1u<<i))continue;
        TsCwPiece p=a->piece[i];
        if(p.material==CW_ORB || ts_cw_jammed(a,i) ||
           (i==a->chute && !ts_cw_hinged(a)))continue;
        int nx=p.x+dx[dir],ny=p.y+dy[dir];
        int rim=(unsigned)nx>=8 || (unsigned)ny>=8 || (a->voids&(UINT64_C(1)<<(ny*8+nx)));
        if(i==a->chute && (rim || a->pad[ny*8+nx]!=p.material+1))continue;
        if(!rim && !ts_cw_vacant(a,nx,ny))continue;
        float arm=((p.x-3.5f-a->center_x)*x+(p.y-3.5f-a->center_y)*y)/angle;
        if(arm<=0)continue;
        float risk=arm+1.75f*a->extra[i]+.003f*ts_cw_load(a,i);
        if(risk>best){best=risk;chosen=i;over=rim;}
    }
    if(!chosen)return 0;
    remember(b);
    int i=chosen;
    TsCwPiece *p=&a->piece[i];
    *act=(TsCwAction){.body=i,.dx=dx[dir],.dy=dy[dir],.slid=1,.over=over,.rub=.84f,.hit=.44f};
    a->remaining=b->steps=0;b->forecast.material=-1;
    if(over){
        unsigned cost=100u*ts_cw_units(a,i);
        if(b->match){
            act->penalty=a->points<cost?a->points:cost;
            a->points-=act->penalty;a->combo=0;
        }
        clear_piece(a,1u<<i);
        if(a->goals){
            a->load_cell=reload_cell(b,i);
            a->pending=i;a->reload_ms=CW_RELOAD_MS;
        }
    }else{
        p->x+=act->dx;p->y+=act->dy;a->selected=i;
        if(a->goals)deliver(b,act);
        else if(b->match){
            resolve_caps(b,act,0);
            if(!(a->cleared&(1u<<i)) && a->groups<ts_cw_sets(b)){
                unsigned set=match_group(a,i,ts_cw_goal(b));
                if(set)score_set(b,act,set);
            }
        }
    }
    act->escape=ts_cw_open(b) && a->piece[0].y*8+a->piece[0].x==a->hatch;
    return 1;
}

int ts_cw_gravity(TsCwBoard *b,unsigned elapsed,TsCwAction *act)
{
    if(b->campaign!=CW_ENDLESS || !b->match || b->board.pending ||
       b->slip_ms+elapsed<CW_SLIP_MS || ts_cw_hinged(&b->board))
        return gravity_step(b,elapsed,act);
    TsCwBoard next=*b;
    int event=gravity_step(&next,elapsed,act);
    if(event && act->slid){
        rejoin_route(&next);
        TsCwBoard trial=next;
        if(trial.board.pending){
            TsCwAction reload;
            gravity_step(&trial,CW_RELOAD_MS,&reload);
        }
        if(!verified(&trial)){
            /* The brake engages before an irreversible accident. */
            b->slip_ms=0;
            *act=(TsCwAction){.ballast=-1};return 1;
        }
    }
    *b=next;
    return event;
}

static unsigned next_choice(TsCwBoard *b)
{ b->seed=1664525u*b->seed+1013904223u;return b->seed>>8; }

/* Single 64-cell flood. Negative sentinels distinguish the origin from
   unreachable cells so direction zero can be a real breadcrumb. */
static void reach(const TsCwLayout *a,int prev[64])
{
    int start=a->piece[0].y*8+a->piece[0].x,queue[64]={start},tail=1;
    for(int i=0;i<64;i++)prev[i]=-2;
    prev[start]=-1;
    for(int i=0;i<tail;i++){
        int pos=queue[i];
        for(int d=0;d<4;d++){
            int x=pos%8+dx[d],y=pos/8+dy[d];
            if(ts_cw_at(a,x,y)!=CW_EMPTY || prev[y*8+x]!=-2)continue;
            prev[y*8+x]=d;queue[tail++]=y*8+x;
        }
    }
}

#include "ts_counterweight_echo.inc"

static int path(TsCwBoard *b,int target,uint64_t *used)
{
    int prev[64];reach(&b->board,prev);
    if(prev[target]==-2)return 0;
    for(;;){
        if(used)*used|=UINT64_C(1)<<target;
        int d=prev[target];
        if(d<0)break;
        b->path[b->steps++]=d;
        target-=dx[d]+8*dy[d];
    }
    return 1;
}

static int route_push(TsCwBoard *b,uint64_t *used)
{
    int k=b->board.remaining-1;
    int i=b->route[k].piece,d=b->route[k].dir;
    TsCwPiece p=b->board.piece[i];
    int x=p.x-dx[d],y=p.y-dy[d];
    if((b->board.cleared&(1u<<i)) || (unsigned)x>=8 || (unsigned)y>=8 ||
       (ts_cw_at(&b->board,p.x+dx[d],p.y+dy[d])!=0 &&
        !ts_cw_vacant(&b->board,p.x+dx[d],p.y+dy[d]) &&
        !fits(b,&b->board,i,p.x+dx[d],p.y+dy[d])))return 0;
    b->path[b->steps++]=d;
    if(!path(b,y*8+x,used)){b->steps=0;return 0;}
    if(used)*used|=(UINT64_C(1)<<(p.y*8+p.x)) | (UINT64_C(1)<<((p.y+dy[d])*8+p.x+dx[d]));
    return 1;
}

static int verify_route(TsCwBoard *b,uint64_t *targets)
{
    TsCwBoard test={.stage=b->stage,.campaign=b->campaign,.board=b->board,.match=1};
    memcpy(test.route,b->route,sizeof test.route);
    b->reserved=0;
    for(int k=test.board.remaining;k>0;k--){
        if(!route_push(&test,&b->reserved))return 0;
        while(test.steps){
            int d=test.path[--test.steps];TsCwAction act;
            if(!ts_cw_move(&test,dx[d],dy[d],CW_PUSH,&act) || act.over)return 0;
            if(targets && act.body){
                TsCwPiece p=test.board.piece[act.body];
                *targets|=UINT64_C(1)<<(p.y*8+p.x);
            }
        }
        if(test.board.remaining!=k-1)return 0;
    }
    return ts_cw_open(&test) && path(&test,test.board.hatch,&b->reserved);
}

/* Recover a real square used by a later push. For a repair or delivery,
   try to leave a multi-push approach. Replay every previous lock as well. */
static int add_gate(TsCwBoard *b,uint64_t targets,int kind)
{
    TsCwLayout before=b->board,*a=&b->board;
    uint64_t reserved=b->reserved;
    int pink=kind==PINK_GATE,fire=kind==FIRE_GATE;
    if(a->count+(pink?2:1)>CW_PIECES)return 0;
    int mat=pink?CW_ORB:fire?CW_FIRE:b->floor;
    if(kind==DOCK){
        mat=b->stage%3?CW_GOLD:CW_ARGENT;
        for(int i=1;i<a->count;i++)if(a->piece[i].material==mat){
            mat=mat==CW_GOLD?CW_ARGENT:mat==CW_ARGENT?CW_COPPER:CW_BRASS;
            i=0;
        }
    }
    int trials=0;
    for(int length=kind>=PATCH?3:1;length;length--)
    for(int i=0;i<64 && trials<48;i++){
        int gate=(17u*i+11u*b->stage)%64;
        if(!(targets&(UINT64_C(1)<<gate)) || !ts_cw_vacant(&before,gate%8,gate/8))continue;
        for(int j=0;j<(pink?256:4) && trials<48;j++){
            int d=(j+(unsigned)b->stage)%4;
            int end=pink?(int)((29u*(j/4)+7u*b->stage)%64u):gate;
            int range=length+(fire||pink);
            int x=end%8-range*dx[d],y=end/8-range*dy[d];
            int sx=x-dx[d],sy=y-dy[d];
            if((unsigned)sx>=8 || (unsigned)sy>=8)continue;
            *a=before;
            if(fire)a->fuse=gate+1;
            else if(pink)a->gate=gate+1;
            else {a->socket=gate+1;a->delivery=kind==DOCK;a->required=mat;}
            int clear=1;
            for(int k=0;k<range+pink;k++)
                if(!ts_cw_vacant(a,x+k*dx[d],y+k*dy[d]))clear=0;
            if(!clear)continue;
            int stand=ts_cw_at(a,sx,sy);
            if(stand!=CW_EMPTY && stand!=0)continue;
            if(b->stage<=3){a->piece[0].x=sx;a->piece[0].y=sy;}
            for(int k=0;k<length;k++){
                b->route[a->remaining].piece=a->count;
                b->route[a->remaining++].dir=d;
            }
            a->selected=a->count;
            a->piece[a->count++]=(TsCwPiece){x,y,mat,weight[mat]};
            if(pink)a->piece[a->count++]=(TsCwPiece){end%8,end/8,mat,weight[mat]};
            /* Keep the fuse key separate from any existing Fire set when
               the player starts this room in Free Play and toggles Match. */
            if(fire && match_group(a,before.count,ts_cw_goal(b)))continue;
            trials++;
            if(verify_route(b,NULL))return 1;
        }
    }
    *a=before;b->reserved=reserved;return 0;
}

/* Walk to the far side of a cube, then pull it into the actor's old cell.
   Every pull has a single legal forward push. Never reconnect a set during
   the scramble, or forward playback would clear it too early. */
static int scramble(TsCwBoard *b,int attempt)
{
    TsCwLayout *a=&b->board;
    unsigned seed=0x81ab9fu+197u*b->stage+31u*attempt;
    int sets=(int)ts_cw_sets(b),need=ts_cw_goal(b);
    int turns=sets+(b->stage<10?b->stage:12+b->stage%7);
    if(b->campaign==CW_ENDLESS){
        seed^=b->puzzle_seed;
        turns=b->stage<=10?sets+1+b->stage/3:b->stage<=25?7:b->stage<=50?10:
              b->stage<=100?14:b->stage<=200?18:b->stage<=500?23:30;
    }
    for(int k=0;k<turns;k++){
        int prev[64],best=-1,body=0,dir=0;
        reach(a,prev);
        for(int i=1;i<a->count;i++){
            if(k<sets && (i-1)/row_width(b)!=k)continue;
            TsCwPiece *p=&a->piece[i];
            for(int d=0;d<4;d++){
                int x=p->x+dx[d],y=p->y+dy[d];
                if((unsigned)x>=8 || (unsigned)y>=8 || prev[y*8+x]==-2 || y*8+x==a->hatch)continue;
                int dest=ts_cw_at(a,x+dx[d],y+dy[d]);
                if(dest!=CW_EMPTY && dest!=0)continue;
                p->x+=dx[d];p->y+=dy[d];
                int connected=match_group(a,i,need)!=0;
                /* An opening side pair would peel during excavation,
                   before the first planned push can separate it. */
                if(a->advanced && a->extra[i])for(int side=0;side<4;side++){
                    int j=ts_cw_at(a,x+dx[side],y+dy[side]);
                    if(j>0 && a->extra[j] && ts_cw_top(a,j)==p->material)connected=1;
                }
                p->x-=dx[d];p->y-=dy[d];
                if(connected)continue;
                seed=seed*1664525u+1013904223u;
                int cost=seed>>24;
                if(b->campaign==CW_ENDLESS){
                    if(k && b->route[k-1].piece==i && b->route[k-1].dir==d)continue;
                    for(int j=0;j<k;j++)if(b->route[j].piece==i)cost-=28;
                }else for(int j=0;j<a->remaining;j++)if(b->route[j].piece==i)cost-=150;
                if(cost>best){body=i;dir=d;best=cost;}
            }
        }
        if(!body)return k>=sets;
        TsCwPiece *p=&a->piece[body];
        p->x+=dx[dir];p->y+=dy[dir];
        a->piece[0].x=p->x+dx[dir];a->piece[0].y=p->y+dy[dir];
        b->route[k].piece=body;b->route[k].dir=(dir+2)%4;
        a->remaining++;
    }
    return 1;
}
/* Once a player changes the verified route, prefer keys and completed
   components, then growth and shorter distances. */
static float match_cost(const TsCwBoard *b,const TsCwLayout *a,int body)
{
    if(body<=0)return 500;
    TsCwPiece prev=b->board.piece[body],now=a->piece[body];
    if(a->socket && now.material==a->required){
        int x=(a->socket-1)%8,y=(a->socket-1)/8;
        int travel=abs(now.x-x)+abs(now.y-y);
        if(!travel)return -650;
        if(travel<abs(prev.x-x)+abs(prev.y-y))return -80+travel;
    }
    if(a->fuse && now.material==CW_FIRE){
        int x=(a->fuse-1)%8,y=(a->fuse-1)/8;
        int travel=abs(now.x-x)+abs(now.y-y),old=abs(prev.x-x)+abs(prev.y-y);
        if(travel==1)return -600;
        if(travel<old)return -60+travel;
    }
    if(match_group(a,body,now.material==CW_ORB?2:ts_cw_goal(b)))return -500;
    int delta=0;
    for(int j=1;j<a->count;j++)if(!(a->cleared&(1u<<j)) && j!=body && a->piece[j].material==now.material){
        TsCwPiece q=a->piece[j];
        int d=abs(q.x-now.x)+abs(q.y-now.y),old=abs(q.x-prev.x)+abs(q.y-prev.y);
        delta+=4*(d-old)+12*((old==1)-(d==1));
    }
    return now.material==CW_ORB && delta<0?-50.f+delta:(float)delta;
}

static void plan(TsCwBoard *b)
{
    TsCwLayout a=b->board;
    TsCwPiece *r=&a.piece[0];
    int start=r->y*8+r->x,queue[64]={start},prev[64]={0},dist[64]={0},tail=1;
    int last=start,dir=-1;
    float best=1e9f;
    prev[start]=-1;
    for(int head=0;head<tail;head++){
        int at=queue[head]; r->x=at%8;r->y=at/8;
        for(int j=0;j<4;j++){
            int x=r->x+dx[j],y=r->y+dy[j],i=ts_cw_at(&a,x,y);
            if(i<CW_EMPTY)continue;
            int dest=y*8+x;
            if(i==-1 && !prev[dest]){
                queue[tail++]=dest;prev[dest]=j+1;dist[dest]=dist[at]+1;
            }
            /* If the destination is free, also consider dragging the
               load behind the player. This can rescue a boxed-in corner. */
            for(int pull=0;pull<=1;pull++){
                if(pull && (i!=-1 || b->push_only))continue;
                int body=pull?ts_cw_at(&a,r->x-dx[j],r->y-dy[j]):i;
                if(pull && (body<=0 || ts_cw_stack_locked(b,body)))continue;
                if(body>0){
                    if(pull?at==a.hatch:(!ts_cw_vacant(&a,x+dx[j],y+dy[j]) && !fits(b,&a,body,x+dx[j],y+dy[j])))continue;
                    a.piece[body].x+=dx[j];a.piece[body].y+=dy[j];
                }
                float tilt[2];r->x=x;r->y=y;ts_cw_balance(&a,tilt);
                float score=.35f*(tilt[0]*tilt[0]+tilt[1]*tilt[1])+.08f*dist[at];
                if(b->match)score=.01f*score+.14f*dist[at]+match_cost(b,&a,body);
                if(b->visits[dest] && b->turn-b->visits[dest]<7)score+=3;
                score+=(next_choice(b)%100)*.006f;
                if(body==-1)score+=b->walking>=6?150:1.7f;
                if(score<best){best=score;dir=j+pull*4;last=at;}
                r->x=at%8;r->y=at/8;
                if(body>0)a.piece[body]=b->board.piece[body];
            }
        }
    }
    if(dir<0)return;
    b->path[b->steps++]=dir;
    while(last!=start){
        int d=prev[last]-1;
        b->path[b->steps++]=d;
        last-=dx[d]+8*dy[d];
    }
}

/* Use the same drops as the player. Removing a cap restores the base
   layout, so the remaining pushes still apply to the uncovered puzzle. */
static int pilot_uncover(TsCwBoard *b,TsCwAction *act)
{
    TsCwLayout *a=&b->board;
    for(int i=1;i<b->initial_count;i++){
        if((a->cleared&(1u<<i)) || !ts_cw_mixed(a,i))continue;
        TsCwPiece p=a->piece[i];
        b->drop=ts_cw_top(a,i);
        if(a->extra[i]==1){
            b->x=p.x;b->y=p.y;
            return ts_cw_drop(b,act);
        }
        for(int d=0;d<4;d++){
            b->x=p.x+dx[d];b->y=p.y+dy[d];
            if(ts_cw_vacant(a,b->x,b->y) && ts_cw_drop(b,act))return 1;
        }
    }
    return 0;
}

#include "ts_counterweight_rescue.inc"
#include "ts_counterweight_endless.inc"
#include "ts_counterweight_shapes.inc"

int ts_cw_pilot(TsCwBoard *b,TsCwAction *act)
{
    TsCwLayout *a=&b->board;
    if(a->echo.mode){
        int d=ts_cw_echo_direction(a);
        return d>=0 && ts_cw_move(b,dx[d],dy[d],CW_STEP,act);
    }
    if(b->match && !ts_cw_fixed_loads(a) && !a->remaining && !ts_cw_open(b))rejoin_route(b);
    if(b->match && ts_cw_hinged(a)){
        a->selected=a->chute;
        TsCwPiece *cargo=&a->piece[a->chute];
        if(cargo->kg<200)ts_cw_mass(b,5);
        *act=(TsCwAction){.body=a->chute,.ballast=1};
        return 1;
    }
    if(a->advanced && b->match){
        if(a->pending){*act=(TsCwAction){0};return 1;}
        if(!a->goals && !ts_cw_open(b)){
            if(pilot_uncover(b,act))return 1;
            if(!a->remaining)return 0;
        }
    }
    if(!b->steps){
        if(ts_cw_open(b) || (a->goals && a->hatch>=0)){
            int reachable=path(b,a->hatch,NULL);
            if(b->match){
                if(!reachable)return 0;
                if(!b->steps){*act=(TsCwAction){.escape=1};return 1;}
            }
        }else if(a->goals || (a->form && b->match)){
            if(!a->remaining && !fixed_plan(b,NULL))return 0;
            if(!route_push(b,NULL))return 0;
        }else if(b->match){
            if(!a->remaining || !route_push(b,NULL))return 0;
        }else{
            float t[2];ts_cw_balance(a,t);
            if(t[0]*t[0]+t[1]*t[1]<2.4f || b->rest>=12){
                b->rest=0;
                if(!ts_cw_full(a)){
                    int first=next_choice(b)%36;
                    for(int i=0;i<36;i++){
                        int n=(first+i)%36;
                        b->x=1+n%6;b->y=1+n/6;
                        if(ts_cw_drop(b,act)){
                            b->drop=next_choice(b)%CW_PLAYER;return 1;
                        }
                    }
                }
            }
        }
        if(!b->steps)plan(b);
    }
    if(!b->steps)return 0;
    int op=b->path[--b->steps],dir=op%4;b->rest++;
    if(!ts_cw_move(b,dx[dir],dy[dir],op>=4?CW_PULL:CW_PUSH,act))return 0;
    b->walking=act->body?0:b->walking+1;
    return 1;
}
#include "ts_counterweight_patch.inc"
