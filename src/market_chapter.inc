/* The venues share four discoverable parts each. Arrival, left resident,
   right resident, then the reel on the back counter. No required order. */
static const int trail[VENUES][4]={{0,2,3,1},{4,6,8,7},{11,9,10,5}};
static int missing(const Score *q,int house,int spot)
{
    return !(q->progress.found&(1u<<trail[house][spot]));
}
static void note(Score *q,const char *s)
{
    SDL_strlcpy(q->notice,s,sizeof q->notice);
    q->until=3.1f;
}
static void audition(Score *q,int id)
{
    q->solo=id+1;q->audition++;
}
static int next_card(const Score *q,int first)
{
    for(int i=0;i<CARDS;i++){
        int id=(first+i)%CARDS;
        if((q->progress.found&(1u<<id)) && q->progress.leads[id]!=q->album->cards[id].needed)
            return id;
    }
    return -1;
}
/* Moving the cursor never commits a card. Only a click or E can do that.
   Keep the column and row in sync for mouse, keyboard and drag releases. */
static void focus_at(Score *q,int col,int row)
{
    q->column=col;q->row=row;q->until=0;
}
static void score_page(Market *m,int page)
{
    Score *q=&m->score;
    release_orbit(m);
    memset(m->keys,0,sizeof m->keys);
    q->drag=q->playing=q->solo=q->hint=0;q->until=0;
    q->page=page;
    if(page==LISTEN){
        q->playing=1;q->seek=0;q->cue++;
    }
    if(page==LOOM){
        int first=next_card(q,SDL_max(q->selected,0));
        focus_at(q,INVENTORY,first>=0?first:SDL_max(q->selected,0));
        q->selected=-1;
    }
}
static void discover(Market *m,int house,int spot)
{
    Score *q=&m->score;
    if(!q->album || !missing(q,house,spot))return;
    int id=trail[house][spot];
    q->progress.found|=1u<<id;
    q->selected=id;q->playing=0;
    audition(q,id);
    char text[64];
    snprintf(text,sizeof text,"CARD FROM %s   /   I  OPEN MOSAIC",
             spot==0?"DOOR REEL":spot==3?"BACK REEL":venues[house].person[spot-1]);
    note(q,text);progress_io(q,1);
}
static int at_reel(const Walker *p)
{
    return p->room && p->z>=venues[p->room-1].depth-2.88f && fabsf(p->x)<1.32f;
}
static int score_pickup(Market *m)
{
    Walker *p=&m->player;
    if(!m->score.album)return 0;
    int door=near_door(p);
    if(door>=0 && missing(&m->score,door,0)){
        discover(m,door,0);return 1;
    }
    if(at_reel(p) && missing(&m->score,p->room-1,3)){
        discover(m,p->room-1,3);return 1;
    }
    return 0;
}
static void select_card(Score *q,int id)
{
    q->until=0;
    if(!(q->progress.found&(1u<<id))){
        for(int h=0;h<VENUES;h++)for(int k=0;k<4;k++)if(trail[h][k]==id){
            char msg[72];
            snprintf(msg,sizeof msg,"TAB THEN %d   /   %s   /   %s",7+h,venues[h].name,
                     k==0?"AT THE DOOR":k==3?"AT THE BACK":venues[h].person[k-1]);
            note(q,msg);
        }
        return;
    }
    q->selected=id;audition(q,id);
    int placed=q->progress.placed&(1u<<id),row=0;
    if(!placed)while(row<CARDS-1 && (q->progress.placed&(1u<<q->album->order[row])))row++;
    focus_at(q,placed?PORTS:SOCKETS,row);
}
static void score_seek(Score *q,int second)
{
    q->seek=SDL_clamp(second,0,SPAN-1);q->cue++;
}
static void apply_patch(Market *m,int column,int row)
{
    Score *q=&m->score;
    Wiring *w=&q->progress;
    int id=q->selected;
    focus_at(q,column,row);
    if(column==INVENTORY){select_card(q,row);return;}
    if(column==SOCKETS && (w->placed&(1u<<q->album->order[row]))){
        if(id>=0 && !(w->placed&(1u<<id))){
            note(q,"ROW TAKEN   /   YOUR CARD IS STILL SELECTED");return;
        }
        select_card(q,q->album->order[row]);return;
    }
    if(id<0){note(q,"SELECT A FOUND CARD ON THE LEFT FIRST");return;}
    const Fragment *c=&q->album->cards[id];
    if(column==SOCKETS){
        if(w->placed&(1u<<id)){note(q,"ALREADY PLACED   /   PICK ANOTHER CARD ON THE LEFT");return;}
        if(c->lane!=row){note(q,"TRY A DIFFERENT ROW   /   K  HEAR ROW    J  HEAR CARD");return;}
        w->placed|=1u<<id;focus_at(q,PORTS,0);
        note(q,"CARD PLACED   /   MATCH THE COLOURED PINS TO THE JACKS");
        audition(q,id);
    }else{
        if(!(w->placed&(1u<<id))){
            focus_at(q,SOCKETS,0);note(q,"PLACE YOUR CARD IN MOSAIC BEFORE CONNECTING A CABLE");return;
        }
        if(!(c->needed&(1<<row))){note(q,"NO RETURN   /   CHECK THE FIVE PINS ON YOUR CARD");return;}
        if(w->leads[id]&(1<<row)){note(q,"ALREADY CONNECTED");return;}
        w->leads[id]|=1<<row;
        if(row<2){
            q->solo=0;
            for(int i=0;i<EVENTS;i++){
                const ScoreEvent *e=&q->album->events[i];
                if(e->source==id && (e->mask&(1<<row))){
                    score_seek(q,e->start+SDL_min(20,e->duration/2));break;
                }
            }
            q->playing=1;
        }
        if(w->leads[id]==c->needed){
            int next=next_card(q,id+1);
            focus_at(q,INVENTORY,next>=0?next:id);
            q->selected=-1;
            char msg[80];
            snprintf(msg,sizeof msg,"%s LIVE   /   %s",c->name,next>=0?
                     "BACK TO CARDS   /   E  SELECT NEXT CARD":"ALL FOUND CARDS LIVE   /   I  RETURN TO CITY");
            note(q,msg);
        }else note(q,row<2?"AUDIO LIVE   /   PATCH THE REMAINING PINS":"LIGHT LIVE   /   PATCH THE REMAINING PINS");
    }
    progress_io(q,1);
    if(complete(q))score_page(m,LISTEN);
}
static void score_toggle(Score *q)
{
    q->playing=!q->playing;q->solo=0;q->until=0;
}
static void score_key(Market *m,int k)
{
    Score *q=&m->score;
    int enter=k==SDL_SCANCODE_E || k==SDL_SCANCODE_RETURN || k==SDL_SCANCODE_KP_ENTER;
    int esc=k==SDL_SCANCODE_ESCAPE || k==SDL_SCANCODE_I;
    if(q->page==REWIND){
        if(enter){
            q->progress=(Wiring){0};q->selected=-1;q->exported=0;
            score_seek(q,0);progress_io(q,1);
            score_page(m,STREET);
        }else score_page(m,q->back);
        return;
    }
    if(k==SDL_SCANCODE_R && q->page!=SLEEVE){
        q->back=q->page;score_page(m,REWIND);return;
    }
    if(q->page==SLEEVE){
        if(k==SDL_SCANCODE_I)score_page(m,complete(q)?LISTEN:LOOM);
        else if(enter || esc)score_page(m,STREET);
        return;
    }
    if(esc){
        int keep=q->page==LISTEN && q->playing && k==SDL_SCANCODE_I;
        score_page(m,STREET);q->playing=keep;return;
    }
    if(k==SDL_SCANCODE_P){score_toggle(q);return;}
    if(q->page==LISTEN){
        if(k==SDL_SCANCODE_T)q->tour^=1;
        if(k==SDL_SCANCODE_J){score_seek(q,293);q->playing=1;}
        if(k==SDL_SCANCODE_U)q->exported=export_chapter(q)?1:-1;
        if(k==SDL_SCANCODE_LEFT || k==SDL_SCANCODE_RIGHT)
            score_seek(q,SDL_AtomicGet(&score_head)/1000+(k==SDL_SCANCODE_LEFT?-10:10));
        if(k==SDL_SCANCODE_HOME)score_seek(q,0);
        if(enter)score_page(m,LOOM);
        return;
    }
    if(k==SDL_SCANCODE_H){q->hint=!q->hint;q->until=0;}
    if(k==SDL_SCANCODE_U && complete(q)){score_page(m,LISTEN);return;}
    if(k==SDL_SCANCODE_LEFT || k==SDL_SCANCODE_RIGHT){
        int col=(q->column+(k==SDL_SCANCODE_LEFT?2:1))%3;
        int row=0;
        if(col==INVENTORY)row=SDL_max(0,q->selected);
        if(col==SOCKETS && q->selected>=0 && (q->progress.placed&(1u<<q->selected)))
            row=q->album->cards[q->selected].lane;
        focus_at(q,col,row);
    }
    int n=q->column==PORTS?JACKS:CARDS;
    if(k==SDL_SCANCODE_UP || k==SDL_SCANCODE_DOWN)
        focus_at(q,q->column,(q->row+(k==SDL_SCANCODE_UP?n-1:1))%n);
    if(k==SDL_SCANCODE_K || k==SDL_SCANCODE_J){
        int id=k==SDL_SCANCODE_J?q->selected:q->column==SOCKETS?q->album->order[q->row]:
               q->column==INVENTORY?q->row:q->selected;
        if(id<0)note(q,"CHOOSE A CARD FIRST   /   E  SELECT");
        else if(q->progress.found&(1u<<id)){
            char msg[72];
            audition(q,id);
            if(k==SDL_SCANCODE_K && q->column==SOCKETS)
                snprintf(msg,sizeof msg,"LISTENING TO MOSAIC ROW %02d   /   J  COMPARE YOUR CARD",q->row+1);
            else snprintf(msg,sizeof msg,"LISTENING TO CARD   /   %s",q->album->cards[id].name);
            note(q,msg);
        }else note(q,"THIS SOUND IS STILL IN THE CITY");
    }
    if(enter)apply_patch(m,q->column,q->row);
}
enum { FIRST_ROW=64, ROW_H=18, FX_Y=66, FX_H=43, JACK_X=499 };
static void score_click(Market *m,int x,int y,int release)
{
    Score *q=&m->score;
    if(release && !q->drag)return;
    q->drag=0;
    if(release && (y<FIRST_ROW || y>=FIRST_ROW+ROW_H*CARDS))return;
    if(q->page==SLEEVE){score_key(m,SDL_SCANCODE_RETURN);return;}
    if(q->page==REWIND){score_key(m,SDL_SCANCODE_ESCAPE);return;}
    if(x>=566 && y<40){score_key(m,SDL_SCANCODE_ESCAPE);return;}
    if(q->page==LISTEN){
        if(y>=315 && x>=480)score_key(m,SDL_SCANCODE_ESCAPE);
        if(y>=153 && y<180)score_key(m,x<390?SDL_SCANCODE_T:SDL_SCANCODE_J);
        if(y>=180 && y<243 && x>=97 && x<=543)score_seek(q,(x-97)*SPAN/446);
        if(y>=250 && y<280)score_key(m,x<242?SDL_SCANCODE_P:x<400?SDL_SCANCODE_U:SDL_SCANCODE_RETURN);
        return;
    }
    if(y>=324){
        score_key(m,x<132?SDL_SCANCODE_P:x<232?SDL_SCANCODE_H:x<340?SDL_SCANCODE_K:
                    x<440?SDL_SCANCODE_J:x<560?SDL_SCANCODE_E:SDL_SCANCODE_I);
        return;
    }
    if(y>=40 && y<64 && x>=209 && x<=368){
        score_seek(q,(x-209)*2);q->playing=1;q->solo=0;return;
    }
    if(x>=JACK_X-8 && y>=FX_Y && y<FX_Y+FX_H*JACKS){
        apply_patch(m,PORTS,(y-FX_Y)/FX_H);return;
    }
    if(y<FIRST_ROW || y>=FIRST_ROW+ROW_H*CARDS || x<12 || x>=393)return;
    int row=(y-FIRST_ROW)/ROW_H,col=x<157?INVENTORY:SOCKETS;
    if(release && col==INVENTORY)return;
    /* A stationary click on a Mosaic lane already acted on button down. */
    if(release && q->selected>=0 && (q->progress.placed&(1u<<q->selected)) &&
       q->album->order[row]==q->selected)return;
    apply_patch(m,col,row);
    if(!release && q->selected>=0 && (col==INVENTORY?row:q->album->order[row])==q->selected){
        q->drag=1;q->mouse_x=x;q->mouse_y=y;
    }
}
static int score_event(Market *m,const SDL_Event *e)
{
    Score *q=&m->score;
    if(q->page && e->type==SDL_MOUSEMOTION && e->motion.windowID==m->id){
        q->mouse_x=SDL_clamp(e->motion.x,0,W-1);q->mouse_y=SDL_clamp(e->motion.y,0,H-1);
        return 1;
    }
    if(q->page && (e->type==SDL_MOUSEBUTTONDOWN || e->type==SDL_MOUSEBUTTONUP) &&
       e->button.windowID==m->id){
        if(e->button.button==SDL_BUTTON_LEFT)score_click(m,e->button.x,e->button.y,e->type==SDL_MOUSEBUTTONUP);
        return 1;
    }
    if((e->type!=SDL_KEYDOWN && e->type!=SDL_KEYUP) || e->key.windowID!=m->id)return 0;
    int k=e->key.keysym.scancode;
    if(!q->page){
        if(q->album && q->playing && k==SDL_SCANCODE_I && !m->help && !m->map && !m->player.talk && !m->materials.picking){
            if(e->type==SDL_KEYDOWN && !e->key.repeat){
                release_orbit(m);memset(m->keys,0,sizeof m->keys);q->page=LISTEN;
            }
            return 1;
        }
        if(k!=SDL_SCANCODE_I || m->help || m->map || m->player.talk || m->materials.picking)return 0;
        if(e->type==SDL_KEYDOWN && !e->key.repeat){
            if(!q->album)notify_source(&m->materials,"MOVEMENT I  /  ALBUM PACK REQUIRED");
            else score_page(m,complete(q)?LISTEN:LOOM);
        }
        return 1;
    }
    if(k==SDL_SCANCODE_F2 || k==SDL_SCANCODE_F3 || k==SDL_SCANCODE_M)return 0;
    if(k==SDL_SCANCODE_SPACE || k==SDL_SCANCODE_BACKSPACE ||
       (k>=SDL_SCANCODE_F1 && k<=SDL_SCANCODE_F12))return 0;
    if(e->type==SDL_KEYDOWN && !e->key.repeat)score_key(m,k);
    return 1;
}
