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

int ts_cw_at(const TsCwLayout *a,int x,int y)
{
    if((unsigned)x>=CW_SIDE || (unsigned)y>=CW_SIDE)return -2;
    for(int i=0;i<a->count;i++)if(a->piece[i].x==x && a->piece[i].y==y)return i;
    return -1;
}

/* Sum moments about the pivot, including the tracks. Rotate into screen
   axes before applying the soft mechanical stops at +/- 7 degrees. */
void ts_cw_balance(const TsCwLayout *a,float target[2])
{
    int x=0,y=0;
    for(int i=0;i<a->count;i++){
        TsCwPiece p=a->piece[i];
        x+=p.kg*(p.x-p.y); y+=p.kg*(p.x+p.y-7);
    }
    target[0]=7*tanhf(x/850.f);target[1]=7*tanhf(y/850.f);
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
            b->speed[i]+=(20*d-(b->floor==CW_WATER?2.7f:4.4f)*b->speed[i])*h;
            b->tilt[i]+=h*b->speed[i];changed=1;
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

int ts_cw_move(TsCwBoard *b,int x,int y,int mode,TsCwAction *act)
{
    if(!((x==0 && (y==1 || y==-1)) || (y==0 && (x==1 || x==-1))))return 0;
    TsCwLayout *a=&b->board;
    TsCwPiece *r=&a->piece[0];
    int i=ts_cw_at(a,r->x+x,r->y+y);
    b->facing=x>0?0:y>0?1:x<0?2:3;
    *act=(TsCwAction){0,x,y,0,.14f};
    if(mode==CW_PRESS){
        if(i<=0)return 0;
        a->selected=i;*act=(TsCwAction){i,0,0,.055f,.43f};return 1;
    }
    if(i==-2)return 0;
    if(mode==CW_PULL){
        if(i!=-1)return 0;
        i=ts_cw_at(a,r->x-x,r->y-y);
        if(i<=0)return 0;
    }else if(i>0){
        if(mode!=CW_PUSH || ts_cw_at(a,r->x+2*x,r->y+2*y)!=-1){
            a->selected=i;*act=(TsCwAction){i,0,0,.29f,0};return 1;
        }
    }
    if(i>0){
        remember(b);
        TsCwPiece *p=&a->piece[i];
        p->x+=x;p->y+=y;a->selected=i;
        int bump=mode!=CW_PULL && ts_cw_at(a,p->x+x,p->y+y)!=-1;
        *act=(TsCwAction){i,x,y,bump?.78f:.18f,.55f+.002f*p->kg};
    }
    r->x+=x;r->y+=y;
    b->visits[r->y*8+r->x]=++b->turn;
    return 1;
}

int ts_cw_drop(TsCwBoard *b,TsCwAction *act)
{
    TsCwLayout *a=&b->board;
    if(a->count==CW_PIECES || ts_cw_at(a,b->x,b->y)!=-1)return 0;
    remember(b);
    a->selected=a->count++;
    a->piece[a->selected]=(TsCwPiece){b->x,b->y,b->drop,weight[b->drop]};
    *act=(TsCwAction){a->selected,0,0,1,0};b->steps=0;
    return 1;
}

/* Plan a legal walk followed by a push. One flood fill, at most 64 cells,
   no search on the audio thread. Consider both the payload and robot at
   their final positions. Prefer balance, discount recently crossed squares. */
static unsigned next_choice(TsCwBoard *b)
{ b->seed=1664525u*b->seed+1013904223u;return b->seed>>8; }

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
                float score=tilt[0]*tilt[0]+tilt[1]*tilt[1]+.08f*dist[at];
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
        if(t[0]*t[0]+t[1]*t[1]<.85f || b->rest>=12){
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
