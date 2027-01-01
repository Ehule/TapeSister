/* The door is on the south face of the old east warehouse, opposite
   Wind Loft. The avatar stays here while the listener explores inside. */
static int creamery_on_foot(const Market *m)
{
    return !(m->score.page || m->east.page || m->weather.page || m->map ||
             m->help || m->materials.picking || m->player.talk ||
             m->player.room || m->player.driver);
}
static int creamery_near(const Market *m)
{
    const Walker *p=&m->player;
    return creamery_on_foot(m) && fabsf(p->x-95)<1.75f && p->z>45.4f && p->z<=48;
}
static void creamery_caption(Market *m,const char *title,const char *keys)
{
    int width=28+6*(int)SDL_max(strlen(title),strlen(keys));
    int left=m->creamery.inside?(W-width)/2:14,top=m->creamery.inside?309:14;
    enamel(m,left,top,width,38,0x181520);
    rect(m,left,top+3,2,32,GOLD);
    label(m,left+14,top+8,1,title,CREAM);
    label(m,left+14,top+22,1,keys,MINT);
}
static int creamery_street_hud(Market *m)
{
    if(!creamery_on_foot(m))return 0;
    int near_door=creamery_near(m);
    if(!near_door && (m->creamery.prompt<=0 || hypotf(m->player.x-95,m->player.z-48)>12))return 0;
    creamery_caption(m,"THE CREAMERY    /    THREE MINUTES IN MARCH",
        !near_door?"W  WALK TOWARD THE LIT DOOR":
        m->creamery.door?"W  STEP INSIDE     E  ENTER     ESC  CLOSE":"W  WALK IN     E  OPEN DOOR");
    if(take_writer)label(m,592,15,1,"REC",GOLD);
    return 1;
}
static void creamery_help(Market *m)
{
    const Creamery *c=&m->creamery;
    enamel(m,103,78,434,204,NIGHT);
    rect(m,103,84,2,192,GOLD);
    label(m,126,97,2,"THREE MINUTES IN MARCH",CREAM);
    label(m,126,124,1,c->upper?"THE CREAMERY   /   MEZZANINE":"THE CREAMERY   /   TOWER FLOOR",GOLD);
    label(m,126,150,1,"WASD  WALK    ARROWS OR RIGHT DRAG  LOOK    WHEEL  ZOOM",CREAM);
    label(m,126,167,1,m->standalone?"F5  FIRST / THIRD PERSON    U  LEVEL    MIDDLE CLICK  CENTER":"SHIFT V  VIEW     U  LEVEL     MIDDLE CLICK  CENTER",CREAM);
    label(m,126,184,1,"ENTER  FILM ONLY OR ROOM     R  RESTART THE FILM",CREAM);
    label(m,126,201,1,"M  MUTE    G  GRAPHICS    F2  RECORD SOUND    F3  TAKES",CREAM);
    label(m,126,218,1,"UPSTAIRS    P  RAIL SEAT    I  TIP MIRROR    J  LOOSE OR HELD",GOLD);
    label(m,126,235,1,"K  REMOVE WASHER     ESC  BACK TO ROOM OR STREET",CREAM);
    char now[64];int t=(int)creamery_seconds();
    snprintf(now,sizeof now,"%d.%02d / 3.00       H  CLOSE",t/60,t%60);
    label(m,126,252,1,now,MINT);
}
static void creamery_paint(Market *m)
{
    Creamery *c=&m->creamery;
    creamery_decode(c);
    if(c->show && c->pixels){
        m->w=MAX_W;m->h=MAX_H;
        const Uint8 *p=c->pixels;
        for(int y=0;y<MAX_H;y++)for(int x=0;x<MAX_W;x++,p+=3)
            m->rgb[y][x]=(p[0]<<16)|(p[1]<<8)|p[2];
    }else{
        viewport(m,widths[m->quality],0);
        float floor=c->upper?5.813f:0;
        m->focal=m->w*inside_camera(m,c->x,floor,c->z,c->yaw,c->pitch,c->zoom);
        creamery_inside(m);inside_avatar(m,c->x,floor,c->z);finish(m);
    }
    if(c->guide)creamery_help(m);
    else if(!c->pixels)creamery_caption(m,"PROJECTOR OFFLINE    /    CHECK SESTRA-MEDIA",
                                        "CREAMERY.REEL AND CREAMERY.PCM    ESC  STREET");
    else if(!c->show && c->prompt>0 && c->upper){
        const char *view[]={"FOLDED","FIRST WINDOW","SECOND WINDOW","BRICK"};
        const char *sound[]={"OFF","LOOSE","HELD"};
        char line[72];
        snprintf(line,sizeof line,"MEZZANINE    /    MIRROR  %s    /    WASHER  %s",view[c->mirror],sound[c->washer]);
        creamery_caption(m,line,"P  RAIL SEAT    I  MIRROR    J  WASHER    K  REMOVE    H  HELP");
    }else if(!c->show && c->prompt>0)
        creamery_caption(m,"THREE MINUTES IN MARCH    /    TOWER FLOOR",
                         m->standalone?"U  MEZZANINE   F5  VIEW   ENTER  FILM ONLY   R  RESTART   H  HELP":"U  MEZZANINE   SHIFT V  VIEW   ENTER  FILM ONLY   R  RESTART   H  HELP");
    if(m->muted==7 && m->quiet_tiles){
        enamel(m,14,12,94,18,NIGHT);
        label(m,22,17,1,"M  UNMUTE",GOLD);
    }
    if(take_writer && !c->show)label(m,598,15,1,"REC",GOLD);
}
