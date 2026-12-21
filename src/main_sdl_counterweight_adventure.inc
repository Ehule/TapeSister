/* Deck-space inlays. Give each circuit a colour and a different number
   of reel holes / rail stripes, so colour is never the only cue. */
static SDL_FPoint cw_inlay_point(int n,float x,float y)
{
    x+=n%8;y+=n/8;
    if(!cw.grid)return cw_project(x,y,.01f);
    return (SDL_FPoint){CW_GX+(x+.5f)*CW_CELL,CW_GY+(y+.5f)*CW_CELL};
}

static void cw_inlay_disc(int n,float x,float y,float radius,int ink)
{
    SDL_FPoint c=cw_inlay_point(n,x,y);
    float k=cw.grid?CW_CELL:74.5f;
    cw_disc((int)lroundf(c.x),(int)lroundf(c.y),(int)lroundf(radius*k),
            (int)lroundf(radius*k*(cw.grid?1:.5f)),ink,255);
}

static void cw_reel_switch(int n,int circuit,int lit)
{
    int ink=lit?CW_MINT:circuit?0xff82bc:0x62d8ff;
    cw_inlay_disc(n,0,0,.46f,CW_INK);
    cw_inlay_disc(n,0,0,.423f,ink);
    cw_inlay_disc(n,0,0,.37f,0x34223d);
    cw_inlay_disc(n,0,0,.326f,ink);
    int holes=circuit?5:3;
    for(int i=0;i<holes;i++){
        float t=6.2831853f*i/holes;
        cw_inlay_disc(n,.205f*cosf(t),.205f*sinf(t),circuit?.084f:.104f,CW_INK);
    }
    cw_inlay_disc(n,0,0,.08f,CW_INK);
    cw_inlay_disc(n,0,0,.045f,CW_WHITE);
}

static void cw_rail(int n,int along_y,float s,float t,float ds,float dt,int ink)
{
    if(along_y){
        float v=s;s=t;t=v;v=ds;ds=dt;dt=v;
    }
    cw_quad(cw_inlay_point(n,s,t),cw_inlay_point(n,s+ds,t),
            cw_inlay_point(n,s+ds,t+dt),cw_inlay_point(n,s,t+dt),ink);
}

static void cw_bridge(int n,int circuit,int up,Uint32 now)
{
    int ink=circuit?0xff82bc:0x62d8ff;
    uint64_t solid=~(cw.game.board.voids|cw.game.board.posts);
    int vertical=n%8==0 || n%8==7 || !(solid&(UINT64_C(1)<<(n-1))) ||
                 !(solid&(UINT64_C(1)<<(n+1)));
    float rise=1;
    if(up && (cw.lifting&(UINT64_C(1)<<n)) && now-cw.lift_at<390)
        rise=(now-cw.lift_at)/390.f;
    /* Two half decks slide over the void. The reel latches mechanically. */
    cw_rail(n,vertical,-.5f,-.5f,1,1,0x10091a);
    for(int side=0;side<2;side++){
        float r=side?.38f:-.43f;
        if(up){
            cw_rail(n,vertical,-.5f,r,1,.05f,CW_MINT);
            for(int i=0;i<5;i++){
                float edge=.1f*i*rise;
                cw_rail(n,vertical,side?.5f-edge-.09f:edge-.5f,-.35f,.088f,.70f,
                        (i%2)?0x487978:0x325456);
            }
        }else{
            for(int j=0;j<4;j++)cw_rail(n,vertical,-.46f+j*.25f,r,.14f,.04f,ink);
            cw_rail(n,vertical,side?.42f:-.5f,-.48f,.08f,.96f,0xa0624b);
        }
    }
    for(int i=0;i<=circuit;i++)cw_rail(n,vertical,-.21f,.12f*(i-.5f*circuit)-.025f,.42f,.05f,up?CW_MINT:ink);
}

static void cw_passage_marks(TsCwPassage p,int n,Uint32 now)
{
    uint64_t bit=UINT64_C(1)<<n;
    for(int k=0;k<2;k++){
        int up=!(cw.game.board.voids&p.span[k]);
        if(bit&p.span[k])cw_bridge(n,k,up,now);
        if(bit&p.key[k])cw_reel_switch(n,k,up);
    }
}
