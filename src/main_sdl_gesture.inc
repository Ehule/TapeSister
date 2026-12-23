/* UI time, independent of soundcard block size. Preserve a held position
   through gaps in input events. The audio side only receives ordinary lanes. */
static void gesture_sample(float x,float y)
{
    Uint32 now=SDL_GetTicks();
    if(!gesture.count)gesture.start=now;
    unsigned end=SDL_min(now-gesture.start,15000u)*(TS_BAND_HISTORY-1)/15000u;
    for(int axis=0;axis<2;axis++){
        float *v=gesture.value[axis];
        float to=axis?y:x;
        if(gesture.count){
            unsigned last=gesture.count-1;
            for(unsigned i=last+1;i<end;i++)
                v[i]=end-last>10?v[last]:v[last]+(to-v[last])*(i-last)/(end-last);
        }
        v[end]=to;
    }
    gesture.count=end+1;
}
static void gesture_move(TsModControls *c,int x,int y,int begin)
{
    if(begin){
        gesture.count=0;gesture.lane=modulation_window.lane;
        gesture.axis=(SDL_GetModState()&KMOD_SHIFT) || gesture.lane+1>=(int)c->count?1:2;
        for(int i=0;i<gesture.axis;i++)gesture.prior[i]=c->lane[gesture.lane+i];
    }
    float u=SDL_clamp((x-MOD_GX)/(float)MOD_GW,0.f,1.f);
    float v=SDL_clamp(1-(y-MOD_GY)/(float)MOD_GH,0.f,1.f);
    gesture_sample(gesture.axis==1?v:u,v);
    for(int i=0;i<gesture.axis;i++){
        TsModLane *l=&c->lane[gesture.lane+i];
        float a=gesture.value[i][gesture.count-1];
        ts_mod_curve_changed(l);
        l->driver=l->band=0;l->count=2;l->point[0]=(TsModPoint){0,a};l->point[1]=(TsModPoint){1,a};
    }
}
static void gesture_finish(TsModControls *c)
{
    unsigned n=SDL_max(gesture.count,2u);
    for(int j=0;j<gesture.axis;j++){
        float *v=gesture.value[j];
        if(gesture.count<2)v[1]=v[0];
        TsModLane *l=c->lane+j+gesture.lane;
        if(gesture.dub)for(unsigned i=0;i<n;i++)
            v[i]=.5f*(v[i]+ts_mod_value(&gesture.prior[j],i/(double)(n-1)));
        ts_mod_capture(l,v,n,fmaxf(.05f,n/150.f));
        l->mode=TS_MOD_LOOP;
        ++c->take[gesture.lane+j];
    }
}
static void gesture_reverse(TsModLane *l)
{
    ts_mod_bake(l);ts_mod_curve_changed(l);
    TsModLane old=*l;
    for(unsigned i=0;i<l->count;i++){
        TsModPoint p=old.point[l->count-i-1];
        l->point[i]=(TsModPoint){1-p.x,p.y};
        if(i && l->point[i].x<=l->point[i-1].x){*l=old;return;}
    }
    l->driver=l->band=0;
}
/* Observe successful editor publications before the host replaces the
   previous control snapshot. Never install a mapping during someone else's edit. */
static void mod_watch_edit(const TsMatrixControls *previous)
{
    if(!gesture.armed || !modulation_window.visible)return;
    TsMatrixControls *now=&matrix_window.controls;
    if(gesture.count){
        int at=ts_mod_target(now,&gesture.target);
        if(at>=0)gesture_sample(ts_mod_parameter_normalized(ts_matrix_effect_at(now,at),&gesture.target),0);
        return;
    }
    for(int slot=0;slot<ts_fx_limit(now);slot++){
        const TsMatrixEffectControls *v=ts_matrix_effect_at(now,slot);
        if(!v || !v->id || v->id==modulation_window.node)continue;
        const TsMatrixEffectControls *old=ts_matrix_effect_at(previous,ts_fx_find(previous,v->id));
        if(!old || old->type!=v->type || !memcmp(old,v,sizeof(*v)))continue;
        if(gesture.armed!=3 && !ts_mod_can_connect(now,modulation_window.node,v->id))continue;
        for(int j=-1;j<(v->type==TS_MATRIX_FX_PEDALBOARD?v->board.count:0);j++){
            uint32_t child=j<0?0:v->board.slot[j].id;
            unsigned type=ts_mod_target_type(v,child);
            if(type!=ts_mod_target_type(old,child))continue;
            for(unsigned k=0;k<TS_MOD_FIELDS;k++){
                if(!ts_mod_field_available(v,child,k) || !ts_mod_field_available(old,child,k))continue;
                TsModMap m={.target=v->id,.child=child,.type=type,.field=k,.enabled=1,
                            .lane=gesture.lane,.high=1};
                if(!ts_mod_bind(v,&m) || !ts_mod_matches(old,&m))continue;
                float a=ts_mod_parameter_normalized(old,&m),b=ts_mod_parameter_normalized(v,&m);
                if(a==b || (gesture.armed!=3 && mod_owned(&m,-1)))continue;
                gesture.target=m;gesture_sample(b,0);
                return;
            }
        }
    }
}
static void gesture_keep_knob(TsModControls *c)
{
    int follow=gesture.armed==3,record=gesture.armed==1;
    gesture.armed=0;
    TsModMap *m=&gesture.target;
    if(follow){
        if(!gesture.count || m->lane>=c->count || ts_mod_target(&matrix_window.controls,m)<0)return;
        TsModLane *l=c->lane+m->lane;
        l->driver=TS_DRIVER_KNOB;l->read_id=m->target;l->read_child=m->child;
        l->read_type=m->type;l->read_field=m->field;l->read_patch=m->patch;
        l->read_initial=(uint16_t)lroundf(32768*m->initial);
        modulation_window.lane=m->lane;
        snprintf(modulation_window.status,sizeof modulation_window.status,"FOLLOWING CARD #%u / USE + ASSIGN TO CHOOSE DESTINATIONS / CURVE TO UNLINK",m->target);
        return;
    }
    if(!gesture.count || m->lane>=c->count || c->map_count>=TS_MOD_MAPS ||
       ts_mod_target(&matrix_window.controls,m)<0 || mod_owned(m,-1) ||
       !ts_mod_can_connect(&matrix_window.controls,modulation_window.node,m->target)){
        snprintf(modulation_window.status,sizeof(modulation_window.status),"TARGET BUSY OR UNAVAILABLE");
        return;
    }
    if(record){
        gesture_sample(gesture.value[0][gesture.count-1],0);
        gesture.axis=1;gesture.prior[0]=c->lane[m->lane];
        gesture_finish(c);
    }
    c->map[c->map_count++]=*m;
    modulation_window.lane=m->lane;modulation_window.page=(mod_map_count(c)-1)/MOD_ROWS;
}
static void gesture_paint(const TsModControls *c,const double *phase)
{
    int at=modulation_window.lane,next=at+1<(int)c->count?at+1:at;
    char s[100];
    if(gesture.armed){
        int slot=gesture.count?ts_mod_target(&matrix_window.controls,&gesture.target):-1;
        if(slot>=0){
            const TsMatrixEffectControls *v=ts_matrix_effect_at(&matrix_window.controls,slot);
            char field[64];ts_mod_parameter_name(v,gesture.target.child,gesture.target.field,field,sizeof(field));
            snprintf(s,sizeof(s),"LANE %d  /  %.22s  /  %.22s  /  %.1f S",gesture.lane+1,ts_matrix_effect_short_name(v->type),field,gesture.count/150.f);
            for(unsigned i=1;i<gesture.count;i++)
                mod_line(MOD_GX+(i-1)*MOD_GW/TS_BAND_HISTORY,MOD_GY+(1-gesture.value[0][i-1])*MOD_GH,
                         MOD_GX+i*MOD_GW/TS_BAND_HISTORY,MOD_GY+(1-gesture.value[0][i])*MOD_GH,MOD_YELLOW);
        }else snprintf(s,sizeof(s),"%s",gesture.armed==3?"MOVE THE KNOB TO FOLLOW IN ANOTHER CARD":"MOVE A FREE KNOB IN ANOTHER FX CARD");
        mod_text(MOD_GX+14,MOD_GY+12,s,MOD_YELLOW,2);
        return;
    }
    snprintf(s,sizeof(s),"X %02d    Y %02d     /     DRAG TO PLAY AND RECORD    SHIFT FOR Y ONLY    MAX 15 S",at+1,next+1);
    mod_text(MOD_GX,MOD_GY+MOD_GH+12,s,MOD_DIM,1);
    int x=0,y=0,recording=modulation_window.drag==9;
    unsigned count=recording?gesture.count:256;
    for(unsigned k=0;k<count;k++){
        double t=k/255.;
        float u=recording?gesture.value[0][k]:ts_mod_value(&c->lane[at],t);
        float v=recording?gesture.value[1][k]:ts_mod_value(&c->lane[next],t);
        int nx=MOD_GX+u*MOD_GW,ny=MOD_GY+(1-v)*MOD_GH;
        if(k)mod_line(x,y,nx,ny,mod_ink[1]);
        x=nx;y=ny;
    }
    if(!recording){
        x=MOD_GX+MOD_GW*ts_mod_value(&c->lane[at],phase[at]);
        y=MOD_GY+MOD_GH*(1-ts_mod_value(&c->lane[next],phase[next]));
    }
    mod_rect(x-5,y-5,11,11,MOD_YELLOW);
}
