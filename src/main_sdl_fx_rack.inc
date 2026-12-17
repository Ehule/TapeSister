static void fx_view(int,TsSamplePages *,TsInstrument *);
/* The rack is a scrollable view of extra cards shared by F9 and the canvas.
   All changes use the same stage / commit / undo path as the parent window. */
enum { RACK_LINES=16, RACK_TOP=150, RACK_PITCH=30, RACK_DRAG=190 };
static TsMatrixEffectControls rack_dial;
static int mx_rack_index(void)
{
    MatrixWindow *w=&matrix_window;
    int i=ts_rack_find(w->controls.rack,ts_rack_port(w->rack_id));
    if(i<0 && ts_rack_count(&w->controls)){
        i=0;const TsMatrixEffectControls *v=w->controls.rack->card[0].fx;
        w->rack_id=v->id;w->rack_confirm=w->drag=w->rack_inputs=w->rack_outputs=0;
        w->rack_mode=v->type==TS_MATRIX_FX_RECALL;
    }
    return i;
}
static void mx_rack_open(uint32_t id)
{
    MatrixWindow *w=&matrix_window;w->rack_id=id;int i=mx_rack_index();if(i<0)return;
    const TsRackCard *card=&w->controls.rack->card[i];
    w->rack_open=w->dirty=1;w->rack_confirm=w->rack_inputs=w->rack_outputs=w->drag=w->rack_move=0;
    w->rack_scroll=SDL_max(0,i-RACK_LINES+1);w->rack_mode=card->fx->type==TS_MATRIX_FX_RECALL;
    for(int j=0;j<w->controls.rack->links;++j) {
        TsRackCable e=w->controls.rack->cable[j];
        if(e.from==ts_rack_port(id) || e.to==ts_rack_port(id))w->rack_mode=1;
    }
    w->effect_menu=w->effect_open=w->compressor_open=0;
    w->status[0]=0;
}
static void mx_rack_source_name(char *name,size_t size,int row)
{
    int p=ts_matrix_input_pair(row);
    if(p>=0)snprintf(name,size,"IN %d/%d %.16s",2*p+1,2*p+2,matrix_window.controls.input_name[p]);
    else if(row==TS_MATRIX_FM || row==TS_MATRIX_LINK || row==TS_MATRIX_MOSAIC || row==TS_MATRIX_TILES || row==TS_MATRIX_TRACKER)
        snprintf(name,size,"%s",row==TS_MATRIX_FM?"FM":row==TS_MATRIX_LINK?"TAPE LINK":row==TS_MATRIX_MOSAIC?"MOSAIC BUS":row==TS_MATRIX_TILES?"TILES":"TRACKSISTER");
    else mx_destination(name,size,row,1);
}
static void mx_rack_detail(char *name,size_t size,const TsFxRack *g,int at)
{
    const TsRackCard *r=&g->card[at];
    if(r->insert>=0) {
        char src[60];mx_rack_source_name(src,sizeof(src),r->insert);
        snprintf(name,size,"AFTER %.22s",src);return;
    }
    int inputs=0,outputs=0;
    for(int i=0;i<g->links;++i) {
        inputs+=g->cable[i].to==ts_rack_port(r->fx->id);
        outputs+=g->cable[i].from==ts_rack_port(r->fx->id);
    }
    if(inputs || outputs)snprintf(name,size,"%d IN / %d OUT",inputs,outputs);
    else snprintf(name,size,"UNPATCHED");
}
/* Enumerate real processors first. The hardware list follows, so all
   previously saved ports are reachable even on a smaller interface. */
static int mx_rack_list(int out,TsRackPort visible[RACK_LINES])
{
    MatrixWindow *w=&matrix_window;const TsMatrixControls *c=&w->controls;
    const TsFxRack *g=c->rack;int count=0,start=out?w->rack_outputs:w->rack_inputs;
    for(int i=0;i<RACK_LINES;++i)visible[i]=-1;
    for(int pass=0;pass<4;++pass) {
        int limit=pass==0?TS_MATRIX_EFFECT_CAPACITY:pass==1?TS_MATRIX_EFFECT_BASE:
                  pass==2?g->count:out?TS_MATRIX_DESTINATIONS:TS_MATRIX_ROWS;
        for(int j=0;j<limit;++j) {
            TsRackPort port;
            if(pass==2) {
                const TsRackCard *r=&g->card[j];
                if(!w->rack_mode || w->rack_id==r->fx->id || r->insert>=0 ||
                   (!out && r->fx->type==TS_MATRIX_FX_RECALL))continue;
                port=ts_rack_port(r->fx->id);
            } else {
                int n=pass==0?TS_MATRIX_EFFECT_BASE+j:j;
                if(pass==3 && n<TS_MATRIX_PROCESSOR_END)continue;
                if(out?!ts_matrix_destination_active(c,n):!ts_rack_source(c,n))continue;
                port=n;
            }
            if(count>=start && count-start<RACK_LINES)visible[count-start]=port;
            ++count;
        }
    }
    return count;
}
static void mx_rack_name(char *name,size_t size,TsRackPort port,int out)
{
    if(port<TS_RACK_BASE) {
        if(out)mx_destination(name,size,(int)port,1);
        else mx_rack_source_name(name,size,(int)port);
    } else {
        const TsFxRack *g=matrix_window.controls.rack;
        int index=ts_rack_find(g,port);if(index<0){*name=0;return;}
        const TsMatrixEffectControls *v=g->card[index].fx;
        snprintf(name,size,"%s #%u",ts_matrix_effect_name(v->type),(unsigned)v->id);
    }
}
static int mx_rack_gain(const TsRackCard *card,TsRackPort port,int out)
{
    MatrixWindow *w=&matrix_window;TsRackPort sel=ts_rack_port(w->rack_id);
    if(!w->rack_mode)return port==card->insert?1000:0;
    return ts_rack_gain(w->controls.rack,out?sel:port,out?port:sel,!out && w->rack_mode==2);
}
static void mx_rack_paint(void)
{
    MatrixWindow *w=&matrix_window;int at=mx_rack_index();if(at<0)return;
    const TsFxRack *g=w->controls.rack;const TsRackCard *card=&g->card[at];
    const TsMatrixEffectControls *v=card->fx;
    if(w->drag==RACK_DRAG && v->id==rack_dial.id)v=&rack_dial;
    char text[160],name[80];
    mx_rect(0,0,MATRIX_W,MATRIX_H,MX_BG);
    mx_text(24,24,"FX RACK",MX_GREEN,3);
    snprintf(text,sizeof(text),"%d TOTAL / %d IN RACK",ts_matrix_effect_count(&w->controls),g->count);
    mx_text(200,29,text,MX_DIM,1);
    mx_button(554,18,98,"UNDO",0);mx_button(662,18,98,"REDO",0);
    mx_button(770,18,148,"+ EFFECT",0);mx_button(928,18,152,"LOCATE",0);
    mx_button(1090,18,164,"BACK",0);
    snprintf(text,sizeof(text),"%s #%u",ts_matrix_effect_name(v->type),(unsigned)v->id);
    mx_text(24,76,text,MX_TEXT,2);
    if(v->type!=TS_MATRIX_FX_RECALL)mx_button(384,68,198,"INSERT AFTER",!w->rack_mode);
    mx_button(592,68,114,"PATCH",w->rack_mode==1);
    if(v->type==TS_MATRIX_FX_COMPRESSOR)mx_button(716,68,108,"KEY",w->rack_mode==2);
    mx_button(838,68,182,"UNPATCH",0);
    mx_button(1030,68,224,w->rack_confirm?"CONFIRM REMOVE":"REMOVE",w->rack_confirm);
    mx_text(24,118,"RACK CARDS",MX_DIM,2);
    mx_text(384,118,!w->rack_mode?"INSERT AFTER":w->rack_mode==2?"KEY INPUTS":"INPUTS",MX_DIM,2);
    w->rack_scroll=SDL_clamp(w->rack_scroll,0,SDL_max(0,g->count-RACK_LINES));
    for(int line=0;line<RACK_LINES && line+w->rack_scroll<g->count;++line) {
        int i=line+w->rack_scroll,y=RACK_TOP+line*RACK_PITCH;
        const TsMatrixEffectControls *fx=g->card[i].fx;
        mx_rect(24,y,336,28,i==at?MX_GREEN:MX_PANEL);
        snprintf(text,sizeof(text),"#%u  %.22s%s",(unsigned)fx->id,ts_matrix_effect_name(fx->type),fx->enabled?"":"  OFF");
        mx_text(34,y+1,text,i==at?MX_BG:MX_TEXT,1);
        mx_rack_detail(text,sizeof(text),g,i);
        mx_text(34,y+15,text,i==at?MX_BG:MX_DIM,1);
    }
    for(int out=0;out<2;++out) {
        int x=out?832:384;
        if(out && (!w->rack_mode || v->type==TS_MATRIX_FX_RECALL))break;
        if(out)mx_text(x,118,"OUTPUTS",MX_DIM,2);
        TsRackPort ports[RACK_LINES];int n=mx_rack_list(out,ports);
        int start=out?w->rack_outputs:w->rack_inputs;
        snprintf(text,sizeof(text),"%d-%d / %d",start+1,SDL_min(start+RACK_LINES,n),n);
        mx_text(x+280,122,text,MX_DIM,1);
        for(int line=0;line<RACK_LINES && ports[line]>=0;++line) {
            int y=RACK_TOP+line*RACK_PITCH;
            int gain=mx_rack_gain(card,ports[line],out);
            mx_rack_name(name,sizeof(name),ports[line],out);
            mx_rect(x,y,422,28,MX_PANEL);
            if(gain)mx_rect(x,y,5,28,MX_GREEN);
            snprintf(text,sizeof(text),"%.24s",name);mx_text(x+12,y+7,text,gain?MX_GREEN:MX_TEXT,2);
            if(gain) {
                if(w->rack_mode)snprintf(text,sizeof(text),"%.1f%%",gain*.1);
                else snprintf(text,sizeof(text),"ACTIVE");
                mx_text(x+336,y+7,text,MX_GREEN,2);
            }
        }
    }
    if(!w->rack_mode || v->type==TS_MATRIX_FX_RECALL) {
        mx_rect(832,150,422,478,MX_PANEL);
        mx_rack_detail(text,sizeof(text),g,at);
        mx_text(856,178,text,MX_GREEN,2);
        if(v->type==TS_MATRIX_FX_RECALL) {
            mx_text(856,234,"Choose an audio input to drive",MX_TEXT,2);
            mx_text(856,262,"the Hostile Recall send.",MX_TEXT,2);
        } else {
            mx_text(856,234,"Choose a row to insert this",MX_TEXT,2);
            mx_text(856,262,"effect before its outgoing",MX_TEXT,2);
            mx_text(856,290,"cables. Inserts run in list",MX_TEXT,2);
            mx_text(856,318,"order. Original cables stay",MX_TEXT,2);
            mx_text(856,346,"in place.",MX_TEXT,2);
            mx_text(856,414,"PATCH adds parallel paths.",MX_DIM,2);
            mx_text(856,442,"Unpatch before changing modes.",MX_DIM,2);
        }
    }
    mx_text(24,648,"SCROLL A LIST  /  CLICK TO TOGGLE  /  SHIFT + WHEEL TO TRIM A PATCH  /  RIGHT-CLICK TO DISCONNECT  /  ESC TO RETURN",MX_DIM,1);
    mx_button(24,684,152,v->enabled?"ACTIVE":"BYPASS",v->enabled);
    if(v->type==TS_MATRIX_FX_COMPRESSOR)mx_button(192,684,200,v->compressor.external?"EXTERNAL KEY":"INTERNAL KEY",v->compressor.external);
    if(v->type==TS_MATRIX_FX_SPECTRAL || v->type==TS_MATRIX_FX_EQ || v->type==TS_MATRIX_FX_FERRITE)
        mx_button(192,684,260,v->type==TS_MATRIX_FX_SPECTRAL?"OPEN SPECTRAL":"EDIT EQ",0);
    int n=mx_effect_controls(v);
    for(int i=0;i<n;++i) {
        int width=1228/n,x=24+i*width;
        mx_effect_label(text,sizeof(text),v,i);mx_text(x,736,text,MX_TEXT,1);
        mx_rect(x,760,width-20,5,MX_DIM);
        mx_rect(x+(int)((width-24)*mx_effect_value(v,i)),754,5,17,MX_GREEN);
    }
    snprintf(text,sizeof(text),"%.157s",w->status);mx_text(24,805,text,MX_AMBER,1);
}
static void mx_rack_commit(int ok,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    MatrixWindow *w=&matrix_window;
    if(!ok) {
        w->controls=audio->sister.matrix.controls;
        snprintf(w->status,sizeof(w->status),"UNCHANGED. CHECK THE PORT, FEEDBACK LOOP OR AVAILABLE MEMORY.");return;
    }
    const TsFxRack *wanted=w->controls.rack;mx_commit_controls(device,audio,ui);
    if(audio->sister.matrix.controls.rack==wanted) {
        ui->project_modified=1;w->status[0]=0;
        if(!wanted)w->rack_open=0;
    }
}
static int mx_rack_event(SDL_Event *e,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,
                         TsSamplePages *pages,TsInstrument *bank,int x,int y,int wheel)
{
    MatrixWindow *w=&matrix_window;int at=mx_rack_index();
    if(at<0){w->rack_open=0;return 1;}
    const TsFxRack *g=w->controls.rack;
    const TsRackCard *card=&g->card[at];TsMatrixEffectControls v=*card->fx;
    int click=e->type==SDL_MOUSEBUTTONDOWN,left=click && e->button.button==SDL_BUTTON_LEFT;
    int right=click && e->button.button==SDL_BUTTON_RIGHT;
    if(e->type==SDL_MOUSEBUTTONUP){
        if(w->drag==RACK_DRAG && e->button.button==SDL_BUTTON_LEFT) {
            w->drag=0;
            if(mx_editable() && v.id==rack_dial.id && memcmp(&v,&rack_dial,sizeof(v)))
                mx_rack_commit(ts_rack_edit(&w->controls,&rack_dial),device,audio,ui);
        }
        return 1;
    }
    if(!left && !right && !wheel && w->drag!=RACK_DRAG)return 1;
    if(left && y>=18 && y<46) {
        if(x>=554 && x<760)mx_undo(device,audio,ui,pages,bank,x>=662);
        else if(x>=770 && x<918) {
            w->rack_open=0;
            if(w->canvas)fx_popup_open_default();else w->effect_menu=1;
        } else if(x>=928 && x<1080) {
            w->rack_open=0;if(!w->canvas)fx_view(1,pages,bank);
            FxCanvasNode n={.row={.kind=4,.tile=v.id},.scale=1};
            TsFxCanvasPosition *p=fx_position(n.row,0);
            if(!p){fx_popup_open_default();fx_canvas.popup=0;fx_place_new_effect(&n);}
            else {n.x=p->x;n.y=p->y;}
            fx_ensure_visible(&n);
        } else if(x>=1090)w->rack_open=0;
        return 1;
    }
    if(!(left && x>=1030 && y>=68 && y<96))w->rack_confirm=0;
    if(y>=RACK_TOP && y<RACK_TOP+RACK_LINES*RACK_PITCH && x<364 && !w->drag) {
        if(wheel)w->rack_scroll=SDL_clamp(w->rack_scroll-wheel,0,SDL_max(0,g->count-RACK_LINES));
        else if(left) {
            int i=w->rack_scroll+(y-RACK_TOP)/RACK_PITCH;
            if(i<g->count){int old=w->rack_scroll;mx_rack_open(g->card[i].fx->id);w->rack_scroll=old;}
        }
        return 1;
    }
    if(!mx_editable())return 1;
    if(left && y>=68 && y<96) {
        w->rack_inputs=w->rack_outputs=0;
        if(x>=384 && x<582 && v.type!=TS_MATRIX_FX_RECALL)w->rack_mode=0;
        else if(x>=592 && x<706)w->rack_mode=1;
        else if(x>=716 && x<824 && v.type==TS_MATRIX_FX_COMPRESSOR)w->rack_mode=2;
        else if(x>=838 && x<1020)mx_rack_commit(ts_rack_insert(&w->controls,v.id,-1),device,audio,ui);
        else if(x>=1030 && x<1254) {
            if(!w->rack_confirm){w->rack_confirm=1;return 1;}
            w->rack_confirm=0;mx_rack_commit(ts_rack_remove(&w->controls,v.id),device,audio,ui);
            if(w->controls.rack)mx_rack_open(w->controls.rack->card[0].fx->id);
        }
        return 1;
    }
    if(x>=384 && y>=RACK_TOP && y<RACK_TOP+RACK_LINES*RACK_PITCH && !w->drag) {
        int out=x>=832;if(out && (!w->rack_mode || v.type==TS_MATRIX_FX_RECALL))return 1;
        TsRackPort ports[RACK_LINES];int n=mx_rack_list(out,ports);
        if(wheel && !(SDL_GetModState()&KMOD_SHIFT)) {
            int *s=out?&w->rack_outputs:&w->rack_inputs;
            *s=SDL_clamp(*s-wheel,0,SDL_max(0,n-RACK_LINES));return 1;
        }
        TsRackPort port=ports[(y-RACK_TOP)/RACK_PITCH];if(port<0)return 1;
        TsRackPort sel=ts_rack_port(v.id);int gain=mx_rack_gain(card,port,out);
        if(!w->rack_mode) {
            if(wheel)return 1;
            for(int i=0;i<g->links;++i)if(g->cable[i].from==sel || g->cable[i].to==sel) {
                snprintf(w->status,sizeof(w->status),"UNPATCH THIS CARD BEFORE SWITCHING TO INSERT MODE.");return 1;
            }
            mx_rack_commit(ts_rack_insert(&w->controls,v.id,right || gain?-1:(int)port),device,audio,ui);
        } else if(card->insert>=0) {
            snprintf(w->status,sizeof(w->status),"UNPATCH THE INSERT BEFORE ADDING CABLES.");
        } else {
            int level=wheel?SDL_clamp(gain+10*wheel,0,2000):right || gain?0:1000;
            mx_rack_commit(ts_rack_connect(&w->controls,out?sel:port,out?port:sel,!out && w->rack_mode==2,level),device,audio,ui);
        }
        return 1;
    }
    if(left && y>=684 && y<712 && x>=192 && x<452) {
        if(v.type==TS_MATRIX_FX_SPECTRAL){spectral_show(w->window);return 1;}
        if(v.type==TS_MATRIX_FX_EQ){eq_editor_open(device,audio,ui,1,v.id,0,w->id);return 1;}
        if(v.type==TS_MATRIX_FX_FERRITE){ferrite_editor_open(audio,ui,1,v.id,0,w->id);return 1;}
    }
    if(left && y>=684 && y<712 && x>=24 && x<176)v.enabled=!v.enabled;
    else if(left && y>=684 && y<712 && x>=192 && x<392 && v.type==TS_MATRIX_FX_COMPRESSOR)
        v.compressor.external=!v.compressor.external;
    else if((w->drag==RACK_DRAG || (y>=724 && y<786 && x>=24 && x<1252)) && mx_effect_controls(&v)) {
        int n=mx_effect_controls(&v),width=1228/n;
        int k=SDL_clamp((x-24)/width,0,n-1);
        if(left){w->rack_dx=(float)k;w->drag=RACK_DRAG;}
        if(w->drag==RACK_DRAG)k=(int)w->rack_dx;
        float value=(x-24-k*width)/(float)(width-24);
        if(wheel)value=mx_effect_value(&v,k)+wheel*((SDL_GetModState()&KMOD_SHIFT)?.001f:.01f);
        if(right){TsMatrixEffectControls d;ts_matrix_effect_default(&d,v.type,v.id);value=mx_effect_value(&d,k);}
        mx_effect_value_set(&v,k,value);
        /* Publish one immutable snapshot per gesture, not per motion event. */
        if(w->drag==RACK_DRAG){rack_dial=v;return 1;}
    } else return 1;
    if(memcmp(card->fx,&v,sizeof(v)))mx_rack_commit(ts_rack_edit(&w->controls,&v),device,audio,ui);
    return 1;
}

static FxCanvasNode fx_rack_node(int i)
{
    MatrixWindow *w=&matrix_window;
    const TsRackCard *r=&w->controls.rack->card[i];
    FxCanvasNode n={.row={.kind=4,.tile=r->fx->id},.scale=1};
    TsFxCanvasPosition *p=fx_position(n.row,0);
    if(!p) {
        float x=fx_canvas.place_x,y=fx_canvas.place_y;
        fx_canvas.place_x=0;fx_canvas.place_y=-128;
        fx_place_new_effect(&n);
        fx_canvas.place_x=x;fx_canvas.place_y=y;
    } else {
        n.x=p->x;n.y=p->y;n.grid_sized=p->grid_sized;
        if(p->scale)n.scale=p->scale;
    }
    return n;
}
static int fx_rack_end(TsRackPort port,int source,int key,float *x,float *y)
{
    FxCanvasNode n;
    if(port>=TS_RACK_BASE) {
        int i=ts_rack_find(matrix_window.controls.rack,port);if(i<0)return 0;
        n=fx_rack_node(i);
    } else {
        int at=-1;
        if(source) {
            for(int i=0;i<fx_canvas.count;++i) {
                MatrixRow row=fx_canvas.node[i].row;
                if((row.kind==2 || row.kind==4) && row.index==port){at=i;break;}
            }
        } else {
            at=fx_canvas.dest[port];
            key=port==TS_MATRIX_SIDECHAIN || (port>=TS_MATRIX_EFFECT_SC_BASE && port<TS_MATRIX_INSTANCE_DESTINATIONS);
        }
        if(at<0 || at>=fx_canvas.count)return 0;
        n=fx_canvas.node[at];
    }
    *x=fx_xf(n.x+(source?fx_node_w(&n):0));
    *y=fx_yf(key?fx_port_y(&n,1):n.y+fx_node_h(&n)*.5f);return 1;
}
static void fx_rack_cables(void)
{
    MatrixWindow *w=&matrix_window;
    const TsFxRack *g=w->controls.rack;if(!g)return;
    float x,y,u,v;
    for(int j=0;j<g->links;++j) {
        TsRackCable e=g->cable[j];
        if(fx_rack_end(e.from,1,0,&x,&y) && fx_rack_end(e.to,0,e.key,&u,&v))
            fx_cables_add(x,y,u,v,e.key?MX_AMBER:FX_CABLE);
    }
    for(int i=0;i<g->count;++i)if(g->card[i].insert>=0) {
        int row=g->card[i].insert;
        TsRackPort source=row;
        for(int k=i-1;k>=0;--k)if(g->card[k].insert==row){source=ts_rack_port(g->card[k].fx->id);break;}
        if(fx_rack_end(source,1,0,&x,&y) && fx_rack_end(ts_rack_port(g->card[i].fx->id),0,0,&u,&v))
            fx_cables_add_kind(x,y,u,v,MX_GREEN,1);
    }
    if(w->rack_move==2 && fx_rack_end(ts_rack_port(w->rack_id),1,0,&x,&y))
        fx_cables_add(x,y,fx_canvas.mouse_x,fx_canvas.mouse_y,MX_YELLOW);
}
static void fx_rack_cards(void)
{
    MatrixWindow *w=&matrix_window;
    for(int i=0;i<ts_rack_count(&w->controls);++i) {
        FxCanvasNode n=fx_rack_node(i);
        const TsRackCard *r=&w->controls.rack->card[i];
        const TsMatrixEffectControls *v=r->fx;
        float left=fx_xf(n.x),top=fx_yf(n.y),right=fx_xf(n.x+fx_node_w(&n)),bottom=fx_yf(n.y+fx_node_h(&n));
        if(right<20 || left>fx_right() || bottom<FX_TOP || top>FX_BOTTOM)continue;
        char title[72],detail[72],compact[44];
        snprintf(title,sizeof(title),"%s #%u",ts_matrix_effect_name(v->type),(unsigned)v->id);
        snprintf(compact,sizeof(compact),"%s %u",ts_matrix_effect_short_name(v->type),(unsigned)v->id);
        mx_rack_detail(detail,sizeof(detail),w->controls.rack,i);
        uint32_t color=v->enabled?MX_GREEN:FX_MUTED;
        fx_node_rect(left,top,right,bottom,title,compact,detail,color,w->rack_id==v->id && w->rack_move,n.scale);
        fx_draw_port(left,(top+bottom)/2,color,FX_PORT_AUDIO);
        if(r->insert<0 && v->type!=TS_MATRIX_FX_RECALL)
            fx_draw_port(right,(top+bottom)/2,color,FX_PORT_AUDIO);
        if(r->insert<0 && v->type==TS_MATRIX_FX_COMPRESSOR)
            fx_draw_port(left,fx_yf(fx_port_y(&n,1)),MX_AMBER,FX_PORT_SIDECHAIN);
    }
}
static int fx_rack_hit(int x,int y,int *key)
{
    *key=0;
    if(x<20 || x>=fx_right() || y<FX_TOP || y>=FX_BOTTOM)return -1;
    for(int i=ts_rack_count(&matrix_window.controls)-1;i>=0;--i) {
        FxCanvasNode n=fx_rack_node(i);
        if(x>=fx_x(n.x)-8 && x<=fx_x(n.x+fx_node_w(&n))+8 &&
           y>=fx_y(n.y) && y<=fx_y(n.y+fx_node_h(&n))) {
            int sc=fx_y(fx_port_y(&n,1));
            *key=matrix_window.controls.rack->card[i].fx->type==TS_MATRIX_FX_COMPRESSOR &&
                 abs(x-fx_x(n.x))<16 && abs(y-sc)<abs(y-fx_y(n.y+fx_node_h(&n)*.5f));
            return i;
        }
    }
    return -1;
}
static int fx_rack_pointer(SDL_Event *e,int x,int y,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui)
{
    MatrixWindow *w=&matrix_window;TsMatrixLayout *l=w->layout;
    int click=e->type==SDL_MOUSEBUTTONDOWN,left=click && e->button.button==SDL_BUTTON_LEFT;
    if(left && x>=MATRIX_W-746 && x<MATRIX_W-582 && y>=MATRIX_H-36 && y<MATRIX_H-8) {
        mx_rack_open(w->rack_id);return 1;
    }
    if(w->rack_move && !w->drag)w->rack_move=0;
    if(w->rack_move && e->type==SDL_MOUSEMOTION) {
        fx_canvas.mouse_x=x;fx_canvas.mouse_y=y;
        if(w->rack_move==1) {
            TsFxCanvasPosition *p=fx_position((MatrixRow){.kind=4,.tile=w->rack_id},0);
            if(p) {
                p->x=(x-20)/l->canvas_zoom-l->canvas_x-w->rack_dx;
                p->y=(y-FX_TOP)/l->canvas_zoom-l->canvas_y-w->rack_dy;
                if(l->canvas_snap && !(SDL_GetModState()&KMOD_ALT)) {
                    p->x=fx_snap(p->x);p->y=fx_snap(p->y);p->grid_sized=1;
                }
            }
        }
        return 1;
    }
    if(!click && e->type!=SDL_MOUSEBUTTONUP)return 0;
    int key=0,i=fx_rack_hit(x,y,&key);
    const TsFxRack *g=w->controls.rack;
    if(e->type==SDL_MOUSEBUTTONUP && w->rack_move) {
        int wire=w->rack_move==2;w->rack_move=w->drag=0;
        if(!wire)return 1;
        TsRackPort to=-1;
        if(i>=0)to=ts_rack_port(g->card[i].fx->id);
        else if(x>=20 && x<fx_right() && y>=FX_TOP && y<FX_BOTTOM) {
            for(int k=fx_canvas.count-1;k>=0;--k) {
                FxCanvasNode *n=&fx_canvas.node[k];
                if(n->destination<0 || x<fx_x(n->x)-14 || x>fx_x(n->x+fx_node_w(n)) ||
                   y<fx_y(n->y) || y>fx_y(n->y+fx_node_h(n)))continue;
                to=n->destination;int sc=ts_matrix_sidechain_for(n->destination);
                if(ts_matrix_destination_active(&w->controls,sc) && abs(x-fx_x(n->x))<18 &&
                   abs(y-fx_y(fx_port_y(n,1)))<abs(y-fx_y(n->y+fx_node_h(n)*.5f)))to=sc;
                break;
            }
        }
        if(to>=0)mx_rack_commit(ts_rack_connect(&w->controls,ts_rack_port(w->rack_id),to,key,1000),device,audio,ui);
        return 1;
    }
    if(i<0)return 0;
    const TsRackCard *r=&g->card[i];
    if(e->type==SDL_MOUSEBUTTONUP && (w->drag==FX_DRAG_WIRE || w->drag==FX_DRAG_SHIFT_NODE)) {
        MatrixRow source=fx_canvas.source;
        if((source.kind==4 || source.kind==2) && mx_editable())
            mx_rack_commit(ts_rack_connect(&w->controls,source.index,ts_rack_port(r->fx->id),key,1000),device,audio,ui);
        else snprintf(w->status,sizeof(w->status),"RACK INPUTS ACCEPT PROCESSORS AND BUSES. ROUTE INDIVIDUAL SOURCES VIA A BUS.");
        fx_canvas.wire=-1;w->drag=0;return 1;
    }
    if(!click || w->drag || e->button.button==SDL_BUTTON_MIDDLE)return 0;
    fx_clear_selection();fx_clear_wires();w->rack_id=r->fx->id;
    if(!left || e->button.clicks>=2){mx_rack_open(w->rack_id);return 1;}
    if(!mx_editable())return 1;
    FxCanvasNode n=fx_rack_node(i);
    w->rack_dx=(x-20)/l->canvas_zoom-l->canvas_x-n.x;
    w->rack_dy=(y-FX_TOP)/l->canvas_zoom-l->canvas_y-n.y;
    w->rack_move=r->insert<0 && r->fx->type!=TS_MATRIX_FX_RECALL &&
        abs(x-fx_x(n.x+fx_node_w(&n)))<12 && abs(y-fx_y(n.y+fx_node_h(&n)*.5f))<12?2:1;
    w->drag=RACK_DRAG;fx_canvas.mouse_x=x;fx_canvas.mouse_y=y;
    snprintf(w->status,sizeof(w->status),"DOUBLE-CLICK FOR RACK CONTROLS AND ROUTING.");
    return 1;
}
