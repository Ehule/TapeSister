/* Canvas-only selection and edit transactions. Cable endpoints retain effect
   identities as well as physical ports, so slot reuse cannot retarget a selection. */
static int fx_wire_reserve(FxWireList *list,int count)
{
    if(count<=list->capacity)return 1;
    if(count<0 || count>INT_MAX/2)return 0;
    int capacity=SDL_max(count,SDL_max(32,list->capacity*2));
    if((size_t)capacity>SIZE_MAX/sizeof(*list->items))return 0;
    FxCanvasWire *items=realloc(list->items,(size_t)capacity*sizeof(*items));
    if(!items)return 0;list->items=items;list->capacity=capacity;return 1;
}
static uint32_t fx_wire_target_id(int destination)
{
    int slot=ts_fx_slot(destination);
    if(destination>=TS_MATRIX_EFFECT_SC_BASE && destination<TS_MATRIX_INSTANCE_DESTINATIONS)
        slot=destination-TS_MATRIX_EFFECT_SC_BASE;
    const TsMatrixEffectControls *v=ts_matrix_effect_at(&matrix_window.controls,slot);return v?v->id:0;
}
static int fx_wire_selected(MatrixRow source,int destination)
{
    for(int i=0;i<fx_canvas.wires.count;++i) {
        FxCanvasWire *wire=&fx_canvas.wires.items[i];
        if(mx_same(wire->source,source) && wire->destination==destination &&
           wire->target_id==fx_wire_target_id(destination))return i;
    }
    return -1;
}
static void fx_primary_wire(void)
{
    fx_canvas.wire=fx_canvas.destination=-1;
    if(fx_canvas.wires.count) {
        FxCanvasWire *wire=&fx_canvas.wires.items[fx_canvas.wires.count-1];
        fx_canvas.source=wire->source;fx_canvas.destination=wire->destination;fx_canvas.wire=0;
    }
}
static void fx_clear_wires(void)
{fx_canvas.wires.count=0;fx_primary_wire();}
static void fx_wire_selection_status(void)
{
    snprintf(matrix_window.status,sizeof(matrix_window.status),"%d CABLES SELECTED / CTRL+SHIFT-CLICK INPUT: MOVE / SHIFT+WHEEL: GAIN / DELETE: REMOVE",fx_canvas.wires.count);
}
static int fx_select_wire(MatrixRow source,int destination,int toggle)
{
    int found=fx_wire_selected(source,destination);
    if(toggle && found>=0) {
        memmove(fx_canvas.wires.items+found,fx_canvas.wires.items+found+1,
            (size_t)(--fx_canvas.wires.count-found)*sizeof(*fx_canvas.wires.items));
    } else if(found<0) {
        if(!fx_wire_reserve(&fx_canvas.wires,fx_canvas.wires.count+1)) {
            snprintf(matrix_window.status,sizeof(matrix_window.status),"CANNOT ALLOCATE CABLE SELECTION.");return 0;
        }
        fx_canvas.wires.items[fx_canvas.wires.count++]=(FxCanvasWire){source,destination,fx_wire_target_id(destination)};
    }
    fx_primary_wire();return 1;
}
static void fx_validate_wires(TsSamplePages *pages,TsInstrument *bank)
{
    for(int i=0;i<fx_canvas.wires.count;) {
        FxCanvasWire *wire=&fx_canvas.wires.items[i];int at=fx_source_at(wire->source),d=wire->destination;
        if(at<0 || d<0 || d>=fx_canvas.ports || fx_canvas.dest[d]<0 ||
           wire->target_id!=fx_wire_target_id(d) ||
           !fx_visible_gain(matrix_window.rows[at],d,pages,bank)) {
            *wire=fx_canvas.wires.items[--fx_canvas.wires.count];continue;
        }
        wire->source=matrix_window.rows[at];++i;
    }
    if(matrix_window.drag!=FX_DRAG_WIRE && matrix_window.drag!=FX_DRAG_SHIFT_NODE)fx_primary_wire();
}
static int fx_modal(void)
{return matrix_window.drag==FX_DRAG_GRAB || matrix_window.drag==FX_DRAG_SCALE || matrix_window.drag==FX_DRAG_LABEL_GRAB || matrix_window.drag==FX_DRAG_LABEL_SCALE;}
static void fx_cancel_gesture(void)
{
    MatrixWindow *w=&matrix_window;
    if(w->drag==FX_DRAG_DIVIDER && w->layout)w->layout->canvas_split=fx_canvas.divider_start;
    fx_divider_cursor(0);
    if((fx_modal() || w->drag==FX_DRAG_NODE || w->drag==FX_DRAG_PAN || w->drag==FX_DRAG_LABEL || w->drag==FX_DRAG_GROUP) && w->pending && w->layout)
        *w->layout=w->pending->layout;
    if(w->drag==FX_DRAG_BOX || w->drag==FX_DRAG_WIRE_BOX) {
        memcpy(fx_canvas.labels,fx_canvas.before_labels,sizeof(fx_canvas.labels));fx_canvas.label_selected=-1;
        w->selection_count=fx_canvas.before_count;
        memcpy(w->selection,fx_canvas.before,(size_t)w->selection_count*sizeof(*w->selection));
        /* The backup capacity was reserved before starting the gesture. */
        fx_canvas.wires.count=fx_canvas.before_wires.count;
        if(fx_canvas.wires.count)memcpy(fx_canvas.wires.items,fx_canvas.before_wires.items,
            (size_t)fx_canvas.wires.count*sizeof(*fx_canvas.wires.items));
    }
    w->drag=0;fx_primary_wire();SDL_CaptureMouse(SDL_FALSE);
}
static int fx_begin_transform(int mode)
{
    MatrixWindow *w=&matrix_window;if(!mx_editable() || !w->pending)return 0;
    for(int i=0;i<fx_canvas.count;i++)if(fx_canvas.node[i].folded && fx_chosen(fx_canvas.node[i].row)){
        snprintf(w->status,sizeof w->status,"DRAG THE INSTRUMENT TITLE OR OPEN IT FIRST.");return 0;
    }
    fx_canvas.move_count=0;int labels=0;
    memset(fx_canvas.moving_labels,0,sizeof(fx_canvas.moving_labels));
    for(int i=0;i<fx_label_limit();++i)if(fx_label_chosen(i) && fx_label_visible(i)) {
        fx_canvas.moving_labels[i]=1;fx_canvas.label_move[i]=*fx_label_at(i);++labels;
    }
    for(int i=0;i<fx_canvas.count;++i) {
        FxCanvasNode *n=&fx_canvas.node[i];if(!fx_chosen(n->row))continue;
        TsFxCanvasPosition *p=fx_position(n->row,1);
        if(!p || fx_canvas.move_count==TS_FX_CANVAS_POSITIONS) {
            *w->layout=w->pending->layout;fx_canvas.move_count=0;
            snprintf(w->status,sizeof(w->status),"UNCHANGED: POSITION STORAGE IS FULL. SELECT FEWER SOURCE NODES.");return 0;
        }
        p->x=n->x;p->y=n->y;p->grid_sized=n->grid_sized;fx_canvas.move[fx_canvas.move_count++]=*p;
    }
    if(!fx_canvas.move_count && !labels){snprintf(w->status,sizeof(w->status),"SELECT MODULES OR TEXT TO %s.",mode==FX_DRAG_SCALE?"RESIZE":"MOVE");return 0;}
    fx_canvas.pointer_x=fx_canvas.mouse_x;fx_canvas.pointer_y=fx_canvas.mouse_y;
    fx_canvas.gesture_zoom=w->layout->canvas_zoom;w->drag=mode;SDL_CaptureMouse(SDL_TRUE);
    snprintf(w->status,sizeof(w->status),mode==FX_DRAG_SCALE?
        "RESIZE: MOVE RIGHT/UP TO ENLARGE / CLICK OR ENTER: PLACE / ESC: CANCEL":
        mode==FX_DRAG_NODE?"MOVE: DRAG POINTER / RELEASE: PLACE / ESC: CANCEL":
        "GRAB: MOVE POINTER / CLICK OR ENTER: PLACE / ESC: CANCEL");return 1;
}
/* Measure facing edges in world units. Diagonal neighbors have no common
   span on the perpendicular axis and do not define a gap. */
static void fx_edge_gap_status(MatrixRow row,const TsFxCanvasPosition *p)
{
    float l=p->x,t=p->y,r=l+fx_card_width(p->scale,p->grid_sized),b=t+fx_card_height(p->scale,p->grid_sized);
    float gap[4]={INFINITY,INFINITY,INFINITY,INFINITY};
    for(int i=0;i<fx_canvas.count;++i){
        const FxCanvasNode *n=&fx_canvas.node[i];if(mx_same(n->row,row))continue;
        float right=n->x+fx_node_w(n),bottom=n->y+fx_node_h(n);
        if(n->y<b && bottom>t){
            if(right<=l)gap[0]=fminf(gap[0],l-right);
            if(n->x>=r)gap[1]=fminf(gap[1],n->x-r);
        }
        if(n->x<r && right>l){
            if(bottom<=t)gap[2]=fminf(gap[2],t-bottom);
            if(n->y>=b)gap[3]=fminf(gap[3],n->y-b);
        }
    }
    char value[4][16];
    for(int i=0;i<4;++i){
        if(isfinite(gap[i]))snprintf(value[i],sizeof(value[i]),"%.1f",gap[i]);
        else strcpy(value[i],"-");
    }
    snprintf(matrix_window.status,sizeof(matrix_window.status),"EDGE GAPS IN CANVAS UNITS / LEFT %s / RIGHT %s / ABOVE %s / BELOW %s",
        value[0],value[1],value[2],value[3]);
}
static void fx_transform_motion(int x,int y)
{
    float dx=x-fx_canvas.pointer_x,dy=y-fx_canvas.pointer_y;
    float factor=powf(2.f,SDL_clamp((dx-dy)/200.f,-8.f,8.f));
    float move_x=dx/fx_canvas.gesture_zoom,move_y=dy/fx_canvas.gesture_zoom;
    int snap=matrix_window.layout->canvas_snap && !(SDL_GetModState()&KMOD_ALT);
    /* Labels translate together. Cards each use their own world coordinate so
       one old off-grid card cannot shift the grid for the entire selection. */
    float label_dx=move_x,label_dy=move_y;
    if(snap)
        for(int i=0;i<fx_label_limit();++i)if(fx_canvas.moving_labels[i]){label_dx=fx_snap(fx_canvas.label_move[i].x+move_x)-fx_canvas.label_move[i].x;label_dy=fx_snap(fx_canvas.label_move[i].y+move_y)-fx_canvas.label_move[i].y;break;}
    for(int i=0;i<fx_label_limit();++i)if(fx_canvas.moving_labels[i]) {
        TsFxCanvasLabel *p=fx_label_at(i);const TsFxCanvasLabel *from=&fx_canvas.label_move[i];if(!p)continue;
        if(matrix_window.drag==FX_DRAG_SCALE)p->scale=SDL_clamp(from->scale*factor,.25f,4.f);
        else {p->x=SDL_clamp(from->x+label_dx,-1000000.f,1000000.f);p->y=SDL_clamp(from->y+label_dy,-1000000.f,1000000.f);}
    }
    for(int i=0;i<fx_canvas.move_count;++i) {
        const TsFxCanvasPosition *from=&fx_canvas.move[i];
        TsFxCanvasPosition *p=fx_position((MatrixRow){.kind=from->kind,.tile=from->id,.index=(int)from->id,.canvas=from->canvas},0);
        if(!p)continue;
        if(matrix_window.drag==FX_DRAG_SCALE) {
            float old=from->scale?from->scale:1;
            p->scale=SDL_clamp(old*factor,.25f,4.f);p->grid_sized=snap;
            if(snap) {
                p->x=fx_snap(from->x);
                p->y=fx_snap_card_y(from->y,old,from->grid_sized,p->scale);
            } else {
                p->x=from->x+(fx_card_width(old,from->grid_sized)-fx_card_width(p->scale,0))*.5f;
                p->y=from->y+(fx_card_height(old,from->grid_sized)-fx_card_height(p->scale,0))*.5f;
            }
        } else {
            float left=from->x+move_x,top=from->y+move_y;
            p->grid_sized=from->grid_sized || snap;
            p->x=SDL_clamp(snap?fx_snap(left):left,-100000.f,100000.f);
            p->y=SDL_clamp(snap?fx_snap_card_y(top,from->scale,from->grid_sized,from->scale):top,-100000.f,100000.f);
        }
    }
    fx_groups_clamp();
    if(fx_canvas.move_count==1 && matrix_window.selection_count==1){
        MatrixRow row=matrix_window.selection[0];TsFxCanvasPosition *p=fx_position(row,0);
        if(p)fx_edge_gap_status(row,p);
    }
}
static int fx_cable_crosses(float x,float y,float xx,float yy,SDL_Rect box)
{
    FxCablePath path;fx_cable_path(&path,x,y,xx,yy);
    for(int i=1;i<path.count;++i) {
        FxPoint a=path.point[i-1],b=path.point[i];
        if(fx_clip_segment(&a,&b,box.x,box.y,box.x+box.w,box.y+box.h))return 1;
    }
    return 0;
}
static int fx_begin_box(int x,int y,int wires,int add)
{
    MatrixWindow *w=&matrix_window;
    if(!fx_wire_reserve(&fx_canvas.before_wires,fx_canvas.wires.count)) {
        snprintf(w->status,sizeof(w->status),"CANNOT ALLOCATE CABLE SELECTION.");return 0;
    }
    fx_canvas.before_count=w->selection_count;
    memcpy(fx_canvas.before,w->selection,(size_t)w->selection_count*sizeof(*w->selection));
    fx_canvas.before_wires.count=fx_canvas.wires.count;
    if(fx_canvas.wires.count)memcpy(fx_canvas.before_wires.items,fx_canvas.wires.items,
        (size_t)fx_canvas.wires.count*sizeof(*fx_canvas.wires.items));
    for(int i=0;i<fx_label_limit();++i)fx_canvas.before_labels[i]=fx_label_chosen(i);
    fx_canvas.box_add=add;
    if(!add){fx_clear_selection();fx_clear_wires();}
    w->effect_open=w->compressor_open=0;
    fx_canvas.pointer_x=fx_canvas.mouse_x=x;fx_canvas.pointer_y=fx_canvas.mouse_y=y;
    w->drag=wires?FX_DRAG_WIRE_BOX:FX_DRAG_BOX;SDL_CaptureMouse(SDL_TRUE);return 1;
}
static void fx_box_update(int x,int y,TsSamplePages *pages,TsInstrument *bank)
{
    fx_navigation_prepare(pages,bank);
    MatrixWindow *w=&matrix_window;int ax=SDL_min((int)fx_canvas.pointer_x,x),ay=SDL_min((int)fx_canvas.pointer_y,y);
    SDL_Rect box={ax,ay,abs(x-(int)fx_canvas.pointer_x)+1,abs(y-(int)fx_canvas.pointer_y)+1};
    fx_canvas.label_selected=-1;
    if(fx_canvas.box_add)memcpy(fx_canvas.labels,fx_canvas.before_labels,sizeof(fx_canvas.labels));else memset(fx_canvas.labels,0,sizeof(fx_canvas.labels));
    if(w->drag==FX_DRAG_BOX)for(int i=0;i<fx_label_limit();++i)if(fx_label_visible(i)) {
        SDL_Rect r=fx_text_object_rect(i);if(SDL_HasIntersection(&box,&r))fx_canvas.labels[i]=1;
    }
    w->selection_count=fx_canvas.box_add?fx_canvas.before_count:0;
    memcpy(w->selection,fx_canvas.before,(size_t)w->selection_count*sizeof(*w->selection));
    fx_canvas.wires.count=fx_canvas.box_add?fx_canvas.before_wires.count:0;
    if(fx_canvas.wires.count)memcpy(fx_canvas.wires.items,fx_canvas.before_wires.items,
        (size_t)fx_canvas.wires.count*sizeof(*fx_canvas.wires.items));
    for(int i=0;i<fx_canvas.count;++i) {
        FxCanvasNode *n=&fx_canvas.node[i];
        if(w->drag==FX_DRAG_BOX) {
            SDL_Rect rect={fx_x(n->x),fx_y(n->y),SDL_max(1,(int)(fx_node_w(n)*w->layout->canvas_zoom)),SDL_max(1,(int)(fx_node_h(n)*w->layout->canvas_zoom))};
            if(SDL_HasIntersection(&box,&rect) && !fx_chosen(n->row))w->selection[w->selection_count++]=n->row;
        } else if(n->at>=0) {
            for(int d=0;d<fx_canvas.ports;++d)if(fx_canvas.dest[d]>=0 && !fx_internal_port(n,d) && fx_visible_gain(n->row,d,pages,bank)) {
                float ax,ay,bx,by;fx_navigation_endpoints(n,d,&ax,&ay,&bx,&by);
                if(fx_cable_crosses(ax,ay,bx,by,box) && !fx_select_wire(n->row,d,0)) {
                    fx_cancel_gesture();return;
                }
            }
        }
    }
    if(!w->selection_count && w->drag==FX_DRAG_BOX) {
        int single=-1;for(int i=0;i<fx_label_limit();++i)if(fx_canvas.labels[i]){if(single>=0){single=-1;break;}single=i;}
        fx_canvas.label_selected=single;
    }
    fx_primary_wire();fx_canvas.mouse_x=x;fx_canvas.mouse_y=y;
}
static void fx_disconnect_mosaic_bus(TsSourceRoute *r)
{
    if(!r->matrix_enabled)memset(r->matrix_gain,0,sizeof(r->matrix_gain));
    r->matrix_enabled=TS_ROUTE_MATRIX;
}
static int fx_remove_wire(MatrixSnapshot *s,FxCanvasWire wire)
{
    int slot=fx_control_source(wire.source);
    if(slot>=0){TsMatrixEffectControls copy=*ts_matrix_effect_at(&s->controls,slot);TsModControls *c=&copy.modulation;int removed=0;
        for(unsigned i=c->map_count;i-->0;)if(c->map[i].target==wire.target_id){memmove(c->map+i,c->map+i+1,(c->map_count-i-1)*sizeof(c->map[0]));memset(c->map+--c->map_count,0,sizeof(c->map[0]));removed=1;}return removed && ts_fx_set(&s->controls,slot,&copy);}
    TsSourceRoute *r=fx_saved_route(s,wire.source);if(!r)return 0;
    if(wire.destination==TS_FX_MOSAIC_BUS){fx_disconnect_mosaic_bus(r);return 1;}
    return fx_saved_connect(s,wire.source,r,wire.destination,0);
}
/* Stage the whole edit before publishing it. No per-wire commits or partially
   removed branch, and the shared event wrapper creates exactly one undo step. */
static void fx_edit_selection(int remove,int wheel,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;if(!mx_editable())return;
    if(!w->controls.enabled){if(remove){fx_delete_labels(w->layout);fx_clear_selection();}return;}
    fx_validate_wires(pages,bank);
    MatrixSnapshot *s=mx_snapshot(device,audio,pages,bank);if(!s)return;
    for(int i=0;i<fx_canvas.wires.count;++i) {
        FxCanvasWire wire=fx_canvas.wires.items[i];TsSourceRoute *r=fx_saved_route(s,wire.source);if(!r)continue;
        if(wire.destination==TS_FX_MOSAIC_BUS || fx_control_source(wire.source)>=0)continue;
        if(wire.source.kind==0 && mx_recall_destination(wire.destination))continue;
        if(r->mode==TS_SOURCE_INHERIT || mx_legacy_direct(*r)) {
            free(s);snprintf(w->status,sizeof(w->status),"UNCHANGED: CONVERT INHERITED / LEGACY SOURCE ROWS IN ROUTING FIRST.");return;
        }
        if(wire.source.kind!=2 && wire.source.kind!=4)*r=mx_display_route(*r);
    }
    int changed=0;
    if(remove){fx_delete_labels(&s->layout);changed=memcmp(&s->layout,w->layout,sizeof(s->layout))!=0;}
    float factor=powf(10.f,SDL_clamp(wheel*.025f,-6.f,6.f)),low=0,high=1e9f;
    if(!remove)for(int i=0;i<fx_canvas.wires.count;++i) {
        FxCanvasWire wire=fx_canvas.wires.items[i];TsSourceRoute *r=fx_saved_route(s,wire.source);if(!r)continue;
        if(wire.destination==TS_FX_MOSAIC_BUS || fx_control_source(wire.source)>=0)continue;
        int gain=fx_saved_gain(s,wire.source,r,wire.destination);if(!gain)continue;
        int delayed=(wire.source.kind==2 || wire.source.kind==4) && ts_fx_delayed(&s->controls,wire.source.index,wire.destination);
        low=fmaxf(low,1.f/gain);high=fminf(high,(delayed?500.f:2000.f)/gain);
    }
    factor=SDL_clamp(factor,low,high);
    for(int i=0;i<fx_canvas.wires.count;++i) {
        FxCanvasWire wire=fx_canvas.wires.items[i];TsSourceRoute *r=fx_saved_route(s,wire.source);if(!r)continue;
        if(remove){changed|=fx_remove_wire(s,wire);continue;}
        if(wire.destination==TS_FX_MOSAIC_BUS || fx_control_source(wire.source)>=0)continue;
        int old=fx_saved_gain(s,wire.source,r,wire.destination);if(!old)continue;
        int gain=remove?0:SDL_clamp((int)lroundf(old*factor),1,2000);
        if(!fx_saved_connect(s,wire.source,r,wire.destination,gain)){free(s);return;}
        changed|=old!=gain;
    }
    if(remove)for(int slot=ts_fx_limit(&s->controls)-1;slot>=0;--slot) {
        uint32_t id=ts_matrix_effect_at(&s->controls,slot)->id;
        if(!id || !fx_chosen((MatrixRow){.kind=4,.tile=id}))continue;
        if(!fx_clear_source(s,slot)){free(s);return;}
        ts_matrix_effect_remove(&s->controls,slot);changed=1;
    }
    if(changed && mx_apply(s,device,audio,ui,pages,bank)) {
        if(remove){fx_clear_wires();fx_clear_selection();w->effect_open=w->compressor_open=0;}
        snprintf(w->status,sizeof(w->status),remove?"DELETED EXPLICIT SELECTION / CTRL+Z: UNDO":"SELECTED CABLE LEVELS UPDATED / SHIFT+WHEEL: GAIN / WHEEL: ZOOM");
    }
    free(s);
}
typedef struct {
    int count,pastes;
    TsMatrixControls controls;
    TsFxCanvasPosition *position;
    int *slot,*paste_slot;
    uint32_t *paste_id;
    TsFxCanvasGroup instrument;
} FxClipboard;
static FxClipboard fx_clipboard;
static void fx_release_clip(FxClipboard *clip)
{
    free(clip->position);free(clip->slot);free(clip->paste_slot);free(clip->paste_id);
    memset(clip,0,sizeof(*clip));
}
static void fx_clipboard_clear(void){fx_release_clip(&fx_clipboard);}
static int fx_allocate_clip(FxClipboard *clip,int count)
{
    fx_release_clip(clip);
    if(count<1 || count>TS_FX_CANVAS_POSITIONS)return 0;
    clip->position=calloc(count,sizeof(*clip->position));
    clip->slot=calloc(count,sizeof(int));clip->paste_slot=calloc(count,sizeof(int));
    clip->paste_id=calloc(count,sizeof(uint32_t));
    if(clip->position && clip->slot && clip->paste_slot && clip->paste_id)return 1;
    fx_release_clip(clip);return 0;
}
static void fx_collect_cards(FxClipboard *clip)
{
    MatrixWindow *w=&matrix_window;int count=0;
    for(int i=0;i<fx_canvas.count;i++)
        count+=fx_canvas.node[i].row.kind==4 && fx_chosen(fx_canvas.node[i].row);
    if(!fx_allocate_clip(clip,count))return;
    clip->controls=w->controls;
    for(int i=0;i<fx_canvas.count;++i) {
        FxCanvasNode *n=&fx_canvas.node[i];if(n->row.kind!=4 || !fx_chosen(n->row))continue;
        int at=clip->count++;
        clip->slot[at]=ts_fx_slot(n->row.index);
        clip->position[at]=(TsFxCanvasPosition){n->row.tile,4,n->x,n->y,n->scale};
        clip->position[at].grid_sized=n->grid_sized;
        TsFxCanvasPosition *style=fx_position(n->row,0);
        if(style)clip->position[at].group=style->group;
        if(n->folded && style){clip->position[at].x=style->x;clip->position[at].y=style->y;}
        if(style){clip->position[at].color=style->color;memcpy(clip->position[at].name,style->name,sizeof(style->name));}
    }
    if(!clip->count)return;
    TsFxCanvasGroup *g=ts_matrix_layout_group(w->layout,clip->position[0].group);
    if(!g)return;
    int panel=0,members=0;
    for(int i=0;i<TS_PANEL_SLOTS;i++)panel|=g->panel[i].kind;
    for(int i=0;i<w->layout->canvas_count;i++)members+=w->layout->canvas[i].group==g->id;
    for(int i=0;i<clip->count;i++)if(clip->position[i].group!=g->id)return;
    if(panel && members==clip->count)clip->instrument=*g;
}
/* Only a complete panel-bearing instrument carries its presentation. Every
   assignment follows a freshly allocated ID when pasted or saved. */
static int fx_paste_panel(TsMatrixLayout *l,const FxClipboard *clip)
{
    if(!clip->instrument.id)return 1;
    if(l->group_count>=TS_FX_GROUP_LIMIT || l->canvas_count<clip->count)return 0;
    TsFxCanvasGroup g=clip->instrument;
    for(g.id=1;ts_matrix_layout_group(l,g.id);g.id++);
    TsFxCanvasPosition *p=l->canvas+(l->canvas_count-clip->count);
    float left=p->x,top=p->y,right=left,bottom=top;
    for(int i=0;i<clip->count;i++){
        p[i].group=g.id;
        left=fminf(left,p[i].x);top=fminf(top,p[i].y);
        float k=p[i].scale?p[i].scale:1;
        right=fmaxf(right,p[i].x+k*FX_NODE_W);bottom=fmaxf(bottom,p[i].y+k*FX_NODE_H);
    }
    g.x=left-48;g.y=top-64;g.w=right-left+96;g.h=bottom-top+112;
    for(int j=0;j<TS_PANEL_SLOTS;j++)if(g.panel[j].kind){
        int i=0;
        while(i<clip->count && clip->position[i].id!=g.panel[j].target)i++;
        if(i==clip->count)g.panel[j]=(TsPanelControl){0};
        else g.panel[j].target=clip->paste_id[i];
    }
    l->groups[l->group_count++]=g;
    return 1;
}
static void fx_copy(void)
{
    MatrixWindow *w=&matrix_window;fx_collect_cards(&fx_clipboard);
    snprintf(w->status,sizeof(w->status),fx_clipboard.count?"COPIED %d EFFECTS WITH INTERNAL WIRING / CTRL+V: PASTE":"SELECT ADDED EFFECTS TO COPY. FIXED BUSES AND ENDPOINTS ARE NOT COPIED.",fx_clipboard.count);
}
/* Both disk instruments and ordinary paste rebind the same set of internal edges. */
static int fx_rebind_cards(MatrixSnapshot *s,FxClipboard *clip)
{
    int *slots=clip->paste_slot;uint32_t *ids=clip->paste_id;
    const TsMatrixControls *src=&clip->controls;
    for(int i=0;i<clip->count;++i) {
        const TsMatrixEffectControls *v=ts_matrix_effect_at(src,clip->slot[i]);
        int slot=ts_matrix_port_add(&s->controls,v->type);
        if(slot<0)slot=ts_rack_add(&s->controls,v->type,&v->sunvox);
        if(slot<0)return 0;
        slots[i]=slot;ids[i]=ts_matrix_effect_at(&s->controls,slot)->id;
        if(slot<TS_MATRIX_EFFECT_CAPACITY) {
            ts_matrix_effect_remove(&s->controls,slot);
            for(int r=0;r<s->count;++r)mx_clear_effect_route(&s->routes[r].route,slot);
            ts_matrix_effect_default(&s->controls.effect[slot],v->type,ids[i]);
        }
    }
    for(int i=0;i<clip->count;++i) {
        int slot=clip->slot[i],row=ts_fx_port(slot);
        TsMatrixEffectControls copy=*ts_matrix_effect_at(src,slot);copy.id=ids[i];
        if(copy.type==TS_MATRIX_FX_MODULATOR) {
            TsModControls *m=&copy.modulation;unsigned keep=0;
            for(unsigned k=0;k<m->count;k++)if(m->lane[k].driver==TS_DRIVER_KNOB){
                uint32_t old=m->lane[k].read_id;
                m->lane[k].read_id=0; /* An outside control must remain unbound. */
                for(int j=0;j<clip->count;j++)if(old==ts_matrix_effect_at(src,clip->slot[j])->id){
                    m->lane[k].read_id=ids[j];break;
                }
            }
            for(unsigned k=0;k<m->map_count;++k)for(int j=0;j<clip->count;++j)
                if(m->map[k].target==ts_matrix_effect_at(src,clip->slot[j])->id) {
                    m->map[keep]=m->map[k];m->map[keep++].target=ids[j];break;
                }
            memset(m->map+keep,0,(TS_MOD_MAPS-keep)*sizeof(m->map[0]));m->map_count=keep;m->retrigger=0;
        }
        if(!ts_fx_set(&s->controls,slots[i],&copy))return 0;
        const TsRackCard *card=slot<TS_MATRIX_EFFECT_CAPACITY?NULL:&src->rack->card[slot-TS_MATRIX_EFFECT_CAPACITY];
        if(!ts_fx_pan(&s->controls,ts_fx_port(slots[i]),card?card->pan:src->row[row].pan,card?card->width:src->row[row].width))return 0;
    }
    for(int delay=0;delay<2;++delay)for(int i=0;i<clip->count;++i)for(int j=0;j<clip->count;++j)for(int side=0;side<2;++side) {
        int old=ts_fx_port(clip->slot[j]),dest=ts_fx_port(slots[j]),row=ts_fx_port(clip->slot[i]);
        if(side){old=ts_fx_key(old);dest=ts_fx_key(dest);}
        int gain=ts_fx_gain(src,row,old);
        if(gain && ts_fx_delayed(src,row,old)==delay &&
           !ts_fx_patch(&s->controls,ts_fx_port(slots[i]),dest,gain,delay))return 0;
    }
    return 1;
}
static void fx_paste_cards(FxClipboard *clip,SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;if(!mx_editable() || !clip->count || !w->controls.enabled)return;
    MatrixSnapshot *s=mx_snapshot(device,audio,pages,bank);if(!s)return;
    int *slots=clip->paste_slot;uint32_t *ids=clip->paste_id;
    const TsMatrixControls *src=&clip->controls;
    if(!fx_rebind_cards(s,clip))goto failed;
    if(!ts_matrix_valid(&s->controls)){free(s);snprintf(w->status,sizeof(w->status),"NOTHING PASTED: INTERNAL FEEDBACK NEEDS FEEDBACK ENABLED.");return;}
    /* Reclaim deleted-instance layout records before reserving the entire paste. */
    for(int i=s->layout.canvas_count-1;i>=0;--i)if(s->layout.canvas[i].kind==4) {
        int live=0;for(int j=0;j<TS_MATRIX_EFFECT_CAPACITY;++j)live|=s->controls.effect[j].id==s->layout.canvas[i].id;
        if(ts_rack_find(s->controls.rack,ts_rack_port((uint32_t)s->layout.canvas[i].id))>=0)live=1;
        if(!live){s->layout.canvas[i]=s->layout.canvas[--s->layout.canvas_count];memset(&s->layout.canvas[s->layout.canvas_count],0,sizeof(s->layout.canvas[0]));}
    }
    if(s->layout.canvas_count+clip->count>TS_FX_CANVAS_POSITIONS){free(s);snprintf(w->status,sizeof(w->status),"NOTHING PASTED: CANVAS POSITION STORAGE IS FULL.");return;}
    float dx=40*(clip->pastes+1),dy=dx;
    int snap=s->layout.canvas_snap && !(SDL_GetModState()&KMOD_ALT);
    for(int i=0;i<clip->count;++i) {
        TsFxCanvasPosition p=clip->position[i];p.id=ids[i];p.x=SDL_clamp(p.x+dx,-100000.f,100000.f);p.y=SDL_clamp(p.y+dy,-100000.f,100000.f);
        if(snap){p.x=fx_snap(p.x);p.y=fx_snap_card_y(p.y,p.scale,p.grid_sized,p.scale);p.grid_sized=1;}
        p.group=0;s->layout.canvas[s->layout.canvas_count++]=p;
        if(slots[i]>=TS_MATRIX_EFFECT_CAPACITY)continue;
        mx_append_port(&s->layout,ts_fx_port(slots[i]));
        if(ts_matrix_has_key(ts_matrix_effect_at(src,clip->slot[i])->type))mx_append_port(&s->layout,TS_MATRIX_EFFECT_SC_BASE+slots[i]);
    }
    if(!fx_paste_panel(&s->layout,clip)){free(s);strcpy(w->status,"CANNOT PASTE INSTRUMENT / GROUP LIMIT");return;}
    if(mx_apply(s,device,audio,ui,pages,bank)) {
        for(int j=0;j<clip->count;++j)if(slots[j]<MATRIX_CAPACITY)fx_canvas.revealed[slots[j]]=ids[j];
        ++clip->pastes;fx_clear_selection();fx_clear_wires();fx_build(pages,bank);
        for(int i=0;i<fx_canvas.count;++i)for(int j=0;j<clip->count;++j)
            if(fx_canvas.node[i].row.kind==4 && fx_canvas.node[i].row.tile==ids[j])fx_select(&fx_canvas.node[i],1);
        w->effect_open=ids[0];w->compressor_open=0;
        if(fx_canvas.movement)fx_fit_selection(1);
        snprintf(w->status,sizeof(w->status),"PASTED %d INDEPENDENT EFFECTS / EXTERNAL PORTS FREE / G: MOVE / CTRL+Z: UNDO",clip->count);
    }
    free(s);
    return;
failed:
    free(s);snprintf(w->status,sizeof(w->status),"NOTHING PASTED / UNABLE TO PREPARE CARDS AND CONNECTIONS");
}
static void fx_paste(SDL_AudioDeviceID device,AudioState *audio,TsUiState *ui,TsSamplePages *pages,TsInstrument *bank)
{
    fx_paste_cards(&fx_clipboard,device,audio,ui,pages,bank);
}
