enum { TAPE_SHOP, CASTING_HALL, WINTER_GARDEN, VENUES };
typedef struct { int deck,treated,met; } Visit;
/* Distances are metres. Local +Z is forward and heading increases clockwise. */
enum { VANS=3, MARKET_TOUR=1, CITY_TOUR=2 };
static const float van_width=1.17f,van_length=2.27f; /* half extents */
typedef struct { float x,z,yaw,wheel; } Van;
typedef struct {
    float x,z,angle,step; /* step is one full left/right cycle in radians */
    int running,pace,clock; /* Clock in minutes within the repeating forecast. */
    int found,auto_walk,next,tiles;
    int talk,held,placed;
    int patch[RELAYS],solo; /* One-based tile and monitor IDs. Zero is off / full mix. */
    int room,option;
    float street_x,street_z;
    Visit visit[VENUES];
    struct { float x,z; int room; } spot[MARKET_TILES];
    Van rig[VANS];
    int driver; /* zero on foot, otherwise 1..3 */
    float speed,steer,coast;
    int brake,blocked;
} Walker;
typedef struct { float x,z; const char *name; } SoundObject;
static const SoundObject objects[MARKET_TILES]={
    {-1.69f,5.62f,"WATER"},{1.53f,16.7f,"BRASS"},{8,24.52f,"COIL"},
    {23.34f,18.35f,"EMBER"},{20.58f,7.1f,"WIND"},{10,2.47f,"VOID"}
};
static int clear_above(const Walker *p,float x,float z,float r,float height);
#include "market_visits.inc"
typedef struct { const char *name; int pair[2]; float yaw; } Station;
static const Station stations[RELAYS]={
    {"FOUNDRY",{3,5},-1.5707963f},{"GLASSHOUSE",{0,1},1.5707963f},
    {"HIGH WIRE",{2,4},3.14159265f}
};
static int near_station(const Walker *p)
{
    if(p->room)return -1;
    for(int i=0;i<RELAYS;i++){
        Block b=blocks[FIRST_RELAY+i];
        if(hypotf(p->x-b.x,p->z-b.z)<5.8f)return i;
    }
    return -1;
}
static int in_court(const Walker *p)
{
    return fabsf(p->x-33)<8 && fabsf(p->z-34)<8;
}
static int linked(const Walker *p)
{
    int n=0;
    for(int i=0;i<RELAYS;i++)n+=p->patch[i]!=0;
    return n;
}
static int next_patch(const Walker *p,int id)
{
    int a=stations[id].pair[0],b=stations[id].pair[1];
    if(p->patch[id]==a+1 && (p->tiles&(1<<b)))return b+1;
    if(p->tiles&(1<<a))return a+1;
    if(p->tiles&(1<<b))return b+1;
    return 0;
}
static const Van parking[VANS]={
    {3.22f,8,-.28f,0},{19,26.65f,-1.5708f,0},{16,-2.65f,1.5708f,0}
};
typedef struct { float x,z; int stop; } Waypoint;
static const Waypoint route[]={{0,6,0},{0,23,0},{22,23,0},{22,1,0},{17,1,0},{0,1,0}};
/* Pick up a usable input for each relay before leaving the old streets.
   A stop waits for an actual patch. Nothing is awarded by the tour. */
static const Waypoint circuit[]={
    {0,6,0},{0,23,0},{22,23,0},{22,1,0},{66,1,0},{66,12,FOUNDRY+1},
    {66,67,0},{55,67,HIGH_WIRE+1},{0,67,0},{0,56,GLASSHOUSE+1},
    {0,45,0},{22,45,0},{22,34,0},{33,34,0}
};
enum { PACE_RECORD, PACE_WALK, PACE_JOG, PACE_RUN, PACES };
static const float speeds[PACES]={1.15f,2.8f,4.2f,6.f};
static const float strides[PACES]={1.42f,2.22f,2.8f,3.57f};
static const char *const pace_names[PACES]={"SLOW","WALK","JOG","RUN"};
static void reset_market(Walker *p)
{
    *p=(Walker){.pace=PACE_WALK,.clock=990};
    memcpy(p->rig,parking,sizeof parking);
    for(int i=0;i<MARKET_TILES;i++){
        p->spot[i].x=objects[i].x;p->spot[i].z=objects[i].z;
    }
}
static float approach(float a,float b,float amount)
{
    return a+SDL_clamp(b-a,-amount,amount);
}
static float distance_to_van(const Van *v,float x,float z)
{
    float c=cosf(v->yaw),s=sinf(v->yaw),dx=x-v->x,dz=z-v->z;
    return hypotf(fmaxf(0,fabsf(dx*c-dz*s)-van_width),fmaxf(0,fabsf(dx*s+dz*c)-van_length));
}
static int nearby(const Walker *p)
{
    if(p->room)return -1;
    int best=-1;
    float range=2.57f;
    for(int i=0;i<VANS;i++){
        float d=distance_to_van(&p->rig[i],p->x,p->z);
        if(d<range){range=d;best=i;}
    }
    return best;
}
static Block obstacle(unsigned i)
{
    return i<SDL_arraysize(blocks)?blocks[i]:furniture[i-SDL_arraysize(blocks)];
}
static int clear_above(const Walker *p,float x,float z,float r,float height)
{
    if(p->room)return clear_room(p,x,z,r,height);
    if(x<WEST_EDGE+r || x>EAST_EDGE-r || z<SOUTH_EDGE+r || z>NORTH_EDGE-r)return 0;
    for(unsigned i=0;i<SDL_arraysize(blocks)+SDL_arraysize(furniture);i++){
        Block b=obstacle(i);
        if(height>b.h+r)continue;
        float dx=fabsf(x-b.x)-b.w*.5f,dz=fabsf(z-b.z)-b.d*.5f;
        if(dx<r && dz<r && (dx<=0 || dz<=0 || dx*dx+dz*dz<r*r))return 0;
    }
    if(height<2.8f+r)for(int i=0;i<VANS;i++)
        if(p->driver!=i+1 && distance_to_van(&p->rig[i],x,z)<r)return 0;
    return 1;
}
static int clear_at(const Walker *p,float x,float z,float r)
{
    return clear_above(p,x,z,r,0);
}
/* Separating axes of the van and the obstacle. Stop corners as well as centres. */
static int fits(const Walker *p,int self,Van v)
{
    const float w=van_width,d=van_length;
    float c=cosf(v.yaw),s=sinf(v.yaw),ac=fabsf(c),as=fabsf(s);
    float rx=w*ac+d*as,rz=w*as+d*ac;
    if(v.x-rx<WEST_EDGE || v.z-rz<SOUTH_EDGE || v.x+rx>EAST_EDGE || v.z+rz>NORTH_EDGE)return 0;
    for(unsigned i=0;i<SDL_arraysize(blocks)+SDL_arraysize(furniture);i++){
        Block b=obstacle(i);
        float x=b.x-v.x,z=b.z-v.z,u=.5f*b.w,t=.5f*b.d;
        if(fabsf(x)<rx+u && fabsf(z)<rz+t &&
           fabsf(x*c-z*s)<w+u*ac+t*as && fabsf(x*s+z*c)<d+u*as+t*ac)return 0;
    }
    for(int i=0;i<VANS;i++)if(i!=self){
        Van b=p->rig[i];
        float x=b.x-v.x,z=b.z-v.z,bc=cosf(b.yaw),bs=sinf(b.yaw);
        float u=fabsf(c*bc+s*bs),t=fabsf(s*bc-c*bs);
        float a=w+w*u+d*t,h=d+w*t+d*u;
        if(fabsf(x*c-z*s)<a && fabsf(x*s+z*c)<h &&
           fabsf(x*bc-z*bs)<a && fabsf(x*bs+z*bc)<h)return 0;
    }
    return 1;
}
static void follow_van(Walker *p,int id)
{
    Van v=p->rig[id];
    p->driver=id+1;p->found|=1<<id;
    p->x=v.x;p->z=v.z;p->angle=v.yaw;p->step=p->coast=0;p->running=0;
}
static int at_stall(const Walker *p)
{
    return !p->room && !p->driver && hypotf(p->x+2.11f,p->z-2.47f)<3.32f;
}
static int pickup(const Walker *p)
{
    int best=-1;
    float distance=2.35f;
    for(int i=0;i<MARKET_TILES;i++)if(p->spot[i].room==p->room && (p->tiles&(1<<i))){
        float d=hypotf(p->spot[i].x-p->x,p->spot[i].z-p->z);
        if(d<distance){distance=d;best=i;}
    }
    return best;
}
static void hold_tile(Walker *p,int i)
{
    p->tiles|=1<<i;p->placed&=~(1<<i);p->held=i+1;
    carry_along(p);
}
static void take_gift(Walker *p)
{
    if(!p->held && !(p->tiles&1))hold_tile(p,0);
}
static int move_tile(Walker *p)
{
    if(p->held){
        float x=p->x+1.13f*sinf(p->angle),z=p->z+1.13f*cosf(p->angle);
        int i=p->held-1;
        if(!clear_at(p,x,z,.41f))return 0;
        for(int j=0;j<MARKET_TILES;j++)if(j!=i && p->spot[j].room==p->room &&
            hypotf(p->spot[j].x-x,p->spot[j].z-z)<.87f)return 0;
        p->spot[i].x=x;p->spot[i].z=z;
        p->placed|=1<<i;p->held=0;
    }else{
        int i=pickup(p);
        if(i>=0)hold_tile(p,i);
    }
    return 1;
}
static void interact(Walker *p)
{
    p->auto_walk=0;
    if(p->room){
        int who=near_person(p);
        if(who>=0)meet(p,who);
        else if(near_exit(p))visit_door(p,-1);
        return;
    }
    int door=near_door(p);
    if(door>=0){visit_door(p,door);return;}
    if(!p->driver){
        int i=nearby(p);
        if(i<0 && at_stall(p))p->talk=1;
        if(i>=0)follow_van(p,i);
        return;
    }
    if(fabsf(p->speed)>.55f)return;
    /* Try both doors, then the tail and the front. Never eject inside a wall. */
    static const float exit_points[][2]={{-1.68f,.55f},{1.68f,.55f},{0,-2.81f},{0,2.81f},
                                          {-1.68f,-1.45f},{1.68f,-1.45f}};
    float c=cosf(p->angle),s=sinf(p->angle);
    for(unsigned i=0;i<SDL_arraysize(exit_points);i++){
        float u=exit_points[i][0],v=exit_points[i][1];
        float x=p->x+u*c+v*s,z=p->z-u*s+v*c;
        if(!clear_at(p,x,z,.33f))continue;
        p->x=x;p->z=z;p->driver=p->blocked=p->brake=0;
        p->speed=p->steer=p->coast=0;return;
    }
    p->blocked=1;
}
static void tour(Walker *p,int kind)
{
    if(p->auto_walk==kind){p->auto_walk=0;return;}
    Walker saved=*p;
    int id=p->driver,found=p->found,tiles=p->tiles;
    reset_market(p);p->found=found;p->tiles=tiles;
    p->pace=saved.pace;p->clock=saved.clock;
    memcpy(p->patch,saved.patch,sizeof p->patch);
    memcpy(p->visit,saved.visit,sizeof p->visit);
    /* A fresh tour brings all previously linked returns back up. */
    if(id){
        p->rig[id-1]=(Van){0,1,0,0};
        follow_van(p,id-1);
        p->next=1;
    }
    /* The tour restores van parking. Keep carried material and moves
       unless a returning vehicle is parked over a custom position. */
    for(int i=0;i<MARKET_TILES;i++){
        if((saved.placed&(1<<i)) && (saved.spot[i].room ||
                                     clear_at(p,saved.spot[i].x,saved.spot[i].z,.41f))){
            p->spot[i]=saved.spot[i];
            p->placed|=1<<i;
        }
    }
    if(saved.held)hold_tile(p,saved.held-1);
    p->auto_walk=kind;
}
static Waypoint destination(const Walker *p)
{
    return p->auto_walk==CITY_TOUR?circuit[p->next]:route[p->next];
}
static int route_end(const Walker *p)
{
    return p->next+1==(int)(p->auto_walk==CITY_TOUR?SDL_arraysize(circuit):SDL_arraysize(route));
}
static int waiting(const Walker *p,Waypoint b)
{
    return b.stop && !p->patch[b.stop-1];
}
static void drive(Walker *p,float dt,float throttle,float turn,int brake)
{
    int id=p->driver-1;
    Van *v=&p->rig[id];
    if(p->auto_walk){
        /* Look ahead through each corner, following the same steering and
           collision model as the player. Slow to a stop at the last junction. */
        Waypoint b=destination(p);
        float dx=b.x-p->x,dz=b.z-p->z,dist=hypotf(dx,dz);
        float angle=remainderf(atan2f(dx,dz)-p->angle,6.2831853f);
        turn=SDL_clamp(angle*2.6f,-1.f,1.f);
        throttle=.58f;
        if(route_end(p) || waiting(p,b)){
            if(dist<2.0f)brake=1;
            if(brake && fabsf(p->speed)<.15f){
                if(route_end(p))p->auto_walk=0;
                p->speed=0;
            }
        }else if(dist<3.45f)p->next+=p->auto_walk==MARKET_TOUR && p->next==3?2:1;
    }
    p->blocked=0;
    p->brake=brake || throttle*p->speed<0;
    float goal=brake?0:throttle*(throttle<0?4.5f:10.f);
    float accel=brake?13:p->brake?9:throttle?5.1f:3.3f;
    p->speed=approach(p->speed,goal,dt*accel);
    p->steer=approach(p->steer,turn,dt*4.7f);
    float travel=p->speed*dt;
    float delta=travel*p->steer*(.358f-.009f*fabsf(p->speed));
    Van n=*v;
    n.x+=sinf(n.yaw+delta*.5f)*travel;
    n.z+=cosf(n.yaw+delta*.5f)*travel;
    n.yaw=remainderf(n.yaw+delta,6.28318531f);
    n.wheel=remainderf(n.wheel+travel/.4f,6.28318531f);
    if(fits(p,id,n))*v=n;
    else{p->speed=0;p->brake=1;p->auto_walk=0;}
    follow_van(p,id);
}
static void walk(Walker *p,float dt,float forward,float sideways,float turn,int run)
{
    if(p->talk)return;
    if(turn || forward || sideways || run)p->auto_walk=0;
    if(p->driver){
        drive(p,dt,forward,SDL_clamp(turn+sideways,-1.f,1.f),run);
    }else{
        p->angle=remainderf(p->angle+turn*dt*2.3f,6.28318531f);
        if(p->auto_walk){
            Waypoint target=destination(p);
            float dx=target.x-p->x,dz=target.z-p->z;
            float diff=remainderf(atan2f(dx,dz)-p->angle,6.2831853f);
            if(dx*dx+dz*dz<.09f){
                if(route_end(p))p->auto_walk=p->next=0;
                else if(!waiting(p,target))p->next++;
            }else{
                p->angle+=SDL_clamp(diff,-dt*2.6f,dt*2.6f);
                forward=fabsf(diff)<.08f;
            }
        }
        int pace=p->auto_walk?PACE_WALK:run>0?PACE_RUN:run<0?PACE_RECORD:p->pace;
        float scale=dt*speeds[pace]/fmaxf(1,hypotf(forward,sideways));
        float s=sinf(p->angle),c=cosf(p->angle),x=p->x,z=p->z;
        float nx=x+(s*forward+c*sideways)*scale,nz=z+(c*forward-s*sideways)*scale;
        if(clear_at(p,nx,z,.32f))p->x=nx;
        if(clear_at(p,p->x,nz,.32f))p->z=nz;
        float moved=hypotf(p->x-x,p->z-z);
        /* Advance only by ground actually covered after clipping. A run has
           a longer stride, so Shift doesn't just spin the walk faster. */
        if(moved>0){
            float stride=strides[pace];
            p->step=fmodf(p->step+moved*(6.28318531f/stride),6.28318531f);
            p->running=pace>=PACE_JOG;
        }
        p->coast=approach(p->coast,moved>0?1:0,dt*8);
    }
    carry_along(p);
    if(p->room)return;
    for(int i=0;i<MARKET_TILES;i++){
        if(p->spot[i].room)continue;
        float x=p->x-p->spot[i].x,z=p->z-p->spot[i].z;
        if(x*x+z*z<2.35f*2.35f)p->tiles|=1<<i;
    }
    for(int i=0;i<VANS;i++)
        if(distance_to_van(&p->rig[i],p->x,p->z)<2.57f)p->found|=1<<i;
}
