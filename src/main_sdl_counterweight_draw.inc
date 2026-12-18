/* Native, fixed-pixel interface. The artwork contains no UI or game state.
   Piece placement, floor tilt and picking share one board projection. */
enum {
    CW_EXIT,CW_AUTO,CW_SPEED,CW_PLAY,CW_REC,CW_LESS,CW_MORE,CW_RES,CW_LEVEL,
    CW_FLOOR,CW_KEY,CW_SCALE,CW_TILE,CW_LINK,CW_UNDO,CW_NEXT,CW_DROP,CW_HELP,
    CW_MOSAIC,CW_CONTROLS
};
static const SDL_Rect cw_rect[CW_CONTROLS]={
    {18,12,161,34},{502,12,150,34},{659,12,80,34},{757,12,85,34},{947,12,87,34},
    {1085,327,32,32},{1218,327,32,32},{998,447,252,24},{998,498,252,24},
    {997,535,254,35},{997,576,82,34},{1086,576,165,34},{997,616,118,32},{1122,616,129,32},
    {542,672,110,34},{670,672,157,34},{834,672,110,34},{958,672,50,34},{1030,672,232,34}
};
enum { CW_INK=0x120f19,CW_WHITE=0xe8ddef,CW_MINT=0x85ded0,CW_SILVER=0xbfaccc,
       CW_AMBER=0xffb56d,CW_EDGE=0x584960,CW_RED=0xff7377 };
static int cw_hit(int x,int y)
{
    SDL_Point p={x,y};
    for(int i=0;i<CW_CONTROLS;i++)if(SDL_PointInRect(&p,&cw_rect[i]))return i;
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
static void cw_button(int id,const char *s,int active)
{
    SDL_Rect q=cw_rect[id];
    int color=active?(id==CW_REC?CW_RED:CW_MINT):CW_EDGE;
    cw_box(q.x,q.y,q.w,q.h,color);
    cw_box(q.x+2,q.y+2,q.w-4,q.h-4,active?(id==CW_REC?0x5f2537:0x25413e):0x2a2232);
    cw_center(q.x+q.w/2,q.y+(q.h-14)/2,s,active?color:CW_WHITE);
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
static float cw_lift(float x,float y)
{return (x-480)*cw.game.tilt[0]*.007f+(y-296)*cw.game.tilt[1]*.011f;}
static SDL_Point cw_site(float x,float y)
{
    float u=(x+.5f)/8,v=(y+.5f)/8;
    float px=468+432*u-416*v+81*u*v;
    float py=41+200*u+264*v+42*u*v;
    return (SDL_Point){8+(int)lroundf(px),58+(int)lroundf(py*.9375f+cw_lift(px,py))};
}

static SDL_Rect cw_bounds(int i,SDL_Point p)
{
    TsCwPiece obj=cw.game.board.piece[i];
    int h=(i?100:80)+2*(obj.x+obj.y-7);
    return (SDL_Rect){p.x-h/2,p.y-h*79/100,h,h};
}

static void cw_pick(int x,int y)
{
    SDL_Point click={x,y};
    TsCwLayout *a=&cw.game.board;
    int front=-1,found=-1;
    for(int i=0;i<a->count;i++){
        SDL_Point p=cw_site(a->piece[i].x,a->piece[i].y);
        SDL_Rect box=cw_bounds(i,p);
        if(SDL_PointInRect(&click,&box) && p.y>front){front=p.y;found=i;}
    }
    if(found>=0){a->selected=found;return;}
    int best=150;
    for(int j=0;j<8;j++)for(int i=0;i<8;i++){
        SDL_Point p=cw_site(i,j);
        int d=abs(x-p.x)+2*abs(y-p.y);
        if(d<best && ts_cw_at(a,i,j)==-1){cw.game.x=i;cw.game.y=j;best=d;}
    }
}

static void cw_sprite(int mat,SDL_Rect dst,int flip)
{
    if(!cw.atlas){
        cw_box(dst.x+10,dst.y+10,dst.w-20,dst.h-20,0x574360);
        cw_center(dst.x+dst.w/2,dst.y+dst.h/2,mat==CW_ROBOT?"BOT":ts_cw_material[mat],CW_WHITE);
        return;
    }
    SDL_Rect src={(mat%3)*192+31,(mat/3)*192+22,130,150};
    if(mat==CW_ROBOT){src.x-=5;src.w+=10;}
    SDL_RenderCopyEx(cw.r,cw.atlas,&src,&dst,0,NULL,flip?SDL_FLIP_HORIZONTAL:SDL_FLIP_NONE);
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

static void cw_board(Uint32 now)
{
    SDL_Rect viewport={8,58,960,600};
    SDL_RenderSetClipRect(cw.r,&viewport);
    TsCwBoard *b=&cw.game;TsCwLayout *a=&b->board;
    static const SDL_Color shade[]={{255,255,255,255},{175,255,247,255},{255,201,147,255},
        {198,204,202,255},{140,202,255,255}};
    if(cw.stage){
        /* The tilt is affine. Copy contiguous columns with the same pixel
           offset together. This avoids software triangle rasterization on
           machines without acceleration and needs no per-frame upload. */
        SDL_SetTextureBlendMode(cw.stage,SDL_BLENDMODE_NONE);
        SDL_Color tone=shade[b->floor];
        SDL_SetTextureColorMod(cw.stage,tone.r,tone.g,tone.b);
        int h=600+(int)lroundf(cw_lift(0,640)-cw_lift(0,0));
        for(int x=0,end;x<960;x=end){
            int offset=(int)lroundf(cw_lift(x,0));
            for(end=x+1;end<960 && (int)lroundf(cw_lift(end,0))==offset;end++){}
            SDL_Rect src={x,0,end-x,640},dst={8+x,58+offset,end-x,h};
            SDL_RenderCopy(cw.r,cw.stage,&src,&dst);
        }
    }else for(int i=0;i<8;i++)for(int j=0;j<8;j++)cw_mark(i,j,CW_EDGE,1);
    SDL_Point mid=cw_site(3.5f,3.5f);
    for(int i=1;i<=5;i++)cw_oval(mid.x,mid.y,32*i,18*i,CW_MINT,185-i*26);
    cw_box(mid.x-15,mid.y,31,2,CW_WHITE);cw_box(mid.x,mid.y-10,2,22,CW_WHITE);
    if(ts_cw_at(a,b->x,b->y)==-1 && a->count<CW_PIECES)cw_mark(b->x,b->y,CW_MINT,1);
    TsCwPiece robot=a->piece[0],sel=a->piece[a->selected];
    int dx=sel.x-robot.x,dy=sel.y-robot.y;
    if(abs(dx)+abs(dy)==1 && ts_cw_at(a,sel.x+dx,sel.y+dy)==-1){
        SDL_Point p=cw_site(sel.x+dx,sel.y+dy);
        cw_disc(p.x,p.y,18,13,CW_AMBER,35);
        int sx=dx-dy,sy=dx+dy;
        for(int j=-1;j<=1;j++){
            cw_color(CW_AMBER,255);
            SDL_RenderDrawLine(cw.r,p.x-11*sx,p.y-5*sy+j,p.x+11*sx,p.y+5*sy+j);
            SDL_RenderDrawLine(cw.r,p.x+11*sx,p.y+5*sy+j,p.x+6*sx,p.y-6*sy+j);
            SDL_RenderDrawLine(cw.r,p.x+11*sx,p.y+5*sy+j,p.x-3*sx,p.y+7*sy+j);
        }
    }
    SDL_Point pos[CW_PIECES];int order[CW_PIECES];
    for(int i=0;i<a->count;i++){
        TsCwPiece obj=a->piece[i];
        float f=cw.started && !cw.fall && (i==0 || i==cw.action.body)?
            fmaxf(0,1-(now-cw.started)/158.f):0;
        pos[i]=cw_site(obj.x-f*cw.action.dx,obj.y-f*cw.action.dy);
        cw_disc(pos[i].x+8,pos[i].y+3,i?52:41,i?23:16,0x090618,130);
        int j=i;
        while(j>0 && pos[order[j-1]].y>pos[i].y){order[j]=order[j-1];--j;}
        order[j]=i;
    }
    cw_mark(sel.x,sel.y,CW_AMBER,0);
    for(int j=0;j<a->count;j++){
        int i=order[j];SDL_Rect dst=cw_bounds(i,pos[i]);
        if(cw.fall && i==cw.action.body){
            float t=fminf(1,(now-cw.started)/290.f);dst.y-=(int)(160*(1-t*t));
        }
        cw_sprite(a->piece[i].material,dst,i==0 && (b->facing==1 || b->facing==2));
    }
    if(cw.until){
        int w=12*(int)strlen(cw.message)+32;
        cw_box(486-w/2,605,w,36,CW_INK);cw_center(486,616,cw.message,CW_AMBER);
    }
    SDL_RenderSetClipRect(cw.r,NULL);
}
static void cw_balance_dial(void)
{
    const int x=1125,y=172,r=74;
    cw_text(997,74,"BALANCE",CW_MINT);
    cw_oval(x,y,r,r,CW_SILVER,255);cw_oval(x,y,r-1,r-1,CW_SILVER,180);
    for(int i=0;i<48;i++){
        double s=sin(.130899694*i),c=cos(.130899694*i);
        int k=r-(i%4?6:11);cw_color(CW_WHITE,210);
        SDL_RenderDrawLine(cw.r,x+(int)(k*s),y+(int)(k*c),x+(int)(r*s),y+(int)(r*c));
    }
    cw_color(CW_MINT,225);SDL_RenderDrawLine(cw.r,x-r,y,x+r,y);
    SDL_RenderDrawLine(cw.r,x,y-r,x,y+r);
    cw_oval(x,y,8,8,CW_MINT,160);
    float u=cw.game.tilt[0],v=cw.game.tilt[1],d=hypotf(u,v);
    float s=fminf(8,67/fmaxf(.01f,d));
    for(int i=4;i>=1;i--)cw_disc(x+(int)(u*s),y+(int)(v*s),4*i,4*i,d<.85f?CW_MINT:CW_AMBER,i==1?255:34);
    char line[32];
    if(d<.85f)snprintf(line,sizeof line,"BALANCED");
    else snprintf(line,sizeof line,"%.1f DEG  %s",d,fabsf(u)>fabsf(v)?(u<0?"LEFT":"RIGHT"):(v<0?"BACK":"FRONT"));
    cw_center(x,259,line,d<.85f?CW_MINT:CW_WHITE);
}
static void cw_fader(int id,const char *label,float level)
{
    int y=cw_rect[id].y+10,end=1002+(int)(244*level);
    char value[10];snprintf(value,sizeof value,"%d%%",(int)lroundf(level*100));
    cw_text(999,y-27,label,CW_MINT);cw_text(1202,y-27,value,CW_WHITE);
    cw_box(1002,y,244,6,CW_EDGE);cw_box(1002,y,end-1001,6,CW_MINT);
    cw_box(end-6,y-7,12,20,CW_MINT);cw_box(end-4,y-5,8,16,CW_INK);
}
static void cw_help_draw(void)
{
    static const char *const lines[]={
        "MOVE THE WEIGHTED ROBOT TO LEVEL THE PLATFORM",
        "WASD / ARROWS    WALK ONE SQUARE OR HOLD TO MOVE",
        "SHIFT + MOVE     PUSH     /     ALT + MOVE    PULL",
        "CTRL + MOVE      PRESS AGAINST A NEIGHBOR",
        "CLICK BODY       SELECT   /     - AND + CHANGE MASS",
        "CLICK FLOOR      SET LANDING    Q CHOOSE    ENTER DROP",
        "P  AUTOPILOT     MOVE TO TAKE OVER     Z  UNDO",
        "SPACE  SOUND     SHIFT+BACKSPACE  DSP PANIC",
        "F  FLOOR         SHIFT+R  RESET PIECES AND LINKS",
        "TILE             DRIVE WITH CURRENT TILE ENVELOPE",
        "LINK CARD        TRIM SELECTED MOSAIC CARD PAN / LEVEL",
        "REC              KEEP A WAV IN CAPTURES",
        "TO MOSAIC        ADD THE TAKE AT THE PLAYHEAD",
        "RIGHT CLICK      CYCLE BACKWARDS    H  CLOSE HELP"
    };
    cw_box(106,103,760,498,CW_EDGE);cw_box(109,106,754,492,CW_INK);
    for(unsigned i=0;i<sizeof lines/sizeof *lines;i++)
        cw_text(143,132+i*33,lines[i],i?CW_WHITE:CW_MINT);
}
/* Fractional SDL scaling rounds individual strokes and plate strips. Draw at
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
static void cw_draw(Uint32 now)
{
    static const char *const notes[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    TsCwBoard *b=&cw.game;int i=b->board.selected;
    TsCwPiece obj=b->board.piece[i];
    char line[64];
    int scaled=cw_begin_frame();
    cw_color(CW_INK,255);SDL_RenderClear(cw.r);
    cw_box(4,4,1272,712,CW_EDGE);cw_box(7,7,1266,706,CW_INK);
    cw_button(CW_EXIT,"< TAPESISTER",0);
    credits_text(cw.r,201,18,"COUNTERWEIGHT",232,222,246,3);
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
    cw_sprite(obj.material,(SDL_Rect){994,298,76,79},0);
    cw_text(1085,301,ts_cw_material[obj.material],CW_WHITE);
    cw_button(CW_LESS,"-",0);cw_button(CW_MORE,"+",0);
    snprintf(line,sizeof line,"%d KG",obj.kg);cw_center(1168,336,line,CW_WHITE);
    cw_box(991,381,267,2,CW_EDGE);
    SDL_Point points[251];
    for(int x=0;x<=250;x++){
        double val=sin((.18+obj.material*.021)*x)*exp(-x*(.035-.026*b->resonance));
        points[x]=(SDL_Point){998+x,404+(int)round(val*(12+9*cw.ring))};
    }
    cw_color(CW_AMBER,255);SDL_RenderDrawLines(cw.r,points,251);
    cw_fader(CW_RES,"RESONANCE",b->resonance);cw_fader(CW_LEVEL,"LEVEL",b->level);
    snprintf(line,sizeof line,"FLOOR  %s",ts_cw_material[b->floor]);cw_button(CW_FLOOR,line,0);
    snprintf(line,sizeof line,"%s1",notes[b->root]);cw_button(CW_KEY,line,0);
    cw_button(CW_SCALE,ts_cw_scale[b->scale],0);
    cw_button(CW_TILE,cw.sound.texture[i].data?"UNASSIGN":"TILE",cw.sound.texture[i].data!=NULL);
    cw_button(CW_LINK,cw.sound.link[i].id?"UNLINK":"LINK CARD",cw.sound.link[i].id!=0);
    cw_text(23,682,"WASD  MOVE    SHIFT  PUSH    CTRL  PRESS",CW_WHITE);
    cw_button(CW_UNDO,"Z UNDO",0);
    snprintf(line,sizeof line,"Q %s",ts_cw_material[b->drop]);cw_button(CW_NEXT,line,0);
    cw_button(CW_DROP,"DROP",0);cw_button(CW_HELP,"?",cw.help);
    cw_button(CW_MOSAIC,"TO MOSAIC",cw.ready);
    if(cw.help)cw_help_draw();
    if(scaled){
        SDL_SetRenderTarget(cw.r,NULL);
        cw_color(CW_INK,255);SDL_RenderClear(cw.r);
        SDL_RenderCopy(cw.r,cw.frame,NULL,&(SDL_Rect){0,0,CW_W,CW_H});
    }
    SDL_RenderPresent(cw.r);cw.painted=now;cw.dirty=0;
}
