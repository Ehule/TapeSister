/* Printed character cells and the warehouse use the same cutouts as the
   street. All rectangles are on the 640 x 360 HUD grid. */
static void east_icon(Market *m,int sheet,int id,int x,int y,int size)
{
    if(sheet==EAST_FOLK && !m->art[sheet].bytes)sheet=RESIDENTS;
    const Atlas *a=&m->art[sheet];
    if(!a->bytes)return;
    int u=id%3*a->cell,v=id/3*a->cell;
    int w=px(m,size),left=px(m,x),top=px(m,y);
    for(int j=0;j<w;j++)for(int i=0;i<w;i++){
        int b=u+i*a->cell/w,c=v+j*a->cell/w;
        if(b>=a->w || c>=a->h)continue;
        const Uint8 *p=a->bytes+4*(c*a->w+b);
        if(p[3]>=115)fill(m,left+i,top+j,1,1,(p[0]<<16)|(p[1]<<8)|p[2]);
    }
}
static int east_number(int id)
{
    if(id==EAST_COURT)return 0;
    for(int i=0;i<9;i++)if(east_id(i/3,i%3)==id)return i+1;
    return -1;
}
static void east_chart(Market *m,int x,int y,float scale,int big)
{
    const Walker *p=&m->player;
    const East *e=&m->east;
    int next=east_next(e,p),r=big?5:2;
    for(int i=0;i<7;i++)
        rect(m,x+(int)(i*22*scale)-r,y-(int)(67*scale)-r,r*2,2*r+(int)(66*scale),0x58405e);
    for(int j=0;j<4;j++)
        rect(m,x-r,y-(int)((j*22+1)*scale)-r,r*2+(int)(132*scale),r*2,0x58405e);
    rect(m,x+(int)(22*scale),y-(int)(34*scale)-r,(int)(44*scale),2*r,0x58405e);
    if(big){
        label(m,x+7,y-(int)(57*scale),1,"WEST",HUSH);
        label(m,x+6,y-13,1,"MARKET",HUSH);
        label(m,x+215,y-132,1,"EAST",HUSH);
    }
    for(int i=0;i<EAST_STOPS;i++){
        float u,v;east_stop(p,i,&u,&v);
        int a=x+(int)(u*scale),b=y-(int)(v*scale);
        if(big && i<6 && in_court(&(Walker){.x=u,.z=v})){a+=u<33?-9:6;b-=10;}
        if(big && i==9)a-=4;
        Color c=i==9?MINT:halls[i<6?east_faces[i].line:i-6].color;
        if(i<6 && halls[east_faces[i].line].guide==i)c=GOLD;
        if(big){
            char num[2]={(char)('0'+east_number(i)),0};
            enamel(m,a-6,b-6,13,13,c);
            label(m,a-2,b-3,1,num,INK);
            if(i==next)focus_ring(m,a-10,b-10,21,21);
        }else rect(m,a-1,b-1,3,3,i==next?CREAM:c);
    }
    int a=x+(int)((p->room?p->street_x:p->x)*scale);
    int b=y-(int)((p->room?p->street_z:p->z)*scale);
    if(big){
        for(int i=0;i<5;i++)rect(m,a-4+i,b+6+i,1+2*(4-i),1,CREAM);
    }else{
        for(int i=0;i<6;i++)rect(m,a+(int)(i*sinf(p->angle)),b-(int)(i*cosf(p->angle)),2,2,CREAM);
        rect(m,a-2,b-2,5,5,CREAM);rect(m,a-1,b-1,3,3,INK);
    }
}
static void east_guide(Market *m)
{
    const East *e=&m->east;
    const Walker *p=&m->player;
    int next=east_next(e,p);
    char line[84];
    fade_scene(m,172,216);
    enamel(m,10,10,620,340,NIGHT);
    rect(m,24,22,3,27,MINT);label(m,37,22,3,"EAST LINE",CREAM);
    snprintf(line,sizeof line,"%d/6 SOUNDS    %d/3 HALLS",bit_count(e->save.loaded),bit_count(e->save.live));
    label(m,240,30,1,line,MINT);
    label(m,487,30,1,"L / ESC   BACK",HUSH);
    rect(m,23,55,593,1,PLUM);
    char when[12];time_text(when,sizeof when,p->clock);
    snprintf(line,sizeof line,"TRAM     %s  /  %s",when,sky_names[sky_at(p->clock)]);
    label(m,26,68,1,line,GOLD);
    label(m,185,68,1,"0 COURT",MINT);
    label(m,245,68,1,"C  CREAMERY",GOLD);
    enamel(m,23,86,293,164,0x2d1e38);
    east_chart(m,36,233,2,1);
    enamel(m,220,131,13,13,GOLD);label(m,224,134,1,"C",INK);
    enamel(m,272,215,13,13,MINT);label(m,276,218,1,"Q",INK);
    label(m,26,259,1,"NUMBER  TRAVEL    Q  NIGHT FERRY    WHITE  YOU",HUSH);
    for(int h=0;h<EAST_LINES;h++){
        const EastHall *a=&halls[h];
        int y=65+70*h;
        Color c=a->color;
        enamel(m,331,y,283,65,0x2c1d35);
        rect(m,331,y+3,2,58,c);
        for(int j=0;j<3;j++){
            int id=east_id(h,j),x=339+(j==0?0:j==1?79:158);
            int width=j<2?75:111;
            snprintf(line,sizeof line,"%d %s",3*h+j+1,east_name(id));
            label(m,x+6,y+9,1,line,j?c:GOLD);
            if(id==next)focus_ring(m,x,y+2,width,20);
            const char *desc=j==2?(e->save.live&(1<<h)?"LIVE":east_ready(e,h)?"GO IN":"DOOR"):
                appointment(p->clock,id).place;
            label(m,x+6,y+26,1,desc,HUSH);
            if(j<2 && (e->save.met&(1<<id)))rect(m,x+66,y+10,3,4,MINT);
        }
        for(int j=0;j<2;j++){
            int i=a->pair[j],x=345+101*j;
            east_icon(m,ELEMENTS,i+3,x,y+40,20);
            label(m,x+24,y+46,1,objects[i].name,CREAM);
            label(m,x+63,y+46,1,(e->save.loaded&(1<<i))?"IN":p->held==i+1?"HELD":"--",c);
        }
        if(e->save.live&(1<<h))for(int j=0;j<6;j++)
            rect(m,565+j*6,y+53,4,2+(int)(5+4*sinf(m->time*5+j)),c);
    }
    if(e->save.played)snprintf(line,sizeof line,"ENTER   /   ENCORE AT %s",east_name(next));
    else snprintf(line,sizeof line,"ENTER   /   %s %s",next==9?"RETURN TO":next<6?"MEET":"GO TO",east_name(next));
    enamel(m,24,283,591,34,MINT);
    label(m,37,293,2,line,NIGHT);
    label(m,29,328,1,e->flash>0?e->message:e->failed?"PROGRESS UNSAVED   /   CHECK SAVE FOLDER":
        "E  TALK OR DELIVER    Q  PICK UP A STREET CUBE    R  RESET EAST LINE",e->flash>0?GOLD:CREAM);
    if(e->page==EAST_ERASE_LINE){
        fade_scene(m,178,178);enamel(m,92,112,456,136,PLUM);
        label(m,117,136,2,"CLEAR EAST LINE PROGRESS?",CREAM);
        label(m,117,177,1,"SIX SOUNDS GO HOME. MOVEMENT I STAYS AS IT IS.",MINT);
        label(m,117,207,2,"ENTER  CLEAR     ESC  BACK",GOLD);
    }
}
static void east_dialogue(Market *m)
{
    const East *e=&m->east;
    const EastFace *person=&east_faces[e->who];
    const EastHall *hall=&halls[e->hall];
    int keeper=e->who==hall->keeper;
    char line[68];
    fade_scene(m,68,40);
    enamel(m,15,180,610,165,NIGHT);
    rect(m,16,186,3,152,hall->color);
    enamel(m,26,190,127,143,mix(PLUM,hall->color,38));
    east_icon(m,EAST_FOLK,e->who,18,195,141);
    label(m,169,197,2,person->name,CREAM);
    label(m,252,202,1,person->trade,hall->color);
    label(m,525,202,1,"ESC  BACK",HUSH);
    label(m,169,228,1,person->story,CREAM);
    char tip[74];
    int h=person->line;
    if(sky_at(m->player.clock)==SKY_STORM && voice_of(e->who)>=0)
        snprintf(tip,sizeof tip,"ESC THEN K   /   CATCH %s WHILE THE GRID SINGS",circuit_voice[voice_of(e->who)].name);
    else if(!keeper)
        snprintf(tip,sizeof tip,"FIND %s AT %s. TRY %s.",east_name(hall->keeper),
                 appointment(m->player.clock,hall->keeper).place,halls[h].name);
    else SDL_strlcpy(tip,person->lead,sizeof tip);
    label(m,169,245,1,tip,GOLD);
    if(keeper){
        for(int j=0;j<2;j++){
            int x=170+215*j,i=hall->pair[j];
            enamel(m,x,266,206,40,PLUM);
            east_icon(m,ELEMENTS,i+3,x+5,268,35);
            label(m,x+47,279,2,objects[i].name,hall->color);
            label(m,x+142,282,1,(e->save.loaded&(1<<i))?"IN DOOR":e->choice==j?
                (m->quiet_tiles?"MUTED":"PLAYING"):"",CREAM);
            if(e->choice==j)focus_ring(m,x,266,206,40);
        }
        snprintf(line,sizeof line,"LEFT RIGHT  HEAR    E  %s    L  MAP",east_ready(e,e->hall)?"NEXT STOP":"TAKE CUBE");
    }else{
        snprintf(line,sizeof line,"MEET %s   /   %s",east_faces[hall->keeper].name,hall->name);
        label(m,169,274,2,line,hall->color);
        SDL_strlcpy(line,"E  OPEN THE TRAM MAP    /    PICK A NUMBER TO TRAVEL",sizeof line);
    }
    label(m,169,318,1,e->flash>0?e->message:line,e->flash>0?GOLD:MINT);
}
static void east_floor(Market *m)
{
    const East *e=&m->east;
    const EastHall *hall=&halls[e->hall];
    const EastDeck *d=&e->deck[e->hall];
    const EastMove *p=&d->pos;
    Color c=hall->color;
    char line[64];
    rect(m,0,0,640,360,0x170f21);
    for(int i=0;i<32;i++){
        unsigned n=pattern((unsigned)i+57*e->hall);
        rect(m,10+i*20,0,1,360,mix(INK,PLUM,n%120));
        rect(m,10+i*20,0,2,4+n%29,mix(c,INK,83));
    }
    enamel(m,15,17,323,326,0x51364c);
    enamel(m,19,21,315,318,0x24182d);
    for(int n=0;n<64;n++){
        int x=25+(n%8)*38,y=26+(n/8)*38;
        char tile=hall->map[n/8][n%8];
        unsigned b=pattern((unsigned)n);
        if(tile=='#'){
            rect(m,x,y+2,36,37,0x17101f);
            enamel(m,x,y-1,36,34,0x47314b);
            rect(m,x+2,y,32,2,0x775263);
            for(int j=0;j<5;j++)rect(m,x+6,y+7+4*j,24,2,0x2c2036);
            if(b%3==0)rect(m,x+6,y+23,24,2,c);
            stud(m,x+4,y+4,1,HUSH);stud(m,x+31,y+28,1,HUSH);
            continue;
        }
        rect(m,x,y,37,37,mix(0x39273f,0x644966,b%105));
        for(int j=0;j<6;j++)rect(m,x+2+(pattern(j+b)%21),y+2+(pattern(j+1+b)%33),9,1,0x48304a);
        if(tile=='*'){
            enamel(m,x+1,y+1,35,35,c);enamel(m,x+4,y+4,29,29,INK);
            rect(m,x+11,y+17,15,3,c);rect(m,x+17,y+11,3,15,c);
        }
        if(n==p->player){
            rect(m,x+3,y+34,31,2,GOLD);
            east_icon(m,ELEMENTS,0,x-2,y-3,41);
        }
        if(n==p->cube[0] || n==p->cube[1]){
            int id=hall->pair[n==p->cube[1]];
            east_icon(m,ELEMENTS,id+3,x+1,y-1,36);
            if(tile=='*')rect(m,x+3,y+34,31,3,c);
            if(n==d->hint)focus_ring(m,x,y,37,37);
        }
    }
    enamel(m,351,18,273,324,NIGHT);
    rect(m,364,27,3,34,c);label(m,375,29,1,"COUNTERWEIGHT   /   EAST LINE",c);
    label(m,375,46,2,hall->name,CREAM);
    snprintf(line,sizeof line,"%s    /    %d STEPS",hall->timbre,d->steps);
    label(m,365,77,1,line,HUSH);
    for(int j=0;j<2;j++){
        int i=hall->pair[j],x=364+125*j;
        int dock=hall->map[p->cube[j]/8][p->cube[j]%8]=='*';
        enamel(m,x,97,118,47,dock?mix(c,INK,174):PLUM);
        east_icon(m,ELEMENTS,i+3,x+4,101,37);
        label(m,x+49,108,1,objects[i].name,CREAM);
        label(m,x+49,125,1,dock?"LIVE":"LOOSE",dock?c:GOLD);
    }
    if(d->complete){
        label(m,365,166,2,"LINE CONNECTED",c);
        snprintf(line,sizeof line,"%d OF 3 HALLS LIVE IN ECHO COURT",bit_count(e->save.live));
        label(m,365,196,1,line,CREAM);
        label(m,365,214,1,e->save.live==7?"RETURN TO THE RING. PRESS E TO PLAY.":"FOLLOW THE NEXT VOICE ON THE TRAM MAP.",GOLD);
        label(m,365,253,2,"ENTER  TRAM MAP",CREAM);
        label(m,365,285,1,"R  PLAY AGAIN    /    ESC  OUTSIDE",HUSH);
    }else{
        label(m,365,164,2,"MOVE ZOYA",CREAM);
        label(m,365,189,1,"PUSH BOTH SOUNDS ONTO THE LIT PLATES.",c);
        label(m,365,204,1,"EITHER PLATE WORKS. YOU CAN ONLY PUSH.",CREAM);
        label(m,365,228,1,"WASD / ARROWS    WALK AND PUSH",MINT);
        label(m,365,243,1,"U  UNDO    R  RESTART    H  HINT",MINT);
        label(m,365,258,1,"K  KNOCK   V  DRY        ESC  EXIT",MINT);
        if(d->hint>=0)snprintf(line,sizeof line,"PUSH %s %s",objects[hall->pair[p->cube[1]==d->hint]].name,east_dirs[d->direction]);
        else SDL_strlcpy(line,d->failed?"UNDO OR RESTART":"H  SHOW NEXT PUSH",sizeof line);
        enamel(m,362,281,247,29,d->failed?GOLD:c);
        label(m,373,288,2,line,NIGHT);
    }
    label(m,365,323,1,e->failed?"UNSAVED   /   CHECK SAVE FOLDER":m->quiet_tiles?"O  UNMUTE SOUNDS":
        take_writer?"F2  RECORDING":m->dry?"V  DRY   /   F2  RECORD":"ROOM ON   /   F2  RECORD",GOLD);
}
static void east_hud(Market *m)
{
    const East *e=&m->east;
    const Walker *p=&m->player;
    if(e->page==EAST_GUIDE || e->page==EAST_ERASE_LINE){east_guide(m);return;}
    if(e->page==EAST_VISITOR){east_dialogue(m);return;}
    if(m->score.page || m->help || p->talk || m->materials.picking)return;
    if(m->map)return;
    if(p->room)return;
    char line[82];
    int id=east_near(p),next=east_next(e,p);
    if(p->x>70){
        panel(m,14,248,92,98);east_chart(m,20,318,.58f,0);
        label(m,24,258,1,"EAST LINE",GOLD);
        label(m,23,332,1,"L  TRAM MAP",MINT);
    }
    if(!p->auto_walk && !m->weather.playing && (e->failed || (!e->show && id<0 && !p->held && (!m->score.album || !complete(&m->score) || p->x>70)))){
        if(!e->save.met && !e->save.loaded && !p->held)
            SDL_strlcpy(line,"L  EAST LINE    /    SIX SOUNDS NEED HOMES",sizeof line);
        else snprintf(line,sizeof line,"L  EAST LINE   %d/3   /   NEXT  %s",bit_count(e->save.live),east_name(next));
        if(e->failed)SDL_strlcpy(line,"EAST LINE UNSAVED   /   CHECK SAVE FOLDER",sizeof line);
        panel(m,180,91,281,20);label(m,191,98,1,line,MINT);
    }
    if(e->flash>0){
        panel(m,125,264,392,23);label(m,137,272,1,e->message,GOLD);
    }
    if(p->held && !p->driver){
        int i=p->held-1;
        panel(m,14,148,125,41);east_icon(m,ELEMENTS,i+3,17,151,35);
        label(m,56,156,1,objects[i].name,GOLD);
        label(m,56,171,1,halls[east_line(i)].name,MINT);
    }
    if(p->driver || p->auto_walk || m->weather.playing || (nearby(p)>=0 && !p->held && !e->show))return;
    if(id>=0 && id<6)snprintf(line,sizeof line,"E  TALK TO %s",east_name(id));
    else if(id>=6 && id<9){
        if(east_ready(e,id-6))SDL_strlcpy(line,"E  ENTER WAREHOUSE",sizeof line);
        else if(p->held && !(hall_mask(id-6)&(1<<(p->held-1))))SDL_strlcpy(line,"E  CHECK DESTINATION",sizeof line);
        else if(p->held)snprintf(line,sizeof line,"E  DELIVER %s",objects[p->held-1].name);
        else SDL_strlcpy(line,"E  CHECK INPUTS",sizeof line);
    }else if(id==EAST_COURT && e->save.live==7)
        SDL_strlcpy(line,e->show?"E  STOP THE RETURN":"E  PLAY THE RETURN",sizeof line);
    else if(id==EAST_COURT)SDL_strlcpy(line,"E  EAST LINE MAP",sizeof line);
    else if(!m->score.album || near_station(p)>=0 || in_court(p))return;
    else if(p->held)snprintf(line,sizeof line,"Q  PLACE %s",objects[p->held-1].name);
    else if(pickup(p)>=0 && !(e->save.loaded&(1<<pickup(p))))snprintf(line,sizeof line,"Q  CARRY %s",objects[pickup(p)].name);
    else return;
    if(!m->score.album || in_court(p) || near_station(p)>=0){
        panel(m,118,291,274,30);label(m,130,299,2,line,GOLD);
    }else if(near_door(p)<0 && !at_stall(p)){
        panel(m,176,315,283,31);label(m,192,323,2,line,GOLD);
    }
}
