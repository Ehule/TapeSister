/* The host provides a PNG-only decoder. Keep the projector's JPEG and
   atlas decoder local to this translation unit in both game builds. */
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_GIF
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
#endif
#include "../third_party/stb_image.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
static void load_art(Market *m)
{
    static const char *paths[]={"assets/counterweight-elements.png","assets/counterweight-zoya.png",
        "assets/counterweight-pieces.png","assets/low-market-walk.png",
        "assets/low-market-walls.png","assets/low-market-surface.png","assets/low-market-sky.png","assets/low-market-crowd.png",
        "assets/low-market-residents.png","assets/low-market-rooms.png","assets/low-market-east.png"};
    char *base=SDL_GetBasePath();
    for(unsigned i=0;i<SDL_arraysize(paths);i++){
        Atlas *a=&m->art[i];
        char *full=NULL;
        if(base && SDL_asprintf(&full,"%s%s",base,paths[i])>0){
            a->bytes=stbi_load(full,&a->w,&a->h,NULL,4);
            SDL_free(full);
        }
        if(!a->bytes)a->bytes=stbi_load(paths[i],&a->w,&a->h,NULL,4);
        if(!a->bytes || a->w<32 || a->h<32){
            stbi_image_free(a->bytes);a->bytes=NULL;continue;
        }
        a->cell=SDL_min(a->w/((int[]){3,2,3,4,2,2,1,4,3,2,3})[i],a->h/((int[]){3,2,2,3,2,2,1,3,2,2,2})[i]);
    }
    SDL_free(base);
}
static void free_art(Market *m)
{
    for(unsigned i=0;i<SDL_arraysize(m->art);i++){
        stbi_image_free(m->art[i].bytes);m->art[i].bytes=NULL;
    }
}
/* Project a vertical, camera-facing plane. Interpolate reciprocal depth and
   texture coordinates per row. Cutout pixels participate in street depth and
   reflections. Tilt the plane towards the camera under the overhead rig. */
static void sprite(Market *m,int atlas,int column,int row,float x,float y,float z,float size,int flip)
{
    const Atlas *a=&m->art[atlas];
    if(!a->bytes)return;
    Vec foot=eye(m,(Vec){x,y,z});
    if(foot.z<=.18f || fabsf(foot.x)>foot.z+size)return;
    int r=a->cell;
    int offset=column*r;
    /* The second row of the original pieces sheet has narrower poses. */
    int narrow=atlas==PIECES && row==1;
    if(narrow)offset=column==1?147:259;
    if(offset<0 || offset+r>a->w || (row+1)*r>a->h)return;
    Vec top=eye(m,(Vec){x,y+size,z});
    if(!m->mirror && m->level<.75f){
        top.y=foot.y+size*.75f;top.z=foot.z-size*.66f;
    }
    if(top.z<=.15f)return;
    float bottom=m->h*.5f-m->focal*foot.y/foot.z;
    float upper=m->h*.5f-m->focal*top.y/top.z;
    if(fabsf(upper-bottom)<1)return;
    int first=SDL_max(0,(int)floorf(fminf(upper,bottom)));
    int end=SDL_min(m->h,(int)ceilf(fmaxf(upper,bottom)));
    int fog=SDL_clamp((int)(foot.z*5)-17,0,185);
    for(int j=first;j<end;j++){
        float t=(j+.5f-upper)/(bottom-upper);
        float q=(1-t)/top.z+t/foot.z;
        if(q<=0)continue;
        int v=(int)(r*t/(foot.z*q));
        if(v<0 || v>=r)continue;
        float left=m->w*.5f+(foot.x-size*.5f)*q*m->focal;
        float span=size*q*m->focal,du=r/span;
        int begin=SDL_max(0,(int)floorf(left)),right=SDL_min(m->w,(int)ceilf(left+span));
        const Uint8 *pixels=a->bytes+4*((row*r+v)*a->w+offset);
        float u=(begin+.5f-left)*du;
        for(int i=begin;i<right;i++,u+=du){
            if(q<m->inv[j][i])continue;
            int b=flip?r-1-(int)u:(int)u;
            if(b<0 || b>=r)continue;
            if(narrow && (column==1?(b<48 || b>146):(b<38 || b>154)))continue;
            const Uint8 *p=pixels+4*b;
            if(p[3]<115)continue;
            Color col=(p[0]<<16)|(p[1]<<8)|p[2];
            if(atlas==ELEMENTS && row>0 && !(m->player.tiles&(1<<((row-1)*3+column))))
                col=mix(col,0x634166,108);
            col=mix(col,0xc293cf,fog);
            m->rgb[j][i]=m->view.alpha?mix(m->rgb[j][i],col,m->view.alpha):col;
            m->inv[j][i]=q;
        }
    }
}
static void shadow(Market *m,float x,float z,float radius)
{
    if(m->mirror)return;
    float dx=x-m->cx,dz=z-m->cz;
    float ahead=dx*m->s+dz*m->c,right=dx*m->c-dz*m->s;
    for(int j=0;j<m->h;j++){
        float slope=(j-m->h*.5f)/m->focal;
        float q=(m->tilt+slope*m->level)/m->cy;
        if(q<.01f)continue;
        float along=((m->level-slope*m->tilt)/q-ahead)*1.65f;
        if(fabsf(along)>radius)continue;
        int center=(int)(m->w*.5f+right*m->focal*q),span=(int)(radius*q*m->focal);
        for(int i=SDL_max(0,center-span);i<SDL_min(m->w,center+span);i++){
            if(m->inv[j][i]>q+.001f)continue;
            float cross=(i-center)/(m->focal*q);
            float gain=1-(cross*cross+along*along)/(radius*radius);
            if(gain>0)m->rgb[j][i]=mix(m->rgb[j][i],0x160b23,(int)(218*gain));
        }
    }
}
static void sound_objects(Market *m)
{
    for(int i=0;i<MARKET_TILES;i++){
        if(m->player.spot[i].room!=m->player.room || m->player.held==i+1 || (m->player.talk==1 && !i))continue;
        float x=m->player.spot[i].x,z=m->player.spot[i].z;
        int active=m->player.tiles&(1<<i);
        Color col=active?MINT:GOLD;
        float pulse=.5f+.5f*sinf(m->time*(active?9.6342f:3)+i);
        shadow(m,x,z,.65f);
        box(m,x,.013f,z,.72f,.071f,.72f,INK);
        box(m,x,.084f,z,.63f,.021f,.63f,col);
        float y=.28f+.09f*pulse;
        if(m->art[ELEMENTS].bytes)sprite(m,ELEMENTS,i%3,1+i/3,x,y,z,.925f,0);
        else box(m,x,y,z,.64f,.64f,.64f,col);
        if(!active){
            box(m,x,y+1.06f,z,.144f,.14f,.144f,GOLD);
            box(m,x,y+1.23f,z,.071f,.071f,.071f,0xffe9c7);
        }else for(int k=-2;k<=2;k++)
            box(m,x+k*.11f,y+.97f,z,.06f,.05f+.12f*(1+sinf(9.6342f*m->time+k)),.06f,col);
    }
}
/* The rear sheet has two variations of the same right boot (1 and 3).
   Alternate one of them with the left boot (2) exactly once per stride.
   Hold each swing, passing through a short planted pose between feet. */
static int gait_pose(const Walker *p)
{
    if(p->coast<.16f)return 0;
    float swing=sinf(p->step);
    if(fabsf(swing)<.39f)return 0;
    return swing<0?2:p->running?3:1;
}
static void walker_art(Market *m,int who,float x,float z,int companion)
{
    const Walker *p=&m->player;
    int cat=who==2,frame=gait_pose(p);
    float stride=sinf(p->step)*p->coast;
    float bob=stride*stride*(cat?.035f:p->running?.059f:.026f);
    float facing=p->angle-m->heading;
    int flip=sinf(facing)<0;
    shadow(m,x,z,cat?.45f:.83f);
    /* Keep the original Counterweight three-quarter poses for front and
       side views. Both passes must agree on the same foot and facing. */
    int front=cat?ELEMENTS:who==1?ZOYA:PIECES;
    int rear=cosf(facing)>.51f && !(companion && p->coast<.16f);
    if((rear || !m->art[front].bytes) && m->art[WALK].bytes){
        float height=cat?1.03f:2.11f;
        float ground=cat?-.13f:who==1?-.025f:-.065f;
        /* Shift weight towards the planted foot while the other swings. */
        float sway=(cat?.016f:.035f)*stride;
        sprite(m,WALK,frame,who,x-m->c*sway,ground+bob,z+m->s*sway,height,0);
    }else if(cat){
        int pose=frame?(frame==2?2:1):0;
        sprite(m,ELEMENTS,pose,0,x,bob-.06f,z,.95f,flip);
    }else if(who==1){
        sprite(m,ZOYA,!!frame,0,x,bob-.075f,z,2.14f,flip);
    }else{
        sprite(m,PIECES,frame?2:1,1,x,bob-.265f,z,2.58f,flip);
    }
}
static void locals(Market *m)
{
    Walker *p=&m->player;
    {
        shadow(m,-2.11f,2.47f,.75f);
        if(m->avatar==1)sprite(m,PIECES,1,1,-2.11f,-.17f,2.47f,2.34f,0);
        else sprite(m,ZOYA,0,0,-2.11f,-.06f,2.47f,2.04f,p->talk);
    }
    if(m->avatar!=2 && !p->driver){
        float s=sinf(p->angle),c=cosf(p->angle);
        float x=p->x+1.35f*s+1.44f*c,z=p->z+1.35f*c-1.44f*s;
        if(p->talk){x=-1.316f;z=3.15f;}
        else{
            /* Test the space between the pair, too. A clear endpoint may
               be on the opposite side of a crate or a narrow pier. */
            for(int i=1;i<=7;i++){
                float u=i/7.f;
                if(clear_at(p,p->x+u*(x-p->x),p->z+u*(z-p->z),.25f))continue;
                x=p->x+.72f*c;z=p->z-.72f*s;
                if(!clear_at(p,x,z,.25f)){x=p->x-.72f*c;z=p->z+.72f*s;}
                break;
            }
        }
        if(clear_at(p,x,z,.22f)){
            if(!p->talk)walker_art(m,2,x,z,1);
            else{
                shadow(m,x,z,.47f);
                sprite(m,PIECES,2,0,x,-.17f,z,1.33f,0);
                sprite(m,ELEMENTS,0,0,x,.856f,z,.97f,1);
            }
        }
    }
    if(p->talk){
        sprite(m,WALK,0,m->avatar,-3.19f,m->avatar==2?.54f:0,1.52f,2.09f,0);
        if(!(p->tiles&1))sprite(m,ELEMENTS,0,1,-2.46f,.85f,1.89f,.47f,0);
        return;
    }
    shadow(m,-2.72f,1.44f,1.17f);
    sprite(m,PIECES,2,0,-3.12f,-.132f,1.83f,1.094f,0);
    sprite(m,PIECES,2,0,-2.555f,-.124f,1.52f,1.02f,0);
    sprite(m,PIECES,0,0,-3.12f,.532f,1.84f,.891f,0);
    shadow(m,3.84f,3.7f,.9f);
    sprite(m,PIECES,0,0,3.84f,-.19f,3.7f,1.24f,0);
    if(!m->view.first && !p->driver && m->art[WALK].bytes)walker_art(m,m->avatar,p->x,p->z,0);
}
