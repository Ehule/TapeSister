/* A scene is just the pair of endpoints of each chosen assignment. The
   unchanged project's connections, transport, live tails and other cards
   stay outside the morph. */
static const char *const scene_source[]={"PLAY","FADER","LIGHT","CONTRAST","CHANGE","FOLLOW KNOB","STEP HIT","STEP CUE"};
static void scene_capture(TsModControls *c,int second)
{
    unsigned captured=0;
    for(unsigned i=0;i<c->map_count;i++){
        TsModMap *m=c->map+i;
        if(m->lane!=(unsigned)modulation_window.lane || !m->enabled)continue;
        int slot=ts_mod_target(&matrix_window.controls,m);if(slot<0)continue;
        float value=ts_mod_parameter_normalized(ts_matrix_effect_at(&matrix_window.controls,slot),m);
        if(second)m->high=value;else m->low=value;
        captured++;
    }
    snprintf(modulation_window.status,sizeof(modulation_window.status),
             "SCENE %c / %u AUTHORED VALUES / ONLY ENABLED ASSIGNMENTS IN THIS LANE",second?'B':'A',captured);
}
enum { SCENE_WIDTH=504, SCENE_PIN=823, SCENE_SLIDER=912, SCENE_RIGHT=1228 };
static int scene_included(const TsModControls *c,unsigned i)
{
    return i<4 && i<c->count && !(c->surface.excluded&(1u<<i));
}
static void scene_move(TsModControls *c,float x,float y)
{
    c->surface.x=x;c->surface.y=y;
    for(unsigned i=0;i<4;i++)if(scene_included(c,i)){
        c->lane[i].manual=ts_mod_blend(&c->surface,x,y,i);
        c->lane[i].driver=TS_DRIVER_FADER;
    }
}
static void scene_store(TsModControls *c,int corner)
{
    for(unsigned i=0;i<4;i++)
        c->surface.corner[corner][i]=scene_included(c,i)?c->lane[i].manual:ts_mod_corner(&c->surface,corner,i);
    c->surface.stored|=1u<<corner;
    c->surface.x=corner&1;c->surface.y=corner>>1;
}
static void scene_keep_path(TsModControls *c)
{
    if(gesture.count<2)return;
    float values[TS_BAND_HISTORY];
    for(unsigned i=0;i<4;i++)if(scene_included(c,i)){
        for(unsigned k=0;k<gesture.count;k++)
            values[k]=ts_mod_blend(&c->surface,gesture.value[0][k],gesture.value[1][k],i);
        if(ts_mod_capture(c->lane+i,values,gesture.count,fmaxf(.05f,gesture.count/150.f))){
            c->lane[i].mode=TS_MOD_LOOP;
            c->take[i]++;
        }
    }
    snprintf(modulation_window.status,sizeof(modulation_window.status),
             "PATH KEPT / OPEN A LANE TO EDIT / CTRL+Z TO RESTORE THE PREVIOUS TAKE");
}
static void scene_drag(TsModControls *c,TsModLane *l,int x,int y)
{
    int drag=modulation_window.drag;
    if(drag==14){
        float u=SDL_clamp((x-MOD_GX)/(float)SCENE_WIDTH,0.f,1.f);
        float v=SDL_clamp((y-MOD_GY)/(float)MOD_GH,0.f,1.f);
        scene_move(c,u,v);
        if(scene_record)gesture_sample(u,v);
        return;
    }
    if(drag>=15 && drag<=18){
        unsigned i=drag-15;
        if(scene_included(c,i)){
            c->lane[i].manual=SDL_clamp((x-SCENE_SLIDER)/(float)(SCENE_RIGHT-SCENE_SLIDER),0.f,1.f);
            c->lane[i].driver=TS_DRIVER_FADER;
        }
        return;
    }
    if(modulation_window.drag==10){
        l->manual=SDL_clamp((x-MOD_GX)/(float)MOD_GW,0.f,1.f);
        l->driver=TS_DRIVER_FADER;
    }else{
        int a=SDL_clamp((modulation_window.origin_x-MOD_GX)*48/MOD_GW,0,47);
        int b=SDL_clamp((SDL_clamp(x,MOD_GX,MOD_GX+MOD_GW)-MOD_GX)*48/MOD_GW,0,47);
        l->first_bin=SDL_min(a,b);l->last_bin=SDL_max(a,b);
        if(l->driver<TS_DRIVER_LIGHT || l->driver>TS_DRIVER_CHANGE)l->driver=TS_DRIVER_LIGHT;
    }
}
static void scene_buttons(const TsModLane *l)
{
    mod_button(276,460,136,"SET A",0);mod_button(416,460,136,"SET B",0);
    for(int i=0;i<5;i++)mod_button(556+i*140,460,136,scene_source[i],l->driver==i);
}
static void scene_paint(const TsModLane *l,const float *light,int available,uint32_t color)
{
    char label[96];
    mod_rect(MOD_GX,MOD_GY,MOD_GW,MOD_GH,0xff1b2026u);
    snprintf(label,sizeof(label),"A     /     MORPH  %.1f%%",l->manual*100);
    mod_text(MOD_GX+4,MOD_GY+8,label,color,2);
    mod_button(994,MOD_GY,180,"PERFORM XY",0);
    mod_text(MOD_GX+MOD_GW-24,MOD_GY+8,"B",color,2);
    mod_rect(MOD_GX,MOD_GY+50,MOD_GW,10,MOD_PANEL);
    int w=(int)(l->manual*MOD_GW);
    mod_rect(MOD_GX,MOD_GY+50,w,10,color);mod_rect(MOD_GX+w-4,MOD_GY+40,8,30,MOD_TEXT);
    snprintf(label,sizeof(label),"SPECTRAL IMAGE   /   %02u - %02u   /   %s",l->first_bin+1,l->last_bin+1,
             available?"DRAG TO SELECT":"LOAD A PHOTO OR CONNECT HOSTILE RECALL");
    mod_text(MOD_GX,MOD_GY+99,label,mod_ink[1],2);
    for(int i=0;i<48;i++){
        int x=MOD_GX+i*MOD_GW/48,h=available?(int)(105*light[i]):0;
        int inside=i>=l->first_bin && i<=l->last_bin;
        mod_rect(x,MOD_GY+133,MOD_GW/48-2,109,inside?0xff35515au:MOD_PANEL);
        mod_rect(x,MOD_GY+240-h,MOD_GW/48-2,h,inside?mod_ink[1]:MOD_DIM);
    }
    mod_text(MOD_GX,MOD_GY+MOD_GH+12,"DRAG ABOVE FOR MANUAL CONTROL OR BELOW TO FOLLOW PART OF THE SCANNED ROW",MOD_DIM,1);
}

static const char *scene_name(const TsModSurface *s,int i)
{
    static const char *const fallback[]={"NORTH WEST","NORTH EAST","SOUTH WEST","SOUTH EAST"};
    return s->title[i][0]?s->title[i]:fallback[i];
}
static void scene_surface_paint(const TsModControls *c,const double *phase)
{
    const TsModSurface *s=&c->surface;
    int px=MOD_GX+(int)(SCENE_WIDTH*s->x),py=MOD_GY+(int)(MOD_GH*s->y);
    mod_rect(MOD_GX-1,MOD_GY-1,SCENE_WIDTH+2,MOD_GH+2,0xff443b50u);
    mod_rect(MOD_GX,MOD_GY,SCENE_WIDTH,MOD_GH,0xff241f2eu);
    for(int i=1;i<12;i++)for(int j=1;j<6;j++)
        mod_rect(MOD_GX+SCENE_WIDTH*i/12,MOD_GY+MOD_GH*j/6,2,2,0xff585061u);
    mod_line(MOD_GX,py,MOD_GX+SCENE_WIDTH,py,0xff735676u);
    mod_line(px,MOD_GY,px,MOD_GY+MOD_GH,0xff735676u);
    mod_rect(px-6,py-6,13,13,MOD_YELLOW);mod_rect(px-3,py-3,7,7,MOD_BG);
    for(unsigned i=0;i<4;i++){
        char label[64];
        const char *name=scene_name(s,i);
        int tx=MOD_GX+10+(i&1)*(SCENE_WIDTH-20-12*(int)strlen(name));
        mod_text(tx,MOD_GY+9+(i>>1)*(MOD_GH-34),name,mod_ink[i],2);
        mod_button(276+170*i,460,165,"",s->stored&(1u<<i));
        int scale=strlen(name)<=12?2:1;
        mod_text(285+170*i,scale==2?468:471,name,(s->stored&(1u<<i))?mod_ink[i]:MOD_TEXT,scale);
        if(i>=c->count)continue;
        const TsModLane *l=c->lane+i;
        int y=MOD_GY+61*i;
        int pin=scene_included(c,i);
        float value=l->driver==TS_DRIVER_FADER?l->manual:ts_mod_value(l,phase[i]);
        mod_button(SCENE_PIN,y+10,78,pin?"PIN":"OUT",pin);
        snprintf(label,sizeof(label),"%d   %.23s",i+1,l->name);
        mod_text(SCENE_SLIDER,y+6,label,pin?mod_ink[i]:MOD_DIM,2);
        mod_rect(SCENE_SLIDER,y+34,SCENE_RIGHT-SCENE_SLIDER,7,MOD_PANEL);
        mod_rect(SCENE_SLIDER,y+34,(int)((SCENE_RIGHT-SCENE_SLIDER)*value),7,pin?mod_ink[i]:MOD_DIM);
        mod_rect(SCENE_SLIDER+(int)((SCENE_RIGHT-SCENE_SLIDER)*value)-2,y+29,5,17,MOD_TEXT);
    }
    mod_text(MOD_GX,MOD_GY+MOD_GH+12,"CLICK A NAME TO RECALL / SHIFT-CLICK TO STORE FADERS / RIGHT-CLICK TO RENAME / RECORD A PATH ON THE PAD",MOD_DIM,1);
    mod_button(956,460,110,scene_record?"ARMED":"RECORD",scene_record);
    mod_button(1071,460,88,"PLAY",0);
    mod_button(1164,460,92,"BACK",0);
}
