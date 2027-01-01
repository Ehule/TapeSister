/* Chapter overlay, on the same 640 x 360 logical grid as SDL input.
   Card order, time order and the physical order of the jacks are distinct. */
enum { CREAM=0xffefd2, HUSH=0xb497af, PLUM=0x402845, NIGHT=0x170f24 };
static void enamel(Market *m,int x,int y,int w,int h,Color color)
{
    rect(m,x+2,y,w-4,h,color);rect(m,x,y+2,w,h-4,color);
}
static void stud(Market *m,int x,int y,int r,Color c)
{
    enamel(m,x-r-1,y-r-1,2*r+3,2*r+3,0x100d1c);
    enamel(m,x-r,y-r,2*r+1,2*r+1,c);
    rect(m,x-1,y-1,3,3,0x21142c);
}
static void fade_scene(Market *m,int left,int right)
{
    for(int j=0;j<m->w;j++){
        int k=left+(right-left)*j/m->w;
        for(int i=0;i<m->h;i++)m->rgb[i][j]=mix(m->rgb[i][j],0x120d22,k);
    }
}
static void waveform(Market *m,int x,int y,const Fragment *c,Color ink)
{
    for(int j=0;j<32;j++){
        int h=c->wave[j];rect(m,x+j,y-h,1,1+2*h,ink);
        if(h>1)rect(m,x+j,y-h,1,1,mix(ink,CREAM,89));
    }
}
static void sleeve(Market *m)
{
    Score *q=&m->score;
    fade_scene(m,233,8);
    for(int i=0;i<5;i++){
        int x=25+i*6;
        rect(m,x,0,1,40+i*4,0x986368);
        stud(m,x,42+i*4,2,jack_colors[i]);
    }
    label(m,69,39,1,"SASNA KRA     /     UNMADE LIGHT",GOLD);
    rect(m,69,55,165,1,0x784656);
    label(m,24,84,6,"SESTRA",0x612f4b);
    label(m,24,81,6,"SESTRA",CREAM);
    label(m,25,141,2,"BEFORE THE DISTANCE",MINT);
    label(m,25,168,1,"MOVEMENT I    /    LOW MARKET    /    2034",GOLD);
    rect(m,25,192,23,1,MINT);
    label(m,25,209,1,complete(q)?"TWELVE CARDS. EVERY CABLE LIVE.":"TWELVE SOUNDS ARE MISSING.",CREAM);
    label(m,25,225,1,complete(q)?"SIX CUBES ARE CALLING FROM THE EAST.":"FIND REELS. LISTEN TO THE RESIDENTS.",CREAM);
    label(m,25,241,1,complete(q)?"ENTER THE CITY. PRESS L FOR EAST LINE.":"RESTORE MOSAIC. PATCH THE FX CANVAS.",CREAM);
    enamel(m,25,272,202,33,GOLD);
    label(m,39,281,2,q->progress.found?"ENTER  CONTINUE":"ENTER  BEGIN",NIGHT);
    enamel(m,335,198,249,64,NIGHT);
    rect(m,335,198,3,64,GOLD);
    label(m,351,209,2,"Q  NIGHT FERRY",CREAM);
    label(m,351,239,1,quay_pcm?"BELL QUAY    /    TWO BANKS":"RECORDINGS OFFLINE    /    H  HELP",MINT);
    enamel(m,335,272,249,33,NIGHT);
    rect(m,335,272,3,33,MINT);
    label(m,351,281,2,"C  THE CREAMERY",CREAM);
    enamel(m,335,305,249,30,NIGHT);
    label(m,351,316,1,creamery_audio_ready()?"THREE MINUTES IN MARCH    /    FILM":"PROJECTOR OFFLINE    /    SEE GUIDE",GOLD);
    label(m,25,321,1,complete(q)?"I   PLAY THE ALBUM CUT":"I   OPEN MOSAIC     /     WASD   WALK",MINT);
}
static void lead(Market *m,int x0,int y0,int x1,int y1,Color c,int active)
{
    int steps=SDL_max(60,SDL_max(abs(x0-x1),abs(y0-y1))*2);
    int pulse=(int)(m->time*113+y0)%steps;
    for(int layer=0;layer<2;layer++)for(int j=0;j<=steps;j++){
        float u=(float)j/steps,f=u*u*(3-2*u);
        int x=x0+(int)((x1-x0)*u),y=y0+(int)((y1-y0)*f+12*u*(1-u));
        if(!layer)rect(m,x-1,y-1,4,4,0x100e1c);
        else rect(m,x,y,2,2,active && abs(j-pulse)<6?CREAM:c);
    }
}
static void panel_pins(Market *m,int x,int y,const Fragment *c,int wired)
{
    for(int i=0;i<JACKS;i++){
        Color color=c->needed&(1<<i)?jack_colors[i]:0x543654;
        rect(m,x+i*6,y-3,4,7,color);
        if(wired&(1<<i))rect(m,x+i*6+1,y-1,2,3,NIGHT);
    }
}
/* The focus ring is the last layer. A clue, patch or playhead must
   never paint over it. Use geometry as well as colour for every state. */
enum { FOCUS_INK=0xfffbea };
static void cursor_tip(Market *m,int x,int y)
{
    for(int i=0;i<6;i++)rect(m,x+i,y-5+i,1,11-2*i,FOCUS_INK);
}
static void focus_ring(Market *m,int x,int y,int w,int h)
{
    rect(m,x,y,w,2,FOCUS_INK);rect(m,x,y+h-2,w,2,FOCUS_INK);
    rect(m,x,y,2,h,FOCUS_INK);rect(m,x+w-2,y,2,h,FOCUS_INK);
}
static void desk_cursor(Market *m,const Score *q)
{
    int y=FIRST_ROW+q->row*ROW_H;
    if(q->column==INVENTORY){
        focus_ring(m,11,y-1,139,18);cursor_tip(m,3,y+8);
    }else if(q->column==SOCKETS){
        focus_ring(m,156,y-1,236,18);cursor_tip(m,149,y+8);
    }else{
        y=FX_Y+q->row*FX_H;
        focus_ring(m,JACK_X-11,y-2,143,40);
        rect(m,JACK_X-23,y+9,12,17,INK);cursor_tip(m,JACK_X-19,y+17);
    }
}
static void desk_title(Market *m,int col,int x,int w,const char *title,Color color)
{
    int active=col==m->score.column;
    if(active)enamel(m,x,42,w,17,FOCUS_INK);
    label(m,x+6,47,1,title,active?INK:color);
}
static void desk_guide(Market *m,int head)
{
    const Score *q=&m->score;
    const Wiring *w=&q->progress;
    int id=q->selected,row=q->row;
    const Fragment *c=id>=0?&q->album->cards[id]:NULL;
    int placed=c && (w->placed&(1u<<id)),live=placed && c->needed==w->leads[id];
    char cursor[36],line[96];
    const char *action="E  SELECT";
    if(q->column==INVENTORY){
        int found=w->found&(1u<<row);
        snprintf(cursor,sizeof cursor,"CARD %02d  %s",row+1,found?q->album->cards[row].name:"MISSING");
        if(!found)action="E  LOCATE";
    }else if(q->column==SOCKETS){
        int taken=w->placed&(1u<<q->album->order[row]);
        snprintf(cursor,sizeof cursor,"MOSAIC %02d  %s",row+1,taken?"SET":"OPEN");
        if(taken && c && !placed)action="ROW TAKEN";
        else if(!taken)action=c && !placed?"E  PLACE":"CHOOSE CARD";
    }else{
        snprintf(cursor,sizeof cursor,"FX  %s",jack_names[row]);
        action=!c?"CHOOSE CARD":!placed?"PLACE FIRST":(w->leads[id]&(1u<<row))?"WIRED":"E  CONNECT";
    }
    rect(m,11,286,618,37,0x34213c);
    rect(m,11,286,3,18,FOCUS_INK);
    label(m,21,292,1,cursor,FOCUS_INK);
    snprintf(line,sizeof line,"SELECTED  %s",c?c->name:"-");
    label(m,185,292,1,line,c?GOLD:HUSH);
    if(c){
        waveform(m,321,295,c,GOLD);
        panel_pins(m,364,295,c,w->leads[id]);
    }
    if(c && placed){
        snprintf(line,sizeof line,"ROW %02d    %d/%d WIRED",c->lane+1,bit_count(w->leads[id]),bit_count(c->needed));
        label(m,419,292,1,line,live?MINT:CREAM);
    }else if(c && q->hint){
        snprintf(line,sizeof line,"CLUE   MATCH ROW %02d",c->lane+1);
        label(m,419,292,1,line,MINT);
    }
    rect(m,11,304,618,19,0x24192f);
    if(q->failed)SDL_strlcpy(line,"CANNOT SAVE   /   CHECK YOUR PROFILE FOLDER",sizeof line);
    else if(q->until>0)SDL_strlcpy(line,q->notice,sizeof line);
    else if(complete(q))SDL_strlcpy(line,"ALL SIGNALS CONNECTED    /    U  OPEN LISTENING ROOM",sizeof line);
    else if(!w->found)SDL_strlcpy(line,"FIND A CARD   /   I  CITY    THEN   TAB  7   FOR THE TAPE SHOP",sizeof line);
    else if(q->column==INVENTORY && next_card(q,0)<0)
        SDL_strlcpy(line,"ALL FOUND CARDS LIVE   /   I  RETURN TO CITY    TAB  MAP",sizeof line);
    else if(q->column==INVENTORY)
        SDL_strlcpy(line,"ARROWS  MOVE THE WHITE FRAME     E  SELECT A CARD     GOLD  SELECTED CARD",sizeof line);
    else if(!c)SDL_strlcpy(line,"CHOOSE A CARD IN THE LEFT COLUMN FIRST   /   ARROWS  MOVE    E  SELECT",sizeof line);
    else if(!placed)SDL_strlcpy(line,q->column==PORTS?"LEFT  RETURN TO MOSAIC    /    PLACE YOUR CARD FIRST":
        (w->placed&(1u<<q->album->order[row]))?"ROW TAKEN   /   FIND AN OPEN ROW FOR YOUR SELECTED CARD":
        "MATCH THE WAVEFORM   /   K  HEAR ROW    J  HEAR CARD    E  PLACE",sizeof line);
    else if(live)SDL_strlcpy(line,"CARD LIVE   /   CHOOSE ANOTHER CARD OR PRESS I TO WALK",sizeof line);
    else if(q->column==SOCKETS)SDL_strlcpy(line,"CARD PLACED   /   RIGHT  MOVE TO FX CANVAS",sizeof line);
    else if(q->column==PORTS && (w->leads[id]&(1<<row)))
        SDL_strlcpy(line,"CONNECTED   /   UP OR DOWN  CHOOSE ANOTHER JACK",sizeof line);
    else SDL_strlcpy(line,"PINS LEFT TO RIGHT MATCH JACKS TOP TO BOTTOM   /   E  CONNECT",sizeof line);
    label(m,21,310,1,line,q->until>0?GOLD:MINT);
    snprintf(line,sizeof line,"P  %s %d:%02d",q->playing?"PAUSE":"PLAY",head/60,head%60);
    label(m,16,336,1,line,MINT);
    label(m,137,336,1,q->hint?"H  HIDE CLUE":"H  CLUE",q->hint?MINT:CREAM);
    label(m,237,336,1,q->column==SOCKETS?"K  HEAR ROW":"K  PREVIEW",CREAM);
    label(m,344,336,1,"J  HEAR CARD",c?GOLD:HUSH);
    label(m,447,336,1,action,FOCUS_INK);label(m,565,336,1,"I  CITY",CREAM);
}
static void mixing_desk(Market *m)
{
    Score *q=&m->score;
    const Album *a=q->album;
    const Wiring *w=&q->progress;
    int id=q->selected,head=SDL_AtomicGet(&score_head)/1000;
    char line[96];
    rect(m,0,0,W,H,0x130e20);
    for(int y=0;y<H;y+=6)for(int x=0;x<W;x+=6)rect(m,x,y,1,1,0x332038);
    rect(m,10,9,620,27,0x32203b);rect(m,10,9,2,27,GOLD);
    label(m,20,16,2,"SESTRA",CREAM);
    label(m,112,20,1,"I   /   BEFORE THE DISTANCE",GOLD);
    snprintf(line,sizeof line,"%02d/12 FOUND   %02d/12 SET   %02d/24 CABLES",
             bit_count(w->found),bit_count(w->placed),cable_count(w));
    label(m,302,20,1,line,MINT);
    label(m,568,20,1,"I  CITY",CREAM);
    desk_title(m,INVENTORY,11,139,"01   CARDS",GOLD);
    desk_title(m,SOCKETS,156,83,"02   MOSAIC",MINT);
    desk_title(m,PORTS,493,136,"03   FX CANVAS",GOLD);
    for(int i=0;i<6;i++){
        int x=209+30*i;
        if(i>0){snprintf(line,sizeof line,"%d:00",i);label(m,x+3,47,1,line,HUSH);}
        rect(m,x,58,1,222,0x50314b);
    }
    for(int i=0;i<CARDS;i++){
        const Fragment *c=&a->cards[i];
        int found=w->found&(1u<<i),placed=w->placed&(1u<<i);
        int y=FIRST_ROW+i*ROW_H,focus=q->column==INVENTORY && i==q->row;
        int live=w->leads[i]==c->needed;
        Color ink=id==i?GOLD:live?MINT:found?CREAM:0x937692;
        enamel(m,12,y,137,16,id==i?0x714029:focus?0x604660:found?0x3e2744:0x24182e);
        if(id==i)rect(m,14,y+2,4,12,GOLD);
        else if(placed)rect(m,16,y+5,2,6,live?MINT:GOLD);
        if(found){
            label(m,21,y+5,1,c->name,ink);
            waveform(m,78,y+8,c,ink);
            panel_pins(m,116,y+8,c,w->leads[i]);
        }else{
            label(m,21,y+5,1,"- - -",ink);
            for(int h=0;h<VENUES;h++)for(int k=0;k<4;k++)if(trail[h][k]==i){
                snprintf(line,sizeof line,"TAB %d",h+7);label(m,109,y+5,1,line,ink);
            }
        }
        int src=a->order[i],set=w->placed&(1u<<src);
        int match=q->hint && src==id;
        focus=q->column==SOCKETS && q->row==i;
        Color col=(set && id==src) || match?GOLD:set?MINT:focus?CREAM:0xb192a9;
        rect(m,157,y,49,16,match && !set?0x714029:focus?0x664063:0x39233d);
        rect(m,207,y+1,174,14,id==src && set?0x53334e:focus?0x503550:0x24192f);
        for(int d=0;d<6;d++)rect(m,209+d*30,y+1,1,14,0x442f48);
        snprintf(line,sizeof line,"%02d",i+1);label(m,159,y+5,1,line,col);
        waveform(m,172,y+8,&a->cards[src],col);
        int sub=0;
        for(int j=0;j<EVENTS;j++){
            const ScoreEvent *e=&a->events[j];
            if(e->lane!=i)continue;
            int x=209+e->start/2,width=SDL_min(e->duration,SPAN-e->start)/2;
            int up=y+2+(sub++%3)*4;
            Color trace=set?jack_colors[(e->mask&1)?0:1]:match?GOLD:0x704760;
            rect(m,x,up,width,4,0x181223);rect(m,x,up,width,3,trace);
            rect(m,x,up,1,3,set?CREAM:HUSH);
        }
        if(match && !set){
            rect(m,343,y+2,36,12,GOLD);
            label(m,346,y+5,1,"MATCH",INK);
        }
        stud(m,385,y+8,4,src==id && set?GOLD:set?MINT:0x6c4d63);
    }
    rect(m,209+head/2,59,1,222,q->playing?CREAM:0x795266);
    for(int pass=0;pass<2;pass++)for(int i=0;i<CARDS;i++)if((i==id)==pass){
        int y=FIRST_ROW+a->cards[i].lane*ROW_H+8;
        for(int k=0;k<JACKS;k++)if(w->leads[i]&(1<<k))
            lead(m,390,y,JACK_X,FX_Y+k*FX_H+17,pass?jack_colors[k]:mix(jack_colors[k],PLUM,96),pass);
    }
    if(q->drag && id>=0){
        int set=w->placed&(1u<<id);
        lead(m,set?390:146,FIRST_ROW+ROW_H*(set?a->cards[id].lane:id)+8,q->mouse_x,q->mouse_y,GOLD,1);
    }
    for(int i=0;i<JACKS;i++){
        int y=FX_Y+i*FX_H;
        int lit=id>=0 && (w->leads[id]&(1<<i));
        int hint=q->hint && id>=0 && (w->placed&(1u<<id)) && (a->cards[id].needed&(1<<i));
        int focus=q->column==PORTS && q->row==i;
        Color c=jack_colors[i];
        enamel(m,JACK_X,y,129,36,focus?0x5c3958:lit?mix(c,NIGHT,185):0x37233e);
        stud(m,JACK_X+1,y+17,7,c);
        if(lit)rect(m,JACK_X-1,y+15,5,5,CREAM);
        label(m,JACK_X+16,y+5,2,jack_names[i],c);
        label(m,JACK_X+16,y+24,1,jack_roles[i],CREAM);
        if(lit || hint){
            rect(m,JACK_X+74,y+21,49,13,lit?MINT:c);
            label(m,JACK_X+81,y+24,1,lit?"WIRED":"NEEDED",INK);
        }
    }
    desk_cursor(m,q);
    desk_guide(m,head);
}
static void listening_room(Market *m)
{
    Score *q=&m->score;
    int ms=SDL_AtomicGet(&score_head);
    char title[60];
    fade_scene(m,102,108);
    enamel(m,74,46,492,268,NIGHT);
    rect(m,93,63,454,1,0x724d64);
    for(int i=0;i<5;i++)stud(m,454+i*20,83,4,jack_colors[i]);
    label(m,97,80,1,"SESTRA    /    ALL 24 CONNECTIONS LIVE",MINT);
    label(m,97,104,2,"SASNA KRA    /    UNMADE LIGHT",GOLD);
    label(m,97,131,3,"BEFORE THE DISTANCE",CREAM);
    label(m,97,163,1,q->tour?"T  TOUR 30 / 39   /   HALLOWING AT 5:00":"T  ALBUM 45   /   THE AIR DIVIDES AT 5:00",MINT);
    label(m,407,163,1,"J  HEAR THE CROSSFADE",GOLD);
    int pos=ms*446/(SPAN*1000);
    for(int i=0;i<223;i++){
        int peak=0;
        for(int j=0;j<160;j++){
            int sample=(int)((i*160+j)*(SPAN*48000./(223*160)));
            int v=abs((int)q->album->mix[q->tour][sample*2]);peak=SDL_max(peak,v);
        }
        int h=1+(int)(sqrtf(peak/32768.f)*18);
        rect(m,97+i*2,201-h,1,2*h,i*2<=pos?GOLD:0x89617b);
    }
    rect(m,97+pos,182,1,39,CREAM);
    snprintf(title,sizeof title,"%d:%02d   /   5:18",ms/60000,ms/1000%60);
    label(m,97,229,1,title,MINT);label(m,354,229,1,"CLICK TO SEEK    /    I  WALK",HUSH);
    for(int i=0;i<3;i++){
        enamel(m,97+152*i,249,142,27,i==1?GOLD:PLUM);
        label(m,110+152*i,259,1,i==2?"ENTER  FX CANVAS":i==1?"U  SAVE PROJECT ZIP":
              q->playing?"P  PAUSE":"P  PLAY",i==1?NIGHT:CREAM);
    }
    label(m,98,290,1,q->exported>0?"SAVED   /   F3  OPEN FOLDER   /   EXTRACT ZIP THEN OPEN THE TSR":
          q->exported<0?"SAVE FAILED   /   CHECK FREE SPACE AND PRESS U AGAIN":
          "U   UNLOCK THE WAV AND EDITABLE PROJECT WITH BOTH TRANSITIONS",MINT);
    label(m,498,327,1,"ESC   STOP AND WALK",CREAM);
}
static void score_overlay(Market *m)
{
    if(m->score.page==SLEEVE)sleeve(m);
    else if(m->score.page==LOOM)mixing_desk(m);
    else if(m->score.page==LISTEN)listening_room(m);
    else{
        fade_scene(m,148,148);
        panel(m,111,138,418,84);
        label(m,132,155,2,"RESET MOVEMENT I PROGRESS?",GOLD);
        label(m,132,187,1,"ENTER   CLEAR CARDS AND CABLES     ESC   CANCEL",CREAM);
    }
    if(m->muted==7 && m->quiet_tiles)label(m,274,2,1,"M  AUDIO MUTED",GOLD);
}
static void score_map(Market *m)
{
    Score *q=&m->score;
    char line[56];
    label(m,328,26,2,"SESTRA",GOLD);
    label(m,328,51,1,"CHECK BOTH RESIDENTS OR THEIR TAPES.",CREAM);
    label(m,328,65,1,"TAKE THE LAST REEL FROM THE BACK.",CREAM);
    for(int i=0;i<VENUES;i++){
        int y=92+i*60;
        snprintf(line,sizeof line,"%d  %s",7+i,venues[i].name);
        label(m,328,y,2,line,venues[i].light);
        for(int j=0;j<4;j++){
            int x=329+66*j;
            const char *spot=j==0?"DOOR":j==3?"BACK":venues[i].person[j-1];
            int done=!missing(q,i,j);
            rect(m,x,y+22,59,20,done?0x23605a:0x412842);
            label(m,x+6,y+29,1,spot,done?MINT:HUSH);
        }
    }
    label(m,328,275,1,"E  TAKE OR TALK    E  KEEP",CREAM);
    label(m,328,295,1,"I  MOSAIC AND FX CANVAS",MINT);
    label(m,328,315,1,m->player.driver?"STEP OUT OF VAN TO VISIT":"7 8 9  TRAVEL     TAB  RETURN",GOLD);
}
static void field_card(Market *m,int id,const char *caption)
{
    const Fragment *c=&m->score.album->cards[id];
    int x=198,y=14;
    enamel(m,x,y,284,45,GOLD);
    enamel(m,x+2,y+2,280,41,0x29192f);
    label(m,x+11,y+8,1,caption,GOLD);
    label(m,x+11,y+21,2,c->name,CREAM);
    waveform(m,x+157,y+28,c,MINT);
    panel_pins(m,x+199,y+28,c,0);
    char count[8];
    snprintf(count,sizeof count,"%02d/12",bit_count(m->score.progress.found));
    label(m,x+242,y+25,1,count,CREAM);
}
static void score_hint(Market *m)
{
    Score *q=&m->score;
    Walker *p=&m->player;
    int h=p->room?p->room-1:near_door(p);
    char text[72],line[64];
    if(q->until>0)SDL_strlcpy(text,q->notice,sizeof text);
    else if(complete(q))SDL_strlcpy(text,q->playing?"I   NOW PLAYING   /   MOVEMENT I":"I  LISTENING ROOM     L  EAST LINE",sizeof text);
    else if(q->progress.found==ALL_CARDS)SDL_strlcpy(text,"I   PLACE CARDS AND PATCH FX",sizeof text);
    else if(h>=0 && !p->room && (missing(q,h,0) || missing(q,h,1) || missing(q,h,2) || missing(q,h,3)))
        SDL_strlcpy(text,missing(q,h,0)?"E   TAKE CARD FROM DOOR REEL":"E   STEP INSIDE",sizeof text);
    else if(h>=0 && (missing(q,h,1) || missing(q,h,2) || missing(q,h,3))){
        if(at_reel(p) && missing(q,h,3))SDL_strlcpy(text,"E   TAKE CARD FROM BACK REEL",sizeof text);
        else if(missing(q,h,1) || missing(q,h,2)){
            int person=near_person(p);
            int k=person>=0 && missing(q,h,person+1)?person:missing(q,h,1)?0:1;
            snprintf(text,sizeof text,on_duty(p->clock,h,k)?"MEET %s ON THE %s   /   E  TALK":"%s TAPE ON THE %s   /   E  HEAR",venues[h].person[k],k?"RIGHT":"LEFT");
        }else SDL_strlcpy(text,"WALK TO THE REEL AT THE BACK",sizeof text);
    }else{
        int house=0;
        for(int i=0;i<VENUES;i++){
            int k=0;while(k<4 && !missing(q,i,k))k++;
            if(k<4){house=i;break;}
        }
        snprintf(text,sizeof text,"TAB THEN %d   /   %s",house+7,venues[house].name);
    }
    int y=14;
    panel(m,198,y,284,45);
    snprintf(line,sizeof line,"I   MOSAIC     %02d/12 CARDS    %02d/24 CABLES",bit_count(q->progress.found),cable_count(&q->progress));
    label(m,208,y+9,1,line,MINT);
    label(m,208,y+27,1,q->failed?"CHECK SAVE FOLDER   /   PROGRESS UNSAVED":text,GOLD);
    if(q->failed)return;
    if(q->until>0 && q->selected>=0)field_card(m,q->selected,q->notice);
    else if(h>=0 && !complete(q)){
        int who=near_person(p);
        int spot=!p->room?0:at_reel(p)?3:who>=0?who+1:-1;
        if(spot>=0 && missing(q,h,spot))
            field_card(m,trail[h][spot],spot==0?"DOOR REEL   /   E  TAKE CARD":
                       spot==3?"BACK REEL   /   E  TAKE CARD":on_duty(p->clock,h,spot-1)?
                       "RESIDENT CARD   /   E  TALK":"RESIDENT TAPE   /   E  HEAR");
    }
}
/* Place an unclaimed card in the scene. Use the same waveform as the
   board, with the scene depth buffer for occlusion by walls and actors. */
static void card_marker(Market *m,const Fragment *c,float x,float y,float z)
{
    Vec v=eye(m,(Vec){x,y,z});
    if(v.z<1.1f || v.z>17.f || fabsf(v.x)>v.z+1.f)return;
    model(m,x,z,m->heading);
    y+=.055f*sinf(m->time*2.6f);
    box(m,0,y,0,.76f,.40f,.038f,GOLD);
    box(m,0,y+.026f,-.022f,.704f,.35f,.016f,NIGHT);
    for(int j=0;j<16;j++){
        float h=.019f+.019f*c->wave[2*j];
        float a=(j-8)*.039f,b=a+.030f;
        face(m,(Vec){a,y+.20f-h,-.034f},(Vec){b,y+.20f-h,-.034f},
               (Vec){b,y+.20f+h,-.034f},(Vec){a,y+.20f+h,-.034f},MINT);
    }
    world(m);
}
static void chapter_props(Market *m)
{
    const Score *q=&m->score;
    if(!q->album)return;
    const Walker *p=&m->player;
    int live=0;
    for(int i=0;i<CARDS;i++)live|=q->progress.leads[i];
    if(p->room)for(int i=0;i<2;i++)if(missing(q,p->room-1,i+1)){
        const Block *b=&neighbours[i];
        card_marker(m,&q->album->cards[trail[p->room-1][i+1]],b->x,2.29f,b->z);
    }
    for(int h=0;h<VENUES;h++){
        const Venue *v=&venues[h];
        if(p->room && p->room!=h+1)continue;
        float x=p->room?0:v->x,y=p->room?2.25f:1.62f,z=p->room?v->depth-1.91f:v->z-.71f;
        if(hypotf(p->x-x,p->z-z)>32)continue;
        if(missing(q,h,p->room?3:0)){
            card_marker(m,&q->album->cards[trail[h][p->room?3:0]],x+(p->room?.89f:1.09f),y+.08f,z);
            model(m,x,z,.4f*sinf(m->time*1.7f));
            y+=.085f*sinf(m->time*2.8f);
            box(m,0,y,0,.74f,.53f,.08f,0xffb352);
            box(m,0,y+.04f,-.045f,.66f,.45f,.025f,0x542443);
            for(int k=-1;k<=1;k+=2){
                disc(m,k*.156f,y+.29f,-.07f,.129f,CREAM);
                disc(m,k*.156f,y+.29f,-.08f,.068f,INK);
                disc(m,k*.156f+.05f*sinf(m->time*4),y+.29f+.05f*cosf(m->time*4),-.09f,.018f,MINT);
            }
            box(m,0,y+.07f,-.07f,.42f,.046f,.03f,MINT);
            world(m);
        }
        for(int i=2;i<JACKS;i++)if(live&(1<<i)){
            float w=p->room?v->half-.5f:2.6f;
            for(int k=-1;k<=1;k+=2){
                float xx=x+k*(w-.12f*i);
                float height=.3f+(.5f+.5f*sinf(m->time*(i-1)+h))*1.8f;
                box(m,xx,.06f,z,.07f,2.7f,.07f,mix(jack_colors[i],INK,93));
                box(m,xx,height,z,.11f,.4f,.11f,jack_colors[i]);
            }
        }
    }
}
static void chapter_hud(Market *m)
{
    Score *q=&m->score;
    Walker *p=&m->player;
    if(q->page){score_overlay(m);return;}
    if(!q->album || m->help || p->talk || m->materials.picking || p->driver || p->auto_walk ||
       near_station(p)>=0 || in_court(p)){
        hud(m);
        if(q->album && p->talk>=2 && missing(q,p->room-1,p->talk-1)){
            field_card(m,trail[p->room-1][p->talk-1],on_duty(p->clock,p->room-1,p->talk-2)?"RESIDENT CARD   /   E  KEEP AND TAKE":"COUNTER TAPE   /   E  KEEP AND TAKE");
            label(m,423,235,1,"E  KEEP AND TAKE CARD",GOLD);
        }
        return;
    }
    if(m->map){city_map(m);return;}
    if(p->room){
        hud(m);
        if(at_reel(p) && missing(q,p->room-1,3)){
            panel(m,199,312,241,35);label(m,222,322,2,"E   TAKE CARD",GOLD);
        }
    }else{
        panel(m,14,14,161,45);label(m,23,21,2,district_name(p),CREAM);
        label(m,24,42,1,"SESTRA   /   2034",MINT);
        panel(m,504,14,122,45);label(m,514,23,1,"H  HELP   C  SWAP",MINT);
        label(m,514,41,1,take_writer?"F2  RECORDING":"F2  RECORD WAV",GOLD);
        panel(m,14,248,92,98);plot_city(m,0);
        panel(m,14,228,92,19);label(m,24,234,1,"TAB  MAP",MINT);
        int d=near_door(p);
        const char *prompt=d>=0?(missing(q,d,0)?"E  TAKE CARD":"E  ENTER"):nearby(p)>=0?"E  DRIVE":
            at_stall(p)?"E  TALK":p->held || pickup(p)>=0?"Q  MOVE TILE":"WASD  WALK";
        panel(m,176,315,283,31);label(m,192,323,2,prompt,GOLD);
        panel(m,468,309,158,37);
        label(m,478,316,1,"SHIFT C  THE CREAMERY",GOLD);
        label(m,478,332,1,m->standalone?(m->view.first?"F5  THIRD PERSON":"F5  FIRST PERSON"):"SHIFT V  CHANGE VIEW",MINT);
        sources_hud(m);
    }
    score_hint(m);
}
