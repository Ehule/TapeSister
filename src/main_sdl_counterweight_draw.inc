/* Native, fixed-pixel interface. The artwork contains no UI or game state.
   Piece placement, floor tilt and picking share one board projection. */
enum {
    CW_EXIT,CW_AUTO,CW_SPEED,CW_PLAY,CW_REC,CW_LESS,CW_MORE,CW_RES,CW_LEVEL,
    CW_FLOOR,CW_KEY,CW_SCALE,CW_TILE,CW_LINK,CW_UNDO,CW_NEXT,CW_DROP,CW_HELP,
    CW_MOSAIC,CW_MATCH,CW_HITS,CW_TONE,CW_DRIVE,CW_ACTOR,CW_TIMER,CW_LOCK,CW_GRID,
    CW_CAMPAIGN,CW_HINT,CW_RESCUE,CW_ENTER_ENDLESS,CW_ENTER_SHAPES,CW_ECHO,CW_ENTER_ADVENTURE,
    CW_TURN,CW_SPIN,CW_GRAVITY,CW_PANEL,CW_DISMISS,CW_FLOOR_OCT,CW_FM_OCT,CW_BLEND,CW_BPM,CW_FADE,CW_PIN,
    CW_BIND_MAT,CW_BIND,CW_STORE,CW_BANK_OPEN,CW_SCORE_OPEN,
    CW_SOURCE,CW_ROLL,CW_FROM_LIBRARY,CW_EVOLVE,CW_PICK_MAT,CW_BANK_LOCK,CW_NEW_PARENT,CW_VARY,
    CW_REPLACE_TILE,CW_REPLACE_CARD,CW_KEEP,CW_KEEP_CARD,CW_POPULATE,CW_LEVEL_BANK,CW_ROUTE,CW_INPUT_BALANCE,
    CW_SCORE_RECORD,CW_SCORE_REPLAY,CW_SCORE_LOOP,CW_SCORE_SAVE,
    CW_SCORE_PAIR,CW_SCORE_PREV,CW_SCORE_NEXT,CW_SCORE_BRANCH,CW_SCORE_BANK,
    CW_SOUND_LINKS,CW_BANK_LINKS,CW_LINK_SOUNDS,CW_LINK_PIECES,CW_LINK_GROUPS,
    CW_LINK_POOL,CW_LINK_ROLL,CW_LINK_AUTO,CW_LINK_MANAGE,CW_CONTROLS,
    CW_CANCEL_RESET=CW_CONTROLS,CW_CONFIRM_RESET,CW_BUTTONS,CW_MATERIAL_CHOSEN
};
static const SDL_Rect cw_rect[CW_BUTTONS]={
    {18,12,161,34},{502,12,150,34},{659,12,80,34},{757,12,85,34},{947,12,87,34},
    {1085,327,32,32},{1218,327,32,32},{998,447,252,24},{998,498,252,24},
    {997,535,254,35},{997,576,82,34},{1086,576,165,34},{997,616,118,32},{1122,616,129,32},
    {176,672,108,34},{294,672,172,34},{476,672,92,34},{958,672,50,34},{1030,672,232,34},
    {18,672,148,34},{578,672,184,34},{772,672,176,34},{1104,66,150,27},
    {670,612,118,33},{750,72,205,56},{796,612,159,33},{550,612,112,33},
    {381,612,161,33},{197,12,120,34},{328,12,138,34},
    {19,72,120,33},{145,72,105,33},{256,72,105,33},{367,72,161,33},
    {535,72,98,33},{639,72,105,33},{750,72,156,33},
    {998,388,118,32},{733,95,88,29},{150,137,309,36},{488,137,332,36},
    {420,187,371,37},{610,242,210,35},{150,242,210,35},{380,242,210,35},
    {371,458,199,35},{592,458,228,35},{631,535,189,33},{150,535,205,33},{371,535,247,33},
    {150,138,154,34},{315,138,151,34},{477,138,162,34},{650,138,170,34},
    {150,311,215,34},{377,311,138,34},{526,311,154,34},{691,311,129,34},
    {150,358,326,34},{489,358,331,34},{150,457,205,34},{366,457,205,34},{582,457,238,34},{150,498,211,30},{150,535,211,33},{371,535,247,33},
    {150,187,215,37},{378,187,216,37},{607,187,213,37},{150,535,205,33},
    {150,278,215,36},{150,362,152,36},{313,362,152,36},{477,362,343,36},{607,278,213,36},
    {150,458,205,35},{549,95,171,29},
    {150,137,215,36},{378,137,215,36},{606,137,215,36},
    {150,217,215,36},{378,217,215,36},{606,217,215,36},{605,535,216,33},
    {294,367,184,42},{498,367,184,42}
};
enum { CW_INK=0x120f19,CW_WHITE=0xe8ddef,CW_MINT=0x85ded0,CW_SILVER=0xbfaccc,
       CW_AMBER=0xffb56d,CW_EDGE=0x584960,CW_RED=0xff7377 };
static SDL_Rect cw_control_rect(int id)
{
    SDL_Rect r=cw_rect[id];
    /* Plain Warehouse has no drop clock. Keep the high edge of the plate clear. */
    if((id==CW_TURN || id==CW_SPIN) && cw.game.match &&
       cw.game.board.goals && !cw.game.board.advanced){
        r.x+=211;r.y=64;
    }
    return r;
}

static int cw_hit(int x,int y)
{
    SDL_Point p={x,y};
    if(cw.rescue_at){
        if(SDL_PointInRect(&p,&cw_rect[CW_CANCEL_RESET]))return CW_CANCEL_RESET;
        if(SDL_PointInRect(&p,&cw_rect[CW_CONFIRM_RESET]))return CW_CONFIRM_RESET;
        return -1;
    }
    if(cw.game.match && cw.game.board.form && !cw.panel && x>=750 && x<955 && y>=72){
        int rows=0;
        for(int j=0;j<4;j++)rows=SDL_max(rows,1+cw.game.board.footprint[j]/8);
        if(y<149+40*rows)return CW_GRID;
    }
    for(int i=0;i<(cw.panel?CW_CONTROLS:CW_DISMISS);i++){
        if(i>=CW_TURN && i<=CW_GRAVITY && (cw.score.home || cw.help || cw.panel || cw.flight ||
           (i==CW_GRAVITY && !ts_cw_free_deck(&cw.game))))continue;
        if((i==CW_HINT || i==CW_RESCUE) && (cw.panel || cw.help))continue;
        if(i==CW_CAMPAIGN && cw.until)continue;
        if(i==CW_TIMER && (ts_cw_fixed_loads(&cw.game.board) || (!cw.grid && ts_cw_open(&cw.game))))continue;
        if((i==CW_TIMER || i==CW_HINT || i==CW_RESCUE) && (!cw.game.match || cw.score.home))continue;
        if(i==CW_ECHO && (cw.game.match || cw.score.home || cw.panel || cw.help ||
           ts_cw_fixed_loads(&cw.game.board) || cw.game.board.pending))continue;
        if((i==CW_ENTER_ENDLESS || i==CW_ENTER_SHAPES || i==CW_ENTER_ADVENTURE) && (cw.game.match || cw.panel))continue;
        if(cw.panel && i<CW_DISMISS && i!=CW_EXIT && i!=CW_PLAY && i!=CW_REC && i!=CW_PANEL)continue;
        if(i>=CW_SOUND_LINKS){
            int panel=i==CW_SOUND_LINKS?1:i==CW_BANK_LINKS?2:4;
            if(cw.panel==panel && SDL_PointInRect(&p,&cw_rect[i]))return i;
            continue;
        }
        if(cw.panel==4 && i>CW_DISMISS)continue;
        if(cw.panel==1 && i>=CW_SOURCE)continue;
        if(cw.panel==2 && i>=CW_SCORE_RECORD)continue;
        if((i==CW_SCORE_SAVE && !cw.score.unsaved) || (i==CW_SCORE_RECORD && cw.score.home) ||
           (i==CW_SCORE_REPLAY && cw.score.recording))continue;
        if(i>=CW_SCORE_PAIR && i<=CW_SCORE_BANK &&
           (cw.panel!=3 || cw.score.recording || cw.score.home || cw.score.unsaved ||
            (i!=CW_SCORE_PAIR && !cw.score.has_bank)))continue;
        if(cw.panel==3 && i>=CW_FLOOR_OCT && i<CW_SCORE_RECORD)continue;
        if(cw.panel==2 && i>=CW_FLOOR_OCT && i<CW_SOURCE && i!=CW_STORE)continue;
        if((i==CW_STORE || i==CW_ROUTE || i==CW_INPUT_BALANCE) && !cw.track.id)continue;
        SDL_Rect r=cw_control_rect(i);
        if(SDL_PointInRect(&p,&r))return i;
    }
    if(cw.panel==2 && x>=150 && x<822 && y>=187 && y<301){
        cw.material=(y-187)/38*4+(x-150)/168;
        return CW_MATERIAL_CHOSEN;
    }
    return -1;
}
static int cw_direction(int k,int *x,int *y)
{
    *x=(k==SDLK_RIGHT || k==SDLK_d)-(k==SDLK_LEFT || k==SDLK_a);
    *y=(k==SDLK_DOWN || k==SDLK_s)-(k==SDLK_UP || k==SDLK_w);
    return *x || *y;
}
static void cw_color(int c,int alpha)
{SDL_SetRenderDrawColor(cw.r,c>>16,c>>8,c,alpha);}
static void cw_box(int x,int y,int w,int h,int c)
{cw_color(c,255);SDL_RenderFillRect(cw.r,&(SDL_Rect){x,y,w,h});}
static void cw_text(int x,int y,const char *s,int c)
{credits_text(cw.r,x,y,s,c>>16,c>>8,c,2);}
static void cw_center(int x,int y,const char *s,int c)
{cw_text(x-6*(int)strlen(s),y,s,c);}
/* Keep the native bitmap edges crisp at 10px instead of resampling a 14px label. */
static void cw_caption(int x,int y,const char *s,int c)
{
    static const int cols[]={0,2,3,5,6,8},rows[]={0,2,3,4,6,7,8,10};
    cw_color(c,255);
    for(;*s;s++,x+=10){
        const char *glyph=ts_ui_glyph((char)toupper((unsigned char)*s));
        for(int v=0;v<7;v++)for(int u=0;u<5;u++)if(glyph[5*v+u]=='1')
            SDL_RenderFillRect(cw.r,&(SDL_Rect){x+cols[u],y+rows[v],cols[u+1]-cols[u],rows[v+1]-rows[v]});
    }
}

static void cw_button(int id,const char *s,int active)
{
    if(cw.score.home){
        if(id==CW_AUTO){s="F2 SCORE";active=1;}
        if(id==CW_HINT || id==CW_RESCUE)return;
    }
    SDL_Rect q=cw_control_rect(id);
    int color=active?(id==CW_REC?CW_RED:CW_MINT):CW_EDGE;
    cw_box(q.x,q.y,q.w,q.h,color);
    cw_box(q.x+2,q.y+2,q.w-4,q.h-4,active?(id==CW_REC?0x5f2537:0x25413e):0x2a2232);
    cw_center(q.x+q.w/2,q.y+(q.h-14)/2,s,active?color:CW_WHITE);
}
static void cw_reset_prompt(void)
{
    /* Keep the live meters visible. Centre the question over this deck. */
    cw_color(CW_INK,145);SDL_RenderFillRect(cw.r,&(SDL_Rect){8,58,960,600});
    cw_box(254,282,468,152,CW_EDGE);cw_box(257,285,462,146,CW_INK);
    cw_box(257,285,462,4,CW_AMBER);
    const char *question="No more moves, reset?";
    credits_text(cw.r,488-9*(int)strlen(question),316,question,232,221,239,3);
    cw_button(CW_CANCEL_RESET,"ESC CANCEL",0);
    cw_button(CW_CONFIRM_RESET,"ENTER RESET",1);
}
static void cw_oval(int x,int y,int w,int h,int color,int alpha)
{
    SDL_Point line[81];cw_color(color,alpha);
    for(int i=0;i<=80;i++){
        double angle=i*.07853981634;
        line[i]=(SDL_Point){x+(int)lround(cos(angle)*w),y+(int)lround(sin(angle)*h)};
    }
    SDL_RenderDrawLines(cw.r,line,81);
}
static void cw_disc(int x,int y,int w,int h,int color,int alpha)
{
    cw_color(color,alpha);
    for(int i=-h;i<=h;i++){
        int r=(int)(w*sqrt(1.-(double)i*i/(h*h)));
        SDL_RenderDrawLine(cw.r,x-r,y+i,x+r,y+i);
    }
}
#include "main_sdl_counterweight_plate.inc"
static SDL_Rect cw_bounds(int i,SDL_Point p)
{
    TsCwPiece obj=cw.game.board.piece[i];
    float depth=cw_pose.front*(obj.x-3.5f)+cw_pose.right*(obj.y-3.5f);
    int h=(i?100:98)+(int)lroundf(2.8f*depth);
    return (SDL_Rect){p.x-h/2,p.y-h*79/100,h,h};
}

enum { CW_GX=290, CW_GY=118, CW_CELL=56 };
static void cw_pick(int x,int y)
{
    SDL_Point click={x,y};
    TsCwLayout *a=&cw.game.board;
    if(cw.grid){
        if(x<CW_GX || y<CW_GY)return;
        int col=(x-CW_GX)/CW_CELL,row=(y-CW_GY)/CW_CELL,i=ts_cw_at(a,col,row);
        if(i>=0){
            a->selected=i;
            if(ts_cw_can_stack(a,i,cw.game.drop)){cw.game.x=col;cw.game.y=row;}
        }
        else if(ts_cw_vacant(a,col,row)){cw.game.x=col;cw.game.y=row;}
        return;
    }
    /* The last paint may have belonged to another FX card. */
    cw_pose_update();
    int front=-1,found=-1;
    for(int i=0;i<a->count;i++){
        if(a->cleared&(1u<<i))continue;
        SDL_Point p=cw_site(a->piece[i].x,a->piece[i].y);
        SDL_Rect box=cw_bounds(i,p);
        int hit=a->piece[i].material<CW_PLAYER?
            cw_cube_hit(a->piece[i],ts_cw_units(a,i),click):SDL_PointInRect(&click,&box);
        if(hit && p.y>=front){front=p.y;found=i;}
    }
    if(found>=0){
        a->selected=found;
        if(ts_cw_can_stack(a,found,cw.game.drop)){cw.game.x=a->piece[found].x;cw.game.y=a->piece[found].y;}
        return;
    }
    int best=150;
    for(int j=0;j<8;j++)for(int i=0;i<8;i++){
        SDL_Point p=cw_site(i,j);
        int d=abs(x-p.x)+2*abs(y-p.y);
        if(d<best && ts_cw_vacant(a,i,j)){cw.game.x=i;cw.game.y=j;best=d;}
    }
}

/* Faceted bullion catches the light in different bands on each face.
   Project around the same foot and roll as the other cubic pieces. */
static void cw_bullion(int mat,SDL_Rect dst,float roll,const SDL_FPoint *world)
{
    const int yellow[]={0x6c3011,0xb15d0e,0xee9c12,0xffce39,0xffed8a,0xfffbd1};
    const int white[]={0x293553,0x586994,0x8398bc,0xb3cae6,0xe3f5ff,0xffffff};
    const int *pal=mat==CW_GOLD?yellow:white;
    float c=cosf(roll*.01745329f),s=sinf(roll*.01745329f);
    SDL_FPoint z[7];
    static const float u[]={0,.43f,.43f,0,-.43f,-.43f,0};
    static const float v[]={-.73f,-.515f,-.06f,.16f,-.06f,-.515f,-.30f};
    if(world)memcpy(z,world,sizeof z);
    else for(int i=0;i<7;i++){
        z[i].x=dst.x+.5f*dst.w+dst.w*(c*u[i]-s*v[i]);
        z[i].y=dst.y+.79f*dst.h+dst.h*(s*u[i]+c*v[i]);
    }
    const int faces[3][4]={{5,0,1,6},{4,5,6,3},{3,6,1,2}};
    const int bands[3][11]={{3,4,4,5,4,3,3,4,5,4,3},{1,2,2,3,3,4,3,2,1,1,2},{0,1,1,2,1,1,2,3,2,1,0}};
    for(int i=0;i<3;i++){
        SDL_FPoint a=z[faces[i][0]],b=z[faces[i][1]],d=z[faces[i][3]],e=z[faces[i][2]];
        cw_quad(a,b,e,d,pal[1]);
        for(int j=0;j<11;j++){
            float l=j/11.f,r=(j+1)/11.f;
            cw_quad((SDL_FPoint){a.x+(d.x-a.x)*l,a.y+(d.y-a.y)*l},
                    (SDL_FPoint){b.x+(e.x-b.x)*l,b.y+(e.y-b.y)*l},
                    (SDL_FPoint){b.x+(e.x-b.x)*r,b.y+(e.y-b.y)*r},
                    (SDL_FPoint){a.x+(d.x-a.x)*r,a.y+(d.y-a.y)*r},pal[bands[i][j]]);
        }
        SDL_FPoint center={(a.x+e.x)*.5f,(a.y+e.y)*.5f};
        for(int k=0;k<3;k++){
            float inset=k==0?1.f:k==1?.91f:.77f;
            SDL_FPoint line[5];
            for(int j=0;j<=4;j++){
                SDL_FPoint f=z[faces[i][j%4]];
                line[j]=(SDL_FPoint){center.x+(f.x-center.x)*inset,center.y+(f.y-center.y)*inset};
            }
            cw_color(k==1?pal[5]:pal[0],240);SDL_RenderDrawLinesF(cw.r,line,5);
        }
        if(i){
            int x=(int)center.x,y=(int)center.y,r=dst.h/11;
            if(r>1){
                cw_disc(x,y,r*3/4,r,pal[0],255);
                cw_disc(x,y,r*3/4-1,r-1,pal[3],255);
                if(mat==CW_ARGENT)cw_disc(x-r/4,y-1,r/2,r-1,pal[0],255);
                else cw_disc(x,y,r/3,r/2,pal[5],255);
            }
        }
    }
    int x=(int)z[6].x,y=(int)z[6].y;
    cw_box(x-1,y-dst.h/13,2,dst.h/7,pal[5]);
    cw_box(x-dst.w/14,y-1,dst.w/7,2,pal[5]);
}

static void cw_sprite(int mat,SDL_Rect dst,int flip,float roll,int pose)
{
    if(mat==CW_GOLD || mat==CW_ARGENT){cw_bullion(mat,dst,roll,NULL);return;}
    SDL_Texture *sheet=cw.atlas;
    SDL_Rect src={(mat%3)*192+31,(mat/3)*192+22,130,150};
    if(mat==CW_ORB){
        sheet=cw.gates;src=(SDL_Rect){39,42,140,140};
        int pad=dst.w/8;dst.x+=pad;dst.y+=pad;dst.w-=2*pad;dst.h-=2*pad;
    }else if(mat==CW_PLAYER && cw.actor==CW_ACTOR_ZOYA){
        /* Keep the boots on the plate when she leans into a push. */
        static const SDL_Rect poses[]={{60,5,101,201},{245,5,133,200},{9,231,190,181},{242,211,142,204}};
        sheet=cw.zoya;src=poses[pose];
        int w=dst.w*src.w/200,h=dst.h*src.h/200;
        dst.x+=(dst.w-w)/2;dst.y+=dst.h-dst.h/10-h;
        dst.w=w;dst.h=h;
    }else if(mat==CW_PLAYER){
        static const SDL_Rect zoya[]={{47,10,146,194},{219,24,187,174},{422,10,196,192}};
        static const SDL_Rect sasna[]={{195,210,98,156},{296,210,120,156},{419,210,156,156}};
        int is_sasna=cw.actor==CW_ACTOR_SASNA;
        sheet=is_sasna?cw.atlas:cw.elements;
        src=is_sasna?sasna[pose]:zoya[pose];
        int width=is_sasna?dst.w*src.w/src.h:dst.w*(pose?94:76)/100;
        dst.x+=(dst.w-width)/2;dst.w=width;dst.y-=dst.h/10;
        if(is_sasna && pose==2)dst.x+=(flip?-1:1)*dst.w/8;
    }else if(mat>=CW_WATER && mat<CW_PLAYER){
        static const SDL_Rect cubes[]={{24,215,173,191},{228,212,171,191},{430,212,172,192},
            {24,420,173,189},{227,420,172,189},{429,420,174,189}};
        sheet=cw.elements;src=cubes[mat-CW_WATER];
        int pad=dst.w/24;dst.x+=pad;dst.w-=2*pad;
    }
    if(!sheet){
        cw_box(dst.x,dst.y,dst.w,dst.h,0x574360);
        return;
    }
    SDL_Point foot={dst.w/2,dst.h*79/100};
    if(mat==CW_PLAYER && cw.jump && cw.flight==1)foot.y=dst.h/2;
    SDL_RenderCopyEx(cw.r,sheet,&src,&dst,roll,&foot,flip?SDL_FLIP_HORIZONTAL:SDL_FLIP_NONE);
}

/* Sample only the faces inside each painted rim. The same vertices
   define adjacent triangles, so no gaps can open as the deck moves. */
static void cw_cube(int m,float x,float y,float base,float size)
{
    static const int uv[][14]={
        {97,31,153,62,153,133,99,166,41,134,41,65,100,96},
        {288,33,342,62,342,131,292,165,232,133,232,64,293,92},
        {481,32,535,62,535,131,482,165,423,133,423,65,482,96},
        {99,220,155,252,155,325,102,359,38,330,38,260,102,288},
        {109,225,185,260,185,358,110,394,34,358,34,260,110,295},
        {313,222,389,258,389,357,314,393,238,357,238,258,314,294},
        {516,222,593,258,593,357,518,393,440,357,440,258,518,294},
        {110,429,187,464,187,562,110,598,34,562,34,464,110,498},
        {312,429,388,464,388,564,313,598,238,564,238,464,313,498},
        {517,429,593,464,593,564,518,598,441,564,441,464,518,498}
    };
    SDL_FPoint z[7];
    int quadrant=cw_corners(z,x,y,base,size);
    if(m==CW_GOLD || m==CW_ARGENT){
        int w=(int)(125*size);
        cw_bullion(m,(SDL_Rect){0,0,w,w},0,z);return;
    }
    SDL_Texture *image=m>=CW_WATER?cw.elements:cw.atlas;
    float w=m>=CW_WATER?627:576,h=m>=CW_WATER?627:384;
    SDL_Vertex v[11];
    for(int i=0;i<7;i++)
        v[i]=(SDL_Vertex){z[i],{255,255,255,255},{uv[m][2*i]/w,uv[m][2*i+1]/h}};
    /* Keep the top texture fixed to the piece as the visible faces change. */
    const int top[]={0,1,6,5};
    for(int i=0;i<4;i++){
        v[7+i]=v[top[i]];
        v[7+i].tex_coord=v[top[(i+quadrant)%4]].tex_coord;
    }
    const int ix[]={10,7,9,7,8,9,5,6,4,6,3,4,6,1,3,1,2,3};
    if(!image || SDL_RenderGeometry(cw.r,image,v,11,ix,18)){
        cw_quad(z[5],z[0],z[1],z[6],CW_SILVER);
        cw_quad(z[5],z[6],z[3],z[4],CW_EDGE);
        cw_quad(z[6],z[1],z[2],z[3],0x403248);
    }
}

static void cw_mark(int x,int y,int color,int dash)
{
    SDL_Point v[]={cw_site(x-.46f,y-.46f),cw_site(x+.46f,y-.46f),
        cw_site(x+.46f,y+.46f),cw_site(x-.46f,y+.46f)};
    cw_color(color,255);
    for(int i=0;i<4;i++){
        SDL_Point p=v[i],q=v[(i+1)%4];
        for(int j=0;j<9;j+=2)if(dash || !j || j==8)for(int k=-1;k<=1;k++)
            SDL_RenderDrawLine(cw.r,p.x+(q.x-p.x)*j/9,p.y+(q.y-p.y)*j/9+k,
                p.x+(q.x-p.x)*(j+1)/9,p.y+(q.y-p.y)*(j+1)/9+k);
    }
}

/* Short raised stops cast their shadows at the base. Draw their caps in
   the same depth order as the player, even at the extremes of tilt. */
static void cw_post(int cell,SDL_Point base)
{
    int fuse=cell+1==cw.game.board.fuse;
    if(cw.gates && (fuse || cell+1==cw.game.board.gate)){
        SDL_Rect src=fuse?(SDL_Rect){457,1,163,203}:(SDL_Rect){241,31,167,164};
        int size=82+2*(cell%8+cell/8-7);
        int h=fuse?size*5/4:size;
        SDL_Rect dst={base.x-size/2,base.y-h*79/100,size,h};
        SDL_Point foot={size/2,h*79/100};
        SDL_RenderCopyEx(cw.r,cw.gates,&src,&dst,cw_pose.roll,&foot,SDL_FLIP_NONE);
        return;
    }
    float i=cell%8,j=cell/8;
    const float r=.5f,h=.49f;
    float rx=cw_pose.eye_i>i?r:-r,ry=cw_pose.eye_j>j?r:-r;
    for(int side=0;side<2;side++){
        float x=i+(side?-rx:rx),y=j+(side?ry:-ry);
        for(int k=0;k<4;k++){
            const float edge[]={0,.07f,.28f,.31f,h};
            const int color[2][4]={{0x251929,0x35283f,0xbd793e,0x44324a},
                                   {0x32253d,0x503a50,0xffb858,0x64475b}};
            cw_quad(cw_project(x,y,edge[k]),cw_project(i+rx,j+ry,edge[k]),
                    cw_project(i+rx,j+ry,edge[k+1]),cw_project(x,y,edge[k+1]),color[side][k]);
        }
    }
    cw_face(cell,.5f,h,0x261d30);cw_face(cell,.47f,h,0xa08193);
    cw_face(cell,.44f,h,0x61495f);cw_face(cell,.34f,h,0x423044);
    for(int t=-1;t<=1;t++){
        float f=t*.17f;
        cw_quad(cw_project(i+f-.12f,j+.22f,h),cw_project(i+f-.04f,j+.22f,h),
                cw_project(i+f+.12f,j-.22f,h),cw_project(i+f+.04f,j-.22f,h),0xc38150);
    }
    for(int k=0;k<4;k++){
        SDL_FPoint stud=cw_project(i+(k&1?.38f:-.38f),j+(k&2?.38f:-.38f),h);
        cw_box((int)stud.x-1,(int)stud.y-1,3,3,0xe5ceb8);
    }
}

static const int cw_tint[CW_PLAYER]={
    0xd8b9d1,0x88feea,0xf6b27d,0xe2cfbf,0x65b5ff,0xffb446,
    0xff8a68,0xff645c,0x8cfccc,0xd692ff,0xffdd53,0xcedfff
};
static const char *const cw_code[CW_PLAYER]={
    "ST","GL","WD","CN","WA","BR","CU","FI","WI","SP","AU","AG"
};

static void cw_label_pad(int x,int y,int material)
{
    cw_box(x-15,y-9,30,18,0x171020);
    cw_center(x,y-7,cw_code[material],cw_tint[material]);
}

/* Clip each moving panel to the lip of the shaft. As the camera crosses
   a hinge the nearer door disappears behind the floor, even under tilt. */
static void cw_leaf(const SDL_FPoint rim[4],SDL_FPoint a,SDL_FPoint b,SDL_FPoint c,SDL_FPoint d,int color)
{
    SDL_FPoint p[2][8]={{a,b,c,d}};
    int count=4;
    for(int edge=0;edge<4;edge++){
        SDL_FPoint u=rim[edge],v=rim[(edge+1)%4];
        SDL_FPoint *in=p[edge%2],*out=p[1-edge%2];
        int n=0;
        for(int i=0;i<count;i++){
            SDL_FPoint start=in[i],end=in[(i+1)%count];
            float f=(v.x-u.x)*(start.y-u.y)-(v.y-u.y)*(start.x-u.x);
            float g=(v.x-u.x)*(end.y-u.y)-(v.y-u.y)*(end.x-u.x);
            if(f>=0)out[n++]=start;
            if((f<0 && g>0) || (f>0 && g<0)){
                float t=f/(f-g);
                out[n++]=(SDL_FPoint){start.x+t*(end.x-start.x),start.y+t*(end.y-start.y)};
            }
        }
        count=n;
        if(count<3)return;
    }
    SDL_Vertex verts[8];
    const int fan[]={0,1,2,0,2,3,0,3,4,0,4,5,0,5,6,0,6,7};
    for(int i=0;i<count;i++)verts[i]=(SDL_Vertex){p[0][i],{color>>16,color>>8,color,255},{0,0}};
    SDL_RenderGeometry(cw.r,NULL,verts,count,fan,3*(count-2));
}

static void cw_doors(int n,float opening)
{
    float x=n%8,y=n/8,r=.405f;
    SDL_FPoint rim[]={cw_project(x-r,y-r,0),cw_project(x+r,y-r,0),
                      cw_project(x+r,y+r,0),cw_project(x-r,y+r,0)};
    cw_face(n,.5f,0,CW_INK);cw_face(n,.47f,0,opening>0?CW_MINT:0xc39469);
    cw_face(n,.43f,0,opening>0?0x236262:0x392130);
    cw_face(n,r,0,0x070614);
    if(opening>0){
        cw_face(n,.29f,0,0x1a726e);cw_face(n,.26f,0,0x070914);
        cw_face(n,.15f,0,0x47aba0);cw_face(n,.12f,0,0x040515);
    }
    float angle=opening*opening*(3-2*opening)*1.57079633f;
    for(int side=-1;side<=1;side+=2){
        float hinge=x+side*r,dx=-side*cosf(angle),dh=-sinf(angle);
        for(int k=0;k<5;k++){
            float lo=y-r+.162f*k,hi=lo+.14f;
            float span=r-.018f;
            cw_leaf(rim,cw_project(hinge,lo,0),cw_project(hinge,hi,0),
                cw_project(hinge+span*dx,hi,span*dh),cw_project(hinge+span*dx,lo,span*dh),
                opening>.65f?0x302433:k%2?0x634458:0x805465);
            if(k==2){
                float lip=span-.105f;
                cw_leaf(rim,cw_project(hinge+lip*dx,lo,lip*dh),cw_project(hinge+lip*dx,hi,lip*dh),
                    cw_project(hinge+span*dx,hi,span*dh),cw_project(hinge+span*dx,lo,span*dh),CW_AMBER);
            }
        }
    }
}

#include "main_sdl_counterweight_adventure.inc"
static void cw_hatch(const TsCwBoard *b,Uint32 now)
{
    const TsCwLayout *a=&b->board;
    TsCwPassage pass=ts_cw_passage(b);
    if(pass.name)for(int n=0;n<64;n++)cw_passage_marks(pass,n,now);
    for(int n=0;n<64;n++)if(a->goals&(UINT64_C(1)<<n)){
        if(a->advanced){
            int mat=a->pad[n]-1,done=!!(a->filled&(UINT64_C(1)<<n));
            int color=done?CW_MINT:cw_tint[mat];
            cw_face(n,.47f,0,color);cw_face(n,.39f,0,done?0x1e4d46:0x20182e);
            SDL_Point p=cw_site(n%8,n/8);
            if(done)cw_face(n,.17f,0,CW_MINT);
            else cw_sprite(mat,(SDL_Rect){p.x-17,p.y-18,34,34},0,0,0);
            continue;
        }
        int on=ts_cw_at(a,n%8,n/8)>0;
        cw_face(n,.47f,0,on?CW_MINT:CW_AMBER);cw_face(n,.39f,0,0x291d32);
        cw_face(n,.23f,0,on?CW_MINT:CW_AMBER);cw_face(n,.15f,0,0x291d32);
    }
    if(a->pending){
        int n=a->load_cell;
        SDL_Point p=cw_site(n%8,n/8);
        cw_face(n,.45f,0,CW_AMBER);cw_face(n,.41f,0,CW_INK);
        cw_oval(p.x,p.y,14,7,CW_AMBER,255);
    }
    if(a->socket){
        int n=a->socket-1,c=a->delivery?CW_MINT:CW_AMBER;
        cw_face(n,.49f,0,c);cw_face(n,.44f,0,0x332137);
        cw_face(n,.39f,0,0x070614);
        if(a->delivery)cw_face(n,.26f,0,0x1b4b50);
        SDL_Point p=cw_site(n%8,n/8);
        cw_sprite(a->required,(SDL_Rect){p.x-15,p.y-16,30,30},0,0,0);
    }
    if(a->hatch<0 || (cw.fall && a->goals))return;
    float open=ts_cw_open(b) && !cw.fall?
        (cw.hatch_at?fminf(1,(now-cw.hatch_at)/(float)CW_DOOR_MS):1):0;
    cw_doors(a->hatch,open);
}

/* A four-point glint is visible in both projections without printing
   labels over pieces. In Memory the return order is left to the player. */
static void cw_echo_mark(const TsCwEcho *e,int cell,SDL_Point p,int grid)
{
    if(!e->mode || e->count>=CW_ECHO_BEATS)return;
    int color=0;
    if(e->count<4){
        if(cell==e->home)color=CW_AMBER;
        for(int i=e->count;i<4;i++)if(e->cell[i]==cell)color=CW_MINT;
    }else if(e->mode==CW_ECHO_GUIDED && cell==ts_cw_echo_cell(e,e->count))color=CW_AMBER;
    if(!color)return;
    if(grid){
        cw_color(color,255);SDL_Rect r={p.x-23,p.y-23,46,46};SDL_RenderDrawRect(cw.r,&r);
    }else cw_mark(cell%8,cell/8,color,1);
    for(int i=-10;i<=10;i++){
        int w=1+(10-abs(i))*(10-abs(i))/10;
        cw_box(p.x-w-2,p.y+i,2*w+5,1,CW_INK);
        cw_box(p.x-w,p.y+i,2*w+1,1,color);
    }
}

static void cw_grid(Uint32 now)
{
    const TsCwBoard *b=&cw.game;
    const TsCwLayout *a=cw.fall && cw.action.peeled?&cw.landing:&b->board;
    int open=!cw.fall && ts_cw_open(b);

    TsCwPassage pass=ts_cw_passage(b);
    cw_center(CW_GX+4*CW_CELL,CW_GY-27,"W",CW_MINT);
    cw_center(CW_GX+4*CW_CELL,CW_GY+8*CW_CELL+14,"S",CW_MINT);
    cw_center(CW_GX-24,CW_GY+4*CW_CELL-7,"A",CW_MINT);
    cw_center(CW_GX+8*CW_CELL+24,CW_GY+4*CW_CELL-7,"D",CW_MINT);
    for(int n=0;n<64;n++){
        int x=n%8,y=n/8,l=CW_GX+CW_CELL*x,t=CW_GY+CW_CELL*y;
        if(a->voids&(UINT64_C(1)<<n)){
            if(pass.name)cw_passage_marks(pass,n,now);
            continue;
        }
        int i=ts_cw_at(a,x,y);
        int selected=!cw.hint.kind && i==a->selected,goal=n==a->hatch;
        int target=!cw.hint.kind && !a->echo.mode && !ts_cw_fixed_loads(a) && !goal && i==CW_EMPTY && b->x==x && b->y==y && !ts_cw_full(a);
        int pad=!!(a->goals&(UINT64_C(1)<<n));
        int done=!!(a->filled&(UINT64_C(1)<<n));
        int color=pad && a->advanced?(done?CW_MINT:cw_tint[a->pad[n]-1]):
            pad?(i>0?CW_MINT:CW_AMBER):selected?CW_AMBER:target?CW_MINT:CW_EDGE;
        cw_box(l,t,CW_CELL-1,CW_CELL-1,color);
        int rim=target || selected || pad?3:1;
        cw_box(l+rim,t+rim,CW_CELL-1-rim*2,CW_CELL-1-rim*2,(x+y)%2?0x292235:0x35283f);
        if(pass.name)cw_passage_marks(pass,n,now);
        SDL_Point p={l+CW_CELL/2,t+CW_CELL/2};
        if(a->echo.mode && i==CW_EMPTY)cw_echo_mark(&a->echo,n,p,1);
        if(goal){
            cw_box(l+5,t+5,45,45,open?CW_MINT:CW_EDGE);
            cw_box(l+8,t+8,39,39,0x090613);
            cw_center(p.x,p.y-7,open?"OUT":"LOCK",open?CW_MINT:CW_SILVER);
        }
        if(pad && !a->advanced && i<=0){cw_box(l+17,t+17,21,21,CW_AMBER);cw_box(l+21,t+21,13,13,CW_INK);}
        if(a->pending && a->load_cell==n)cw_center(p.x,p.y-7,"IN",CW_AMBER);
        else if(i==CW_SOCKET){
            cw_box(l+4,t+4,47,47,a->delivery?CW_MINT:CW_AMBER);cw_box(l+7,t+7,41,41,0x080511);
            cw_center(p.x,p.y-7,a->delivery?"IN":"+",CW_WHITE);
        }else if(i==CW_POST){
            int fuse=a->fuse==n+1;
            if((fuse || a->gate==n+1) && cw.gates){
                SDL_Rect src=fuse?(SDL_Rect){457,1,163,203}:(SDL_Rect){241,31,167,164};
                SDL_RenderCopy(cw.r,cw.gates,&src,&(SDL_Rect){l+5,t+4,46,48});
            }else{
                cw_box(l+1,t+1,53,53,0x714e5d);
                cw_box(l+5,t+5,45,45,0x493446);
                cw_center(p.x,p.y-7,"///",CW_AMBER);
            }
        }else if(i>=0){
            SDL_Rect dst={l+4,t+5,48,48};
            if(cw.fall && cw.action.body==i){
                float f=fminf(1,(now-cw.started)/290.f);
                dst.y-=(int)(55*(1-f*f));
            }
            if(ts_cw_mixed(a,i)){
                for(int k=0;k<=a->extra[i];k++){
                    SDL_Rect part={dst.x-1+6*k,dst.y+16-10*k,32,32};
                    cw_sprite(ts_cw_layer(a,i,k),part,0,0,0);
                    cw_box(l+4,t+39-15*k,5,13,cw_tint[ts_cw_layer(a,i,k)]);
                }
            }else cw_sprite(a->piece[i].material,dst,0,0,0);
            if(a->extra[i]){
                cw_box(l+33,t+2,20,19,CW_INK);
                cw_center(l+43,t+5,a->extra[i]==1?"2":"3",CW_AMBER);
            }
            if(i && a->piece[i].material<CW_PLAYER && (!a->form || a->labels[0]))
                cw_label_pad(p.x,p.y+15,ts_cw_top(a,i));
            if(!i && goal){
                cw_box(l+3,t+35,49,18,0x422532);
                cw_center(p.x,t+37,open?"OUT":"LOCK",open?CW_MINT:CW_AMBER);
            }
            if(cw.sound.texture[i].data)cw_box(l+5,t+5,6,6,CW_MINT);
            if(cw.sound.link[i].id)cw_box(l+13,t+5,6,6,CW_AMBER);
        }
        if(pad && a->advanced && !goal){
            if(done && i<0)cw_center(p.x,p.y-7,"OK",CW_MINT);
            if(!done)cw_label_pad(p.x,p.y-(i>=0?15:0),a->pad[n]-1);
        }
    }
}

#include "main_sdl_counterweight_hint.inc"

/* A little wind-up, a full somersault at the top of the jump, then feet
   first through the open doors. Keep room above the back edge of the deck. */
static float cw_exit_pose(SDL_Rect *dst,SDL_Point foot,Uint32 elapsed)
{
    float roll=0;
    if(cw.jump && elapsed<CW_JUMP_MS){
        float t=SDL_clamp(((float)elapsed-90)/(CW_JUMP_MS-90),0.f,1.f);
        float arc=4*t*(1-t);
        float height=SDL_clamp(dst->y-96.f,16.f,84.f);
        int crouch=elapsed<90?(int)(13*sinf(elapsed*.034906585f)):0;
        dst->y+=crouch-(int)(height*arc);dst->h-=crouch;
        roll=360*t*t*(3-2*t);
        for(int k=0;k<7;k++){
            float a=k*.8975979f+1.8f*t;
            int x=foot.x+(int)((22+49*t)*cosf(a));
            int y=foot.y-(int)(12+arc*(height*.68f+19)+(16+13*t)*sinf(a));
            int r=(int)(arc*(k%2?5:4));
            if(!r)continue;
            cw_box(x-r,y,2*r+1,1,k%2?CW_MINT:CW_AMBER);
            cw_box(x,y-r,1,2*r+1,CW_WHITE);
        }
    }else{
        float t=SDL_clamp(((float)elapsed-(cw.jump?CW_JUMP_MS:150))/(CW_EXIT_MS-150),0.f,1.f);
        int shrink=(int)(dst->w*t*t);
        dst->x+=shrink/2;dst->y+=shrink*4/5;dst->w-=shrink;dst->h-=shrink;
    }
    return roll;
}

static void cw_scene(Uint32 now)
{
    SDL_Rect viewport={8,58,960,600};
    SDL_RenderSetClipRect(cw.r,&viewport);
    TsCwBoard *b=&cw.game;TsCwLayout *a=&b->board;
    if(cw.fall && cw.action.peeled)a=&cw.landing;
    static const SDL_Color shade[]={{255,255,255,255},{175,255,247,255},{255,201,147,255},
        {198,204,202,255},{140,202,255,255},{255,223,114,255},{255,167,124,255},
        {255,110,85,255},{191,255,229,255},{184,140,255,255},{255,209,93,255},{194,216,255,255}};
    cw_pose_update();
    if(cw.shaft)SDL_RenderCopy(cw.r,cw.shaft,NULL,&viewport);
    if(cw.grid){
        cw_grid(now);cw_hint_draw();SDL_RenderSetClipRect(cw.r,NULL);return;
    }
    if(!cw.stage || !cw_plate(shade[b->floor]))
        for(int i=0;i<8;i++)for(int j=0;j<8;j++)
            if(!(a->voids&(UINT64_C(1)<<(j*8+i))))cw_mark(i,j,CW_EDGE,1);
    if(!a->voids)cw_pivot();
    cw_hatch(b,now);
    if(a->echo.mode){
        for(int i=0;i<5;i++){
            int n=i==4?a->echo.home:a->echo.cell[i];
            if(ts_cw_at(a,n%8,n/8)==CW_EMPTY)cw_echo_mark(&a->echo,n,cw_site(n%8,n/8),0);
        }
    }else if(!cw.hint.kind && !ts_cw_fixed_loads(a) && ts_cw_vacant(a,b->x,b->y) && !ts_cw_full(a))cw_mark(b->x,b->y,CW_MINT,1);
    TsCwPiece player=a->piece[0],sel=a->piece[a->selected];
    int dx=sel.x-player.x,dy=sel.y-player.y;
    if(!cw.hint.kind && !a->echo.mode && abs(dx)+abs(dy)==1 && ts_cw_vacant(a,sel.x+dx,sel.y+dy)){
        SDL_Point p=cw_site(sel.x+dx,sel.y+dy);
        cw_disc(p.x,p.y,18,13,CW_AMBER,35);
        SDL_Point origin=cw_site(sel.x,sel.y);
        float scale=13.f/fmaxf(1,hypotf(p.x-origin.x,p.y-origin.y));
        int sx=(int)lroundf((p.x-origin.x)*scale),sy=(int)lroundf((p.y-origin.y)*scale);
        for(int j=-1;j<=1;j++){
            cw_color(CW_AMBER,255);
            SDL_RenderDrawLine(cw.r,p.x-sx,p.y-sy+j,p.x+sx,p.y+sy+j);
            for(int h=-1;h<=1;h+=2)
                SDL_RenderDrawLine(cw.r,p.x+sx,p.y+sy+j,p.x+h*sy/2,p.y-h*sx/2+j);
        }
    }
    float px[CW_PIECES],py[CW_PIECES];
    SDL_Point pos[CW_PIECES+64];int order[CW_PIECES+64],visible=0;
    for(int n=0;n<64;n++)if(a->gate==n+1 || a->fuse==n+1 || (a->posts&(UINT64_C(1)<<n))){
        SDL_Point p=cw_site(n%8,n/8);
        cw_disc(p.x+4,p.y+2,30,14,0x090618,135);
        pos[CW_PIECES+n]=p;order[visible++]=CW_PIECES+n;
    }
    for(int i=0;i<a->count;i++){
        if(((a->cleared&~cw.clearing)&(1u<<i)) && !(cw.fall && cw.action.stacked && (cw.action.cleared&(1u<<i))))continue;
        TsCwPiece obj=a->piece[i];
        float f=cw.started && !cw.fall && ((!i && !cw.action.slid) || i==cw.action.body)?
            fmaxf(0,1-(now-cw.started)/158.f):0;
        px[i]=obj.x-f*cw.action.dx;py[i]=obj.y-f*cw.action.dy;
        pos[i]=cw_site(px[i],py[i]);
        if(obj.material<CW_PLAYER){
            float x=px[i],y=py[i];
            cw_quad(cw_project(x-.34f,y-.41f,0),cw_project(x+.48f,y-.41f,0),
                    cw_project(x+.48f,y+.41f,0),cw_project(x-.34f,y+.41f,0),0x211729);
        }else if(i || cw.flight!=1)cw_disc(pos[i].x+5,pos[i].y+2,35,15,0x090618,130);
        order[visible++]=i;
    }
    for(int j=1;j<visible;j++){
        int i=order[j],k=j;
        while(k>0 && pos[order[k-1]].y>pos[i].y){order[k]=order[k-1];--k;}
        order[k]=i;
    }
    if(!cw.hint.kind && (a->selected || !cw.flight))cw_mark(sel.x,sel.y,CW_AMBER,0);
    for(int j=0;j<visible;j++){
        int i=order[j];
        if(i>=CW_PIECES){cw_post(i-CW_PIECES,pos[i]);continue;}
        SDL_Rect dst=cw_bounds(i,pos[i]);
        float roll=cw_pose.roll;
        if(!i && cw.flight==1)roll+=cw_exit_pose(&dst,pos[i],now-cw.flight_at);
        else if(!i && cw.flight==2){
            float t=fminf(1,(now-cw.flight_at)/420.f);dst.y-=(int)(370*(1-t*t));
        }
        int stack=a->extra[i];
        float size=CW_CUBE,lift=0;
        if(cw.clearing&(1u<<i)){
            float t=SDL_clamp(((float)(now-cw.clear_time)-140)/380.f,0.f,1.f);
            size*=1-t*t;lift=.65f*t;
            int shrink=(int)(dst.w*t*t);
            dst.x+=shrink/2;dst.y+=shrink/2-(int)(38*t);dst.w-=shrink;dst.h-=shrink;
            cw_oval(pos[i].x,pos[i].y,15+(int)(51*t),9+(int)(25*t),CW_AMBER,(int)(255*(1-t)));
        }
        float drop=0;
        if(cw.fall && i==cw.action.body){
            float t=fminf(1,(now-cw.started)/290.f);drop=2.5f*(1-t*t);
        }
        if(a->piece[i].material<CW_PLAYER){
            if(cw.started && cw.action.delivered && cw.action.stack_bonus && cw.action.body==i){
                float t=SDL_clamp(((float)(now-cw.started)-100)/120,0.f,1.f);
                lift=CW_CUBE*(1-t*t);
                if(lift>.01f)cw_cube(cw.action.delivered-1,px[i],py[i],0,lift);
            }
            for(int k=0;k<=stack && size>.01f;k++)
                cw_cube(ts_cw_layer(a,i,k),px[i],py[i],lift+k*size+(k==stack?drop:0),size);
        }else if(dst.w>0){
            int pose=!i && cw.started && !cw.fall && !cw.flight && !cw.action.slid?(cw.action.body?2:1):0;
            if(!i && cw.actor==CW_ACTOR_ZOYA && cw.flight==1 && cw.jump &&
               now-cw.flight_at>=90 && now-cw.flight_at<CW_JUMP_MS)pose=3;
            dst.y-=(int)(64*drop);
            float face[]={cw_pose.right,-cw_pose.front,-cw_pose.right,cw_pose.front};
            cw_sprite(a->piece[i].material,dst,!i && face[b->facing]<0,roll,pose);
        }
        int cell=a->piece[i].y*8+a->piece[i].x;
        if(i && (a->goals&(UINT64_C(1)<<cell))){
            int wrong=a->advanced && !(a->filled&(UINT64_C(1)<<cell));
            if(wrong){
                cw_mark(a->piece[i].x,a->piece[i].y,CW_RED,1);
                cw_sprite(a->pad[cell]-1,(SDL_Rect){pos[i].x-14,pos[i].y-5,28,28},0,0,0);
            }
        }
        int slot=i;
        int tile=cw.sound.texture[slot].data!=NULL,card=cw.sound.link[slot].id!=0;
        if((tile || card) && (i || !cw.flight)){
            if(tile)cw_disc(pos[i].x-(card?5:0),pos[i].y-11,4,4,CW_MINT,255);
            if(card)cw_disc(pos[i].x+(tile?5:0),pos[i].y-11,4,4,CW_AMBER,255);
        }
    }
    if(cw.clearing && cw.burst_cell){
        int n=cw.burst_cell-1;SDL_Point p=cw_site(n%8,n/8);
        float t=fminf(1,(now-cw.clear_time)/520.f);
        int color=cw.blast?0xff8a36:0xfa55bc;
        cw_disc(p.x,p.y-12,5+(int)(33*t),4+(int)(24*t),color,(int)(200*(1-t)));
        cw_oval(p.x,p.y,25+(int)(56*t),12+(int)(24*t),color,(int)(250*(1-t)));
        for(int i=0;i<21;i++){
            float angle=i*2.399963f,r=15+t*(46+(i*17)%55);
            int x=p.x+(int)(cosf(angle)*r),y=p.y-15+(int)(sinf(angle)*r*.56f-155*t+182*t*t);
            int w=1+(int)((5+i%4)*(1-t));
            cw_box(x-w/2,y-w/2,w,w,i%3?color:CW_WHITE);
        }
    }
    if(cw.over){
        float t=fminf(1,(now-cw.edge_at)/670.f),d=t*2.4f;
        float size=CW_CUBE*(1-t*t);
        for(int k=0;k<cw.falling_layers && size>.01f;k++){
            float shift=d*(1+.12f*k);
            cw_cube(cw.falling_material[k],cw.falling.x+cw.edge_dx*shift,
                    cw.falling.y+cw.edge_dy*shift,k*size-3.8f*t*t,size);
        }
    }
    if(a->socket && !cw.flight){
        int n=a->socket-1;cw_mark(n%8,n/8,a->delivery?CW_MINT:CW_AMBER,1);
    }
    cw_hint_draw();
    SDL_RenderSetClipRect(cw.r,NULL);
}

/* Precompose a settled scene on software renderers. Build it before the
   optional fractional-scale frame so neither target inherits the other's
   logical scale. Live meters, link feedback and notices stay independent. */
static void cw_cache_scene(Uint32 now)
{
    if(cw.dirty || cw.started || cw.clearing || cw.flight || cw.over)cw.cached=0;
    if(!cw.scene || cw.cached || cw.started || cw.clearing || cw.flight || cw.over ||
       fabsf(cw.game.speed[0])+fabsf(cw.game.speed[1])>.025f)return;
    if(SDL_SetRenderTarget(cw.r,cw.scene)<0)return;
    cw_color(CW_INK,255);SDL_RenderClear(cw.r);
    cw_scene(now);
    SDL_SetRenderTarget(cw.r,NULL);
    cw.cached=1;
}

/* The miniature is always in WASD coordinates, just like the overhead
   view. Lit tiles belong to one possible placement, not a sum of matches
   scattered across incompatible translations. */
static void cw_form_card(const TsCwLayout *a,unsigned fit)
{
    int w=0,h=0;
    for(int j=0;j<4;j++){
        w=SDL_max(w,1+a->footprint[j]%8);
        h=SDL_max(h,1+a->footprint[j]/8);
    }
    int pitch=40,x=852-w*pitch/2,y=111;
    int tall=77+h*pitch;
    cw_box(750,72,205,tall,CW_INK);cw_box(952,72,3,tall,CW_MINT);
    cw_center(852,84,a->groups?"COMPLETE":"TARGET",CW_MINT);
    for(int j=0;j<4;j++){
        int u=x+(a->footprint[j]%8)*pitch,v=y+(a->footprint[j]/8)*pitch;
        int hit=(fit>>j)&1,m=a->labels[j]-1;
        int color=m>=0?cw_tint[m]:CW_MINT;
        cw_box(u+1,v+1,38,38,hit?CW_MINT:CW_SILVER);
        cw_box(u+3,v+3,34,34,hit?0x224a49:0x282033);
        if(m>=0 && cw.grid)cw_center(u+20,v+11,cw_code[m],color);
        else if(m>=0)cw_sprite(m,(SDL_Rect){u+4,v+4,32,32},0,0,0);
        if(hit)cw_box(u+7,v+30,26,4,CW_MINT);
        if(hit && m<0)cw_box(u+13,v+11,14,14,CW_MINT);
    }
    cw_center(852,y+h*pitch+10,cw.grid?"W UP   D RIGHT":"G TOP VIEW",CW_SILVER);
}

static void cw_board(Uint32 now)
{
    SDL_Rect viewport={8,58,960,600};
    if(cw.cached)SDL_RenderCopy(cw.r,cw.scene,&viewport,&viewport);
    else cw_scene(now);
    TsCwBoard *b=&cw.game;TsCwLayout *a=&b->board;
    if(cw.score.home){
        char line[64];
        snprintf(line,sizeof line,"F2  REPLAY  %02u:%02u   LV %d   %u PTS",cw.score.position/60000,
            cw.score.position/1000%60,b->stage,a->points);
        cw_box(19,72,490,33,CW_INK);cw_text(29,81,line,CW_MINT);
        return;
    }
    if(!cw.panel && !cw.help && !cw.flight){
        cw_button(CW_TURN,"TURN 90",cw.turn_by!=0);
        cw_button(CW_SPIN,cw.spin==CW_SYNC?"F4 SYNC":cw.spin==CW_PER_PUSH?"F4 PUSH":"F4 SPIN",cw.spin);
        if(ts_cw_free_deck(b))cw_button(CW_GRAVITY,b->free_gravity?"F5 FALL ON":"F5 FALL OFF",b->free_gravity);
    }
    if(!b->match && !cw.panel && !cw.help){
        cw_button(CW_ENTER_ENDLESS,"N ENDLESS",0);
        cw_button(CW_ENTER_ADVENTURE,"F6 ADVENTURE",0);
        cw_button(CW_ENTER_SHAPES,"Y SHAPES",0);
        if(!ts_cw_fixed_loads(a) && !a->pending){
            const TsCwEcho *e=&a->echo;
            cw_button(CW_ECHO,e->mode?"F3 END":"F3 ECHO",e->mode);
            if(e->mode){
                int color=e->count<4?CW_MINT:CW_AMBER;
                cw_box(19,113,231,97,CW_INK);cw_box(19,113,3,97,color);
                cw_text(32,122,e->mode==CW_ECHO_MEMORY?"ECHO / MEMORY":"ECHO / GUIDED",color);
                for(int k=0;k<8;k++)cw_box(33+k*26,146,21,8,k>=e->count?CW_EDGE:k<4?CW_MINT:CW_AMBER);
                if(cw.sound.playing && b->bpm)cw_box(33+26*(cw.step/2),156,21,3,CW_WHITE);
                const char *next=e->count<4?"PICK ANY STAR":e->count<7?"RETRACE 3  2  1":
                    e->count==7?"RETURN HOME":b->bpm?"PHRASE LOOPING":"DONE / BPM OFF";
                cw_text(32,163,next,CW_WHITE);
                cw_text(32,185,e->count==8?"F2 WAV + SCORE":"I HINT   P AUTO",CW_SILVER);
            }
        }
    }
    if(b->match && !cw.panel && !cw.help){
        char row[48];
        unsigned fit=ts_cw_fit(a);
        int joined=0;
        for(unsigned bits=fit;bits;bits&=bits-1)joined++;
        char status[4][48];
        TsCwPassage pass=ts_cw_passage(b);
        if(pass.name)snprintf(status[0],sizeof status[0],"AV-%02d  %s",b->stage,pass.name);
        else if(a->form)snprintf(status[0],sizeof status[0],"LV %02d  %s",b->stage,ts_cw_form[a->form]);
        else if(a->chute)snprintf(status[0],sizeof status[0],"LV %02d  HINGE",b->stage);
        else if(a->goals)snprintf(status[0],sizeof status[0],"LV %02d  %s",b->stage,a->advanced?"DELIVERY":"WAREHOUSE");
        else snprintf(status[0],sizeof status[0],"LV %02d   JOIN %d",b->stage,ts_cw_goal(b));
        if(a->form)snprintf(status[1],sizeof status[1],"%d/4 FIT  %u PTS",joined,a->points);
        else if(a->goals)snprintf(status[1],sizeof status[1],"%u/%d PADS %u PTS",a->groups,a->advanced?4:a->count-1,a->points);
        else snprintf(status[1],sizeof status[1],"%u/%u SETS  %u PTS",a->groups,ts_cw_sets(b),a->points);
        if(cw.flight)snprintf(status[2],sizeof status[2],"%s",cw.flight==1?"LEVEL CLEAR":"LANDING");
        else if(ts_cw_open(b))snprintf(status[2],sizeof status[2],"%s",cw.grid?"WALK TO OUT":"FOLLOW THE GLOW");
        else if(a->form)snprintf(status[2],sizeof status[2],"%s",!a->labels[0]?"BUILD ANYWHERE":cw.grid?"MATCH THE LABELS":"MATCH THE ICONS");
        else if(a->pending)snprintf(status[2],sizeof status[2],"RELOAD IN %u S",(a->reload_ms+999)/1000);
        else if(ts_cw_hinged(a))snprintf(status[2],sizeof status[2],"+ WEIGHT TO SLIDE");
        else if(a->chute)snprintf(status[2],sizeof status[2],"SIDE CHUTE LAST");
        else if(a->advanced && a->goals)snprintf(status[2],sizeof status[2],"BASE TO ITS PAD");
        else if(pass.name && ((pass.span[0]|pass.span[1])&a->voids))
            snprintf(status[2],sizeof status[2],"PUSH ONTO A REEL");
        else if(a->goals)snprintf(status[2],sizeof status[2],"COVER AMBER PADS");
        else if(ts_cw_mixed(a,a->selected))snprintf(status[2],sizeof status[2],"%s %s",a->extra[a->selected]==2?
            "SIDE MATCH":"DROP",ts_cw_material[ts_cw_top(a,a->selected)]);
        else if(cw.clearing && cw.burst_cell)snprintf(status[2],sizeof status[2],"%s",cw.blast?"BLAST  +250":
            cw.action.patched?"LOCK OPEN  +300":"GATE OPEN  +150");
        else if(a->gate)snprintf(status[2],sizeof status[2],"PAIR PINK SPHERES");
        else if(a->fuse)snprintf(status[2],sizeof status[2],"FIRE NEXT TO FUSE");
        else if(a->socket)snprintf(status[2],sizeof status[2],"%s %s",a->delivery?"DELIVER":"PATCH WITH",ts_cw_material[a->required]);
        else if(cw.clearing)snprintf(status[2],sizeof status[2],"MATCH   X%u",a->combo);
        else snprintf(status[2],sizeof status[2],"NEXT SCORE  X%u",a->combo+1);
        if(pass.name)snprintf(status[3],sizeof status[3],"TEMPLE %d/%d  BRIDGES %d/%d",
            (b->stage-1)%CW_CHAMBERS+1,CW_CHAMBERS,!(pass.span[0]&a->voids)+
            (pass.span[1] && !(pass.span[1]&a->voids)),pass.span[1]?2:1);
        else if(b->warehouse>0 && b->campaign==CW_WAREHOUSE)snprintf(status[3],sizeof status[3],"BOXOBAN   WH-%d",b->stage);
        else if(b->warehouse>0)snprintf(status[3],sizeof status[3],"BOXOBAN   %02d / 64",b->warehouse);
        else if(b->warehouse<0)snprintf(status[3],sizeof status[3],"LOCAL ROOM");
        else if(a->form)snprintf(status[3],sizeof status[3],"SHAPES    %08X",(unsigned)b->puzzle_seed);
        else if(b->campaign==CW_ENDLESS)snprintf(status[3],sizeof status[3],"ENDLESS   %08X",(unsigned)b->puzzle_seed);
        else if(a->socket && (a->gate || a->fuse))
            snprintf(status[3],sizeof status[3],"%s %s",a->delivery?"DELIVER":"PATCH WITH",ts_cw_material[a->required]);
        else snprintf(status[3],sizeof status[3],"%s   /   %s",ts_cw_room(b),ts_cw_material[b->floor]);
        int width=186;
        for(int i=0;i<4;i++)width=SDL_max(width,18+10*(int)strlen(status[i]));
        const int ink[]={CW_MINT,CW_WHITE,a->gate?0xff86cd:CW_AMBER,CW_SILVER};
        cw_box(16,64,width,68,CW_INK);cw_box(16,64,2,68,CW_MINT);
        for(int i=0;i<4;i++)cw_caption(26,70+15*i,status[i],ink[i]);
        TsCwPiece incoming;
        int timed=b->clock_mode!=CW_UNTIMED && ts_cw_incoming(b,&incoming);
        int color=timed && b->clock_ms<=5000?CW_RED:CW_AMBER;
        int show_timer=!ts_cw_fixed_loads(a) && (cw.grid || !ts_cw_open(b));
        if(show_timer){
            cw_box(750,72,205,56,CW_INK);cw_box(952,72,3,56,color);
        }
        if(a->form)cw_form_card(a,fit);
        else if(a->goals && a->advanced && !ts_cw_open(b)){
            cw_box(750,72,205,132,CW_INK);
            cw_box(952,72,3,132,CW_MINT);
            cw_text(779,82,"DELIVERIES",CW_MINT);
            int y=108;
            for(int n=0;n<64;n++)if(a->pad[n]){
                int mat=a->pad[n]-1,done=!!(a->filled&(UINT64_C(1)<<n));
                if(cw.grid){
                    snprintf(row,sizeof row,"%s  %s",done?"OK":cw_code[mat],ts_cw_material[mat]);
                    cw_text(779,y,row,done?CW_EDGE:cw_tint[mat]);
                }else{
                    cw_sprite(mat,(SDL_Rect){778,y-4,23,23},0,0,0);
                    cw_box(812,y+4,110,6,done?CW_MINT:cw_tint[mat]);
                    if(!done)cw_box(814,y+6,106,2,CW_INK);
                }
                y+=23;
            }
        }else if(timed){
            cw_sprite(incoming.material,(SDL_Rect){758,76,46,47},0,0,0);
            snprintf(row,sizeof row,"T DROP %2u S",(b->clock_ms+999)/1000);
            cw_text(811,81,row,color);
            int on=ts_cw_at(a,incoming.x,incoming.y);
            snprintf(row,sizeof row,"%s%s",on>0?"ADD ":"",cw.grid?ts_cw_material[incoming.material]:"");
            cw_text(811,103,row,CW_WHITE);
            cw_box(750,126,205*b->clock_ms/ts_cw_interval(b),2,color);
            if(b->clock_ms<=5000){
                if(cw.grid){
                    cw_color(color,255);
                    SDL_RenderDrawRect(cw.r,&(SDL_Rect){CW_GX+CW_CELL*incoming.x+2,CW_GY+CW_CELL*incoming.y+2,51,51});
                }else cw_mark(incoming.x,incoming.y,color,1);
            }
        }else if(show_timer)cw_center(852,94,ts_cw_open(b)?"HATCH OPEN":b->clock_mode==CW_UNTIMED?"T DROPS OFF":"DROPS HELD",CW_MINT);
    }
    if(cw.fade_pct && cw.sound.playing)cw_box(8,654,960*(100-cw.fade_pct)/100,3,CW_MINT);
    static const char *const names[CW_CAMPAIGNS]={"J MIXED","J WAREHOUSE","J MATCH","J ENDLESS","J SHAPES","J ADVANCED","J ADVENTURE"};
    if(!cw.until)cw_button(CW_CAMPAIGN,names[b->campaign],b->campaign!=CW_MIXED);
    cw_button(CW_GRID,"G GRID",cw.grid);
    static const char *const actors[CW_ACTORS]={"C CAT","C SASNA","C ZOYA"};
    cw_button(CW_ACTOR,actors[cw.actor],1);
    int slot=a->selected;
    int locked=(ts_cw_fixed_loads(a) && b->match) || ts_cw_stack_locked(b,slot);
    cw_button(CW_LOCK,a->echo.mode?"WALK ONLY":b->match && ts_cw_jammed(a,slot)?"JAMMED":locked?"PUSH ONLY":b->push_only?"K PUSH ONLY":"K PULL OK",b->push_only || locked);
    int tile=cw.sound.texture[slot].data!=NULL,card=cw.sound.link[slot].id!=0;
    if(!cw.until){
        cw_box(19,592,352,54,CW_INK);cw_box(19,592,3,54,tile || card?CW_MINT:CW_EDGE);
        char line[48];
        if(tile){
            snprintf(line,sizeof line,"ENV  %.22s",cw.tile_name[slot]);
            cw_text(33,601,line,CW_MINT);
            cw_box(33,617,(int)SDL_clamp(cw.excitation*640.f,1.f,320.f),2,CW_MINT);
        }else cw_text(33,601,a->echo.mode?"WASD MOVE    CTRL PRESS":"WASD MOVE    SHIFT PUSH",CW_WHITE);
        if(card){
            int active=cw.card_seen&(1u<<a->selected);
            snprintf(line,sizeof line,"%s %.18s",active?"LIVE PAN":"WAIT FOR",cw.card_name[slot]);
            cw_text(33,624,line,active?CW_MINT:CW_AMBER);
        }else if(a->echo.mode)cw_text(33,624,"SHIFT+F3 NEW MEMORY TRAIL",CW_SILVER);
        else if(ts_cw_mixed(a,slot)){
            char layers[40];
            snprintf(layers,sizeof layers,"%s > %s%s%s",ts_cw_material[a->piece[slot].material],
                ts_cw_material[ts_cw_layer(a,slot,1)],a->extra[slot]==2?" > ":"",
                a->extra[slot]==2?ts_cw_material[ts_cw_top(a,slot)]:"");
            cw_text(33,624,layers,CW_AMBER);
        }else if(a->extra[slot] && b->match){
            char line[40];
            snprintf(line,sizeof line,"STACK BONUS +%d   RIM -%d",100*a->extra[slot],100*ts_cw_units(a,slot));
            cw_text(33,624,line,CW_AMBER);
        }else cw_text(33,624,b->push_only || locked?"TAB SELECT   CTRL PRESS":"ALT PULL     CTRL PRESS",CW_SILVER);
    }
    if(cw.until){
        char line[75];snprintf(line,sizeof line,"%s",cw.message);
        char *rest=NULL;
        if(strlen(line)>42){
            int n=42;while(n>32 && line[n]!=' ')n--;
            line[n]=0;rest=line+n+1;
        }
        cw_box(19,592,525,54,CW_INK);
        cw_text(33,rest?600:612,line,CW_AMBER);
        if(rest)cw_text(33,624,rest,CW_AMBER);
    }
}
static void cw_balance_dial(void)
{
    int compass=!cw.grid && (cw.spin || fabsf(cw.game.yaw)>.01f);
    const int x=1125,y=compass?175:172,r=compass?61:74;
    cw_text(997,74,"BALANCE",CW_MINT);
    float drive=ts_cw_strain(&cw.game);
    char caption[20]="X DRIVE OFF";
    if(!cw.game.clean)snprintf(caption,sizeof caption,"X DRIVE %d%%",(int)lroundf(100*drive));
    cw_button(CW_DRIVE,caption,!cw.game.clean);
    if(!cw.game.clean && drive>0)cw_box(1104,90,(int)(150*drive),3,drive>.75f?CW_RED:CW_AMBER);
    cw_oval(x,y,r,r,CW_SILVER,255);cw_oval(x,y,r-1,r-1,CW_SILVER,180);
    for(int i=0;i<48;i++){
        double s=sin(.130899694*i),c=cos(.130899694*i);
        int k=r-(i%4?6:11);cw_color(CW_WHITE,210);
        SDL_RenderDrawLine(cw.r,x+(int)(k*s),y+(int)(k*c),x+(int)(r*s),y+(int)(r*c));
    }
    cw_color(CW_MINT,225);SDL_RenderDrawLine(cw.r,x-r,y,x+r,y);
    SDL_RenderDrawLine(cw.r,x,y-r,x,y+r);
    cw_oval(x,y,8,8,CW_MINT,160);
    float angle=cw.game.yaw*.01745329252f,c=cosf(angle),sn=sinf(angle);
    float u=c*cw.game.tilt[0]-sn*cw.game.tilt[1],v=sn*cw.game.tilt[0]+c*cw.game.tilt[1],d=hypotf(u,v);
    if(compass){
        for(int i=0;i<4;i++){
            float a=angle+.6981317f+i*1.5707963f;
            int dx=(int)lroundf(74*cosf(a)),dy=(int)lroundf(72*sinf(a));
            cw_center(x+dx,y+dy-7,(const char *[]){"D","S","A","W"}[i],CW_AMBER);
        }
    }
    float s=fminf(8,(r-7)/fmaxf(.01f,d));
    for(int i=4;i>=1;i--)cw_disc(x+(int)(u*s),y+(int)(v*s),4*i,4*i,d<.85f?CW_MINT:drive>.75f?CW_RED:CW_AMBER,i==1?255:34);
    char line[32];
    if(d<.85f)snprintf(line,sizeof line,"BALANCED");
    else snprintf(line,sizeof line,"%.1f DEG  %s",d,fabsf(u)>fabsf(v)?(u<0?"LEFT":"RIGHT"):(v<0?"BACK":"FRONT"));
    if(ts_cw_gravity_active(&cw.game) && !ts_cw_open(&cw.game)){
        cw_box(1000,279,250,5,CW_EDGE);
        unsigned stress=100*cw.game.stress_ms/CW_STRESS_MS;
        cw_box(1000,279,(int)(50*SDL_clamp((d-7.f)*.5f,0.f,1.f)),5,CW_MINT);
        cw_box(1050,279,(int)stress,5,CW_AMBER);
        if(d>=9 || stress)snprintf(line,sizeof line,"%.1f DEG  STRESS %u%%",d,stress);
        else if(d>7)snprintf(line,sizeof line,"%.1f DEG  WARNING",d);
        if(cw.game.slip_ms){
            cw_box(1150,279,100*cw.game.slip_ms/CW_SLIP_MS,5,CW_RED);
            unsigned tenths=(CW_SLIP_MS-cw.game.slip_ms+99)/100;
            snprintf(line,sizeof line,"%.1f DEG  SLIP %u.%u S",d,tenths/10,tenths%10);
        }
    }
    cw_center(x,259,line,d<.85f?CW_MINT:cw.game.slip_ms?CW_RED:cw.game.stress_ms?CW_AMBER:CW_WHITE);
}
static void cw_fader(int id,const char *label,float level)
{
    int y=cw_rect[id].y+10,end=1002+(int)(244*level);
    char value[10];snprintf(value,sizeof value,"%d%%",(int)lroundf(level*100));
    cw_text(999,y-27,label,CW_MINT);cw_text(1202,y-27,value,CW_WHITE);
    cw_box(1002,y,244,6,CW_EDGE);cw_box(1002,y,end-1001,6,CW_MINT);
    cw_box(end-6,y-7,12,20,CW_MINT);cw_box(end-4,y-5,8,16,CW_INK);
}
static void cw_sound_draw(void)
{
    const TsCwBoard *b=&cw.game;
    int fm=!b->tone && cw.sound.fm.data;
    char line[60];
    cw_box(122,77,728,506,CW_EDGE);cw_box(125,80,722,500,CW_INK);
    cw_box(125,80,722,3,CW_MINT);
    cw_text(149,101,"SOUND   /   COUNTERWEIGHT",CW_MINT);
    cw_text(509,101,fm?"FM LOGIC LIVE":b->tone?"V  FIXED VOICE":"OPEN FM LOGIC",fm?CW_MINT:CW_AMBER);
    cw_button(CW_DISMISS,"BACK",0);
    snprintf(line,sizeof line,"PLATE OCT %d",b->octave);cw_button(CW_FLOOR_OCT,line,0);
    snprintf(line,sizeof line,"FM OCT %d",b->fm_octave);cw_button(CW_FM_OCT,line,fm);
    snprintf(line,sizeof line,"FM BLEND  %3d%%",(int)lroundf(100*b->fm_blend));
    cw_text(150,198,line,fm?CW_MINT:CW_WHITE);
    cw_box(430,202,350,6,CW_EDGE);
    int x=(int)lroundf(350*b->fm_blend);
    cw_box(430,202,x,6,CW_MINT);cw_box(425+x,195,10,20,CW_WHITE);
    cw_box(149,229,674,2,CW_EDGE);
    snprintf(line,sizeof line,"FADE  %d S",b->fade_seconds);cw_button(CW_FADE,line,b->fade_seconds>0);
    cw_button(CW_PIN,b->pin_floor?"FLOOR HOLD":"FLOOR AUTO",!b->pin_floor);
    snprintf(line,sizeof line,"BPM  %d",b->bpm);cw_button(CW_BPM,b->bpm?line:"BEAT OFF",b->bpm>0);
    cw_text(150,296,"CUBES",CW_SILVER);cw_text(351,296,"STRIKES PER BAR",CW_SILVER);
    static const int material[]={CW_COPPER,CW_ARGENT,CW_GOLD,CW_BRASS,CW_STEEL};
    static const int color[]={0xf28e69,0xcef3ff,0xffd351,0xe9ab54,0xc6abbf};
    const TsCwProgram *prog=&cw.sound.program;
    for(int m=0;m<CW_METALS;m++){
        int y=322+24*m,n=prog->units[material[m]];
        snprintf(line,sizeof line,"%-7s %2d",ts_cw_material[material[m]],n);
        cw_text(150,y,line,n?color[m]:CW_SILVER);
        for(int j=0;j<16;j++){
            int l=350+29*j,active=prog->rhythm[m].steps&(1u<<j);
            cw_box(l,y-1,24,16,active?color[m]:j%4?0x33283c:0x56425b);
            if(cw.sound.playing && b->bpm && cw.step==(unsigned)j)
                cw_box(l,y+16,24,3,CW_WHITE);
        }
    }
    cw_box(149,449,674,2,CW_EDGE);
    int count=cw.bound[cw.binding_material];
    cw_button(CW_SOUND_LINKS,"CARD LINKS",cw.links.automatic!=0);
    cw_button(CW_BIND_MAT,ts_cw_material[cw.binding_material],0);
    snprintf(line,sizeof line,"UNLINK  %d",count);
    cw_button(CW_BIND,count?line:"LINK SELECTED",count>0);
    if(count)snprintf(line,sizeof line,"%d CARD%s FOLLOW %s   /   LEVEL %d%%",count,
        count==1?"":"S",ts_cw_material[cw.binding_material],
        40+10*SDL_min(6,prog->units[cw.binding_material]));
    else snprintf(line,sizeof line,"SELECT AUDIO CARDS IN MOSAIC TO LINK THEIR LEVEL");
    cw_text(150,507,line,count?CW_MINT:CW_WHITE);
    cw_button(CW_BANK_OPEN,"U MATERIALS",0);
    cw_button(CW_SCORE_OPEN,"F2 SCORE",cw.score.recording || cw.score.home);
    if(cw.track.id)cw_button(CW_STORE,"STORE SETUP",0);
}

static void cw_score_draw(void)
{
    const CwScore *s=&cw.score;
    unsigned ms=s->recording || s->home?s->position:s->duration;
    char line[72];
    cw_box(122,77,728,506,CW_EDGE);cw_box(125,80,722,500,CW_INK);
    cw_box(125,80,722,3,CW_MINT);
    cw_text(150,101,"PERFORMANCE SCORE",CW_MINT);
    cw_button(CW_DISMISS,"BACK",0);
    snprintf(line,sizeof line,"%s   %02u:%02u.%03u    %u CUES",
        s->recording?"RECORDING":s->home?"PLAYING":s->count?"READY":"EMPTY",
        ms/60000,ms/1000%60,ms%1000,s->count);
    cw_text(150,147,line,s->recording?CW_RED:CW_WHITE);
    if(!s->home)cw_button(CW_SCORE_RECORD,s->recording?"FINISH + SAVE":"RECORD MOVES",s->recording);
    if(!s->recording)cw_button(CW_SCORE_REPLAY,s->home?"STOP REPLAY":"REPLAY",s->home!=NULL);
    cw_button(CW_SCORE_LOOP,s->loop?"LOOP ON":"LOOP OFF",s->loop);
    cw_box(150,249,670,6,CW_EDGE);
    if(s->duration)cw_box(150,249,(int)(670ULL*SDL_min(s->position,s->duration)/s->duration),6,CW_MINT);
    if(s->recording){
        cw_text(150,284,s->paired?"RECORDING WAV + SCORE":"RECORDING MOVES ONLY",CW_RED);
        cw_text(150,331,"P   AUTOPILOT     ARROW   TAKE OVER",CW_WHITE);
        cw_text(150,376,"FINISH + SAVE KEEPS THE PAUSE AT THE END",CW_SILVER);
    }else if(s->home){
        cw_text(150,284,"U   TRY A DIFFERENT BANK DURING REPLAY",CW_WHITE);
        cw_text(150,331,"STOP REPLAY TO RETURN TO YOUR PUZZLE",CW_WHITE);
        cw_text(150,376,"THEN PICK A MOVE TO START A NEW TAKE",CW_SILVER);
    }else if(!s->unsaved){
        cw_button(CW_SCORE_PAIR,"WAV + SCORE",0);
        if(s->has_bank){
            cw_button(CW_SCORE_BANK,"RECALL BANK",0);
            unsigned t=cw_cue_time(s->cue+s->fork);
            snprintf(line,sizeof line,"BRANCH POINT   %02u:%02u.%03u   CUE %u",
                t/60000,t/1000%60,t%1000,s->fork+1);
            cw_text(150,330,line,CW_MINT);
            cw_button(CW_SCORE_PREV,"< MOVE",0);cw_button(CW_SCORE_NEXT,"MOVE >",0);
            cw_button(CW_SCORE_BRANCH,"BRANCH + RECORD",0);
        }else{
            cw_text(150,337,"PAIR YOUR NEXT SCORE WITH A BOARD WAV",CW_WHITE);
            cw_text(150,377,"F2   FINISH + SAVE     U   MATERIALS",CW_SILVER);
        }
    }else cw_text(150,321,"SCORE IN MEMORY / RETRY BEFORE CLOSING",CW_RED);
    cw_box(150,429,670,2,CW_EDGE);
    cw_text(150,457,"DROP A .CWSCORE FILE ON THE BOARD TO LOAD IT",CW_MINT);
    cw_text(150,492,"P   AUTOPILOT     ARROW   TAKE OVER",CW_SILVER);
    if(s->unsaved)cw_button(CW_SCORE_SAVE,"RETRY SAVE",1);
    else if(s->count){
        snprintf(line,sizeof line,"INITIAL SEED  %08X",(unsigned)cw_get(s->cue->bytes+4,4));
        cw_text(150,545,line,CW_SILVER);
    }
}

static void cw_bank_draw(void)
{
    int i=cw.material;
    const TsCwBankRecipe *r=&cw.recipe;
    char line[74];
    cw_box(122,77,728,506,CW_EDGE);cw_box(125,80,722,500,CW_INK);
    cw_box(125,80,722,3,CW_MINT);
    cw_text(150,101,"MATERIALS",CW_MINT);
    if(cw.job){
        int total=0;
        for(unsigned bits=cw.job->make;bits;bits&=bits-1)total++;
        snprintf(line,sizeof line,"RENDERING %d/%d",SDL_AtomicGet(&cw.job->done),total);
    }else snprintf(line,sizeof line,"SEED %08X",(unsigned)r->seed);
    cw_text(333,101,line,CW_SILVER);cw_button(CW_DISMISS,"BACK",0);
    cw_button(CW_BANK_LINKS,"CARD LINKS",cw.links.automatic!=0);
    cw_button(CW_SOURCE,r->source==CW_NATIVE?"FM / PLATE":"BANK ON",r->source!=CW_NATIVE);
    cw_button(CW_ROLL,"GENERATE",0);cw_button(CW_FROM_LIBRARY,"LIBRARY",0);
    cw_button(CW_EVOLVE,"EVOLVE",0);
    for(int j=0;j<CW_SLOTS;j++){
        int x=150+(j%4)*168,y=187+(j/4)*38;
        int ready=cw.materials.texture[j].frames!=0;
        cw_box(x,y,162,32,j==i?CW_MINT:CW_EDGE);
        cw_box(x+2,y+2,158,28,CW_INK);
        snprintf(line,sizeof line,"%c %-8s %c",r->locked&(1u<<j)?'*':' ',ts_cw_material[j],
            !ready?'-':r->parent[j]?'G':r->cards&(1u<<j)?'C':'T');
        cw_text(x+7,y+8,line,ready?CW_MINT:CW_SILVER);
    }
    cw_button(CW_PICK_MAT,ts_cw_material[i],0);cw_button(CW_BANK_LOCK,
        r->locked&(1u<<i)?"LOCKED":"LOCK",r->locked&(1u<<i));
    cw_button(CW_NEW_PARENT,"ROLL ONE",0);cw_button(CW_VARY,"VARY",0);
    cw_button(CW_REPLACE_TILE,"REPLACE FROM TILE",0);cw_button(CW_REPLACE_CARD,"REPLACE FROM CARD",0);
    TsCwTexture t=cw.materials.texture[i];
    if(t.frames){
        for(int k=0;k<319;k++){
            float v=t.data[(size_t)t.frames*k/319];
            int h=1+(int)(fabsf(v)*16);
            cw_box(150+k,423-h,1,h*2,CW_MINT);
        }
        snprintf(line,sizeof line,"%s   %.2f S",r->parent[i]?"GENERATED":r->cards&(1u<<i)?"CARD":"TILE",
                 (double)t.frames/cw.sound.program.rate);
        cw_text(499,414,line,CW_WHITE);
    }else cw_text(150,414,"EMPTY / GENERATE OR REPLACE A SOUND",CW_SILVER);
    cw_button(CW_KEEP,"KEEP TILE",0);cw_button(CW_KEEP_CARD,"KEEP CARD",0);
    cw_button(CW_POPULATE,"POPULATE TILES",0);
    static const char *const mode[]={"PER LEVEL  OFF","PER LEVEL  NEW","PER LEVEL  VARY"};
    cw_button(CW_LEVEL_BANK,mode[cw.per_level],cw.per_level!=CW_LEVEL_OFF);
    cw_caption(376,500,"* LOCKED   G GENERATED   T TILE   C CARD",CW_SILVER);
    cw_caption(376,515,(cw.links.automatic&(1u<<CW_DEAL_SOUNDS))?"CARD SOUNDS AUTO HAS PRIORITY":
        !cw.per_level?"KEEP THIS BANK BETWEEN LEVELS":
        cw.per_level==CW_LEVEL_NEW?"NEW FM EACH ROOM / KEEP LOCKS AND TILES":"VARY FM EACH ROOM / KEEP LOCKS AND TILES",CW_MINT);
    if(cw.track.id){
        cw_button(CW_ROUTE,cw.route==CW_FILTER?"FILTER":cw.route==CW_HYBRID?"HYBRID":"INSTRUMENT",cw.route!=0);
        snprintf(line,sizeof line,"HYBRID IN  %d%%",cw.balance);
        cw_button(CW_INPUT_BALANCE,line,cw.route==CW_HYBRID);
        cw_button(CW_STORE,"STORE SETUP",0);
    }else cw_text(150,545,"U OR ESC TO RETURN",CW_WHITE);
}

static void cw_help_draw(void)
{
    static const char *const lines[]={
        "F3 ECHO TRAIL   SHIFT+F3 MEMORY   IN FREE PLAY",
        "F4 SPIN   32 BEATS / QUARTER TURN PER PUSH / OFF",
        "BRACKETS TURN 90   HOME RESET   F5 FREE PLAY FALL",
        "M MATCH   J CAMPAIGN   SHIFT+J BACK   F6 ADVENTURE",
        "N ENDLESS    Y SHAPES     SHIFT + N OR Y REROLL",
        "CTRL+C/V LEVEL CODE   WH-20   AUTO RESUME ON OPEN",
        "I LIGHT NEXT STEP OR PUSH   R RESCUE   Z UNDO",
        "ADVANCED  BASE TO MATCHING PAD THEN PUSH TOP ON",
        "PAIR CAPS FROM SIDE OR ABOVE   11 DEG SLIPS IN 5S",
        "WAREHOUSE   PUSH ONE CUBE ONTO EACH AMBER PAD",
        "HINGE   ADD WEIGHT TO THE LAST CUBE WITH +",
        "PINK PAIR OPENS A GATE   FIRE AT A FUSE BLASTS",
        "PUSH THE NAMED CUBE INTO A HOLE OR DELIVERY PAD",
        "WASD OR ARROWS   MOVE     SHIFT PUSH   ALT PULL",
        "K PUSH ONLY    CTRL PRESS    B HITS ON / AVATAR / OFF",
        "E MATERIAL  CLICK CELL OR CUBE  ENTER DROP",
        "STACKS PUSH ONLY   +100 PER EXTRA   RIM -100",
        "SHIFT+R RETRY   DRAG IN A SMALL XSB ROOM",
        "T TIMER   Q FLOOR   X DRIVE   C CAT/SASNA/ZOYA   G GRID",
        "P AUTOPILOT   MOVE TO TAKE OVER   SPACE PLAY",
        "L SOUND   U MATERIALS   F2 PERFORMANCE SCORE",
        "V AUTO FM / PLATE / SUB / BELL    O FM OCTAVE",
        "SHIFT+L CARD LINKS    + TILE OR + CARD FOR ONE PIECE",
        "REC  WAV IN CAPTURES     TO MOSAIC  ADD TAKE",
        "SHIFT+BACKSPACE  DSP PANIC    H  CLOSE HELP"
    };
    cw_box(106,80,760,536,CW_EDGE);cw_box(109,83,754,530,CW_INK);
    for(unsigned i=0;i<sizeof lines/sizeof *lines;i++)
        cw_text(143,94+i*20,lines[i],i?CW_WHITE:CW_MINT);
}
/* Fractional SDL scaling rounds individual strokes and mesh edges. Draw at
   native resolution first so those edges meet, then scale the finished image.
   At 1:1 there is no intermediate surface or extra copy. */
static int cw_begin_frame(void)
{
    float x,y;SDL_RenderGetScale(cw.r,&x,&y);
    if(cw.frame_failed || (x==floorf(x) && y==floorf(y)))return 0;
    if(!cw.frame){
        cw.frame=SDL_CreateTexture(cw.r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,CW_W,CW_H);
        if(!cw.frame){cw.frame_failed=1;return 0;}
        SDL_SetTextureBlendMode(cw.frame,SDL_BLENDMODE_NONE);
        SDL_SetTextureScaleMode(cw.frame,SDL_ScaleModeLinear);
    }
    if(SDL_SetRenderTarget(cw.r,cw.frame)<0){cw.frame_failed=1;return 0;}
    return 1;
}
static void cw_links_draw(void);
static void cw_draw(Uint32 now)
{
    static const char *const notes[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    TsCwBoard *b=&cw.game;int i=b->board.selected;
    TsCwPiece obj=b->board.piece[i];
    char line[64];
    cw_cache_scene(now);
    int scaled=cw_begin_frame();
    cw_color(CW_INK,255);SDL_RenderClear(cw.r);
    cw_box(4,4,1272,712,CW_EDGE);cw_box(7,7,1266,706,CW_INK);
    cw_button(CW_EXIT,"< TAPESISTER",0);
    if(b->match && !cw.panel && !cw.help){
        cw_button(CW_HINT,"I HINT",cw.hint.kind);
        cw_button(CW_RESCUE,"R RESCUE",cw.rescue_at!=0);
    }else credits_text(cw.r,201,18,"COUNTERWEIGHT",232,222,246,3);
    cw_button(CW_AUTO,"AUTOPILOT",cw.pilot);cw_button(CW_SPEED,cw_speed[cw.pace],0);
    cw_button(CW_PLAY,cw.sound.playing?"STOP":"PLAY",cw.sound.playing);
    snprintf(line,sizeof line,"%02u:%02u",cw.seconds/60,cw.seconds%60);
    cw_center(893,22,line,CW_WHITE);cw_button(CW_REC,cw.writer?"REC ON":"REC",cw.writer!=NULL);
    for(int j=0;j<2;j++){
        cw_text(1050,11+18*j,j?"R":"L",CW_WHITE);
        int lit=cw.peak[j]>0?SDL_clamp((int)(24+8*log10f(cw.peak[j])),0,24):0;
        for(int n=0;n<24;n++)cw_box(1070+n*8,12+18*j,6,12,n<lit?(n<19?CW_MINT:CW_AMBER):CW_EDGE);
    }
    cw_box(6,54,1266,3,CW_EDGE);cw_box(6,659,1266,3,CW_EDGE);
    cw_box(969,55,3,606,CW_EDGE);
    cw_board(now);cw_balance_dial();
    cw_box(991,289,267,2,CW_EDGE);
    cw_sprite(obj.material,(SDL_Rect){994,298,76,79},0,0,0);
    static const char *const players[CW_ACTORS]={"ZOYA CAT","SASNA","ZOYA"};
    snprintf(line,sizeof line,"%s%s",!i?players[cw.actor]:ts_cw_material[obj.material],
             b->board.extra[i]?" STACK":"");
    cw_text(1085,301,line,CW_WHITE);
    cw_button(CW_LESS,"-",0);cw_button(CW_MORE,"+",cw.hint.kind==CW_CUE_WEIGHT);
    snprintf(line,sizeof line,"%d KG",ts_cw_load(&b->board,i));cw_center(1168,336,line,CW_WHITE);
    cw_box(991,381,267,2,CW_EDGE);
    cw_button(CW_PANEL,"L SOUND",cw.panel);
    for(int n=0;n<16;n++){
        int l=1126+8*n;
        for(int m=0;m<CW_METALS;m++){
            int active=(cw.sound.program.rhythm[m].steps>>n)&1u;
            int color=m==0?0xe28962:m==1?0xdef3ff:m==2?0xffcf48:m==3?CW_AMBER:CW_SILVER;
            cw_box(l,390+m*5,6,4,active?color:CW_EDGE);
        }
        if(cw.sound.playing && b->bpm && cw.step==(unsigned)n)cw_box(l,416,6,3,CW_MINT);
    }
    cw_fader(CW_RES,"RESONANCE",b->resonance);cw_fader(CW_LEVEL,"LEVEL",b->level);
    snprintf(line,sizeof line,"Q FLOOR  %s",ts_cw_material[b->floor]);cw_button(CW_FLOOR,line,0);
    snprintf(line,sizeof line,"%s%d",notes[b->root],b->octave);cw_button(CW_KEY,line,0);
    cw_button(CW_SCALE,ts_cw_scale[b->scale],0);
    int slot=i;
    int tile=cw.sound.texture[slot].data!=NULL,card=cw.sound.link[slot].id!=0;
    cw_button(CW_TILE,tile?"- TILE":"+ TILE",tile);
    cw_button(CW_LINK,card?"- CARD":"+ CARD",card);
    cw_button(CW_MATCH,"M MATCH",b->match);
    cw_button(CW_UNDO,"Z UNDO",0);
    int codes=ts_cw_fixed_loads(&b->board) && b->warehouse>=0;
    snprintf(line,sizeof line,"E %s",ts_cw_material[b->drop]);cw_button(CW_NEXT,b->board.echo.mode?"NEW MEMORY":codes?"COPY CODE":line,0);
    int on=ts_cw_at(&b->board,b->x,b->y);
    int stack=ts_cw_can_stack(&b->board,on,b->drop);
    cw_button(CW_DROP,b->board.echo.mode?"HINT":codes?"PASTE":b->board.goals?"LOCK":stack?"STACK":"DROP",!b->board.echo.mode && stack);
    static const char *const hits[CW_HIT_MODES]={"B HITS ON","B AVATAR OFF","B ALL HITS OFF"};
    cw_button(CW_HITS,hits[b->quiet_robot],b->quiet_robot==CW_HITS_ON);
    const char *voices[]={"V AUTO PLATE","V PLATE","V SUB","V BELL"};
    const char *source=cw.route==CW_FILTER?"U FILTER":cw.route==CW_HYBRID?"U HYBRID":
        cw.sound.bank?"U MATERIALS":!b->tone && cw.sound.fm.data?"V AUTO FM":voices[b->tone];
    cw_button(CW_TONE,source,cw.route || cw.sound.bank || (!b->tone && cw.sound.fm.data));
    cw_button(CW_HELP,"?",cw.help);
    cw_button(CW_MOSAIC,cw.reader?"LOADING...":"TO MOSAIC",cw.ready);
    if(cw.score.recording){cw_box(468,15,32,27,CW_RED);cw_text(473,21,"F2",CW_INK);}
    if(cw.panel==4)cw_links_draw();
    else if(cw.panel==3)cw_score_draw();else if(cw.panel==2)cw_bank_draw();else if(cw.panel)cw_sound_draw();
    if(cw.help)cw_help_draw();
    if(cw.rescue_at)cw_reset_prompt();
    if(scaled){
        SDL_SetRenderTarget(cw.r,NULL);
        cw_color(CW_INK,255);SDL_RenderClear(cw.r);
        SDL_RenderCopy(cw.r,cw.frame,NULL,&(SDL_Rect){0,0,CW_W,CW_H});
    }
    SDL_RenderPresent(cw.r);cw.painted=now;cw.dirty=0;
}
