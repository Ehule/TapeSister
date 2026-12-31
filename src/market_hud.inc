/* The instruments use a 640 by 360 design grid on every display preset. */
static int px(Market *m,int v){return (v*m->w+W/2)/W;}
static void rect(Market *m,int x,int y,int w,int h,Color c)
{
    fill(m,px(m,x),px(m,y),SDL_max(1,px(m,x+w)-px(m,x)),SDL_max(1,px(m,y+h)-px(m,y)),c);
}
static void label(Market *m,int x,int y,int scale,const char *s,Color color)
{
    static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-/:._?";
    static const unsigned char glyph[][5]={
        {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
        {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
        {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
        {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
        {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
        {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
        {3,4,120,4,3},{97,81,73,69,67},{62,81,73,69,62},{0,66,127,64,0},
        {98,81,73,73,70},{34,65,73,73,54},{24,20,18,127,16},{39,69,69,69,57},
        {62,73,73,73,50},{1,113,9,5,3},{54,73,73,73,54},{38,73,73,73,62},
        {8,8,8,8,8},{32,16,8,4,2},{0,0,36,0,0},{0,64,64,0,0},
        {64,64,64,64,64},{2,1,81,9,6}};
    int start=px(m,x),pos=0;
    for(;*s;s++,x+=6*scale,pos++){
        const char *g=strchr(alphabet,*s);
        if(!g)continue;
        for(int i=0;i<5;i++)for(int j=0;j<7;j++)if(glyph[g-alphabet][i]&(1<<j)){
            if(m->quality==LITE && scale==1)fill(m,start+pos*5+i,px(m,y)+j,1,1,color);
            else rect(m,x+i*scale,y+j*scale,scale,scale,color);
        }
    }
}
static void panel(Market *m,int x,int y,int w,int h)
{
    rect(m,x,y,w,h,INK);
    rect(m,x,y,2,h,MINT);
    rect(m,x+2,y,w-2,1,0x87697e);
    rect(m,x+w-6,y+h-1,6,1,GOLD);
}
static void path_label(Market *m,int x,int y,const char *path,int width,Color color)
{
    char name[80];
    size_t len=strlen(path),start=len>(size_t)width?len-width:0;
    size_t i=0;
    for(;path[start+i] && i<sizeof name-1;i++){
        unsigned char c=(unsigned char)path[start+i];
        name[i]=c>=128?'?':(char)SDL_toupper(c);
    }
    name[i]=0;
    label(m,x,y,1,name,color);
}
static void sources_hud(Market *m)
{
    Materials *a=&m->materials;
    if(a->picking){
        Entries *d=&a->folders;
        panel(m,88,36,464,286);
        label(m,107,51,2,"SOUND FOLDER",MINT);
        label(m,374,56,1,"L  LOAD THIS FOLDER",GOLD);
        path_label(m,107,80,*d->path?d->path:"DRIVES",65,0xffe3ba);
        int first=SDL_max(0,d->choice-4);
        if(!d->count)label(m,115,108,1,"NO SUBFOLDERS  /  L TO LOAD WAV FILES HERE",MINT);
        for(int i=0;i<9 && first+i<d->count;i++){
            int y=98+17*i,k=first+i;
            if(k==d->choice)rect(m,104,y,426,15,0x5a3759);
            path_label(m,113,y+4,d->names[k],65,k==d->choice?GOLD:0xe3cddd);
        }
        label(m,107,264,1,"UP DOWN  SELECT    ENTER  OPEN    LEFT  PARENT    ESC  BACK",MINT);
        label(m,107,282,1,"FIRST SIX WAV FILES  /  UP TO EIGHT SECONDS EACH",GOLD);
        label(m,107,300,1,"YOU CAN ALSO DROP A FOLDER ON THE CITY WINDOW",0xe3cddd);
    }
    if(a->worker || (a->notice[0] && !SDL_TICKS_PASSED(SDL_GetTicks(),a->until))){
        panel(m,157,327,225,23);
        label(m,168,335,1,a->worker?"READING WAV FILES":a->notice,GOLD);
    }
}
static void exchange_hud(Market *m)
{
    const Walker *p=&m->player;
    int gift=!(p->tiles&1) && !p->held;
    panel(m,13,294,614,55);
    panel(m,13,269,118,26);
    label(m,23,276,2,m->avatar==1?"SASNA":"ZOYA",MINT);
    const char *message=gift?"TRY THIS SOUND UNDER THE BRIDGE.":p->held?
        "PRESS Q TO SET YOUR SOUND DOWN.":"CARRY A TILE TO THE FAR LANE.";
    label(m,26,316,2,message,0xffebcc);
    rect(m,425,300,1,42,0x966484);
    for(int i=0;i<25;i++){
        int h=1+(pattern(17*i)%9)+(int)(4*(1+sinf(m->time*3+i)));
        rect(m,437+i*2,321-h,1,2*h,GOLD);
    }
    label(m,498,306,1,gift?"WATER  /  01":"LOW MARKET",GOLD);
    label(m,498,325,1,gift?"E  TAKE TILE":"E  BACK",MINT);
}
static void hud(Market *m)
{
    Walker *p=&m->player;
    if(take_writer){
        char timecode[32];
        unsigned seconds=(unsigned)(ts_performance_recorder_frames(&take)/take.sample_rate);
        snprintf(timecode,sizeof timecode,"F2 REC %02u:%02u",seconds/60,seconds%60);
        panel(m,267,49,107,20);
        label(m,279,55,1,timecode,0xff8280);
    }
    if(p->talk){exchange_hud(m);return;}
    int count=(p->found&1)+((p->found>>1)&1)+((p->found>>2)&1);
    char line[80];
    panel(m,14,14,159,44);
    label(m,23,21,2,"LOW MARKET",MINT);
    for(int i=0;i<3;i++)for(int j=0;j<9;j++)rect(m,147+i*6-j/3,23+j,4,1,i<count?GOLD:0x5a445f);
    snprintf(line,sizeof line,"2034   /   %d OF 3 FOUND",count);
    label(m,23,43,1,count==3?"ALL SOUND SYSTEMS FOUND":line,count==3?MINT:GOLD);
    const MarketSpace *a=&m->space;
    const char *zone=m->dry?"DRY":a->bridge>.5f?"BRIDGE":
                     a->market>.5f?"MARKET":a->lane>.5f?"LANE":"OPEN AIR";
    panel(m,14,61,159,26);
    label(m,23,70,1,"V",GOLD);
    label(m,41,67,2,zone,m->dry?0xc9b4c5:a->bridge>.5f?GOLD:MINT);
    panel(m,506,14,120,67);
    label(m,516,22,1,m->array?"D  /  ARRAY":"D  /  STEREO",MINT);
    label(m,598,22,1,"92",GOLD);
    for(int i=0;i<VANS;i++){
        float d=hypotf(p->rig[i].x-p->x,p->rig[i].z-p->z);
        int y=39+i*14,audible=!(m->muted&(1<<i));
        snprintf(line,sizeof line,"%d %s",i+1,voices_ui[i]);
        label(m,516,y,1,line,audible?accents[i]:0x74617c);
        float shadow=m->dry?0:a->shadow[i];
        if(audible && shadow>.45f)label(m,559,y,1,"X",GOLD);
        float gain=(p->driver==i+1?.65f:range_gain(d))*wall_gain(shadow);
        for(int j=0;j<9;j++)rect(m,567+6*j,y,4,7,audible && gain*9>j?accents[i]:0x48354e);
    }
    int found=0,nearest=0;
    float closest=100;
    for(int i=0;i<MARKET_TILES;i++){
        float length=hypotf(p->spot[i].x-p->x,p->spot[i].z-p->z);
        if(length<closest){closest=length;nearest=i;}
        if(p->tiles&(1<<i))found++;
    }
    panel(m,506,84,120,54);
    snprintf(line,sizeof line,"O  TILES %d / %d",found,MARKET_TILES);
    label(m,516,92,1,m->quiet_tiles?"O  TILES MUTED":line,m->quiet_tiles?0xc9b4c5:MINT);
    for(int i=0;i<MARKET_TILES;i++){
        int on=p->tiles&(1<<i);
        rect(m,516+i*17,105,14,4,on?MINT:0x624560);
        if(!on)rect(m,522+i*17,105,2,4,GOLD);
    }
    label(m,516,113,1,m->materials.origin,0xe3cddd);
    label(m,516,125,1,"N ROLL  F FOLDER",GOLD);
    if(found==MARKET_TILES && count==3){
        panel(m,234,14,172,25);label(m,245,20,2,"CITY IN TUNE",MINT);
    }else if(closest<4.55f){
        int playing=p->tiles&(1<<nearest);
        panel(m,240,14,160,25);
        snprintf(line,sizeof line,"%s  /  %s",objects[nearest].name,playing?"FOUND":"MOVE CLOSER");
        label(m,251,23,1,line,playing?MINT:GOLD);
    }
    panel(m,14,H-99,86,85);
    for(int j=0;j<2;j++){
        rect(m,28+44*j,H-93,12,72,0x513851);
        rect(m,21,H-82+44*j,73,12,0x513851);
    }
    for(int i=0;i<MARKET_TILES;i++){
        int x=34+(int)(p->spot[i].x*2),y=H-30-(int)(p->spot[i].z*2);
        Color c=p->tiles&(1<<i)?MINT:GOLD;
        rect(m,x-2,y-2,5,5,INK);rect(m,x-2,y,5,1,c);rect(m,x,y-2,1,5,c);
        rect(m,x-1,y-1,3,3,c);
    }
    for(int i=0;i<VANS;i++){
        int x=34+(int)(p->rig[i].x*2),y=H-30-(int)(p->rig[i].z*2);
        if(i+1==p->driver)continue;
        rect(m,x-4,y-4,9,9,INK);rect(m,x-3,y-3,7,7,accents[i]);
        if(p->found&(1<<i))rect(m,x-1,y-1,3,3,INK);
    }
    int x=34+(int)(p->x*2),y=H-30-(int)(p->z*2);
    /* The cream arrow is the direction of travel. Show where you're
       looking separately while orbiting, even in a parked van. */
    if(fabsf(m->orbit.yaw)>.08f)
        for(int j=8;j<13;j++)
            rect(m,x+(int)(j*m->s),y-(int)(j*m->c),2,2,MINT);
    float s=sinf(p->angle),c=cosf(p->angle);
    for(int j=0;j<8;j++)for(int i=-j/2;i<=j/2;i++)
        rect(m,x+(int)((6-j)*s+i*c),y+(int)((j-6)*c+i*s),2,2,0xffedc5);
    if(!take_writer && !m->help){
        panel(m,14,H-123,86,20);
        label(m,24,H-117,1,"F2 RECORD",GOLD);
    }
    panel(m,401,319,225,27);
    snprintf(line,sizeof line,"P %s   G %s   H HELP",p->auto_walk?"STOP TOUR":p->driver?"DRIVE TOUR":"WALK TOUR",graphics_names[m->quality]);
    label(m,411,329,1,line,0xf1d6ca);
    int close=nearby(p);
    if(p->driver){
        panel(m,461,278,165,35);
        snprintf(line,sizeof line,"%02d", (int)(fabsf(p->speed)*3.6f+.5f));
        label(m,470,288,2,line,accents[p->driver-1]);
        label(m,498,291,1,p->speed<0?"REV":"KM/H",GOLD);
        label(m,535,285,1,voices_ui[p->driver-1],accents[p->driver-1]);
        label(m,535,298,1,p->blocked?"MOVE TO EXIT":fabsf(p->speed)>.55f?"SHIFT BRAKE":"E STEP OUT",0xf1d6ca);
    }else if(close>=0 && !m->help){
        panel(m,232,290,176,30);
        snprintf(line,sizeof line,"E DRIVE %s",voices_ui[close]);
        label(m,244,298,2,line,accents[close]);
    }
    if(!p->driver && close<0){
        panel(m,470,291,156,22);
        label(m,481,299,1,((const char*[]){"C   SASNA","C   ZOYA","C   ZOYA THE CAT"})[m->avatar],MINT);
    }
    if(!p->driver && !m->help){
        int candidate=p->held?p->held-1:pickup(p);
        if(candidate>=0){
            panel(m,216,322,180,24);
            snprintf(line,sizeof line,"Q  %s %s",p->held?"PLACE":"CARRY",objects[candidate].name);
            label(m,229,330,1,line,GOLD);
        }
        if(at_stall(p) && close<0){
            panel(m,470,264,156,23);
            label(m,481,272,1,m->avatar==1?"E   TALK TO SASNA":"E   TALK TO ZOYA",GOLD);
        }
    }
    if(p->placed){
        int placed=0;
        for(int i=0;i<MARKET_TILES;i++)placed+=(p->placed>>i)&1;
        panel(m,14,90,159,24);
        snprintf(line,sizeof line,"%d OF 6 PLACED",placed);
        label(m,25,98,1,placed==6?"ALL SIX PLACED":line,placed==6?MINT:GOLD);
    }
    if(m->help){
        panel(m,99,31,442,306);
        label(m,118,46,2,"GRAND THEFT AUDIO",MINT);
        const char *lines[]={"FIND 3 VANS AND 6 GOLD TILES",
            "RIGHT DRAG  ORBIT   WHEEL  ZOOM",
            "MIDDLE CLICK  RECENTER VIEW",
            "Q  CARRY / PLACE   E  TALK",
            "O  MUTE TILES    N  ROLL SOUNDS",
            m->materials.provider?"F  WAV FOLDER   T  MOSAIC CARDS":"F  WAV FOLDER OR DROP FOLDER",
            "W S  MOVE    A D  STEP OR STEER","ARROWS  MOVE AND TURN",
            "SHIFT RUN / BRAKE   E ENTER/EXIT",
            "P  TOUR FROM START  /  STOP TOUR","R  RESET     C  CHANGE CHARACTER",
            "1 2 3  MUTE VAN    M  MUTE ALL",
            m->standalone?"STEREO / D / 92 BPM":"B  ARRAY / F9 AMBISONICS",
            "V  CITY / DRY    X  OBSTRUCTED",
            "F2  RECORD WAV    F3  OPEN TAKES",
            "G  CHANGE GRAPHICS    H  RETURN"};
        for(int i=0;i<(int)SDL_arraysize(lines);i++)label(m,118,73+i*16,2,lines[i],i==0?GOLD:0xe3cddd);
        snprintf(line,sizeof line,"%s   %d X %d",graphics_names[m->quality],m->w,m->h);
        label(m,398,50,1,line,GOLD);
    }
    sources_hud(m);
}
