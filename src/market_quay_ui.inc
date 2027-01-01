static int quay_entrance(const Market *m);
static int quay_street_hud(Market *m)
{
    if(!creamery_on_foot(m))return 0;
    int entry=quay_entrance(m);
    if(!entry && (m->quay.street<=0 || hypotf(m->player.x-121,m->player.z-6)>12))return 0;
    creamery_caption(m,"NIGHT FERRY    /    BELL QUAY",
        entry?"W  STEP THROUGH     E  ENTER":"W  WALK TOWARD THE BLUE GLASS");
    return 1;
}
static const char *const quay_names[]={
    "BELL QUAY","THE PRESS","EIGHTFOLD","SOUTH LANDING","AGENT GALLERY",
    "THE MISSING SQUARE","LATE KITCHEN","THE AGENT DRONE","SOUNDING STICKS","NORTH LANDING"
};
static const char *const quay_methods[]={
    "WASD  WALK    SHIFT V  VIEW    H  GUIDE    C  CREAMERY",
    "E  CUT OR CLOSE THE LIT STRIP    /    4  SEE YOUR PRINT",
    "E  OPEN OR BANK THE COALS",
    "E  CROSS TO THE GALLERY",
    "E  HEAR CUTS OR PAPER OR SILENCE    /    1  EDIT AT THE PRESS",
    "E  SEPARATE THE TWO SURVEYS    /    WALK THROUGH",
    "E  LISTEN WITH OLGA OR SIT IN SILENCE",
    "E  CHANGE THE BEAT OR REST    /    WALK BETWEEN THE TWO TONES",
    "E  MOVE CORD    A D  LINE UP THE LIGHT    LISTEN BELOW",
    "E  CROSS TO THE PRESS"
};
static void quay_guide(Market *m)
{
    Quay *q=&m->quay;
    enamel(m,67,30,506,300,NIGHT);
    rect(m,67,34,3,291,GOLD);
    label(m,90,50,2,"BELL QUAY",CREAM);
    label(m,244,56,1,"C  THE CREAMERY",GOLD);
    label(m,417,56,1,"H  CLOSE GUIDE",MINT);
    label(m,90,82,1,"SOUTH   /   STREET",GOLD);
    label(m,325,82,1,"NORTH   /   FERRY OR FOOTBRIDGE",GOLD);
    for(int i=1;i<=9;i++){
        int west=i<4 || i==8;
        int x=west?90:325,y=102+(west?(i==8?3:i-1):(i==9?3:i-4))*18;
        if(i==7){x=90;y=177;}
        char t[48];snprintf(t,sizeof t,"%d   %s",i,quay_names[i]);
        label(m,x,y,1,t,quay_place(q)==i?MINT:CREAM);
    }
    label(m,325,177,1,"0   STREET END",CREAM);
    rect(m,90,201,455,1,PLUM);
    label(m,90,214,1,"NUMBER  GO THERE      E  PLAY OR BOARD      T  CHANGE WEATHER",MINT);
    label(m,90,232,1,"WASD  WALK    SHIFT  RUN    ARROWS OR RIGHT DRAG  LOOK    WHEEL  ZOOM",CREAM);
    label(m,90,250,1,m->standalone?"F5  FIRST / THIRD PERSON    V  WALL FILTER    F  HIDE    M  MUTE   G  DETAIL":"SHIFT V  VIEW    V  WALL FILTER    F  HIDE TEXT    M  MUTE    G  DETAIL",CREAM);
    label(m,90,268,1,"F2  RECORD SOUND    F3  TAKES    ESC  BACK TO EAST LINE",CREAM);
    label(m,90,289,1,"PRESS AND GALLERY    Z X  GUEST PRINTS    Y  YOURS    P  SAVE BMP",GOLD);
    label(m,90,306,1,q->failed?"SAVE FAILED   /   CHANGES KEPT THIS VISIT":
        !quay_pcm?"RECORDINGS OFFLINE    /    CHECK SESTRA-MEDIA / QUAY.PCM":
        !q->horizon.bytes?"SKY IMAGE OFFLINE    /    CHECK SESTRA-MEDIA / QUAY.PNG":
        "LEAVE A CUT AT THE PRESS. LISTEN FOR IT ACROSS THE WATER.",GOLD);
}
static void quay_paint(Market *m)
{
    const Quay *q=&m->quay;
    int w=widths[m->quality],sky=quay_weather(q,m->player.clock);
    float floor=q->ride?.021f+.033f*sinf(m->time*1.62f):0;
    float zoom=inside_camera(m,q->x,floor,q->z,q->yaw,q->pitch,q->zoom);
    int room=quay_room(q->x,q->z);
    if(!room || fabsf(q->x)<7 || q->x*sinf(q->yaw)<0){
        viewport(m,w/2,1);m->focal=m->w*zoom;
        m->cy+=.84f;quay_sky(m);quay_models(m);inside_avatar(m,q->x,floor,q->z);m->cy-=.84f;
        for(int y=0;y<m->h;y++)memcpy(m->reflection[y],m->rgb[y],m->w*sizeof(Color));
    }
    viewport(m,w,0);m->focal=m->w*zoom;
    quay_sky(m);quay_ground(m);quay_models(m);inside_avatar(m,q->x,floor,q->z);
    if(sky==SKY_FOG || sky==SKY_STORM || sky==SKY_RAIN){
        int fog=sky==SKY_FOG?168:sky==SKY_STORM?97:48;
        for(int y=0;y<m->h;y++)for(int x=0;x<w;x++){
            int a=fog-(int)(m->inv[y][x]*603);
            if(a>0)m->rgb[y][x]=mix(m->rgb[y][x],sky==SKY_FOG?0x998a9a:0x1c2544,a);
        }
    }
    finish(m);
    if(!room && (sky==SKY_RAIN || sky==SKY_STORM)){
        int count=(sky==SKY_STORM?w:w/3);
        for(int i=0;i<count;i++){
            unsigned n=pattern(i+9099);
            int t=(int)(m->time*(410+n%280));
            int y=(int)((n+t)%m->h),x=(int)((n/196+t/7)%w);
            for(int j=0;j<4 && y+j<m->h;j++)
                m->rgb[y+j][x]=mix(m->rgb[y+j][x],0xbfcce0,29+(n%63));
        }
    }
    if(q->help){quay_guide(m);return;}
    int here=quay_place(q);
    if(!q->hidden && (q->notice>0 || q->prompt>0)){
        char title[100];
        snprintf(title,sizeof title,"%s    /    %s",q->ride?"NIGHT FERRY":quay_names[here],
                 q->ride?(q->side?"SOUTHBOUND":"NORTHBOUND"):sky_names[sky]);
        if(here==Q_CLERK)snprintf(title,sizeof title,"SOUNDING STICKS    /    CORD %d OF 5",q->notch+1);
        if(here==Q_PRESS)snprintf(title,sizeof title,"THE PRESS   /   %s   /   Z X  GUESTS   Y  MINE   P  SAVE",quay_title(q));
        if(here==Q_GALLERY)snprintf(title,sizeof title,"GALLERY   /   %s   /   %s   /   Z X  GUESTS    Y  MINE",quay_title(q),q->edition==0?"SILENCE":q->edition==1?"CUTS":"PAPER");
        const char *keys=q->notice>0?q->note:q->ride?"LOOK AROUND     /     LANDING IN A FEW SECONDS":quay_methods[here];
        if(!here && q->notice<=0 && !q->ride && m->standalone)
            keys="WASD  WALK    F5  VIEW    H  GUIDE    C  CREAMERY";
        int width=28+6*(int)SDL_max(strlen(title),strlen(keys)),x=(W-width)/2;
        enamel(m,x,307,width,39,NIGHT);rect(m,x,310,2,33,GOLD);
        label(m,x+14,315,1,title,CREAM);label(m,x+14,329,1,keys,MINT);
    }
    if(m->muted==7 && m->quiet_tiles)label(m,17,16,1,"M  UNMUTE",GOLD);
    if(take_writer)label(m,591,15,1,"REC",GOLD);
}
