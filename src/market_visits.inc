/* Local +Z points into each building. The door is (0,0) inside. Store
   the exact street position because the player can leave a van nearby. */
typedef struct {
    const char *name,*person[2],*line[2],*returning[2],*setting[2];
    float x,z,half,depth,height;
    int input[2];
    Color light,trim;
} Venue;
static const Venue venues[VENUES]={
    {"TAPE SHOP",{"MINA","ORIN"},
     {"I SALVAGED TWO REELS FROM THE OLD STATION. WANT A COPY?",
      "THE RUG HELPS. THE CURTAINS DO MORE. LISTEN."},
     {"STILL LIKE MY REELS? PICK ONE FOR THE DECK.",
      "I CAN PULL THE VELVET ACROSS THE SHELVES AGAIN."},
     {"BARE WOOD","VELVET"},8,5,4.65f,8.6f,3.55f,{2,5},0xffbb58,0x803951},
    {"CASTING HALL",{"BAS","RANI"},
     {"I TAP THE PIPES BEFORE EACH POUR. HEAR THE RING?",
      "THE STEEL DOORS THROW EVERY HIT BACK. I CAN OPEN THEM."},
     {"THE FURNACE IS COLD. THE TAPES STILL RUN.",
      "HAVE YOU TRIED A KNOCK WITH THE DOORS SHUT?"},
     {"STEEL","OPEN BAYS"},55,6,5.85f,11.3f,8.8f,{3,1},0xff8451,0x7b434a},
    {"GLASSHOUSE",{"LIN","TEO"},
     {"THE ROOF LEAKS IN D. I KEPT TWO TAKES OF THE STORM.",
      "I LOWER THE SHADE CLOTH WHEN THE GLASS GETS TOO LOUD."},
     {"THAT WAS THE LAST STORM BEFORE THE POWER WENT OUT.",
      "SHALL WE GIVE THE ORCHIDS A LITTLE SHADE?"},
     {"GLASS","SHADE"},11,50,5.45f,10.6f,5.65f,{0,4},0x7cf1d8,0x316969}
};
static const Block neighbours[2]={{-2.14f,4.52f,.93f,.78f,2.04f},{2.14f,5.34f,.93f,.78f,2.04f}};
/* Counter, left and right side pieces, monitor and the control pedestal.
   Keep the centre aisle open. Geometry uses these exact footprints. */
static Block furnishing(int id,int k)
{
    Venue v=venues[id];
    if(k<2)return neighbours[k];
    if(k==2)return (Block){0,v.depth-1.38f,3.15f,.91f,1.62f};
    if(k==3)return (Block){-v.half+.65f,2.38f,1.25f,1.65f,1.4f};
    if(k==4)return (Block){v.half-.68f,3,1.31f,2.06f,1.49f};
    if(k==5)return (Block){-v.half+1,v.depth-1.01f,1.32f,1.31f,2.28f};
    return (Block){v.half-1.05f,v.depth-1,1.38f,1.31f,2.28f};
}
enum { ROOM_ITEMS=7 };
static int near_door(const Walker *p)
{
    if(p->room || p->driver)return -1;
    for(int i=0;i<VENUES;i++){
        float dz=venues[i].z-p->z;
        if(dz>0 && dz<2.6f && fabsf(p->x-venues[i].x)<1.68f)return i;
    }
    return -1;
}
static int near_person(const Walker *p)
{
    if(p->room)for(int i=0;i<2;i++)
        if(hypotf(p->x-neighbours[i].x,p->z-neighbours[i].z)<2.19f)return i;
    return -1;
}
static int near_exit(const Walker *p)
{
    return p->room && p->z<2.15f && fabsf(p->x)<1.7f;
}
static int clear_room(const Walker *p,float x,float z,float r,float y)
{
    int id=p->room-1;
    const Venue *v=&venues[id];
    if(fabsf(x)>v->half-r || z<r || z>v->depth-r)return 0;
    for(int k=0;k<ROOM_ITEMS;k++){
        Block b=furnishing(id,k);
        if(y>b.h+r)continue;
        float dx=fmaxf(0,fabsf(x-b.x)-b.w*.5f),dz=fmaxf(0,fabsf(z-b.z)-b.d*.5f);
        if(dx*dx+dz*dz<r*r)return 0;
    }
    return 1;
}
static void carry_along(Walker *p)
{
    if(!p->held)return;
    int i=p->held-1;
    p->spot[i].x=p->x;p->spot[i].z=p->z;p->spot[i].room=p->room;
}
static void visit_door(Walker *p,int door)
{
    if(!p->room){
        p->street_x=p->x;p->street_z=p->z;
        p->room=door+1;p->x=0;p->z=1.14f;p->angle=0;
    }else{
        p->x=p->street_x;p->z=p->street_z;p->room=0;p->angle=3.14159265f;
    }
    p->step=p->coast=0;p->running=p->auto_walk=0;
    carry_along(p);
}
/* Optional shortcuts on the map leave all parked vehicles where they are.
   They cannot strand the player in a blocked doorway. */
static int go_to_door(Walker *p,int id)
{
    Walker trial=*p;
    trial.room=0;
    for(int j=0;j<5;j++)for(int k=0;k<7;k++){
        float x=venues[id].x+(k%2?1:-1)*((k+1)/2)*.47f;
        float z=venues[id].z-2.38f+j*.4f;
        if(!clear_above(&trial,x,z,.36f,0))continue;
        p->room=p->auto_walk=p->running=0;
        p->x=x;p->z=z;p->angle=p->step=p->coast=0;
        carry_along(p);
        return 1;
    }
    return 0;
}
/* Talk 1 is the original stall. Talk 2 and 3 select the two residents.
   Choices are auditioned without editing the session until accepted. */
static int deck_source(const Walker *p)
{
    int id=p->room-1;
    int deck=p->talk==2?p->option:p->visit[id].deck;
    return deck?venues[id].input[deck-1]+1:0;
}
static int treatment(const Walker *p)
{
    return p->talk==3?p->option:p->visit[p->room-1].treated;
}
static void meet(Walker *p,int who)
{
    Visit *v=&p->visit[p->room-1];
    p->talk=who+2;
    p->option=who?!v->treated:v->deck==1?2:1;
}
static void choose(Walker *p,int accept)
{
    if(accept){
        Visit *v=&p->visit[p->room-1];
        v->met|=1<<(p->talk-2);
        if(p->talk==3)v->treated=p->option;
        else{
            v->deck=p->option;
            int source=deck_source(p);
            if(source)p->tiles|=1<<(source-1);
        }
    }
    p->talk=p->option=0;
}
