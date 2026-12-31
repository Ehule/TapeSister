#include "low_market.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W=640,H=360,F=376, SKY=122, MINT=0x85ded0,GOLD=0xffb56d,INK=0x180f20 };
typedef unsigned int Color;
typedef struct { float x,y,z; } Vec;
typedef struct { float x,z,w,d,h; } Block;
typedef struct { float x,z,angle,step; int found,auto_walk,next; } Walker;
typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    Uint32 id,last;
    int help,muted,array,standalone;
    Uint8 keys[SDL_NUM_SCANCODES];
    Walker player;
    float cx,cz,cy,s,c;
    Color rgb[H][W];
    float inv[H][W];
} Market;
static Market *city;
static const Block blocks[]={
    {-10,4,10,22,14},{-10,20,10,10,19},{11,11,12,12,17},
    {10,-9,18,8,14},{23,-9,8,8,23},{7,32,18,8,4},{23,32,13,8,13},
    {31,5,9,20,16},{32,22,10,13,22},
    {-3.8f,5,2.3f,4,2.6f},{-3.8f,10,2.3f,4,2.6f},
    {3.6f,8,2.2f,4.3f,2.6f},{19,25.65f,2.2f,4.3f,2.6f},{17,-2,2.2f,4.3f,2.6f},
    {4,14,1,2,5},{-4,14,1,2,5},{19,14,1,2,5},{25,14,1,2,5}
};
static const Block stops[]={{2,6,0,0,0},{19,23,0,0,0},{17,1,0,0,0}};
static const Block route[]={{0,6,0,0,0},{0,23,0,0,0},{22,23,0,0,0},{22,1,0,0,0},{17,1,0,0,0},{0,1,0,0,0}};
#include "market_audio.inc"

static int clear_at(float x,float z,float r)
{
    if(x < -5+r || x>26.5f-r || z < -5+r || z>28-r)return 0;
    for(unsigned i=0;i<SDL_arraysize(blocks);i++){
        Block b=blocks[i];
        if(fabsf(x-b.x)<b.w*.5f+r && fabsf(z-b.z)<b.d*.5f+r)return 0;
    }
    return 1;
}
static void walk(Walker *p,float dt,float forward,float sideways,float turn,int run)
{
    float speed=run?6:3.6f;
    if(turn || forward || sideways)p->auto_walk=0;
    p->angle+=turn*dt*2.3f;
    if(p->auto_walk){
        Block target=route[p->next];
        float dx=target.x-p->x,dz=target.z-p->z;
        float diff=remainderf(atan2f(dx,dz)-p->angle,6.2831853f);
        if(dx*dx+dz*dz<.09f){
            if(++p->next==(int)SDL_arraysize(route))p->auto_walk=p->next=0;
        }else{
            p->angle+=SDL_clamp(diff,-dt*2.6f,dt*2.6f);
            forward=fabsf(diff)<.08f;
        }
    }
    float scale=dt*speed/fmaxf(1,hypotf(forward,sideways));
    float s=sinf(p->angle),c=cosf(p->angle),x=p->x,z=p->z;
    float nx=x+(s*forward+c*sideways)*scale,nz=z+(c*forward-s*sideways)*scale;
    if(clear_at(nx,z,.32f))p->x=nx;
    if(clear_at(p->x,nz,.32f))p->z=nz;
    p->step+=hypotf(p->x-x,p->z-z)*4;
    for(int i=0;i<3;i++)
        if(hypotf(p->x-stops[i].x,p->z-stops[i].z)<2.35f)p->found|=1<<i;
}
static Color mix(Color a,Color b,int k)
{
    unsigned rb=0xff00ff,g=0x00ff00;
    return ((((a&rb)*(256-k)+(b&rb)*k)>>8)&rb) |
           ((((a&g)*(256-k)+(b&g)*k)>>8)&g);
}
static Vec eye(Market *m,Vec p)
{
    float x=p.x-m->cx,z=p.z-m->cz;
    return (Vec){x*m->c-z*m->s,p.y-m->cy,x*m->s+z*m->c};
}
/* Clip a convex face in eye space. Screen-space inverse depth varies
   linearly along each edge and across each scan line. */
static void face(Market *m,Vec a,Vec b,Vec c,Vec d,Color color)
{
    Vec v[]={eye(m,a),eye(m,b),eye(m,c),eye(m,d)},p[6];
    int n=0;
    float top=H,bottom=0;
    for(int i=0;i<4;i++){
        Vec u=v[(i+3)%4],w=v[i];
        if((u.z<.15f)!=(w.z<.15f)){
            float t=(.15f-u.z)/(w.z-u.z);
            p[n++]=(Vec){u.x+t*(w.x-u.x),u.y+t*(w.y-u.y),.15f};
        }
        if(w.z>=.15f)p[n++]=w;
    }
    if(n<3)return;
    for(int i=0;i<n;i++){
        float q=1/p[i].z;
        p[i]=(Vec){W*.5f+p[i].x*F*q,SKY-p[i].y*F*q,q};
        if(p[i].y<top)top=p[i].y;
        if(p[i].y>bottom)bottom=p[i].y;
    }
    top=fmaxf(0,top);bottom=fminf(H,bottom);
    float range=(v[0].z+v[1].z+v[2].z+v[3].z)*.25f;
    if(range>9)color=mix(color,0xbd8dc0,SDL_min(190,(int)(range-9)*4));
    for(int y=(int)ceilf(top);y<bottom;y++){
        float left=W,right=-1,ql=0,qr=0;
        for(int i=0,j=n-1;i<n;j=i++){
            Vec u=p[i],w=p[j];
            if((u.y>y)==(w.y>y))continue;
            float t=(y-u.y)/(w.y-u.y),x=u.x+t*(w.x-u.x),q=u.z+t*(w.z-u.z);
            if(x<left){left=x;ql=q;}
            if(x>right){right=x;qr=q;}
        }
        if(right<=left)continue;
        float dq=(qr-ql)/(right-left);
        int start=SDL_max(0,(int)ceilf(left)),end=SDL_min(W,(int)ceilf(right));
        float q=ql+(start-left)*dq;
        for(int x=start;x<end;x++,q+=dq)if(q>=m->inv[y][x]){
            m->inv[y][x]=q;m->rgb[y][x]=color;
        }
    }
}
static void box(Market *m,float x,float y,float z,float width,float h,float depth,Color col)
{
    float l=x-width*.5f,r=x+width*.5f,f=z-depth*.5f,b=z+depth*.5f,t=y+h;
    if(m->cz<f)face(m,(Vec){l,y,f},(Vec){r,y,f},(Vec){r,t,f},(Vec){l,t,f},col);
    if(m->cz>b)face(m,(Vec){l,y,b},(Vec){r,y,b},(Vec){r,t,b},(Vec){l,t,b},mix(col,INK,40));
    if(m->cx<l || m->cx>r){
        float u=m->cx<l?l:r;
        face(m,(Vec){u,y,f},(Vec){u,y,b},(Vec){u,t,b},(Vec){u,t,f},mix(col,INK,72));
    }
    if(m->cy>t || m->cy<y){
        float u=m->cy>t?t:y;
        face(m,(Vec){l,u,f},(Vec){r,u,f},(Vec){r,u,b},(Vec){l,u,b},m->cy>t?mix(col,0xffbec6,44):INK);
    }
}
static void rect(Market *m,int x,int y,int w,int h,Color color)
{
    for(int j=SDL_max(0,y);j<SDL_min(H,y+h);j++)
        for(int i=SDL_max(0,x);i<SDL_min(W,x+w);i++)m->rgb[j][i]=color;
}
static void landscape(Market *m)
{
    memset(m->inv,0,sizeof m->inv);
    for(int y=0;y<=SKY;y++)rect(m,0,y,W,1,mix(0x875798,0xffb69e,y*256/SKY));
    for(int i=0;i<88;i++){
        int x=(i*173-(int)(m->player.angle*390)+90000)%900-120;
        int h=15+i*73%99;
        rect(m,x,SKY-h,12+i%28,h+1,0xae7ba8);
        rect(m,x+7,SKY-h-14,1,16,0xae7ba8);
        for(int j=4;j<h;j+=6)rect(m,x+4,SKY-h+j,5,2,0xeeafa4);
    }
    for(int y=SKY+1;y<H;y++){
        float z=F*m->cy/(y-SKY),q=1/z;
        float wx=m->cx+z*(m->s-m->c*W/(2*F)),wz=m->cz+z*(m->c+m->s*W/(2*F));
        float dx=z*m->c/F,dz=-z*m->s/F;
        for(int x=0;x<W;x++,wx+=dx,wz+=dz){
            int u=(int)((wx+1000)*32),v=(int)((wz+1000)*32);
            unsigned noise=(unsigned)u*2711u^(unsigned)v*73291u;
            int road=(fabsf(wx)<3 || fabsf(wx-22)<3 || fabsf(wz-23)<3 || fabsf(wz-1)<3);
            Color base=road?0x352940:0x675069;
            if(!road && (u%48<2 || v%48<2))base=0x3c324a;
            if(road && (fabsf(wx)<.055f || fabsf(wx-22)<.055f) && (v%112<58))base=0xe19e69;
            if(fabsf(fabsf(wx)-2.65f)<.055f)base=0xc39789;
            if(road && (noise%11)<7){
            float ripple=(int)(noise%15)*.017f;
            float band=fabsf(fabsf(wx)-2.5f+ripple);
            if(band<.34f && v%7>1)base=mix(base,wx<0?0x87dad3:0xfd6389,(int)(93-band*200));
            if((v%141)<2)base=mix(base,INK,110);
        }
        if((noise%23)<5)base=mix(base,0xcd97bc,17);
            if(wx< -1.5f && wx> -2.9f && wz<12 && (noise%17)<9)base=mix(base,0xfd823e,85);
            m->rgb[y][x]=mix(base,0xbb87ab,SDL_min(235,(int)(z*5)));
            m->inv[y][x]=q;
        }
    }
}
static void tower(Market *m,Block a,int id)
{
    Color tint[]={0x563f5e,0x382d49,0x715066,0x654264};
    box(m,a.x,0,a.z,a.w,a.h,a.d,tint[id%4]);
    box(m,a.x,a.h,a.z,a.w*.65f,id==5?.3f:3,a.d*.7f,0x473250);
    box(m,a.x,3.4f,a.z,a.w+.35f,.28f,a.d+.35f,0x2b1c34);
    /* Only detail outward walls facing the camera. */
    for(int axis=0;axis<2;axis++){
        float delta=axis?m->cx-a.x:m->cz-a.z;
        float edge=(axis?a.w:a.d)*.5f;
        if(fabsf(delta)<edge)continue;
        float span=axis?a.d:a.w,front=copysignf(edge+.025f,delta);
        for(float u=1;u<span;u+=1.65f){
            float x=a.x+(axis?front:u-span*.5f),z=a.z+(axis?u-span*.5f:front);
            Vec v=eye(m,(Vec){x,0,z});
            if(v.z<-.6f || fabsf(v.x)>v.z+.8f)continue;
            for(float h=1;h<a.h-1;h+=2.2f){
                int n=(int)(u*17+h*11+id*5);
                Color col=n%7<2?0xffb17a:n%13==0?MINT:0x281c38;
                box(m,x,h,z,axis?.09f:1.18f,h<2?1.85f:.86f,axis?1.18f:.09f,col);
            }
            if((int)u%4==1)box(m,x,0,z,.19f,a.h,.19f,0x251d35);
        }
    }
}
static void disc(Market *m,float x,float y,float z,float r,Color color)
{
    for(int i=0;i<12;i++){
        float u=i*.52359878f,v=u+.52359878f;
        face(m,(Vec){x,y,z},(Vec){x+cosf(u)*r,y+sinf(u)*r,z},
             (Vec){x+cosf(v)*r,y+sinf(v)*r,z},(Vec){x,y,z},color);
    }
}
static void van(Market *m,float x,float z,Color color)
{
    box(m,x,.02f,z,2.54f,.02f,4.8f,0x21192c);
    box(m,x,.37f,z,2.2f,1.98f,4.3f,color);
    box(m,x,1.25f,z,2.25f,.13f,4.34f,MINT);
    box(m,x,1.55f,z+1.54f,2.23f,.65f,1.26f,0x26283b);
    box(m,x,2.36f,z,1.98f,.14f,3.7f,0x231b30);
    for(int j=-2;j<=2;j++)box(m,x,2.52f,z+j*.75f,2.06f,.09f,.06f,INK);
    box(m,x,1.55f,z+2.19f,.06f,.65f,.06f,INK);
    box(m,x,.86f,z+2.18f,1,.27f,.07f,INK);
    for(int j=0;j<3;j++)box(m,x,.9f+j*.083f,z+2.23f,.87f,.03f,.05f,0x827687);
    box(m,x,.35f,z+2.21f,2.32f,.16f,.14f,INK);
    for(int k=-1;k<=1;k+=2){
        box(m,x+k*1.12f,1.1f,z+.8f,.03f,1.16f,.04f,INK);
        box(m,x+k*1.15f,1.4f,z+1.07f,.06f,.06f,.25f,INK);
        box(m,x+k*1.19f,1.65f,z+1.9f,.21f,.23f,.14f,INK);
        for(int j=-1;j<=1;j+=2)
            box(m,x+k*1.18f,.19f,z+j*1.42f,.055f,.34f,.36f,0xa78787);
        box(m,x+k*.94f,2.49f,z,.07f,.18f,3.57f,INK);
    }
    for(int k=-1;k<=1;k+=2){
        for(int j=-1;j<=1;j+=2){
            box(m,x+k*1.04f,0,z+j*1.42f,.24f,.75f,.72f,INK);
            float sx=x+k*.46f,sy=1.44f+j*.46f;
            disc(m,sx,sy,z-2.19f,.444f,0x1b1429);
            disc(m,sx,sy,z-2.20f,.365f,0x574054);
            disc(m,sx,sy,z-2.21f,.29f,0x302139);
            disc(m,sx,sy,z-2.22f,.145f,INK);
        }
        box(m,x+k*.98f,.62f,z-2.18f,.14f,.37f,.1f,0xff5248);
        box(m,x+k*.76f,.76f,z+2.16f,.46f,.22f,.1f,0xffedab);
    }
    box(m,x,.36f,z-2.2f,2.3f,.16f,.17f,INK);
    box(m,x,.59f,z-2.2f,.46f,.17f,.04f,GOLD);
}
static void scene(Market *m)
{
    for(int i=0;i<9;i++)tower(m,blocks[i],i);
    /* Cantilevered markers, illuminated marquees and drooping power lines. */
    for(int i=0;i<4;i++){
        float x=i%2?4.42f:-4.42f,z=i<2?6:22;
        Color glow=i%2?0xf5658d:MINT;
        box(m,x,3.6f,z,1.1f,2.8f,.27f,INK);
        for(int j=0;j<5;j++){
            float len=.35f+(j*7%5)*.12f;
            box(m,x,3.95f+j*.42f,z,len,.17f,.32f,glow);
        }
        box(m,x,3.59f,z,1.2f,.05f,.31f,glow);
    }
    for(int i=0;i<2;i++)for(int j=0;j<26;j++){
        float u=j*.4f-5.2f,v=u+.4f,z=9+i;
        float a=4.55f+i*.5f+u*u*.055f,b=4.55f+i*.5f+v*v*.055f;
        face(m,(Vec){u,a,z},(Vec){u,a+.037f,z},(Vec){v,b+.037f,z},(Vec){v,b,z},INK);
        if(i==0 && j%3==0)box(m,u,a-.13f,z,.13f,.16f,.14f,0xffcc71);
    }
    for(int i=9;i<11;i++){
        float z=blocks[i].z;
        box(m,-3.8f,0,z,2.3f,.9f,4,0x703941);
        box(m,-3.8f,2.36f,z,3,.22f,4.25f,0xb4384b);
        for(int k=0;k<8;k++){
            box(m,-3.72f,2.57f,z-1.75f+k*.5f,2.9f,.08f,.48f,k%2?0xfa7857:0x99203c);
            box(m,-3.2f,.93f,z-1.75f+k*.5f,.48f,.24f+(k%3)*.1f,.43f,k%3?GOLD:MINT);
        }
        for(int k=-1;k<=1;k+=2){
            box(m,-2.8f,.9f,z+k*1.9f,.12f,1.5f,.12f,INK);
            box(m,-2.63f,1.77f,z+k*1.62f,.32f,.54f,.34f,0xffb250);
        }
    }
    for(int i=0;i<3;i++){
        Block b=blocks[11+i],s=stops[i];
        van(m,b.x,b.z,((Color[]){0xd75b2d,0x2b968e,0xa14784})[i]);
        Color c=(m->player.found&(1<<i))?MINT:GOLD;
        for(int j=-1;j<=1;j+=2){
            box(m,s.x+j*.7f,.015f,s.z,.08f,.02f,1.5f,c);
            box(m,s.x,.015f,s.z+j*.7f,1.5f,.02f,.08f,c);
        }
        for(int k=0;k<3;k++)box(m,b.x,2.92f+k*.24f,b.z,1.2f-k*.32f,.08f,.18f,c);
    }
    for(int i=14;i<18;i++){
        Block b=blocks[i];
        box(m,b.x,0,b.z,1,5,2,0x564454);
        box(m,b.x,1,b.z,1.1f,.34f,2.12f,MINT);
        box(m,b.x,4,b.z,2.3f,1,2.7f,0x473446);
    }
    box(m,11,5,14,36,1.1f,3.5f,0x33233c);
    box(m,11,5.26f,14,36,.09f,3.56f,0xfa9c65);
    for(int i=-5;i<29;i+=2)box(m,i,6.1f,12.3f,.1f,.91f,.1f,INK);
    box(m,11,6.97f,12.3f,36,.11f,.1f,INK);
    for(int k=0;k<3;k++){
        float x=4+k*4.6f;
        box(m,x,6.16f,14,4.42f,1.85f,2.2f,0x743555);
        for(int j=-1;j<=1;j++)box(m,x+j*1.36f,7,14,1.16f,.7f,2.24f,0xffb572);
    }
    for(int k=0;k<5;k++){
        box(m,0,.01f,18+k*.65f,4,.01f,.29f,0xb5999f);
        box(m,22,.01f,18+k*.65f,4,.01f,.29f,0xb5999f);
    }
    for(int k=0;k<4;k++){
        float x=k%2?24.8f:-2.94f,z=k<2?18:26;
        box(m,x,0,z,.09f,4.5f,.09f,INK);
        box(m,x,4.45f,z,1.15f,.11f,.3f,INK);
        box(m,x,4.36f,z,1.02f,.08f,.28f,GOLD);
    }
    for(int i=0;i<4;i++){
        float x=i<2?10:(i==2?-5:26.5f),z=i<2?(i?-5:28):12;
        box(m,x,0,z,i<2?33:.1f,1.2f,i<2?.1f:33,0x623e54);
    }
}
/* Camera-facing local axes keep the walk cycle aligned with the follow rig. */
static void part(Market *m,float x,float y,float z,float w,float h,float d,Color color)
{
    Vec p[8];
    for(int i=0;i<8;i++){
        float u=x+((i&1)?w:-w)*.5f,v=z+((i&2)?d:-d)*.5f;
        p[i]=(Vec){m->player.x+u*m->c+v*m->s,y+((i&4)?h:0),m->player.z-u*m->s+v*m->c};
    }
    face(m,p[0],p[1],p[5],p[4],color);
    face(m,p[4],p[5],p[7],p[6],mix(color,0xffbf93,54));
    int i=x>0?0:1;
    face(m,p[i],p[i+2],p[i+6],p[i+4],mix(color,INK,80));
}
static void actor(Market *m)
{
    float cycle=sinf(m->player.step),b=.04f*fabsf(cycle);
    part(m,0,.01f,0,1.06f,.015f,.6f,0x221a30);
    for(int k=-1;k<=1;k+=2){
        float stride=cycle*k*.24f,lift=fmaxf(0,stride)*.55f;
        part(m,.17f*k,.12f+lift,stride*.6f,.29f,.67f,.31f,0x31233f);
        part(m,.17f*k,.04f+lift,stride,.315f,.25f,.42f,0x180f22);
        part(m,.43f*k,.8f+b,-stride,.2f,.52f,.35f,0x38283e);
        part(m,.43f*k,.72f+b,-stride,.18f,.17f,.24f,0xb96444);
        part(m,.43f*k,.92f+b,-stride,.21f,.05f,.37f,GOLD);
    }
    part(m,0,.65f+b,0,.68f,.78f,.46f,0x221829);
    part(m,0,.71f+b,0,.7f,.07f,.49f,0x50354a);
    part(m,0,1.32f+b,0,.51f,.42f,.46f,0x613440);
    for(int i=-3;i<=3;i++){
        float low=1.26f-.05f*(abs(i)%3);
        part(m,i*.088f,low+b,-.176f,.1f,1.7f-low,.22f,i%2?0x713c31:0x522834);
    }
    part(m,0,1.64f+b,0,.62f,.19f,.59f,0x21162c);
    part(m,0,1.8f+b,0,.5f,.13f,.48f,0x36233c);
    part(m,0,1.68f+b,-.306f,.076f,.08f,.03f,0xff3f53);
    for(int k=-1;k<=1;k+=2)part(m,.041f*k,1.73f+b,-.31f,.072f,.052f,.035f,0xff3f53);
    for(int k=-1;k<=1;k+=2){
        part(m,k*.3f,.83f+b,-.238f,.035f,.46f,.025f,0x6e415d);
        part(m,k*.25f,1.35f+b,-.27f,.12f,.18f,.06f,0x6a392a);
        part(m,k*.29f,1.49f+b,-.21f,.105f,.19f,.17f,0x181322);
        part(m,k*.29f,1.52f+b,-.308f,.07f,.11f,.027f,0xbc6b39);
        part(m,k*.23f,1.67f+b,-.31f,.09f,.03f,.02f,0x642e57);
        part(m,k*.18f,.14f+fmaxf(0,cycle*k)*.132f,k*.24f*cycle-.22f,.24f,.046f,.04f,0x533455);
    }
    for(int j=-4;j<=4;j++)
        part(m,0,1.01f+b+j*.036f,-.244f,.04f*sqrtf(81-4*j*j),.037f,.02f,0xf2a447);
    for(int j=0;j<5;j++)
        part(m,.096f*cosf(j*1.25664f),1.0f+b+.096f*sinf(j*1.25664f),-.266f,.06f,.055f,.02f,INK);
}
static void label(Market *m,int x,int y,int scale,const char *s,Color color)
{
    static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-/";
    static const int masks[]={0x2bea,0x6bae,0x3923,0x6b6e,0x79e7,0x79e4,0x396b,
        0x5bed,0x7497,0x124a,0x5bad,0x4927,0x5fed,0x5fed,0x2b6a,0x6ba4,0x2b7b,
        0x6bad,0x39ce,0x7492,0x5b6f,0x5b6a,0x5bfd,0x5aad,0x5a92,0x72a7,
        0x7b6f,0x3497,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7292,0x7bef,0x7bcf,0x1c0,0x12a4};
    for(;*s;s++,x+=4*scale){
        const char *g=strchr(alphabet,*s);
        if(!g)continue;
        for(int i=0;i<15;i++)if(masks[g-alphabet]&(1<<(14-i)))
            rect(m,x+i%3*scale,y+i/3*scale,scale,scale,color);
    }
}
static void hud(Market *m)
{
    Walker p=m->player;
    rect(m,14,14,186,48,INK);rect(m,14,14,3,48,MINT);
    label(m,26,22,3,"LOW MARKET",MINT);
    label(m,156,25,2,"2034",GOLD);
    char line[40];
    int n=(p.found&1)+((p.found>>1)&1)+((p.found>>2)&1);
    snprintf(line,sizeof line,"FIND SYSTEMS  %d / 3",n);
    label(m,26,44,2,n==3?"ALL SYSTEMS FOUND":line,n==3?MINT:0xffdfcd);
    rect(m,14,H-102,88,88,INK);
    for(int i=0;i<9;i++){
        Block b=blocks[i];
        int l=34+(int)((b.x-b.w*.5f)*2),t=H-32-(int)((b.z+b.d*.5f)*2);
        int r=SDL_min(99,l+(int)b.w*2),bottom=SDL_min(H-17,t+(int)b.d*2);
        l=SDL_max(17,l);t=SDL_max(H-99,t);
        rect(m,l,t,r-l,bottom-t,0x543c59);
    }
    for(int i=0;i<3;i++)rect(m,31+(int)stops[i].x*2,H-35-(int)stops[i].z*2,6,6,
        p.found&(1<<i)?MINT:GOLD);
    int px=34+(int)(2*p.x),py=H-32-(int)(2*p.z);
    rect(m,px-2,py-2,5,5,0xffffff);
    rect(m,px-1+(int)(m->s*5),py-1-(int)(m->c*5),3,3,MINT);
    rect(m,W-215,H-40,201,26,INK);
    label(m,W-206,H-32,2,p.auto_walk?"P  STOP TOUR":"P  WALK TOUR",MINT);
    label(m,W-87,H-32,2,"H  HELP",GOLD);
    rect(m,W-144,14,130,88,INK);
    label(m,W-135,23,2,m->array?"D / ARRAY":"D / STEREO",MINT);
    const char *names[]={"1 DRONE","2 PULSE","3 BELLS"};
    Color colors[]={0xff974c,0x70e4d3,0xff89ca};
    for(int i=0;i<3;i++){
        int y=45+18*i;
        Block b=blocks[11+i];
        float gain=range_gain(hypotf(p.x-b.x,p.z-b.z));
        int audible=!(m->muted&(1<<i));
        label(m,W-135,y,2,names[i],audible?colors[i]:0x786684);
        for(int j=0;j<9;j++)rect(m,W-73+6*j,y+1,4,8,
            audible && gain*9>j?colors[i]:0x453449);
    }
    if(m->help){
        rect(m,140,70,360,264,INK);rect(m,140,70,360,3,MINT);
        label(m,164,92,3,"GRAND THEFT AUDIO",MINT);
        const char *lines[]={"W S  WALK    A D  STRAFE","ARROWS  TURN OR WALK    SHIFT  RUN",
          "WALK TO ALL THREE AMBER MARKS","P  GUIDED WALK FROM START","R  RESET    ESC  CLOSE","1 2 3  MUTE VAN    M  MUTE ALL",
          m->standalone?"STEREO / D / 92 BPM":"B  ARRAY / ENABLE F9 AMBISONICS",
          "H  RETURN TO THE STREET"};
        for(int i=0;i<8;i++)label(m,164,134+23*i,2,lines[i],i==2?GOLD:0xeee1ec);
    }
}
/* Diffuse the bright pixels on an eighth-size grid for cheap neon spill. */
static void lights(Market *m)
{
    float lamp[H/8+2][W/8+2]={0};
    for(int j=0;j<H;j+=2)for(int i=0;i<W;i+=2){
        Color c=m->rgb[j][i];
        if((c>>16)>222 && ((c>>8)&255)>95)lamp[1+j/8][1+i/8]+=1;
    }
    for(int k=0;k<3;k++){
        for(int j=1;j<=H/8;j++){
            float prev=0;
            for(int i=1;i<=W/8;i++){
                float curr=lamp[j][i];
                lamp[j][i]=(prev+2*curr+lamp[j][i+1])*.25f;prev=curr;
            }
        }
        for(int i=1;i<=W/8;i++){
            float prev=0;
            for(int j=1;j<=H/8;j++){
                float curr=lamp[j][i];
                lamp[j][i]=(prev+2*curr+lamp[j+1][i])*.25f;prev=curr;
            }
        }
    }
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        int u=(x+4)/8,v=(y+4)/8;
        float a=((x+4)%8)*.125f,b=((y+4)%8)*.125f;
        float spill=(1-b)*((1-a)*lamp[v][u]+a*lamp[v][u+1])+
                     b*((1-a)*lamp[v+1][u]+a*lamp[v+1][u+1]);
        Color c=m->rgb[y][x];
        int red=(c>>16)+(int)(spill*6),green=((c>>8)&255)+(int)(spill*2.5f);
        m->rgb[y][x]=(SDL_min(255,red)<<16)|(SDL_min(255,green)<<8)|(c&255);
    }
}
static void paint(Market *m)
{
    Walker p=m->player;
    m->s=sinf(p.angle);m->c=cosf(p.angle);
    float boom=0;
    while(boom<4.9f && clear_at(p.x-(boom+.1f)*m->s,p.z-(boom+.1f)*m->c,.16f))boom+=.1f;
    if(boom<2.9f)boom=0; /* shoulder against a wall: see through the player's eyes */
    m->cx=p.x-boom*m->s;m->cz=p.z-boom*m->c;
    m->cy=boom?1.6f+boom*.21f:1.64f;
    landscape(m);scene(m);
    if(boom)actor(m);
    lights(m);hud(m);
}

int market_active(void){return city!=NULL;}

void market_close(void)
{
    if(!city)return;
    publish_pose(NULL);
    if(city->texture)SDL_DestroyTexture(city->texture);
    if(city->renderer)SDL_DestroyRenderer(city->renderer);
    if(city->window)SDL_DestroyWindow(city->window);
    free(city);city=NULL;
}
int market_open(void)
{
    if(city){
        SDL_RestoreWindow(city->window);
        SDL_RaiseWindow(city->window);
        return 1;
    }
    Market *m=city=calloc(1,sizeof *city);
    if(!m){SDL_OutOfMemory();return 0;}
    m->window=SDL_CreateWindow("Grand Theft Audio / Low Market",SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,960,540,SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI);
    if(m->window){
        m->renderer=SDL_CreateRenderer(m->window,-1,SDL_RENDERER_ACCELERATED);
        if(!m->renderer)m->renderer=SDL_CreateRenderer(m->window,-1,SDL_RENDERER_SOFTWARE);
    }
    if(m->renderer){
        SDL_RenderSetLogicalSize(m->renderer,W,H);
        m->texture=SDL_CreateTexture(m->renderer,SDL_PIXELFORMAT_RGB888,
                    SDL_TEXTUREACCESS_STREAMING,W,H);
    }
    if(!m->texture){market_close();return 0;}
    SDL_SetTextureScaleMode(m->texture,SDL_ScaleModeNearest);
    m->id=SDL_GetWindowID(m->window);
    publish_pose(m);
    m->last=SDL_GetTicks()-34;
    return 1;
}
int market_open_standalone(void)
{
    if(!market_open())return 0;
    city->standalone=1;
    return 1;
}
int market_event(const SDL_Event *e)
{
    Market *m=city;
    if(!m)return 0;
    if(e->type==SDL_WINDOWEVENT && e->window.windowID==m->id){
        switch(e->window.event){
        case SDL_WINDOWEVENT_CLOSE:market_close();break;
        case SDL_WINDOWEVENT_HIDDEN:case SDL_WINDOWEVENT_MINIMIZED:
        case SDL_WINDOWEVENT_FOCUS_LOST:memset(m->keys,0,sizeof m->keys);break;
        }
        return 1;
    }
    if((e->type!=SDL_KEYDOWN && e->type!=SDL_KEYUP) || e->key.windowID!=m->id)return 0;
    int k=e->key.keysym.scancode;
    switch(k){
    case SDL_SCANCODE_W:case SDL_SCANCODE_S:case SDL_SCANCODE_A:case SDL_SCANCODE_D:
    case SDL_SCANCODE_UP:case SDL_SCANCODE_DOWN:case SDL_SCANCODE_LEFT:case SDL_SCANCODE_RIGHT:
    case SDL_SCANCODE_LSHIFT:case SDL_SCANCODE_RSHIFT:case SDL_SCANCODE_ESCAPE:
    case SDL_SCANCODE_1:case SDL_SCANCODE_2:case SDL_SCANCODE_3:
    case SDL_SCANCODE_M:case SDL_SCANCODE_B:
    case SDL_SCANCODE_R:case SDL_SCANCODE_H:case SDL_SCANCODE_P:break;
    default:return 0; /* Keep TapeSister transport and panic available. */
    }
    m->keys[k]=e->type==SDL_KEYDOWN;
    if(!m->keys[k] || e->key.repeat)return 1;
    if(k>=SDL_SCANCODE_1 && k<=SDL_SCANCODE_3)m->muted^=1<<(k-SDL_SCANCODE_1);
    if(k==SDL_SCANCODE_M)m->muted=m->muted==7?0:7;
    if(k==SDL_SCANCODE_B && !m->standalone)m->array^=1;
    if(k==SDL_SCANCODE_H)m->help=!m->help;
    if(k==SDL_SCANCODE_R)m->player=(Walker){0};
    if(k==SDL_SCANCODE_P){
        if(m->player.auto_walk)m->player.auto_walk=0;
        else m->player=(Walker){.auto_walk=1,.found=m->player.found};
        m->help=0;
    }
    if(k==SDL_SCANCODE_ESCAPE){
        if(m->help)m->help=0;
        else market_close();
    }
    return 1;
}
unsigned market_service(unsigned interval)
{
    Market *m=city;
    if(!m)return interval;
    Uint32 now=SDL_GetTicks(),ms=now-m->last;
    if(SDL_GetWindowFlags(m->window)&(SDL_WINDOW_MINIMIZED|SDL_WINDOW_HIDDEN)){
        m->last=now;return interval;
    }
    if(ms<33)return SDL_min(interval,33-ms);
    m->last=now;
    const Uint8 *k=m->keys;
    int f=(k[SDL_SCANCODE_W]||k[SDL_SCANCODE_UP])-(k[SDL_SCANCODE_S]||k[SDL_SCANCODE_DOWN]);
    int side=k[SDL_SCANCODE_D]-k[SDL_SCANCODE_A];
    int turn=k[SDL_SCANCODE_RIGHT]-k[SDL_SCANCODE_LEFT];
    int run=k[SDL_SCANCODE_LSHIFT]||k[SDL_SCANCODE_RSHIFT];
    int remaining=SDL_min(ms,100u);
    while(!m->help && remaining>0){
        int step=SDL_min(remaining,12);
        walk(&m->player,step*.001f,f,side,turn,run);
        remaining-=step;
    }
    publish_pose(m);
    paint(m);
    SDL_UpdateTexture(m->texture,NULL,m->rgb,W*sizeof(Color));
    SDL_RenderClear(m->renderer);
    SDL_RenderCopy(m->renderer,m->texture,NULL,NULL);
    SDL_RenderPresent(m->renderer);
    return SDL_min(interval,33u);
}
