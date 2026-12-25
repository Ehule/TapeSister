/* Distances are metres. Local +Z is forward and heading increases clockwise. */
enum { VANS=3 };
typedef struct { float x,z,yaw,wheel; } Van;
typedef struct {
    float x,z,angle,step; /* step is one full left/right cycle in radians */
    int running;
    int found,auto_walk,next,tiles;
    int talk,held,placed;
    struct { float x,z; } spot[MARKET_TILES];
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
static const Van parking[VANS]={
    {3.22f,8,-.28f,0},{19,26.65f,-1.5708f,0},{16,-2.65f,1.5708f,0}
};
static const Block route[]={{0,6,0,0,0},{0,23,0,0,0},{22,23,0,0,0},
                            {22,1,0,0,0},{17,1,0,0,0},{0,1,0,0,0}};
static void reset_market(Walker *p)
{
    *p=(Walker){0};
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
    return hypotf(fmaxf(0,fabsf(dx*c-dz*s)-1.1f),fmaxf(0,fabsf(dx*s+dz*c)-2.15f));
}
static int nearby(const Walker *p)
{
    int best=-1;
    float range=2.57f;
    for(int i=0;i<VANS;i++){
        float d=distance_to_van(&p->rig[i],p->x,p->z);
        if(d<range){range=d;best=i;}
    }
    return best;
}
static int clear_at(const Walker *p,float x,float z,float r)
{
    if(x < -5+r || x>26.5f-r || z < -5+r || z>28-r)return 0;
    for(unsigned i=0;i<SDL_arraysize(blocks);i++){
        Block b=blocks[i];
        if(fabsf(x-b.x)<b.w*.5f+r && fabsf(z-b.z)<b.d*.5f+r)return 0;
    }
    for(int i=0;i<VANS;i++)
        if(p->driver!=i+1 && distance_to_van(&p->rig[i],x,z)<r)return 0;
    return 1;
}
/* Separating axes of the van and the obstacle. Stop corners as well as centres. */
static int fits(const Walker *p,int self,Van v)
{
    const float w=1.11f,d=2.22f;
    float c=cosf(v.yaw),s=sinf(v.yaw),ac=fabsf(c),as=fabsf(s);
    float rx=w*ac+d*as,rz=w*as+d*ac;
    if(v.x-rx< -5 || v.z-rz< -5 || v.x+rx>26.5f || v.z+rz>28)return 0;
    for(unsigned i=0;i<SDL_arraysize(blocks);i++){
        Block b=blocks[i];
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
    return !p->driver && hypotf(p->x+2.11f,p->z-2.47f)<3.32f;
}
static int pickup(const Walker *p)
{
    int best=-1;
    float distance=2.35f;
    for(int i=0;i<MARKET_TILES;i++)if(p->tiles&(1<<i)){
        float d=hypotf(p->spot[i].x-p->x,p->spot[i].z-p->z);
        if(d<distance){distance=d;best=i;}
    }
    return best;
}
static void hold_tile(Walker *p,int i)
{
    p->tiles|=1<<i;p->placed&=~(1<<i);p->held=i+1;
    p->spot[i].x=p->x;p->spot[i].z=p->z;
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
        for(int j=0;j<MARKET_TILES;j++)if(j!=i && hypotf(p->spot[j].x-x,p->spot[j].z-z)<.87f)return 0;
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
static void tour(Walker *p)
{
    if(p->auto_walk){p->auto_walk=0;return;}
    Walker saved=*p;
    int id=p->driver,found=p->found,tiles=p->tiles;
    reset_market(p);p->found=found;p->tiles=tiles;
    if(id){
        p->rig[id-1]=(Van){0,1,0,0};
        follow_van(p,id-1);
        p->next=1;
    }
    /* The tour restores van parking. Keep carried material and moves
       unless a returning vehicle is parked over a custom position. */
    for(int i=0;i<MARKET_TILES;i++){
        if((saved.placed&(1<<i)) && clear_at(p,saved.spot[i].x,saved.spot[i].z,.41f)){
            p->spot[i]=saved.spot[i];
            p->placed|=1<<i;
        }
    }
    if(saved.held)hold_tile(p,saved.held-1);
    p->auto_walk=1;
}
static void drive(Walker *p,float dt,float throttle,float turn,int brake)
{
    int id=p->driver-1;
    Van *v=&p->rig[id];
    if(p->auto_walk){
        /* Look ahead through each corner, following the same steering and
           collision model as the player. Slow to a stop at the last junction. */
        Block b=route[p->next];
        float dx=b.x-p->x,dz=b.z-p->z,dist=hypotf(dx,dz);
        float angle=remainderf(atan2f(dx,dz)-p->angle,6.2831853f);
        turn=SDL_clamp(angle*2.6f,-1.f,1.f);
        throttle=.58f;
        if(p->next==5 && dist<2.0f)brake=1;
        if(p->next==5 && brake && fabsf(p->speed)<.15f){p->auto_walk=0;p->speed=0;}
        if(p->next<5 && dist<3.45f)p->next=p->next==3?5:p->next+1;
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
    if(turn || forward || sideways || run)p->auto_walk=0;
    if(p->driver){
        drive(p,dt,forward,SDL_clamp(turn+sideways,-1.f,1.f),run);
    }else{
        p->angle=remainderf(p->angle+turn*dt*2.3f,6.28318531f);
        if(p->auto_walk){
            Block target=route[p->next];
            float dx=target.x-p->x,dz=target.z-p->z;
            float diff=remainderf(atan2f(dx,dz)-p->angle,6.2831853f);
            if(dx*dx+dz*dz<.09f){
                if(++p->next==(int)SDL_arraysize(route))p->auto_walk=p->next=0;
            }else{
                p->angle+=SDL_clamp(diff,-dt*2.6f,dt*2.6f);
                forward=fabsf(diff)<.08f;
            }
        }
        float scale=dt*(run?4.2f:1.5f)/fmaxf(1,hypotf(forward,sideways));
        float s=sinf(p->angle),c=cosf(p->angle),x=p->x,z=p->z;
        float nx=x+(s*forward+c*sideways)*scale,nz=z+(c*forward-s*sideways)*scale;
        if(clear_at(p,nx,z,.32f))p->x=nx;
        if(clear_at(p,p->x,nz,.32f))p->z=nz;
        float moved=hypotf(p->x-x,p->z-z);
        /* Advance only by ground actually covered after clipping. A run has
           a longer stride, so Shift doesn't just spin the walk faster. */
        if(moved>0){
            float stride=run?2.8f:1.6f;
            p->step=fmodf(p->step+moved*(6.28318531f/stride),6.28318531f);
            p->running=run;
        }
        p->coast=approach(p->coast,moved>0?1:0,dt*8);
    }
    if(p->held){
        p->spot[p->held-1].x=p->x;p->spot[p->held-1].z=p->z;
    }
    for(int i=0;i<MARKET_TILES;i++){
        float x=p->x-p->spot[i].x,z=p->z-p->spot[i].z;
        if(x*x+z*z<2.35f*2.35f)p->tiles|=1<<i;
    }
    for(int i=0;i<VANS;i++)
        if(distance_to_van(&p->rig[i],p->x,p->z)<2.57f)p->found|=1<<i;
}
