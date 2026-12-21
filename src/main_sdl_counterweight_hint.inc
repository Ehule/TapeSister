/* A hint is one board-space action. Project it after the pieces so that a
   stack cannot hide the destination. Nothing here runs the solver. */
static SDL_FPoint cw_hint_point(float x,float y)
{
    if(cw.grid)return (SDL_FPoint){CW_GX+(x+.5f)*CW_CELL,CW_GY+(y+.5f)*CW_CELL};
    return cw_project(x,y,0);
}

static void cw_hint_line(SDL_FPoint a,SDL_FPoint b,int r,int color)
{
    float dx=b.x-a.x,dy=b.y-a.y,k=r/fmaxf(1,hypotf(dx,dy));
    float x=-dy*k,y=dx*k;
    cw_quad((SDL_FPoint){a.x-x,a.y-y},(SDL_FPoint){b.x-x,b.y-y},
            (SDL_FPoint){b.x+x,b.y+y},(SDL_FPoint){a.x+x,a.y+y},color);
    cw_disc((int)lroundf(a.x),(int)lroundf(a.y),r,r,color,255);
    cw_disc((int)lroundf(b.x),(int)lroundf(b.y),r,r,color,255);
}

static void cw_hint_outline(SDL_FPoint *points,int count,int color)
{
    for(int w=4;w>=2;w-=2)
        for(int j=0;j<count;j++)
            cw_hint_line(points[j],points[(j+1)%count],w,w==4?CW_INK:color);
}

static void cw_hint_cell(int x,int y,int color)
{
    float r=.43f;
    SDL_FPoint rim[]={cw_hint_point(x-r,y-r),cw_hint_point(x+r,y-r),
        cw_hint_point(x+r,y+r),cw_hint_point(x-r,y+r)};
    cw_hint_outline(rim,4,color);
}

static void cw_hint_draw(void)
{
    CwHint h=cw.hint;
    if(!h.kind || cw.score.home || cw.flight)return;
    const TsCwLayout *a=&cw.game.board;
    SDL_FPoint to=cw_hint_point(h.x,h.y);
    int x=(int)lroundf(to.x),y=(int)lroundf(to.y);
    if(h.kind!=CW_CUE_WEIGHT)cw_hint_cell(h.x,h.y,0x70ffdc);
    if(h.kind==CW_CUE_WALK){
        cw_disc(x,y,11,9,CW_INK,255);
        cw_disc(x,y,8,6,0x70ffdc,255);
        cw_disc(x,y,4,3,CW_WHITE,255);
        return;
    }
    if(h.kind==CW_CUE_DROP){
        cw_sprite(cw.game.drop,(SDL_Rect){x-16,y-21,32,32},0,0,0);return;
    }
    if(h.body<=0 || h.body>=a->count)return;
    TsCwPiece p=a->piece[h.body];
    if(cw.grid || p.material>=CW_PLAYER)cw_hint_cell(p.x,p.y,CW_AMBER);
    else{
        SDL_FPoint base[7],cap[7];
        cw_corners(base,p.x,p.y,0,CW_CUBE);
        cw_corners(cap,p.x,p.y,a->extra[h.body]*CW_CUBE,CW_CUBE);
        for(int k=2;k<=4;k++)cap[k]=base[k];
        cw_hint_outline(cap,6,CW_AMBER);
    }
    if(h.kind!=CW_CUE_PUSH)return;
    SDL_FPoint from=cw_hint_point(p.x,p.y);
    float dx=to.x-from.x,dy=to.y-from.y,len=fmaxf(1,hypotf(dx,dy));
    dx/=len;dy/=len;
    float back=fmaxf(13,len*.63f);
    SDL_FPoint tail={to.x-back*dx,to.y-back*dy},tip={to.x+11*dx,to.y+11*dy};
    for(int w=5;w>=3;w-=2){
        int color=w==5?CW_INK:CW_AMBER;
        cw_hint_line(tail,tip,w,color);
        for(int s=-1;s<=1;s+=2)
            cw_hint_line(tip,(SDL_FPoint){to.x-2*dx+s*10*dy,to.y-2*dy-s*10*dx},w,color);
    }
}
