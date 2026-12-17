static void sp_box(int x,int y,int w,int h,int r,int g,int b)
{
    SDL_Rect q={x,y,w,h};SDL_SetRenderDrawColor(sp.renderer,r,g,b,255);SDL_RenderFillRect(sp.renderer,&q);
}
static void sp_text(int x,int y,const char *s,int bright)
{credits_text(sp.renderer,x,y,s,bright?251:187,bright?221:169,bright?192:207,2);}
static void sp_button(int x,int y,int w,const char *s,int lit)
{
    sp_box(x,y,w,33,lit?134:64,lit?64:44,lit?37:79);
    sp_text(x+(w-12*(int)strlen(s))/2,y+10,s,1);
}
static const int sp_keyx[]={0,1,2,3,4,6,7,8,9,10,11,12};
static SDL_Rect sp_key(int k)
{
    int black=sp_keyx[k]&1;
    return (SDL_Rect){16+sp_keyx[k]*54+black*25,438,black?58:106,black?42:74};
}
static SDL_Rect sp_rect(int i)
{return (SDL_Rect){SP_X+(i%4)*110,61+(i/4)*109,102,100};}

static void sp_photo(float row)
{
    const TsSpectralRecipe *p=&sp_current()->p;
    const TsSpectralField *f=&sp.field[sp.bank.selected];
    int w=sp.view.width,h=sp.view.height;
    SDL_Rect dst={16,56,528,297};
    if(w){
        if(sp.dirty)SDL_UpdateTexture(sp.texture,&(SDL_Rect){0,0,w,h},sp.view.rgb,w*4);
        sp.dirty=0;
        SDL_RenderCopy(sp.renderer,sp.texture,&(SDL_Rect){0,0,w,h},&dst);
    }else sp_box(16,56,528,297,12,7,18);
    SDL_SetRenderDrawBlendMode(sp.renderer,SDL_BLENDMODE_BLEND);
    for(int x=0;x<48;x++){
        if(!(p->mask&(1u<<(x/4)))){
            /* Muting is acoustic. The source stays visible beneath the shade. */
            SDL_SetRenderDrawColor(sp.renderer,7,4,15,151);
            SDL_RenderFillRect(sp.renderer,&(SDL_Rect){16+x*11,56,11,297});
        }else for(int y=0;y<24;y++){
            int v=f->grid[y*48+x];
            int alpha=w?sp.bank.overlay*(40+v*215/255)/100:255;
            SDL_SetRenderDrawColor(sp.renderer,18+v*230/255,8+v*v/355,25+v*v/620,alpha);
            SDL_RenderFillRect(sp.renderer,&(SDL_Rect){16+x*11,56+y*297/24,11,(y+1)*297/24-y*297/24});
        }
        if(!(x%4)){
            SDL_SetRenderDrawColor(sp.renderer,19,12,28,108);
            SDL_RenderFillRect(sp.renderer,&(SDL_Rect){16+x*11,56,1,297});
        }
    }
    SDL_SetRenderDrawBlendMode(sp.renderer,SDL_BLENDMODE_NONE);
    for(int k=0;k<12;k++){
        int on=(p->mask>>k)&1;
        if(on)sp_box(16+k*44,354,43,3,229,146,82);
        sp_text(25+k*44,364,sp_note[k],on);
    }
    if((sp.run&sp_bit()) || sp.filter || sp.monitor){
        int y=56+(int)(295*row);
        sp_box(16,y,528,1,38,21,34);sp_box(16,y+1,528,1,255,244,201);
    }
}

static void sp_draw(unsigned notes,float row,Uint32 now)
{
    if(!window_drawable(sp.window) || (sp.last_draw && now-sp.last_draw<45))return;
    sp.last_draw=now;
    SDL_SetRenderDrawColor(sp.renderer,24,16,32,255);SDL_RenderClear(sp.renderer);
    SpPad *pad=sp_current();TsSpectralRecipe *p=&pad->p;
    char t[100];
    snprintf(t,sizeof t,"SPECTRAL RETURN / %02d",sp.bank.selected+1);sp_text(16,20,t,1);
    const char *state=pad->frozen.width?"FROZEN":sp.error?"TX ERROR":sp.live.width==384?"COLOR":sp.live.width?"LUMA":sp.socket?"WAIT HR":"LOCAL";
    sp_text(284,20,state,0);
    sp_button(400,10,98,sp.run&sp_bit()?"STOP":"RUN",sp.run&sp_bit());
    sp_button(506,10,126,"STOP ALL",0);
    sp_button(640,10,130,"HR NET",0);
    sp_photo(row);
    sp_button(556,56,214,p->drone?"MODE  DRONE":"MODE  MOTION",p->drone);
    snprintf(t,sizeof t,"SEED %08X",p->seed);sp_button(556,94,214,t,0);
    snprintf(t,sizeof t,"BLEND %s",sp_mode[p->blend]);sp_button(556,132,214,t,0);
    snprintf(t,sizeof t,"FM %s",sp_fm[p->fm]);sp_button(556,170,214,t,0);
    int w,h;ts_spectral_dimensions(p->detail,&w,&h);
    snprintf(t,sizeof t,"DETAIL %dX%d",w,h);sp_button(556,208,214,t,0);
    snprintf(t,sizeof t,"SWEEP %d S",p->seconds);sp_button(556,246,214,t,0);
    sp_button(556,284,103,pad->frozen.width?"FROZEN":"FREEZE",pad->frozen.width);
    sp_button(667,284,103,p->automatic?"AUTO ON":"AUTO OFF",p->automatic);
    sp_button(556,322,214,sp.filter?"FX INPUT ACTIVE":sp.monitor?"MONITOR ON":"MONITOR OFF",sp.filter||sp.monitor);
    if(sp.view.width)snprintf(t,sizeof t,"VIEW %dX%d",sp.view.width,sp.view.height);
    else snprintf(t,sizeof t,"SEED ONLY");
    sp_text(557,364,t,0);
    snprintf(t,sizeof t,"ROOT %s",sp_note[p->root]);sp_button(16,393,124,t,0);
    snprintf(t,sizeof t,"SCALE %s",sp_scale[p->scale]);sp_button(148,393,234,t,0);
    sp_button(390,393,240,"COPY MASK TO FREE",0);
    sp_button(638,393,132,"RESET PAD",0);
    for(int black=0;black<=1;black++)for(int k=0;k<12;k++)if((sp_keyx[k]&1)==black){
        SDL_Rect q=sp_key(k);int on=!!(p->mask&(1u<<k));
        int v=black?23:84;
        sp_box(q.x,q.y,q.w,q.h,on?(black?151:222):v,on?(black?74:153):v-4,on?(black?46:100):v+12);
        if(notes&(1u<<k))sp_box(q.x+3,q.y+2,q.w-6,4,249,248,174);
        int c=on && !black?32:240;
        credits_text(sp.renderer,q.x+q.w/2-10,q.y+q.h-21,sp_note[k],c,c,c,2);
    }
    const char *title[]={"ARCHIVE","OVERLAY","PROJECT","VOLUME"};
    int value[]={p->mix,sp.bank.overlay,p->projector,p->volume};
    for(int j=0;j<4;j++){
        int x=16+j*192;
        snprintf(t,sizeof t,"%s %d%%",title[j],value[j]);sp_text(x,534,t,1);
        sp_box(x,562,176,12,65,47,79);
        sp_box(x,562,176*value[j]/(j==2?65:100),12,213,123,73);
    }
    sp_box(16,595,754,1,79,54,97);
    sp_text(16,610,*sp.notice?sp.notice:"RIGHT CLICK A PAD TO LOCK / SHIFT + PLAY TO LAYER",1);
    sp_text(16,642,"SPACE PLAY / BACKSPACE STOP ALL / CTRL C OR V COPY PASTE SEED",0);
    sp_box(776,10,1,651,73,52,83);
    sp_button(SP_X,10,136,"CREATE",1);sp_button(929,10,132,"SAVE BANK",0);sp_button(1070,10,146,"RECALL",0);
    for(int i=0;i<TS_SP_PADS;i++){
        SDL_Rect q=sp_rect(i);int x=q.x,y=q.y;
        const SpPad *tile=&sp.bank.pad[i];
        int sel=i==sp.bank.selected,play=!!(sp.run&(1u<<i));
        sp_box(x,y,q.w,q.h,sel?241:71,sel?170:49,sel?96:87);
        sp_box(x+2,y+2,98,96,play?64:33,play?79:23,play?63:44);
        snprintf(t,sizeof t,"%c %02d",sp_keys[i],i+1);
        sp_text(x+7,y+8,t,1);
        sp_box(x+64,y+4,34,22,tile->locked?186:69,tile->locked?94:50,55);
        credits_text(sp.renderer,x+69,y+12,tile->locked?"LOCK":"FREE",255,227,187,1);
        /* Decimate the grid into the pad's own illuminated thumbnail. */
        for(int u=0;u<48;u++)for(int v=0;v<12;v++){
            int b=sp.field[i].grid[v*96+u];
            sp_box(x+3+u*2,y+30+v*4,2,4,11+b*238/255,7+b*b/400,20+b*b/780);
        }
        snprintf(t,sizeof t,"%s %s",tile->p.drone?"DRONE":"MOVE",play?"ON":"");
        credits_text(sp.renderer,x+8,y+85,t,play?175:205,play?245:184,play?178:208,1);
        if(play)sp_box(x+78,y+85,16,6,158,244,185);
    }
    sp_button(SP_X,393,210,sp.layer?"LAYER ON":"SOLO PLAY",sp.layer);
    sp_button(1002,393,214,pad->locked?"UNLOCK PAD":"LOCK PAD",pad->locked);
    snprintf(t,sizeof t,"LOOP %d S",sp.bank.length);sp_button(SP_X,438,164,t,0);
    sp_button(956,438,260,"TO SAMPLE TILE",0);
    sp_text(SP_X,491,"CLICK OR QWER / ASDF / ZXCV",1);
    sp_text(SP_X,517,"CTRL CLICK TO EDIT SILENTLY",0);
    sp_text(SP_X,543,"CREATE KEEPS LOCKED PADS",0);
    sp_text(SP_X,569,"FREEZE HOLDS THE PHOTOGRAPH",0);
    sp_box(SP_X,595,432,1,79,54,97);
    snprintf(t,sizeof t,"ANCHOR %s / %s",sp_note[ts_spectral_anchor(p)],sp.filter?"IMAGE FILTER ON":"FM BUS");
    sp_text(SP_X,610,t,1);
    snprintf(t,sizeof t,"CYCLE %u / %s",sp.cycles,sp.socket?sp.host:"LOCAL");sp_text(SP_X,642,t,0);
    SDL_RenderPresent(sp.renderer);
}
