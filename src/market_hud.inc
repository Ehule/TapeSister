/* The instruments use a 640 by 360 design grid on every display preset. */
static int px(Market *m,int v){return (v*m->w+W/2)/W;}
static void rect(Market *m,int x,int y,int w,int h,Color c)
{
    fill(m,px(m,x),px(m,y),SDL_max(1,px(m,x+w)-px(m,x)),SDL_max(1,px(m,y+h)-px(m,y)),c);
}
static void label(Market *m,int x,int y,int scale,const char *s,Color color)
{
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
        panel(m,128,266,260,20);
        label(m,139,272,1,a->worker?"READING WAV FILES":a->notice,GOLD);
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
static void portrait(Market *m,int id,int who)
{
    const Atlas *a=&m->art[RESIDENTS];
    int side=px(m,87),r=a->cell,x=px(m,24),y=px(m,253);
    if(!a->bytes)return;
    rect(m,24,253,87,87,venues[id].trim);
    for(int j=0;j<side;j++)for(int i=0;i<side;i++){
        int u=id*r+r/5+(3*r*i)/(5*side),v=who*r+(3*r*j)/(5*side);
        const Uint8 *p=a->bytes+4*(v*a->w+u);
        if(p[3]>115)m->rgb[y+j][x+i]=(p[0]<<16)|(p[1]<<8)|p[2];
    }
}
static void house_hud(Market *m)
{
    Walker *p=&m->player;
    int id=p->room-1,who=near_person(p),source=deck_source(p);
    const Venue *v=&venues[id];
    char line[64];
    panel(m,14,14,177,47);
    label(m,24,22,2,v->name,v->light);
    snprintf(line,sizeof line,"V  %s    K  KNOCK",m->dry?"DRY":v->setting[treatment(p)]);
    label(m,24,44,1,line,MINT);
    panel(m,491,14,135,47);
    snprintf(line,sizeof line,"DECK  /  %s",source?objects[source-1].name:"OFF");
    label(m,502,23,1,line,GOLD);
    label(m,502,42,1,m->quiet_tiles?"O  TILES MUTED":m->materials.origin,MINT);
    if(p->talk>=2){
        who=p->talk-2;
        const char *msg=(p->visit[id].met&(1<<who))?v->returning[who]:v->line[who];
        int away=!on_duty(p->clock,id,who);
        if(away)msg=who?"I LEFT THE ROOM SWITCHES ON. TRY BOTH SETTINGS.":"I LEFT MY TAPES FOR YOU. PICK A REEL TO PLAY.";
        panel(m,14,222,612,127);
        portrait(m,id,who);
        label(m,125,231,2,v->person[who],v->light);
        label(m,209,235,1,away?"RECORDED MESSAGE":who?"ROOM ACOUSTICS":"LISTENING DECK",MINT);
        int n=SDL_min(40,(int)strlen(msg));
        if(msg[n])while(n>1 && msg[n]!=' ')n--;
        snprintf(line,sizeof line,"%.*s",n,msg);
        label(m,125,252,2,line,0xffe9d4);
        if(msg[n])label(m,125,270,2,msg+n+1,0xffe9d4);
        for(int i=0;i<(who?2:3);i++){
            int x=125+i*(who?162:111),selected=i==p->option;
            const char *opt=who?v->setting[i]:i?objects[v->input[i-1]].name:"STOP";
            rect(m,x,292,who?154:103,25,selected?v->light:0x3c2949);
            label(m,x+9,298,2,opt,selected?INK:0xffe9d4);
        }
        if(m->dry || m->quiet_tiles)label(m,473,301,1,m->dry?"V  HEAR ROOM":"O  UNMUTE TILES",GOLD);
        label(m,125,327,1,"LEFT / RIGHT  PREVIEW    E  KEEP    ESC  CANCEL    K  KNOCK",MINT);
        return;
    }
    panel(m,14,318,166,28);
    label(m,24,328,1,"ESC  STREET    TAB  MAP",MINT);
    if(who>=0 || (near_exit(p) && cosf(p->angle)<0)){
        if(who>=0)snprintf(line,sizeof line,on_duty(p->clock,id,who)?"E  TALK TO %s":"E  %s TAPE",v->person[who]);
        else snprintf(line,sizeof line,"E  STEP OUT");
        panel(m,214,312,212,34);
        label(m,231,322,2,line,v->light);
    }else{
        panel(m,202,318,236,28);
        label(m,214,328,1,"E  TALK OR PLAY A COUNTER TAPE",GOLD);
    }
    int candidate=p->held?p->held-1:pickup(p);
    panel(m,460,318,166,28);
    if(candidate>=0)snprintf(line,sizeof line,"Q  %s %s",p->held?"PLACE":"CARRY",objects[candidate].name);
    else snprintf(line,sizeof line,"F2  RECORD    H  HELP");
    label(m,470,328,1,line,candidate>=0?GOLD:MINT);
}
static void plot_city(Market *m,int full)
{
    const Walker *p=&m->player;
    if(!full && p->x>70)return;
    float scale=full?1.85f:1.08f;
    int left=full?41:23,bottom=full?226:336;
    int edge=(int)(scale*3);
    int size=full?5:4;
    int length=full?132:66;
    rect(m,left-edge,bottom-(int)(67*scale)-edge,2*edge+(int)(length*scale),
         2*edge+(int)(66*scale),0x2c2139);
    for(int i=0;i<(full?7:4);i++){
        int x=left+(int)(22*i*scale),y=bottom-(int)((1+22*i)*scale);
        rect(m,x-edge,bottom-(int)(67*scale)-edge,2*edge,2*edge+(int)(66*scale),0x604560);
        if(i<4)rect(m,left-edge,y-edge,2*edge+(int)(length*scale),2*edge,0x604560);
    }
    rect(m,left+(int)(22*scale),bottom-(int)(36*scale),(int)(44*scale),(int)(3*scale),0x604560);
    {
        float x=33,z=34;
        int cx=left+(int)(x*scale),cy=bottom-(int)(z*scale);
        rect(m,cx-size,cy-size,2*size+1,2*size+1,MINT);
        rect(m,cx-size+1,cy-size+1,2*size-1,2*size-1,INK);
        if(full){
            label(m,cx-15,cy-21,1,"COURT",MINT);
            label(m,38,248,1,"MARKET",0xffd6b3);
            label(m,208,248,1,"EAST LINE",GOLD);
            label(m,33,69,1,"L   EAST LINE TRAM AND WAREHOUSES",GOLD);
            for(int j=0;j<EAST_LINES;j++){
                float u,v;east_stop(p,6+j,&u,&v);
                int a=left+(int)(u*scale),b=bottom-(int)(v*scale);
                rect(m,a-5,b-9,11,7,halls[j].color);
                rect(m,a-3,b-7,7,5,INK);
            }
        }
    }
    if(full || p->auto_walk==CITY_TOUR){
        for(unsigned i=1;i<SDL_arraysize(circuit);i++){
            Waypoint a=circuit[i-1],b=circuit[i];
            int n=(int)(hypotf(b.x-a.x,b.z-a.z)*scale/5);
            for(int j=0;j<n;j++){
                float t=(float)j/n;
                int x=left+(int)((a.x+(b.x-a.x)*t)*scale);
                int y=bottom-(int)((a.z+(b.z-a.z)*t)*scale);
                rect(m,x,y,2,2,p->auto_walk==CITY_TOUR && p->next==(int)i?GOLD:0x98778e);
            }
        }
    }
    for(int i=0;i<RELAYS;i++){
        Block b=blocks[FIRST_RELAY+i];
        int x=left+(int)(b.x*scale),y=bottom-(int)(b.z*scale);
        Color color=accents[i];
        for(int j=-size;j<=size;j++){
            int d=size-abs(j);
            rect(m,x-d,y+j,2*d+1,1,color);
            if(!p->patch[i] && d>=2)rect(m,x-d+2,y+j,2*d-3,1,INK);
        }
        if(full){
            int u=left+(int)(blocks[FIRST_LANDMARK+i].x*scale);
            int v=bottom-(int)(blocks[FIRST_LANDMARK+i].z*scale);
            char name[2]={(char)('A'+i),0};
            label(m,u-5,v-12,2,name,color);
        }
    }
    for(int i=0;i<MARKET_TILES;i++){
        int x=left+(int)(p->spot[i].x*scale),y=bottom-(int)(p->spot[i].z*scale);
        Color c=p->tiles&(1<<i)?MINT:GOLD;
        if(p->held==i+1 || p->spot[i].room || (!full && p->spot[i].x>71))continue;
        int r=full?3:1;
        rect(m,x-r,y-r,2*r+1,2*r+1,INK);
        rect(m,x-r,y,2*r+1,1,c);rect(m,x,y-r,1,2*r+1,c);
        if(full){
            rect(m,x-1,y-1,3,3,c);
            if(!(p->placed&(1<<i)))for(int k=0;k<RELAYS;k++)
                if(stations[k].pair[0]==i || stations[k].pair[1]==i){
                    char key[2]={(char)('A'+k),0};
                    label(m,x+5,y-3,1,key,accents[k]);
                }
        }
    }
    for(int i=0;i<VANS;i++){
        int x=left+(int)(p->rig[i].x*scale),y=bottom-(int)(p->rig[i].z*scale);
        if(i+1==p->driver || (!full && p->rig[i].x>71))continue;
        int r=full?4:2;
        rect(m,x-r-1,y-r-1,2*r+3,2*r+3,INK);rect(m,x-r,y-r,2*r+1,2*r+1,accents[i]);
        if(p->found&(1<<i))rect(m,x-1,y-1,3,3,INK);
    }
    for(int i=0;i<VENUES;i++){
        int u=left+(int)(venues[i].x*scale),v=bottom-(int)(venues[i].z*scale);
        Color c=p->visit[i].met==3?MINT:venues[i].light;
        if(full){
            char num[2]={(char)('7'+i),0};
            rect(m,u-6,v-14,13,13,c);
            rect(m,u-5,v-13,11,11,INK);
            label(m,u-2,v-11,1,num,c);
        }else rect(m,u-1,v-3,3,3,c);
    }
    if(full){
        /* Same letters and approach points as the East Line tram map.
           Leave the street below each pin free for the player's arrow. */
        for(int i=0;i<2;i++){
            int x=left+(int)((i?121:95)*scale),y=bottom-(int)((i?6:48)*scale);
            Color c=i?MINT:GOLD;
            rect(m,x-7,y-17,15,14,INK);rect(m,x-6,y-16,13,12,c);
            label(m,x-2,y-14,1,i?"Q":"C",INK);
            for(int j=0;j<4;j++)rect(m,x-3+j,y-4+j,7-2*j,1,c);
        }
    }
    int x=left+(int)((p->room?p->street_x:p->x)*scale);
    int y=bottom-(int)((p->room?p->street_z:p->z)*scale);
    if(fabsf(m->orbit.yaw)>.08f)
        for(int j=8;j<13;j++)rect(m,x+(int)(j*m->s),y-(int)(j*m->c),2,2,MINT);
    float s=sinf(p->angle),c=cosf(p->angle);
    for(int j=0;j<8;j++)for(int i=-j/2;i<=j/2;i++)
        rect(m,x+(int)((6-j)*s+i*c),y+(int)((j-6)*c+i*s),2,2,0xffedc5);
}
static void city_map(Market *m)
{
    Walker *p=&m->player;
    char line[56];
    panel(m,15,12,610,336);
    label(m,36,25,2,"LOW MARKET",0xffe1c3);
    label(m,213,31,1,"NORTH   /   2034",MINT);
    plot_city(m,1);
    label(m,36,311,1,"7 TAPE SHOP   8 CASTING HALL   9 GLASSHOUSE",GOLD);
    label(m,36,326,1,"C  THE CREAMERY",GOLD);
    label(m,150,326,1,"Q  NIGHT FERRY",MINT);
    rect(m,310,25,1,306,0x634563);
    if(m->score.album && !complete(&m->score)){score_map(m);return;}
    snprintf(line,sizeof line,"RELAYS   %d / 3",linked(p));
    label(m,329,25,2,line,MINT);
    label(m,329,49,1,"FIND EITHER TILE. STOP BY ITS DIAMOND.",0xffe1c3);
    label(m,329,63,1,"X  LINK OR SWITCH THE SOUND",GOLD);
    for(int i=0;i<RELAYS;i++){
        int y=85+50*i;
        snprintf(line,sizeof line,"%c  %s",'A'+i,stations[i].name);
        label(m,329,y,2,line,accents[i]);
        if(p->patch[i]){
            snprintf(line,sizeof line,"LIVE  /  %s",objects[p->patch[i]-1].name);
            label(m,503,y+4,1,line,MINT);
        }else label(m,503,y+4,1,next_patch(p,i)?"READY":"OFFLINE",GOLD);
        for(int j=0;j<2;j++){
            int k=stations[i].pair[j],x=330+129*j;
            int on=(p->tiles>>k)&1;
            snprintf(line,sizeof line,"%s  /  %s",objects[k].name,on?"FOUND":"FIND");
            label(m,x,y+24,1,line,on?MINT:0xb598b5);
        }
        rect(m,329,y+39,272,1,0x46334e);
    }
    label(m,329,239,2,"ECHO COURT",0xffe1c3);
    label(m,329,262,1,linked(p)==RELAYS?"X  SOLO / MIX     4 5 6  CHANGE INPUTS":
          "LINK ALL THREE TO UNLOCK SOLO LISTENING",MINT);
    label(m,329,282,1,"J  RELAY TOUR FROM START / STOP",GOLD);
    label(m,329,297,1,"P  ORIGINAL MARKET TOUR / STOP",0xd6b9cb);
    label(m,329,313,1,p->driver?"STEP OUT OF VAN TO VISIT":"7 / 8 / 9  GO TO DOOR ON FOOT",GOLD);
    label(m,329,328,1,"TAB  BACK",MINT);
    if(take_writer)label(m,524,322,1,"F2  REC",0xff8280);
}
static const char *district_name(const Walker *p)
{
    if(in_court(p))return "ECHO COURT";
    if(p->x>71)return p->z<21?"BELL QUAY":p->z<44?"SALT CUT":"ARC YARDS";
    if(p->z>45)return p->x<24?"GLASSHOUSE":"HIGH WIRE";
    if(p->x>43)return p->z>24?"CUT THROUGH":"FOUNDRY";
    if(p->z>27 || p->x>26)return "NORTH LINE";
    return "LOW MARKET";
}
static void mission(Market *m)
{
    Walker *p=&m->player;
    char line[56];
    int id=near_station(p);
    if(id>=0){
        int next=next_patch(p,id);
        snprintf(line,sizeof line,"%s / %s",stations[id].name,
            p->patch[id]?objects[p->patch[id]-1].name:"OFFLINE");
        panel(m,187,14,266,49);
        label(m,199,22,2,line,accents[id]);
        if(!next)snprintf(line,sizeof line,"FIND %s OR %s",objects[stations[id].pair[0]].name,
                         objects[stations[id].pair[1]].name);
        else if(fabsf(p->speed)>.55f)snprintf(line,sizeof line,"%s",p->auto_walk==CITY_TOUR && !p->patch[id]?"STOPPING AT RELAY":"SHIFT  BRAKE TO PATCH");
        else if(p->patch[id]==next)snprintf(line,sizeof line,"LIVE   /   FIND THE OTHER INPUT");
        else if(p->patch[id])snprintf(line,sizeof line,"X  SWITCH TO %s",objects[next-1].name);
        else snprintf(line,sizeof line,"X  SEND %s TO ECHO COURT",objects[next-1].name);
        label(m,210,46,1,line,GOLD);
    }else if(in_court(p)){
        panel(m,199,14,242,50);
        if(m->weather.playing){
            label(m,210,22,2,"THE LEAKING SKY",MINT);
            label(m,210,44,1,"Y  CHANGE LEAD    /    F2  RECORD",GOLD);
            return;
        }
        if(m->east.save.live && !p->auto_walk && (m->east.show || linked(p)!=RELAYS)){
            snprintf(line,sizeof line,"%d/3 HALLS LIVE",bit_count(m->east.save.live));
            label(m,210,22,2,m->east.show?"THE RETURN":line,MINT);
            label(m,210,44,1,m->east.show?"SIX SOUNDS IN ORBIT   /   F2 RECORD":
                m->east.save.live==7?"E  PLAY AT THE CENTRE OF THE RING":"L  FOLLOW THE NEXT EAST LINE LEAD",GOLD);
            return;
        }
        snprintf(line,sizeof line,"%d OF 3 RELAYS LIVE",linked(p));
        if(linked(p)!=RELAYS)label(m,207,22,2,line,MINT);
        if(linked(p)==RELAYS){
            snprintf(line,sizeof line,"X SOLO  /  %s",p->solo?stations[p->solo-1].name:"MIX");
            label(m,209,22,1,line,GOLD);
            label(m,353,22,1,"4 5 6  SWAP",MINT);
            for(int i=0;i<RELAYS;i++){
                snprintf(line,sizeof line,"%d %s",4+i,objects[p->patch[i]-1].name);
                label(m,209+i*75,45,1,line,p->solo && p->solo!=i+1?0x89768b:accents[i]);
            }
        }else label(m,212,43,1,"LINK ALL THREE FOR SOLO CONTROL",GOLD);
    }else if(p->auto_walk==CITY_TOUR){
        int k=p->next;
        while(k<(int)SDL_arraysize(circuit)-1 && !waiting(p,circuit[k]))k++;
        int target=circuit[k].stop-1;
        snprintf(line,sizeof line,"NEXT  /  %s",target<0?"ECHO COURT":stations[target].name);
        panel(m,237,14,165,24);label(m,248,23,1,line,GOLD);
    }
}
static void hud(Market *m)
{
    if(m->map){city_map(m);return;}
    Walker *p=&m->player;
    if(take_writer){
        char timecode[32];
        unsigned seconds=(unsigned)(ts_performance_recorder_frames(&take)/take.sample_rate);
        snprintf(timecode,sizeof timecode,"F2 REC %02u:%02u",seconds/60,seconds%60);
        panel(m,267,68,107,20);
        label(m,279,74,1,timecode,0xff8280);
    }
    if(p->room && !m->help){house_hud(m);sources_hud(m);return;}
    if(p->talk){exchange_hud(m);return;}
    int count=(p->found&1)+((p->found>>1)&1)+((p->found>>2)&1);
    char line[80];
    panel(m,14,14,159,44);
    label(m,23,21,2,district_name(p),MINT);
    for(int i=0;i<3;i++)rect(m,147+i*6,43,4,7,p->patch[i]?accents[i]:0x5a445f);
    snprintf(line,sizeof line,"%d/3 VANS  %d/3 RELAYS",count,linked(p));
    label(m,23,43,1,line,count==3?MINT:GOLD);
    const MarketSpace *a=&m->space;
    const char *zone=m->dry?"DRY":in_court(p)?"STAGE":p->x>40 && a->bridge>.5f?"GANTRY":
                     p->z>40 && a->market>.5f?"CANOPY":a->bridge>.5f?"BRIDGE":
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
    float closest=150;
    for(int i=0;i<MARKET_TILES;i++){
        float length=hypotf(p->spot[i].x-p->x,p->spot[i].z-p->z);
        if(!p->spot[i].room && length<closest){closest=length;nearest=i;}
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
    if(near_station(p)>=0 || in_court(p) || p->auto_walk==CITY_TOUR)mission(m);
    else if(found==MARKET_TILES && count==3){
        panel(m,234,14,172,25);label(m,245,20,2,"CITY IN TUNE",MINT);
    }else if(closest<4.55f){
        int playing=p->tiles&(1<<nearest);
        panel(m,240,14,160,25);
        snprintf(line,sizeof line,"%s  /  %s",objects[nearest].name,playing?"FOUND":"MOVE CLOSER");
        label(m,251,23,1,line,playing?MINT:GOLD);
    }
    panel(m,14,H-107,92,93);
    plot_city(m,0);
    panel(m,14,H-128,92,19);
    label(m,18,H-122,1,"TAB MAP/DOORS",MINT);
    if(!take_writer && !m->help){
        panel(m,14,H-149,92,19);
        label(m,24,H-143,1,"F2   RECORD",GOLD);
    }
    panel(m,401,319,225,27);
    snprintf(line,sizeof line,"%s   %s    H HELP",p->auto_walk==MARKET_TOUR?"P STOP":"P MARKET",
             p->auto_walk==CITY_TOUR?"J STOP TOUR":"J RELAY TOUR");
    label(m,411,329,1,line,0xf1d6ca);
    int close=nearby(p);
    if(p->driver){
        panel(m,461,278,165,35);
        snprintf(line,sizeof line,"%02d", (int)(fabsf(p->speed)*3.6f+.5f));
        label(m,470,288,2,line,accents[p->driver-1]);
        label(m,498,291,1,p->speed<0?"REV":"KM/H",GOLD);
        label(m,535,285,1,voices_ui[p->driver-1],accents[p->driver-1]);
        label(m,535,298,1,p->blocked?"MOVE TO EXIT":fabsf(p->speed)>.55f?"SHIFT BRAKE":"E STEP OUT",0xf1d6ca);
    }else if(near_door(p)>=0 && !m->help){
        int id=near_door(p);
        panel(m,173,284,294,35);
        snprintf(line,sizeof line,"E  ENTER %s",venues[id].name);
        label(m,187,295,2,line,venues[id].light);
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
        if(candidate>=0 && !(m->east.save.loaded&(1<<candidate)) && east_near(p)<0){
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
        panel(m,99,16,442,328);
        label(m,118,31,2,"SESTRA / LOW MARKET",MINT);
        label(m,352,20,1,"Y FORECAST  K SIGNAL  SHIFT RUN",GOLD);
        const char *lines[]={"I  MOSAIC    TAB THEN 7 8 9  DOORS",
            "RIGHT DRAG  ORBIT   WHEEL  ZOOM",
            m->standalone?"F5  VIEW    MIDDLE CLICK  CENTER":"SHIFT V  VIEW    MIDDLE  CENTER",
            "Q  CARRY / PLACE   E  TALK  R RESET",
            "O  MUTE TILES    N  ROLL SOUNDS",
            m->materials.provider?"F  WAV FOLDER   T  MOSAIC CARDS":"F  WAV FOLDER OR DROP FOLDER",
            "W S  MOVE    A D  STEP OR STEER","ARROWS  MOVE AND TURN",
            "SHIFT 1-4  PACE    CTRL  SLOW",
            "P  MARKET TOUR    J  RELAY TOUR",
            "L  EAST LINE    X  PATCH / SOLO","4 5 6  SWAP SOUNDS IN ECHO COURT",
            "C  CREAMERY    L THEN Q  FERRY",
            "1 2 3  MUTE VAN    M  MUTE ALL",
            m->standalone?"STEREO / D / 92 BPM":"B  ARRAY / F9 AMBISONICS",
            "V  ROOM / DRY    K  KNOCK INSIDE",
            "F2  RECORD WAV    F3  OPEN TAKES",
            "G  CHANGE GRAPHICS    H  RETURN"};
        for(int i=0;i<(int)SDL_arraysize(lines);i++)label(m,118,54+i*16,2,lines[i],i==0?GOLD:0xe3cddd);
        snprintf(line,sizeof line,"%s   %d X %d",graphics_names[m->quality],m->w,m->h);
        label(m,398,35,1,line,GOLD);
    }
    sources_hud(m);
}
