#include "low_market.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W=640,H=360, MAX_W=960,MAX_H=540, MINT=0x8ce1c8,GOLD=0xffbd70,INK=0x160f23 };
typedef unsigned int Color;
enum { ELEMENTS, ZOYA, PIECES, WALK, FACADES, SURFACE, HORIZON, CROWD,
       RESIDENTS, INTERIORS, EAST_FOLK, ART_COUNT };
typedef struct { Uint8 *bytes; int w,h,cell; } Atlas;
typedef struct { float x,y,z; } Vec;
typedef struct { float x,z,w,d,h; } Block;
/* Roads cross at x = 0 through 132 in steps of 22 and z = 1,23,45,67. The centre
   block is an open performance space. */
enum { WEST_EDGE=-5, SOUTH_EDGE=-5, EAST_EDGE=137, NORTH_EDGE=72 };
enum { FOUNDRY, GLASSHOUSE, HIGH_WIRE, RELAYS, FIRST_RELAY=15,
       FIRST_SPEAKER=FIRST_RELAY+RELAYS, FIRST_OUTER=FIRST_SPEAKER+RELAYS,
       FIRST_LANDMARK=FIRST_OUTER+12, FIRST_EAST=FIRST_LANDMARK+RELAYS };
static const Block blocks[]={
    {-10,4,10,22,7},{-10,20,10,10,5.5f},{11,11,12,12,17},
    {10,-9,18,8,6},{23,-9,8,8,23},{11,34,13,12,6},{33,56,13,13,22},
    {33,11,12,13,16},{55,30,13,5,11},
    {-3.8f,5,2.56f,4.2f,2.65f},{-3.8f,10,2.56f,4.2f,2.65f},
    {4,14,1.15f,2.12f,5},{-4,14,1.15f,2.12f,5},
    {19,14,1.15f,2.12f,5},{25,14,1.15f,2.12f,5},
    /* The outward facing cabinets, then their three returns in Echo Court. */
    {62,12,1.4f,2.6f,3},{4,56,1.4f,2.6f,3},{55,63,2.6f,1.4f,3},
    {38,29.5f,2.56f,2.56f,2.7f},{28,29.5f,2.56f,2.56f,2.7f},{33,40,1.8f,1.8f,2.7f},
    /* Warehouses, broken skyline and the service alley through the east block. */
    {55,38.5f,13,4,7},{-9,34,8,13,13},{-9,50,8,12,5},{-9,66,8,10,19},
    {10,77,17,10,6},{34,77,14,10,10},{58,77,20,10,16},
    {76,56,10,16,8},{76,34,10,17,19},{76,11,10,12,7},
    {41,-10,11,10,9},{60,-10,17,10,14},
    {55,12,12.6f,12,4.5f},{11,56,12.6f,12,6},{55,56,12,12.6f,4},
    /* East Line. The first three blocks are the halls, in route order.
       Several small blocks frame the side passages and the outer quay. */
    {99,34,14,12,8},{121,56,14,12,12},{99,12,14,12,7},
    {99,55,12,14,17},{121,11,12,10,9},
    {121,29.5f,12,4,14},{121,38.5f,12,4,9},
    {88,77,14,10,15},{110,77,18,10,7},{130,77,14,10,18},
    {82,-10,15,10,12},{102,-10,14,10,19},{124,-10,18,10,8},
    {142,12,10,14,18},{142,33,10,14,7},{142,56,10,14,11}
};
/* Solid street furniture affects movement and sight lines. It does not
   behave like a masonry wall in the reflection and occlusion model. */
static const Block furniture[]={
    {-2.11f,2.47f,.76f,.68f,2.04f},{-2.91f,1.69f,1.36f,1.02f,1.41f},
    {3.84f,3.7f,.97f,.94f,1.12f},
    {10.2f,27.68f,5.14f,.64f,4.66f},{26.68f,9,.64f,5.14f,4.66f},
    {11,-4.68f,5.14f,.64f,4.66f},{17.32f,8,.64f,5.14f,4.66f}
};
#include "market_drive.inc"
#include "market_folder.inc"
/* Both hosts resolve optional media beside the executable. Keep the new
   pack outside assets/ so staging the public artwork cannot pick it up.
   Older standalone editions placed the five files directly in assets/. */
static SDL_RWops *sestra_media(const char *name)
{
#ifdef TS_SESTRA_TEST
    if(!test_with_content)return NULL;
#endif
    char *base=SDL_GetBasePath();
    if(!base)return NULL;
    static const char *const dirs[]={"Sestra-Media","assets"};
    SDL_RWops *file=NULL;
    for(unsigned i=0;!file && i<SDL_arraysize(dirs);i++){
        char *path=NULL;
        if(SDL_asprintf(&path,"%s%s/%s",base,dirs[i],name)>0)
            file=SDL_RWFromFile(path,"rb");
        SDL_free(path);
    }
    SDL_free(base);
    return file;
}
#include "market_score.inc"
#include "market_weather.inc"
#include "market_east.inc"
#include "market_quay.h"
enum { LITE, STANDARD, HIGH, PRESETS };
static const char *const graphics_names[]={"LITE","STANDARD","HIGH"};
static const int widths[]={512,640,960};
static const Color accents[]={0xff9756,0x73f1de,0xff82bd};
static const char *const voices_ui[]={"DRONE","PULSE","BELLS"};
typedef struct {
    float bridge,market,lane,shadow[VANS],wall[4];
} MarketSpace;
typedef struct {
    float yaw,pitch,zoom;
    int dragging,relative;
} Orbit;
/* Perspective only belongs to the renderer. Even at a doorway, the
   simulation and its ears stay on the floor under the same two feet. */
typedef struct {
    int first,seat,alpha;
    float step,walking,reach;
    unsigned shown,place,left,length;
    Color previous[MAX_H][MAX_W];
} Perspective;
enum { MARCH_FPS=24, MARCH_COUNT=180*MARCH_FPS };
typedef struct {
    int inside,show,door,upper,guide,mirror,washer;
    float open,x,z,yaw,pitch,zoom,prompt,down_x,down_z;
    float light[2][3],reveal;
    SDL_RWops *reel;
    Uint32 offsets[MARCH_COUNT+1];
    Uint8 *jpeg,*pixels;
    int frame;
} Creamery;
typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    Uint32 id,last;
    int help,map,muted,array,dry,standalone,quality,initial_quality;
    Uint8 keys[SDL_NUM_SCANCODES];
    Walker player;
    Score score;
    East east;
    Weather weather;
    Orbit orbit;
    Perspective view;
    Creamery creamery;
    Quay quay;
    MarketSpace space;
    unsigned knocks,journey;
    Atlas art[ART_COUNT];
    int avatar,quiet_tiles;
    unsigned seed;
    Materials materials;
    float cx,cz,cy,s,c,tilt,level,focal;
    float time,heading,radius,lift;
    int w,h,mirror,local;
    float ox,oz,ls,lc,bx,bz;
    Color rgb[MAX_H][MAX_W];
    float inv[MAX_H][MAX_W];
    Color reflection[MAX_H/2][MAX_W/2];
} Market;
static Market *city;
/* The ears stay on the player, never at the end of the camera boom.
   A wall lifting the camera or a cut to the stall cannot pan the mix. */
static float listener_yaw(const Market *m)
{
    return remainderf(m->player.angle+m->orbit.yaw,6.28318531f);
}
#include "market_acoustics.inc"
#include "market_tiles.inc"
#include "market_import.inc"
#include "market_capture.inc"
#include "market_monitor.inc"
#include "market_audio.inc"
static Color mix(Color a,Color b,int k)
{
    unsigned rb=0xff00ff,g=0x00ff00;
    return ((((a&rb)*(256-k)+(b&rb)*k)>>8)&rb) |
           ((((a&g)*(256-k)+(b&g)*k)>>8)&g);
}
static Color add_light(Color c,int r,int g,int b)
{
    unsigned red=SDL_min(255,(int)(c>>16)+r);
    unsigned green=SDL_min(255,(int)((c>>8)&255)+g);
    unsigned blue=SDL_min(255,(int)(c&255)+b);
    return (red<<16)|(green<<8)|blue;
}
static unsigned pattern(unsigned i)
{
    i^=i>>16;i*=0x7feb352du;i^=i>>15;i*=0x846ca68bu;return i^(i>>16);
}
static void model(Market *m,float x,float z,float yaw)
{
    m->local=1;m->ox=x;m->oz=z;m->ls=sinf(yaw);m->lc=cosf(yaw);
    m->bx=(m->cx-x)*m->lc-(m->cz-z)*m->ls;
    m->bz=(m->cx-x)*m->ls+(m->cz-z)*m->lc;
}
static void world(Market *m)
{
    m->local=0;m->bx=m->cx;m->bz=m->cz;
}
static Vec eye(Market *m,Vec p)
{
    float x=p.x-m->cx,z=p.z-m->cz;
    if(m->local){
        x=m->ox-m->cx+p.x*m->lc+p.z*m->ls;
        z=m->oz-m->cz-p.x*m->ls+p.z*m->lc;
    }
    float u=x*m->s+z*m->c,y=(m->mirror?-p.y:p.y)-m->cy;
    return (Vec){x*m->c-z*m->s,y*m->level+u*m->tilt,u*m->level-y*m->tilt};
}
typedef struct { float u,v; } UV;
enum { FACADE_GLASS, FACTORY, SHOP, SHUTTER, SPEAKERS, PANEL, ASPHALT, CONCRETE,
       REELS, PIPEWORK, PANES, VELVET, MARCH_SCREEN };
static int wall_atlas(int tile)
{
    return tile<4?FACADES:tile<8?SURFACE:INTERIORS;
}
static Color sample_wall(const Market *m,int tile,float u,float v)
{
    if(tile==MARCH_SCREEN){
        if(!m->creamery.pixels)return 0x201f2d;
        int x=(int)(SDL_clamp(u,0.f,1.f)*(MAX_W-1)+.5f);
        int y=(int)(SDL_clamp(v,0.f,1.f)*(MAX_H-1)+.5f);
        const Uint8 *p=m->creamery.pixels+3*(y*MAX_W+x);
        return (p[0]<<16)|(p[1]<<8)|p[2];
    }
    const Atlas *a=&m->art[wall_atlas(tile)];
    int x=(tile&1)*a->cell+3+(int)(SDL_clamp(u,0.f,1.f)*(a->cell-7));
    int y=((tile>>1)&1)*a->cell+3+(int)(SDL_clamp(v,0.f,1.f)*(a->cell-7));
    const Uint8 *p=a->bytes+4*(y*a->w+x);
    return (p[0]<<16)|(p[1]<<8)|p[2];
}
/* Clip in camera space, then interpolate inverse depth and UV divided by
   depth. The same mapping is used in the reflected pass. */
static void polygon(Market *m,Vec a,Vec b,Vec c,Vec d,Color color,int tile)
{
    Vec v[]={eye(m,a),eye(m,b),eye(m,c),eye(m,d)},p[6];
    const UV corner[]={{0,1},{1,1},{1,0},{0,0}};
    UV coord[6];
    if(v[0].z<.15f && v[1].z<.15f && v[2].z<.15f && v[3].z<.15f)return;
    int n=0;
    float top=m->h,bottom=0,x0=m->w,x1=0;
    for(int i=0;i<4;i++){
        int j=(i+3)%4;
        Vec u=v[j],w=v[i];
        if((u.z<.15f)!=(w.z<.15f)){
            float t=(.15f-u.z)/(w.z-u.z);
            coord[n]=(UV){corner[j].u+t*(corner[i].u-corner[j].u),
                          corner[j].v+t*(corner[i].v-corner[j].v)};
            p[n++]=(Vec){u.x+t*(w.x-u.x),u.y+t*(w.y-u.y),.15f};
        }
        if(w.z>=.15f){coord[n]=corner[i];p[n++]=w;}
    }
    if(n<3)return;
    for(int i=0;i<n;i++){
        float q=1/p[i].z;
        coord[i].u*=q;coord[i].v*=q;
        p[i]=(Vec){m->w*.5f+p[i].x*m->focal*q,m->h*.5f-p[i].y*m->focal*q,q};
        x0=fminf(x0,p[i].x);x1=fmaxf(x1,p[i].x);
        if(p[i].y<top)top=p[i].y;
        if(p[i].y>bottom)bottom=p[i].y;
    }
    if(x0>=m->w || x1<=0)return;
    top=fmaxf(0,top);bottom=fminf(m->h,bottom);
    float range=(v[0].z+v[1].z+v[2].z+v[3].z)*.25f;
    if(!m->creamery.inside && !m->quay.inside && range>5)color=mix(color,0xbe94d4,SDL_min(209,(int)((range-5)*5.7f)));
    for(int y=(int)ceilf(top);y<bottom;y++){
        float left=1e9f,right=-1e9f,ql=0,qr=0;
        UV l={0},r={0};
        for(int i=0,j=n-1;i<n;j=i++){
            Vec u=p[i],w=p[j];
            if((u.y>y)==(w.y>y))continue;
            float t=(y-u.y)/(w.y-u.y),x=u.x+t*(w.x-u.x),q=u.z+t*(w.z-u.z);
            UV uv={coord[i].u+t*(coord[j].u-coord[i].u),coord[i].v+t*(coord[j].v-coord[i].v)};
            if(x<left){left=x;ql=q;l=uv;}
            if(x>right){right=x;qr=q;r=uv;}
        }
        if(right<=left)continue;
        float dq=(qr-ql)/(right-left);
        int start=SDL_max(0,(int)ceilf(left)),end=SDL_min(m->w,(int)ceilf(right));
        float q=ql+(start-left)*dq;
        if(tile<0){
            for(int x=start;x<end;x++,q+=dq)if(q>=m->inv[y][x]){
                m->inv[y][x]=q;m->rgb[y][x]=color;
            }
            continue;
        }
        float du=(r.u-l.u)/(right-left),dv=(r.v-l.v)/(right-left);
        float uu=l.u+(start-left)*du,vv=l.v+(start-left)*dv;
        for(int x=start;x<end;x++,q+=dq,uu+=du,vv+=dv){
            if(q<m->inv[y][x] || q<=0)continue;
            float depth=1/q;
            Color t=sample_wall(m,tile,uu*depth,vv*depth);
            if(tile==PANEL){
                if(color==0x218b8d)t=((t&255)<<16)|(t>>16)|((t>>8)&0xff00);
                else if(color==0xa74276)t=(t&0xffff00)|((t>>16)*3/4);
            }
            int haze=(m->creamery.inside || m->quay.inside)?0:SDL_clamp((int)(depth*6)-25,0,218);
            m->inv[y][x]=q;m->rgb[y][x]=mix(t,0xb88ecf,haze);
        }
    }
}
static void face(Market *m,Vec a,Vec b,Vec c,Vec d,Color color)
{
    polygon(m,a,b,c,d,color,-1);
}
static void mural(Market *m,float x,float z,float dx,float dz,float y,float h,int tile,Color tint)
{
    if(!m->art[wall_atlas(tile)].bytes)return;
    polygon(m,(Vec){x,y,z},(Vec){x+dx,y,z+dz},(Vec){x+dx,y+h,z+dz},
           (Vec){x,y+h,z},tint,tile);
}
static void box(Market *m,float x,float y,float z,float width,float h,float depth,Color col)
{
    float l=x-width*.5f,r=x+width*.5f,f=z-depth*.5f,b=z+depth*.5f,t=y+h;
    if(m->bz<f)face(m,(Vec){l,y,f},(Vec){r,y,f},(Vec){r,t,f},(Vec){l,t,f},col);
    if(m->bz>b)face(m,(Vec){l,y,b},(Vec){r,y,b},(Vec){r,t,b},(Vec){l,t,b},mix(col,INK,40));
    if(m->bx<l || m->bx>r){
        float u=m->bx<l?l:r;
        face(m,(Vec){u,y,f},(Vec){u,y,b},(Vec){u,t,b},(Vec){u,t,f},mix(col,INK,72));
    }
    float height=m->mirror?-m->cy:m->cy;
    if(height>t || height<y){
        float u=height>t?t:y;
        face(m,(Vec){l,u,f},(Vec){r,u,f},(Vec){r,u,b},(Vec){l,u,b},height>t?mix(col,0xffbec6,44):INK);
    }
}
static void fill(Market *m,int x,int y,int w,int h,Color c)
{
    int end=SDL_min(m->w,x+w),bottom=SDL_min(m->h,y+h);
    for(int j=SDL_max(0,y);j<bottom;j++)
        for(int i=SDL_max(0,x);i<end;i++)m->rgb[j][i]=c;
}
#include "market_art.inc"
#include "market_quay_save.inc"
#include "market_creamery_video.inc"
#include "market_models.inc"
#include "market_districts.inc"
#include "market_east_street.inc"
#include "market_street.inc"
#include "market_rooms.inc"
#include "market_creamery_space.inc"
#include "market_quay_space.inc"
#include "market_sounding_sticks.inc"
#include "market_quay_flock.inc"
#include "market_quay_houses.inc"
#include "market_view.inc"
#include "market_perspective.inc"
static void score_map(Market *m);
#include "market_hud.inc"

static void release_orbit(Market *m);
#include "market_chapter.inc"
#include "market_canvas.inc"
#include "market_east_ui.inc"
#include "market_weather_ui.inc"
#include "market_creamery_ui.inc"
#include "market_quay_ui.inc"

static void paint(Market *m)
{
    if(m->quay.inside){quay_paint(m);return;}
    if(m->creamery.inside){creamery_paint(m);return;}
    camera(m);
    /* Let the eye follow the tower down to the door on the approach. */
    if(m->creamery.reveal>0 && creamery_on_foot(m)){
        float a=m->creamery.reveal*.455f;
        float pitch=atan2f(m->tilt,m->level)-a;
        m->tilt=sinf(pitch);m->level=cosf(pitch);
    }
    int w=widths[m->quality];
    if(m->east.page==EAST_FLOOR){viewport(m,w,0);east_floor(m);return;}
    if(m->score.page==LOOM){viewport(m,w,0);score_overlay(m);return;}
    if(m->player.room){
        viewport(m,w,0);
        interior(m);
        chapter_props(m);finish(m);chapter_hud(m);east_hud(m);weather_hud(m);
        return;
    }
    if(m->quality!=LITE){
        /* Reflect real geometry into a reduced target, then distort the
           projection in world space. Both passes reuse the depth buffer. */
        viewport(m,w/(m->quality==HIGH?2:3),1);
        skyline(m);scene(m);
        for(int y=0;y<m->h;y++)memcpy(m->reflection[y],m->rgb[y],m->w*sizeof(Color));
    }
    viewport(m,w,0);
    skyline(m);sky_bolt(m);pavement(m);scene(m);
    chapter_props(m);finish(m);
    if(creamery_street_hud(m) || quay_street_hud(m))return;
    chapter_hud(m);east_hud(m);weather_hud(m);
}
int market_active(void){return city!=NULL;}

static void preference(Market *m,int save);
static void release_orbit(Market *m)
{
    /* Relative mode is process-wide in SDL2. Only undo our own grab. */
    if(m->orbit.relative)SDL_SetRelativeMouseMode(SDL_FALSE);
    m->orbit.relative=m->orbit.dragging=0;
}
static void center_view(Market *m)
{
    release_orbit(m);
    m->orbit=(Orbit){0};
    m->heading=m->player.angle;
}
static void threshold(Market *m)
{
    center_view(m);
    m->view.seat=0;m->view.walking=0;m->view.reach=-1;
    m->creamery.reveal=0;
    m->radius=m->lift=0;
    memset(m->keys,0,sizeof m->keys);
    m->materials.notice[0]=0;
}
static int orbit_event(Market *m,const SDL_Event *e)
{
    Orbit *o=&m->orbit;
    int paused=m->score.page || m->help || m->map || m->player.talk || m->materials.picking;
    switch(e->type){
    case SDL_MOUSEBUTTONDOWN:
        if(e->button.windowID!=m->id)return 0;
        if(paused)return 1;
        if(e->button.button==SDL_BUTTON_MIDDLE)center_view(m);
        if(e->button.button==SDL_BUTTON_RIGHT && !o->dragging){
            o->dragging=1;
            /* Ordinary drag still works on backends without raw input. */
            if(SDL_GetKeyboardFocus()==m->window && !SDL_GetRelativeMouseMode())
                o->relative=SDL_SetRelativeMouseMode(SDL_TRUE)==0;
        }
        return 1;
    case SDL_MOUSEBUTTONUP:
        if(e->button.windowID!=m->id)return 0;
        if(e->button.button==SDL_BUTTON_RIGHT)release_orbit(m);
        return 1;
    case SDL_MOUSEMOTION:
        if(e->motion.windowID!=m->id)return 0;
        if(o->dragging && !(e->motion.state&SDL_BUTTON_RMASK))release_orbit(m);
        if(o->dragging && !paused){
            o->yaw=remainderf(o->yaw+e->motion.xrel*.0055f,6.28318531f);
            o->pitch=SDL_clamp(o->pitch+e->motion.yrel*.0035f,m->view.first?-.98f:-.15f,m->view.first?.98f:.60f);
        }
        return 1;
    case SDL_MOUSEWHEEL:
        if(e->wheel.windowID!=m->id)return 0;
        if(!paused){
            float direction=e->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-1.f:1.f;
            o->zoom=SDL_clamp(o->zoom-direction*e->wheel.y*.075f,-.14f,.50f);
        }
        return 1;
    default:return 0;
    }
}
void market_close(void)
{
    if(!city)return;
    release_orbit(city);
    if(city->weather.started)weather_io(&city->weather,&city->player,1);
    stop_take(city);
    publish_pose(NULL);
    quay_memory(city,1);quay_swap(NULL);stbi_image_free(city->quay.horizon.bytes);
    creamery_audio_free();
    creamery_video_free(&city->creamery);
    atomic_store(&device_rate,0);
    finish_read(&city->materials,1);
    clear_entries(&city->materials.folders);
    swap_bank(NULL);
    free_album(city->score.album);
    free_art(city);
    if(city->quality!=city->initial_quality)preference(city,1);
    if(city->texture)SDL_DestroyTexture(city->texture);
    if(city->renderer)SDL_DestroyRenderer(city->renderer);
    if(city->window)SDL_DestroyWindow(city->window);
    free(city);city=NULL;
}
/* The two hosts share just this visual preference, separate from projects.
   A read-only profile can still change quality for the current window. */
static void preference(Market *m,int save)
{
    char *dir=SDL_GetPrefPath("TapeSister","LowMarket");
    if(!dir)return;
    char *path=NULL;
    if(SDL_asprintf(&path,"%sgraphics.txt",dir)>0){
        FILE *f=fopen(path,save?"w":"r");
        if(f){
            if(save)fprintf(f,"%s\n",graphics_names[m->quality]);
            else{
                char name[16];
                if(fscanf(f,"%15s",name)==1)
                    for(int i=0;i<PRESETS;i++)if(!strcmp(name,graphics_names[i]))m->quality=i;
            }
            fclose(f);
        }
        SDL_free(path);
    }
    SDL_free(dir);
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
    m->window=SDL_CreateWindow("Sestra / Low Market",SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,960,540,SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI);
    if(m->window){
        m->renderer=SDL_CreateRenderer(m->window,-1,SDL_RENDERER_ACCELERATED);
        if(!m->renderer)m->renderer=SDL_CreateRenderer(m->window,-1,SDL_RENDERER_SOFTWARE);
    }
    if(m->renderer){
        SDL_RenderSetLogicalSize(m->renderer,W,H);
        m->texture=SDL_CreateTexture(m->renderer,SDL_PIXELFORMAT_RGB888,
                    SDL_TEXTUREACCESS_STREAMING,MAX_W,MAX_H);
    }
    if(!m->texture){market_close();return 0;}
    SDL_SetTextureScaleMode(m->texture,SDL_ScaleModeLinear);
    reset_market(&m->player);
    m->quality=STANDARD;
    load_art(m);
    m->seed=(unsigned)SDL_GetPerformanceCounter();
    populate(m);
    east_load(&m->east,&m->player);
    weather_io(&m->weather,&m->player,0);m->weather.started=1;
    perspective_io(m,0);
    preference(m,0);m->initial_quality=m->quality;
    m->id=SDL_GetWindowID(m->window);
    m->score.album=load_album();
    if(m->score.album){
        m->score.page=SLEEVE;
        m->score.selected=-1;
        m->score.cue=1;
        progress_io(&m->score,0);
    }
    quay_load(m);
    creamery_video_load(&m->creamery);
    if(m->creamery.reel)creamery_audio_load();
    publish_pose(m);
    m->last=SDL_GetTicks()-34;
    return 1;
}
int market_open_with_materials(MarketProvider provider,void *owner)
{
    if(!market_open())return 0;
    city->materials.provider=provider;city->materials.owner=owner;
    return 1;
}
int market_open_standalone(void)
{
    if(!market_open())return 0;
    city->standalone=1;
    return 1;
}
#include "market_east_input.inc"
#include "market_weather_input.inc"
#include "market_creamery.inc"
#include "market_quay_input.inc"
#include "market_view_switch.inc"
static void patch_station(Market *m,int remote)
{
    Walker *p=&m->player;
    int id=remote>=0?remote:near_station(p);
    char message[40];
    if(id>=0){
        int tile=next_patch(p,id);
        if(remote<0 && fabsf(p->speed)>.55f)notify_source(&m->materials,"SHIFT  BRAKE TO PATCH");
        else if(!tile){
            snprintf(message,sizeof message,"FIND %s OR %s",
                objects[stations[id].pair[0]].name,objects[stations[id].pair[1]].name);
            notify_source(&m->materials,message);
        }else if(tile==p->patch[id])notify_source(&m->materials,"FIND THE SECOND TILE TO SWITCH");
        else{
            p->patch[id]=tile;
            snprintf(message,sizeof message,"%s LIVE  /  %s",stations[id].name,objects[tile-1].name);
            notify_source(&m->materials,message);
        }
    }else if(in_court(p) && linked(p)==RELAYS){
        p->solo=(p->solo+1)%(RELAYS+1);
    }else notify_source(&m->materials,"TAB  FIND A RELAY");
}
int market_event(const SDL_Event *e)
{
    Market *m=city;
    if(!m)return 0;
    if(e->type==SDL_WINDOWEVENT && e->window.windowID==m->id){
        switch(e->window.event){
        case SDL_WINDOWEVENT_CLOSE:market_close();break;
        case SDL_WINDOWEVENT_HIDDEN:case SDL_WINDOWEVENT_MINIMIZED:
        case SDL_WINDOWEVENT_FOCUS_LOST:
            m->weather.changed=0;m->score.drag=0;release_orbit(m);memset(m->keys,0,sizeof m->keys);break;
        }
        return 1;
    }
    if(view_event(m,e))return 1;
    if(m->creamery.inside)return creamery_event(m,e);
    if(m->quay.inside)return quay_event(m,e);
    if(quay_street_event(m,e))return 1;
    if(creamery_street_event(m,e))return 1;
    if(weather_event(m,e) || east_event(m,e) || score_event(m,e) || orbit_event(m,e))return 1;
    Materials *a=&m->materials;
    if(e->type==SDL_DROPFILE && e->drop.windowID==m->id){
        start_read(a,e->drop.file);SDL_free(e->drop.file);return 1;
    }
    if((e->type!=SDL_KEYDOWN && e->type!=SDL_KEYUP) || e->key.windowID!=m->id)return 0;
    int k=e->key.keysym.scancode;
    if(m->player.talk>=2 && e->type==SDL_KEYDOWN &&
       (k==SDL_SCANCODE_E || k==SDL_SCANCODE_RETURN || k==SDL_SCANCODE_ESCAPE ||
        k==SDL_SCANCODE_LEFT || k==SDL_SCANCODE_RIGHT)){
        if(e->key.repeat)return 1;
        Walker *p=&m->player;
        if(k==SDL_SCANCODE_LEFT || k==SDL_SCANCODE_RIGHT){
            int n=p->talk==2?3:2;
            p->option=(p->option+(k==SDL_SCANCODE_LEFT?n-1:1))%n;
        }else{
            if(k!=SDL_SCANCODE_ESCAPE)discover(m,p->room-1,p->talk-1);
            choose(p,k!=SDL_SCANCODE_ESCAPE);
        }
        return 1;
    }
    if(m->player.talk==1 && e->type==SDL_KEYDOWN &&
       (k==SDL_SCANCODE_E || k==SDL_SCANCODE_ESCAPE)){
        if(!e->key.repeat){
            if(k==SDL_SCANCODE_E)take_gift(&m->player);
            m->player.talk=0;
        }
        return 1;
    }
    if(a->picking && e->type==SDL_KEYDOWN && picker_key(a,k,e->key.repeat))return 1;
    if(k==SDL_SCANCODE_K && m->player.room){
        if(e->type==SDL_KEYDOWN && !e->key.repeat && !m->map && !m->help && !a->picking)
            m->knocks++;
        return 1;
    }
    switch(k){
    case SDL_SCANCODE_F2:case SDL_SCANCODE_F3:
        if(e->type==SDL_KEYDOWN && !e->key.repeat){
            if(k==SDL_SCANCODE_F3)open_takes(m);
            else if(take_writer)stop_take(m);
            else start_take(m);
        }
        return 1;
    case SDL_SCANCODE_T:if(!a->provider)return 0;break;
    case SDL_SCANCODE_F:case SDL_SCANCODE_PAGEUP:case SDL_SCANCODE_PAGEDOWN:
    case SDL_SCANCODE_L:case SDL_SCANCODE_RETURN:
        if(k!=SDL_SCANCODE_F && !a->picking)return 0;
        break;
    case SDL_SCANCODE_W:case SDL_SCANCODE_S:case SDL_SCANCODE_A:case SDL_SCANCODE_D:
    case SDL_SCANCODE_UP:case SDL_SCANCODE_DOWN:case SDL_SCANCODE_LEFT:case SDL_SCANCODE_RIGHT:
    case SDL_SCANCODE_LSHIFT:case SDL_SCANCODE_RSHIFT:case SDL_SCANCODE_ESCAPE:
    case SDL_SCANCODE_1:case SDL_SCANCODE_2:case SDL_SCANCODE_3:
    case SDL_SCANCODE_4:case SDL_SCANCODE_5:case SDL_SCANCODE_6:
    case SDL_SCANCODE_7:case SDL_SCANCODE_8:case SDL_SCANCODE_9:
    case SDL_SCANCODE_C:case SDL_SCANCODE_G:case SDL_SCANCODE_E:case SDL_SCANCODE_V:
    case SDL_SCANCODE_Q:case SDL_SCANCODE_N:case SDL_SCANCODE_O:
    case SDL_SCANCODE_M:case SDL_SCANCODE_B:
    case SDL_SCANCODE_TAB:case SDL_SCANCODE_J:case SDL_SCANCODE_X:
    case SDL_SCANCODE_R:case SDL_SCANCODE_H:case SDL_SCANCODE_P:break;
    default:return 0; /* Keep TapeSister transport and panic available. */
    }
    m->keys[k]=e->type==SDL_KEYDOWN;
    int audition=m->player.talk>=2 && (k==SDL_SCANCODE_V || k==SDL_SCANCODE_O || k==SDL_SCANCODE_M);
    if(a->picking || (m->player.talk && !audition)){m->keys[k]=0;return 1;}
    if(!m->keys[k] || e->key.repeat)return 1;
    if(k==SDL_SCANCODE_TAB || (m->map && k==SDL_SCANCODE_ESCAPE)){
        release_orbit(m);memset(m->keys,0,sizeof m->keys);
        m->map=!m->map;m->help=0;
        return 1;
    }
    if(m->map && k!=SDL_SCANCODE_F2 && k!=SDL_SCANCODE_F3){
        memset(m->keys,0,sizeof m->keys);
        if(k>=SDL_SCANCODE_7 && k<=SDL_SCANCODE_9){
            m->map=0;
            if(m->player.driver)notify_source(a,"STEP OUT OF THE VAN FIRST");
            else if(go_to_door(&m->player,k-SDL_SCANCODE_7)){m->journey++;threshold(m);}
            else notify_source(a,"DOOR BLOCKED  /  MOVE THE VAN");
            return 1;
        }
        if(k!=SDL_SCANCODE_J && k!=SDL_SCANCODE_P)return 1;
        m->map=0;
    }
    /* Look around without redirecting a held stride. Starting a new move
       after releasing the button takes the direction visible on screen. */
    if(!m->help && !m->player.driver && !m->orbit.dragging &&
       (k==SDL_SCANCODE_W || k==SDL_SCANCODE_S || k==SDL_SCANCODE_UP ||
        k==SDL_SCANCODE_DOWN || k==SDL_SCANCODE_A || k==SDL_SCANCODE_D)){
        m->player.angle=listener_yaw(m);
        m->orbit.yaw=0;
    }
    if(k==SDL_SCANCODE_F){release_orbit(m);picker_open(m);}
    if(k==SDL_SCANCODE_T)use_project(a);
    if(k>=SDL_SCANCODE_1 && k<=SDL_SCANCODE_3)m->muted^=1<<(k-SDL_SCANCODE_1);
    if(k==SDL_SCANCODE_N && !a->worker){
        populate(m);
        notify_source(a,"SIX NEW SOUNDS");
    }
    if(k==SDL_SCANCODE_O)m->quiet_tiles^=1;
    if(k==SDL_SCANCODE_M){
        m->quiet_tiles=!(m->muted==7 && m->quiet_tiles);
        m->muted=m->quiet_tiles?7:0;
    }
    if(k==SDL_SCANCODE_B && !m->standalone)m->array^=1;
    if(k==SDL_SCANCODE_V)m->dry=!m->dry;
    if(k==SDL_SCANCODE_H){release_orbit(m);m->help=!m->help;}
    if(k==SDL_SCANCODE_C && !m->player.driver)m->avatar=(m->avatar+1)%3;
    if(k==SDL_SCANCODE_G){
        m->quality=(m->quality+1)%PRESETS;
    }
    if(k==SDL_SCANCODE_R){
        m->weather.playing=0;
        int pace=m->player.pace,clock=m->player.clock;
        reset_market(&m->player);center_view(m);m->radius=m->lift=0;
        m->player.pace=pace;m->player.clock=clock;
        for(int i=0;i<6;i++)if(m->east.save.loaded&(1<<i))east_dock(&m->player,i);
    }
    if(k==SDL_SCANCODE_E && !m->help){
        int before=m->player.driver,room=m->player.room;
        if(!score_pickup(m))interact(&m->player);
        if(room!=m->player.room)threshold(m);
        if(m->player.driver!=before)center_view(m);
        if(m->player.talk){release_orbit(m);memset(m->keys,0,sizeof m->keys);}
    }
    if(k==SDL_SCANCODE_Q && !m->help && !m->player.driver){
        if(!move_tile(&m->player))notify_source(a,"STEP INTO OPEN SPACE");
    }
    if(k==SDL_SCANCODE_X && !m->help && !m->player.room)patch_station(m,-1);
    if(k>=SDL_SCANCODE_4 && k<=SDL_SCANCODE_6 && !m->help && in_court(&m->player)
       && linked(&m->player)==RELAYS)patch_station(m,k-SDL_SCANCODE_4);
    if(k==SDL_SCANCODE_P || k==SDL_SCANCODE_J){
        tour(&m->player,k==SDL_SCANCODE_P?MARKET_TOUR:CITY_TOUR);
        if(m->player.auto_walk){center_view(m);m->radius=m->lift=0;}
        m->help=0;
    }
    if(k==SDL_SCANCODE_ESCAPE){
        if(m->help)m->help=0;
        else if(m->orbit.dragging)release_orbit(m);
        else if(m->player.room){visit_door(&m->player,-1);threshold(m);}
        else market_close();
    }
    return 1;
}
unsigned market_service(unsigned interval)
{
    Market *m=city;
    if(!m)return interval;
    if(take_writer && (atomic_load(&rate_change) ||
       ts_performance_recorder_state(&take)==TS_PERFORMANCE_FILE_FAILED))stop_take(m);
    finish_read(&m->materials,0);
    Uint32 now=SDL_GetTicks(),ms=now-m->last;
    if(SDL_GetWindowFlags(m->window)&(SDL_WINDOW_MINIMIZED|SDL_WINDOW_HIDDEN)){
        m->last=now;return interval;
    }
    unsigned period=(m->quay.inside || m->creamery.inside)?16u:33u;
    if(ms<period)return SDL_min(interval,period-ms);
    m->last=now;
    const Uint8 *k=m->keys;
    int f=(k[SDL_SCANCODE_W]||k[SDL_SCANCODE_UP])-(k[SDL_SCANCODE_S]||k[SDL_SCANCODE_DOWN]);
    int side=k[SDL_SCANCODE_D]-k[SDL_SCANCODE_A];
    int turn=k[SDL_SCANCODE_RIGHT]-k[SDL_SCANCODE_LEFT];
    int run=movement_modifier(m);
    int remaining=SDL_min(ms,100u);
    while(!m->help && !m->map && !m->materials.picking && remaining>0){
        int step=SDL_min(remaining,12);
        weather_tick(m,step*.001f);
        if(m->creamery.inside)creamery_walk(m,step*.001f);
        else if(m->quay.inside)quay_walk(m,step*.001f);
        else if(!m->player.talk && !m->score.page && !m->east.page && !m->weather.page){
            walk(&m->player,step*.001f,f,side,turn,run);
            creamery_approach(m,step*.001f,f);
            if(!m->creamery.inside)quay_approach(m,step*.001f,f);
        }
        m->east.flash=fmaxf(0,m->east.flash-step*.001f);
        m->score.until=fmaxf(0,m->score.until-step*.001f);
        m->time=fmodf(m->time+step*.001f,630.f);
        remaining-=step;
    }
    if(m->player.room || !in_court(&m->player))m->east.show=0;
    publish_pose(m);
    view_paint(m,ms);
    SDL_Rect area={0,0,m->w,m->h};
    SDL_UpdateTexture(m->texture,&area,m->rgb,MAX_W*sizeof(Color));
    SDL_RenderClear(m->renderer);
    SDL_RenderCopy(m->renderer,m->texture,&area,NULL);
    SDL_RenderPresent(m->renderer);
    if(m->creamery.inside || m->quay.inside){
        unsigned elapsed=SDL_GetTicks()-now;
        return SDL_min(interval,elapsed<period?period-elapsed:1u);
    }
    return SDL_min(interval,period);
}
