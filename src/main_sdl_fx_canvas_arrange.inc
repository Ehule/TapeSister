/* Presentation-only arrangement; natural names put "Effect 2" before "Effect 10". */
static int fx_natural_compare(const char *a,const char *b)
{
    while(*a && *b) {
        if(*a>='0' && *a<='9' && *b>='0' && *b<='9') {
            const char *ae=a,*be=b;while(*ae>='0' && *ae<='9')++ae;while(*be>='0' && *be<='9')++be;
            while(a<ae && *a=='0')++a;while(b<be && *b=='0')++b;
            if(ae-a!=be-b)return ae-a<be-b?-1:1;
            int n=memcmp(a,b,(size_t)(ae-a));if(n)return n;
            a=ae;b=be;continue;
        }
        int ac=SDL_tolower((unsigned char)*a),bc=SDL_tolower((unsigned char)*b);
        if(ac!=bc)return ac<bc?-1:1;
        ++a;++b;
    }
    return !!*a-!!*b;
}
static const char *fx_node_title(const FxCanvasNode *n)
{
    TsMosaicEvent *source=n->row.kind==3?mx_card(n->row):NULL;if(source)return source->name;
    TsFxCanvasPosition *p=fx_position(n->row,0);if(p && p->name[0])return p->name;
    const TsMatrixEffectControls *c=n->row.kind==4?ts_matrix_effect_at(&matrix_window.controls,ts_fx_slot(n->row.index)):NULL;
    return c && c->type==TS_MATRIX_FX_SUNVOX?ts_sunvox_name(&c->sunvox):
        c && c->type==TS_MATRIX_FX_META?c->meta.name:n->row.name;
}
enum { FX_SORT_NAME, FX_SORT_TYPE, FX_SORT_COLOR };
enum { FX_LAYOUT_GRID, FX_LAYOUT_VERTICAL, FX_LAYOUT_HORIZONTAL };
static const char *const fx_sort_names[]={"Name","Type","Color"};
static const char *const fx_layout_names[]={"Grid","Vertical","Horizontal"};

typedef struct {
    FxCanvasNode *node;
    const char *title;
    uint32_t key,color;
} FxArrangeCard;

static uint32_t fx_arrange_type(MatrixRow r)
{
    if(r.kind==4)return 100+ts_matrix_effect_at(&matrix_window.controls,ts_fx_slot(r.index))->type;
    if(r.kind==5)return 200;
    return (uint32_t)r.kind;
}
static int fx_arrange_compare(const void *left,const void *right)
{
    const FxArrangeCard *a=left,*b=right;
    if(a->key!=b->key)return a->key<b->key?-1:1;
    int n=fx_natural_compare(a->title,b->title);if(n)return n;
    MatrixRow ar=a->node->row,br=b->node->row;
    if(ar.canvas!=br.canvas)return ar.canvas<br.canvas?-1:1;
    if(ar.kind!=br.kind)return ar.kind-br.kind;
    uint64_t ai=mx_row_id(ar),bi=mx_row_id(br);return ai<bi?-1:ai>bi;
}
static int fx_object_selected(const FxCanvasNode *n)
{
    TsFxCanvasPosition *p=fx_position(n->row,0);
    return fx_chosen(n->row) || (fx_canvas.group_selected && p && p->group==fx_canvas.group_selected);
}
static TsFxCanvasGroup *fx_arrange_group(TsMatrixLayout *layout,const FxArrangeCard *card,int sort)
{
    if(layout->group_count==TS_FX_GROUP_LIMIT)return NULL;
    uint32_t id=1;
    while(ts_matrix_layout_group(layout,id))++id;
    TsFxCanvasGroup *group=&layout->groups[layout->group_count++];
    *group=(TsFxCanvasGroup){.id=id,.color=card->color|0xff000000u,.opacity=.12f};
    if(sort==FX_SORT_COLOR)snprintf(group->name,sizeof(group->name),"#%06X",(unsigned)(card->color&0xffffff));
    else {
        static const char *const kinds[]={"Tracks","Tiles","Buses","Mosaic cards","Effects","Outputs"};
        MatrixRow row=card->node->row;
        const char *title=sort==FX_SORT_NAME?card->title:row.kind==4?
            ts_matrix_effect_name(ts_matrix_effect_at(&matrix_window.controls,ts_fx_slot(row.index))->type):kinds[row.kind];
        snprintf(group->name,sizeof(group->name),"%.47s",title);
    }
    return group;
}

/* Only remove rugs whose last member is being regrouped. Text, headings and
   cards outside the selection retain their memberships. */
static void fx_arrange_detach_groups(TsMatrixLayout *l,FxArrangeCard *cards,int count)
{
    unsigned char removed[TS_FX_GROUP_LIMIT]={0},used[TS_FX_GROUP_LIMIT]={0};
    for(int i=0;i<count;++i) {
        TsFxCanvasPosition *p=fx_position(cards[i].node->row,0);
        TsFxCanvasGroup *g=ts_matrix_layout_group(l,p->group);
        if(g){removed[g-l->groups]=1;p->group=0;}
    }
    for(int i=0;i<l->canvas_count;++i) {
        TsFxCanvasGroup *g=ts_matrix_layout_group(l,l->canvas[i].group);if(g)used[g-l->groups]=1;
    }
    for(int i=0;i<fx_label_limit();++i) {
        TsFxCanvasLabel *label=fx_label_at(i);
        TsFxCanvasGroup *g=label?ts_matrix_layout_group(l,label->group):NULL;if(g)used[g-l->groups]=1;
    }
    for(int i=l->group_count;i-->0;)if(removed[i] && !used[i]) {
        memmove(l->groups+i,l->groups+i+1,(size_t)(--l->group_count-i)*sizeof(l->groups[0]));
        memset(&l->groups[l->group_count],0,sizeof(l->groups[0]));
    }
}
static void fx_arrange_cards(int sort,int shape,int columns,int groups,TsSamplePages *pages,TsInstrument *bank)
{
    MatrixWindow *w=&matrix_window;if(!mx_editable() || !w->pending)return;
    fx_build(pages,bank);
    FxArrangeCard *cards=calloc((size_t)fx_canvas.count,sizeof(*cards));if(!cards)return;
    int count=0;float x=1e9f,y=1e9f;
    for(int i=0;i<fx_canvas.count;++i)if(fx_object_selected(&fx_canvas.node[i])) {
        FxCanvasNode *n=&fx_canvas.node[i];uint32_t color=fx_source_color(n->row);
        cards[count++]=(FxArrangeCard){n,fx_node_title(n),
            sort==FX_SORT_COLOR?color:sort==FX_SORT_TYPE?fx_arrange_type(n->row):0,color};
        x=fminf(x,n->x);y=fminf(y,n->y);
    }
    if(count<2){free(cards);snprintf(w->status,sizeof(w->status),"SELECT TWO OR MORE CARDS TO ARRANGE");return;}
    qsort(cards,(size_t)count,sizeof(*cards),fx_arrange_compare);
    if(!columns)columns=(int)ceilf(sqrtf((float)count));
    columns=shape==FX_LAYOUT_VERTICAL?1:shape==FX_LAYOUT_HORIZONTAL?count:SDL_clamp(columns,1,count);
    int snap=w->layout->canvas_snap,ports=snap && w->layout->canvas_snap_ports;
    float gap=fx_canvas.arrange_gap;
    if(snap){x=fx_snap(x);y=fx_snap(y);}
    const char *error=NULL;
    for(int i=0;i<count;++i)if(!fx_position(cards[i].node->row,1)){error="CANVAS POSITION STORAGE FULL";break;}
    if(!error && groups)fx_arrange_detach_groups(w->layout,cards,count);
    for(int start=0;!error && start<count;) {
        int end=count;TsFxCanvasGroup *group=NULL;
        if(groups) {
            end=start+1;
            while(end<count && cards[start].key==cards[end].key &&
                  (sort!=FX_SORT_NAME || !fx_natural_compare(cards[start].title,cards[end].title)))++end;
            if(end-start>1) {
                group=fx_arrange_group(w->layout,&cards[start],sort);
                if(!group){error="GROUP LIMIT REACHED";break;}
            }
        }
        float row_top=y,row_right=x;
        for(int first=start;first<end;first+=columns) {
            int limit=SDL_min(end,first+columns);float row_height=0;
            for(int i=first;i<limit;++i) {
                FxCanvasNode *n=cards[i].node;
                row_height=fmaxf(row_height,fx_card_height(n->scale,snap || n->grid_sized));
            }
            float left=x;
            for(int i=first;i<limit;++i) {
                FxCanvasNode *n=cards[i].node;TsFxCanvasPosition *p=fx_position(n->row,0);
                p->grid_sized=snap || n->grid_sized;
                float width=fx_card_width(n->scale,p->grid_sized),height=fx_card_height(n->scale,p->grid_sized);
                p->x=left;p->y=row_top+(ports?(row_height-height)*.5f:0);
                if(group)p->group=group->id;
                TsFxCanvasGroup *g=ts_matrix_layout_group(w->layout,p->group);
                if(g) {
                    if(group && i==start){g->x=p->x-32;g->y=p->y-48;}
                    float gx=fminf(g->x,p->x-32),gy=fminf(g->y,p->y-48);
                    g->w=fmaxf(g->x+g->w,p->x+width+32)-gx;
                    g->h=fmaxf(g->y+g->h,p->y+height+32)-gy;g->x=gx;g->y=gy;
                }
                row_right=left+width;left=row_right+gap;
            }
            row_top+=row_height+gap;
        }
        /* Leave room for the rug padding between separately grouped runs. */
        if(shape==FX_LAYOUT_HORIZONTAL)x=row_right+gap+64;
        else y=row_top+80;
        start=end;
    }
    free(cards);
    if(!error && !ts_matrix_layout_valid(w->layout))error="ARRANGEMENT EXCEEDS CANVAS BOUNDS";
    if(error){*w->layout=w->pending->layout;snprintf(w->status,sizeof(w->status),"%s / LAYOUT RESTORED",error);return;}
    if(groups)fx_canvas.group_selected=0;
    snprintf(w->status,sizeof(w->status),"ARRANGED %d CARDS / %s BY %s / CTRL+Z: UNDO",count,fx_layout_names[shape],fx_sort_names[sort]);
}
static void fx_arrange(int sort,TsSamplePages *pages,TsInstrument *bank)
{fx_arrange_cards(sort,FX_LAYOUT_GRID,0,0,pages,bank);}

enum { FX_ARRANGE_X=376, FX_ARRANGE_Y=258, FX_ARRANGE_W=532, FX_ARRANGE_H=314 };
static void fx_arrange_paint(void)
{
    int x=FX_ARRANGE_X,y=FX_ARRANGE_Y;char text[64];
    mx_rect(x,y,FX_ARRANGE_W,FX_ARRANGE_H,FX_CABLE);
    mx_rect(x+2,y+2,FX_ARRANGE_W-4,FX_ARRANGE_H-4,FX_PANEL);
    snprintf(text,sizeof(text),"Arrange %d cards",fx_canvas.arrange_count);mx_text(x+16,y+14,text,FX_TEXT,2);
    mx_text(x+16,y+62,"Layout",FX_TEXT,2);mx_text(x+16,y+104,"Sort by",FX_TEXT,2);
    for(int i=0;i<3;++i){
        mx_button(x+112+132*i,y+54,130,fx_layout_names[i],fx_canvas.arrange_shape==i);
        mx_button(x+112+132*i,y+96,130,fx_sort_names[i],fx_canvas.arrange_sort==i);
    }
    if(fx_canvas.arrange_shape==FX_LAYOUT_GRID) {
        mx_text(x+16,y+146,"Columns",FX_TEXT,2);
        mx_button(x+120,y+138,44,"-",0);snprintf(text,sizeof(text),"%d",fx_canvas.arrange_columns);
        mx_button(x+170,y+138,78,text,0);mx_button(x+254,y+138,44,"+",0);
        mx_text(x+312,y+150,"Wheel to adjust",FX_DIM,1);
    }
    mx_button(x+16,y+180,298,"Group matching cards",fx_canvas.arrange_groups);
    mx_text(x+16,y+232,"Edge gap",FX_TEXT,2);
    mx_button(x+120,y+222,44,"-",0);snprintf(text,sizeof(text),"%d units",fx_canvas.arrange_gap);
    mx_button(x+170,y+222,142,text,0);mx_button(x+318,y+222,44,"+",0);
    mx_text(x+374,y+233,"Wheel to adjust",FX_DIM,1);
    mx_button(x+168,y+270,148,"Cancel",0);mx_button(x+326,y+270,150,"Arrange",1);
}
static void fx_arrange_event(SDL_Event *e,int x,int y,int wheel,TsSamplePages *pages,TsInstrument *bank)
{
    x-=FX_ARRANGE_X;y-=FX_ARRANGE_Y;
    int apply=0,delta=0,gap_delta=0;
    if(e->type==SDL_KEYDOWN) {
        SDL_Keycode key=e->key.keysym.sym;
        if(key==SDLK_ESCAPE){fx_canvas.popup=0;return;}
        if(key==SDLK_RETURN || key==SDLK_KP_ENTER)apply=!e->key.repeat;
        if(key==SDLK_LEFT || key==SDLK_RIGHT)delta=key==SDLK_RIGHT?1:-1;
    } else if(wheel && x>=120 && x<298 && y>=138 && y<168)delta=wheel;
    else if(wheel && x>=120 && x<362 && y>=222 && y<252)gap_delta=wheel;
    else if(e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT) {
        if(x>=112 && x<508 && (x-112)%132<130) {
            if(y>=54 && y<84)fx_canvas.arrange_shape=(x-112)/132;
            if(y>=96 && y<126)fx_canvas.arrange_sort=(x-112)/132;
        }
        if(y>=138 && y<168){if(x>=120 && x<164)delta=-1;if(x>=254 && x<298)delta=1;}
        if(y>=180 && y<210 && x>=16 && x<314)fx_canvas.arrange_groups^=1;
        if(y>=222 && y<252){if(x>=120 && x<164)gap_delta=-1;if(x>=318 && x<362)gap_delta=1;}
        if(y>=270 && y<300){
            if(x>=168 && x<316)fx_canvas.popup=0;
            if(x>=326 && x<476)apply=1;
        }
    }
    if(delta && fx_canvas.arrange_shape==FX_LAYOUT_GRID)
        fx_canvas.arrange_columns=SDL_clamp(fx_canvas.arrange_columns+delta,1,fx_canvas.arrange_count);
    if(gap_delta)fx_canvas.arrange_gap=(int)SDL_clamp((double)fx_canvas.arrange_gap+(double)gap_delta*FX_GRID,0,100000);
    if(apply) {
        fx_arrange_cards(fx_canvas.arrange_sort,fx_canvas.arrange_shape,fx_canvas.arrange_columns,
            fx_canvas.arrange_groups,pages,bank);
        fx_canvas.popup=0;
    }
}
