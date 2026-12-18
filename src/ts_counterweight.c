#include "tapesister/counterweight.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

const char *const ts_cw_material[]={"STEEL","GLASS","WOOD","CONCRETE","WATER","ROBOT"};
const char *const ts_cw_scale[]={"ROOT + 5","OCTAVES","MINOR","PHRYGIAN","DORIAN","MAJOR"};
static const int weight[]={80,20,30,100,55,35};
static const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};

void ts_cw_init(TsCwBoard *b)
{
    *b=(TsCwBoard){
        .board={.piece={{5,5,CW_ROBOT,35},{6,5,CW_STEEL,80},{1,6,CW_GLASS,20},
            {1,3,CW_WOOD,30},{6,2,CW_STONE,100},{3,1,CW_WATER,55}},.count=6,.selected=1},
        .root=2,.x=2,.y=7,.drop=CW_WOOD,.resonance=.64f,.level=.62f,.seed=1369
    };
}

/* Three materials per puzzle. Each has exactly one complete set and a
   route along its lane. Later rounds rotate and stagger the sets. */
void ts_cw_stage(TsCwBoard *b,int stage,unsigned points)
{
    static const int lanes[3][3][4]={
        {{4,6},{2,5},{2,4}}, {{1,4,6},{2,3,5},{1,3,6}},
        {{1,3,4,6},{1,2,4,6},{1,3,5,6}}
    };
    TsCwLayout *a=&b->board;
    b->stage=stage;b->stage_start=points;
    *a=(TsCwLayout){.count=1,.selected=1,.points=points};
    a->piece[0]=(TsCwPiece){stage==1?3:0,5,CW_ROBOT,35};
    int need=ts_cw_goal(b);
    for(int i=0;i<3;i++){
        int m=(stage-1+i)%CW_ROBOT;
        for(int j=0;j<need;j++){
            int x=lanes[need-2][(i+(stage-1)/4)%3][j];
            if(stage>3 && (stage+i)%2)x=7-x;
            a->piece[a->count++]=(TsCwPiece){x,5-i*2,m,weight[m]};
        }
    }
    for(int i=0;i<a->count;i++)for(int j=1;j<=(stage-1)%4;j++){
        int x=a->piece[i].x;a->piece[i].x=7-a->piece[i].y;a->piece[i].y=x;
    }
    b->history=b->turn=b->rest=b->walking=b->steps=0;
    memset(b->visits,0,sizeof b->visits);
}

int ts_cw_at(const TsCwLayout *a,int x,int y)
{
    if((unsigned)x>=CW_SIDE || (unsigned)y>=CW_SIDE)return -2;
    for(int i=0;i<a->count;i++)if(!(a->cleared&(1u<<i)) && a->piece[i].x==x && a->piece[i].y==y)return i;
    return -1;
}

/* Sum moments about the pivot, including the tracks. Rotate into screen
   axes. Limit the combined deflection so a corner cannot sink through the mount. */
void ts_cw_balance(const TsCwLayout *a,float target[2])
{
    int x=0,y=0;
    for(int i=0;i<a->count;i++){
        if(a->cleared&(1u<<i))continue;
        TsCwPiece p=a->piece[i];
        x+=p.kg*(p.x-p.y); y+=p.kg*(p.x+p.y-7);
    }
    float length=hypotf(x,y),gain=12.5f*tanhf(length/900.f)/fmaxf(1,length);
    target[0]=x*gain;target[1]=y*gain;
}

float ts_cw_strain(const TsCwBoard *b)
{
    float x=fminf(1,fmaxf(0,(hypotf(b->tilt[0],b->tilt[1])-7.f)/4.f));
    return x*x*(3-2*x);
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
    b->board=b->undo[--b->history];b->steps=0;return 1;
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
    unsigned mask=1u<<first;
    int queue[CW_PIECES]={first},n=1;
    for(int k=0;k<n;k++){
        TsCwPiece p=a->piece[queue[k]];
        for(int j=0;j<4;j++){
            int i=ts_cw_at(a,p.x+dx[j],p.y+dy[j]);
            if(i>0 && !(mask&(1u<<i)) && a->piece[i].material==p.material){
                mask|=1u<<i;queue[n++]=i;
            }
        }
    }
    return n>=need?mask:0;
}

int ts_cw_move(TsCwBoard *b,int x,int y,int mode,TsCwAction *act)
{
    if(!((x==0 && (y==1 || y==-1)) || (y==0 && (x==1 || x==-1))))return 0;
    TsCwLayout *a=&b->board;
    TsCwPiece *r=&a->piece[0];
    int i=ts_cw_at(a,r->x+x,r->y+y);
    b->facing=x>0?0:y>0?1:x<0?2:3;
    *act=(TsCwAction){0,x,y,0,.14f,0};
    if(mode==CW_PRESS){
        if(i<=0)return 0;
        a->selected=i;*act=(TsCwAction){i,0,0,.055f,.43f,0};return 1;
    }
    if(i==-2)return 0;
    if(mode==CW_PULL){
        if(i!=-1)return 0;
        i=ts_cw_at(a,r->x-x,r->y-y);
        if(i<=0)return 0;
    }else if(i>0){
        if(mode!=CW_PUSH || ts_cw_at(a,r->x+2*x,r->y+2*y)!=-1){
            a->selected=i;*act=(TsCwAction){i,0,0,.29f,0,0};return 1;
        }
    }
    if(i>0){
        remember(b);
        TsCwPiece *p=&a->piece[i];
        p->x+=x;p->y+=y;a->selected=i;
        int bump=mode!=CW_PULL && ts_cw_at(a,p->x+x,p->y+y)!=-1;
        *act=(TsCwAction){i,x,y,bump?.78f:.18f,.55f+.002f*p->kg,0};
        if(b->stage && (act->cleared=match_group(a,i,ts_cw_goal(b)))){
            a->cleared|=act->cleared;
            a->points+=100u*ts_cw_goal(b)*++a->groups;
            a->selected=0;
            for(int k=1;k<a->count;k++)if(!(a->cleared&(1u<<k))){a->selected=k;break;}
            b->steps=0;
        }
    }
    r->x+=x;r->y+=y;
    b->visits[r->y*8+r->x]=++b->turn;
    return 1;
}

int ts_cw_drop(TsCwBoard *b,TsCwAction *act)
{
    TsCwLayout *a=&b->board;
    if(b->stage || a->count==CW_PIECES || ts_cw_at(a,b->x,b->y)!=-1)return 0;
    remember(b);
    a->selected=a->count++;
    a->piece[a->selected]=(TsCwPiece){b->x,b->y,b->drop,weight[b->drop]};
    *act=(TsCwAction){a->selected,0,0,1,0,0};b->steps=0;
    return 1;
}

/* Plan a legal walk followed by a push. One flood fill, at most 64 cells,
   no search on the audio thread. Consider both the payload and robot at
   their final positions. Prefer balance, discount recently crossed squares. */
static unsigned next_choice(TsCwBoard *b)
{ b->seed=1664525u*b->seed+1013904223u;return b->seed>>8; }

/* Prefer a completed component, then growth and shorter distances. Use
   balance to break ties. Walk the actual path before applying a move. */
static float match_cost(const TsCwBoard *b,const TsCwLayout *a,int body)
{
    if(body<=0)return 500;
    if(match_group(a,body,ts_cw_goal(b)))return -500;
    TsCwPiece prev=b->board.piece[body],now=a->piece[body];
    int delta=0;
    for(int j=1;j<a->count;j++)if(j!=body && a->piece[j].material==now.material){
        TsCwPiece q=a->piece[j];
        int d=abs(q.x-now.x)+abs(q.y-now.y),old=abs(q.x-prev.x)+abs(q.y-prev.y);
        delta+=4*(d-old)+12*((old==1)-(d==1));
    }
    return (float)delta;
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
            if(i==-2)continue;
            int dest=y*8+x;
            if(i==-1 && !prev[dest]){
                queue[tail++]=dest;prev[dest]=j+1;dist[dest]=dist[at]+1;
            }
            /* If the destination is free, also consider dragging the
               load behind the robot. This can rescue a boxed-in corner. */
            for(int pull=0;pull<=1;pull++){
                if(pull && i!=-1)continue;
                int body=pull?ts_cw_at(&a,r->x-dx[j],r->y-dy[j]):i;
                if(pull && body<=0)continue;
                if(body>0){
                    if(!pull && ts_cw_at(&a,x+dx[j],y+dy[j])!=-1)continue;
                    a.piece[body].x+=dx[j];a.piece[body].y+=dy[j];
                }
                float tilt[2];r->x=x;r->y=y;ts_cw_balance(&a,tilt);
                float score=.35f*(tilt[0]*tilt[0]+tilt[1]*tilt[1])+.08f*dist[at];
                if(b->stage)score=.01f*score+.14f*dist[at]+match_cost(b,&a,body);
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

int ts_cw_pilot(TsCwBoard *b,TsCwAction *act)
{
    if(!b->steps){
        float t[2];ts_cw_balance(&b->board,t);
        if(!b->stage && (t[0]*t[0]+t[1]*t[1]<2.4f || b->rest>=12)){
            b->rest=0;
            if(b->board.count<CW_PIECES){
                int first=next_choice(b)%36;
                for(int i=0;i<36;i++){
                    int n=(first+i)%36;
                    b->x=1+n%6;b->y=1+n/6;
                    if(ts_cw_drop(b,act)){
                        b->drop=next_choice(b)%CW_ROBOT;return 1;
                    }
                }
            }
        }
        plan(b);
    }
    if(!b->steps)return 0;
    int op=b->path[--b->steps],dir=op%4;b->rest++;
    if(!ts_cw_move(b,dx[dir],dy[dir],op>=4?CW_PULL:CW_PUSH,act))return 0;
    b->walking=act->body?0:b->walking+1;
    return 1;
}
