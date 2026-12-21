/* A scene is just the pair of endpoints of each chosen assignment. The
   unchanged project's connections, transport, live tails and other cards
   stay outside the morph. */
static const char *const scene_source[]={"PLAY","FADER","LIGHT","CONTRAST","CHANGE"};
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
static void scene_drag(TsModLane *l,int x)
{
    if(modulation_window.drag==10){
        l->manual=SDL_clamp((x-MOD_GX)/(float)MOD_GW,0.f,1.f);
        l->driver=TS_DRIVER_FADER;
    }else{
        int a=SDL_clamp((modulation_window.origin_x-MOD_GX)*48/MOD_GW,0,47);
        int b=SDL_clamp((SDL_clamp(x,MOD_GX,MOD_GX+MOD_GW)-MOD_GX)*48/MOD_GW,0,47);
        l->first_bin=SDL_min(a,b);l->last_bin=SDL_max(a,b);
        if(l->driver<TS_DRIVER_LIGHT)l->driver=TS_DRIVER_LIGHT;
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
