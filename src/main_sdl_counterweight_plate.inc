/* Rigid suspended plate, in cells. X goes across the view, Z towards the
   camera, Y up. Rotate about the horizontal axis perpendicular to the
   load. Objects, hit tests, rim, shadows and markings share these axes. */
typedef struct {
    float x,z,cosine,sine,roll;
} CwPose;
static CwPose cw_pose;

static void cw_pose_update(void)
{
    float x=cw.game.tilt[0],z=cw.game.tilt[1],r=hypotf(x,z);
    float angle=r*.01745329252f;
    cw_pose=(CwPose){x/fmaxf(r,.00001f),z/fmaxf(r,.00001f),cosf(angle),sinf(angle),0};
    cw_pose.roll=atan2f(cw_pose.x*cw_pose.sine,
                        .8660254f*cw_pose.cosine-.5f*cw_pose.z*cw_pose.sine)*57.29578f;
}
static SDL_FPoint cw_project(float i,float j,float height)
{
    const CwPose p=cw_pose;
    i-=cw.game.board.center_x;j-=cw.game.board.center_y;
    float x=.76604444f*(i-3.5f)-.64278761f*(j-3.5f);
    float z=.64278761f*(i-3.5f)+.76604444f*(j-3.5f);
    float along=p.x*x+p.z*z,delta=along*(p.cosine-1)+height*p.sine;
    float y=height*p.cosine-along*p.sine;
    x+=delta*p.x;z+=delta*p.z;
    float k=74.5f/(1-.013f*(.8660254f*z+.5f*y));
    return (SDL_FPoint){486+x*k,319+(.5f*z-.8660254f*y)*k};
}

static SDL_Point cw_site(float x,float y)
{
    SDL_FPoint p=cw_project(x,y,0);
    return (SDL_Point){(int)lroundf(p.x),(int)lroundf(p.y)};
}

/* UVs are calibrated to the original deck. */
static SDL_Vertex cw_vertex(float u,float v,int below,SDL_Color tint)
{
    float inv=1/(1-.00978332f*u-.16595406f*v);
    float x=(469+439.0287f*u-443.1446f*v)*inv;
    float y=(28+204.7009f*u+228.8862f*v)*inv;
    SDL_FPoint where=cw_project(8*u-.5f,8*v-.5f,below?-.49f:0);
    return (SDL_Vertex){where,tint,{x/960.f,(y+below*30)/640.f}};
}

/* Cut the suspended plate into its real silhouette. Share top vertices.
   The two visible risers use a dark band along every exposed edge. */
static int cw_plate(SDL_Color tint)
{
    const TsCwLayout *a=&cw.game.board;
    SDL_Vertex v[162];
    int ix[64*18],count=0;
    for(int y=0;y<=8;y++)for(int x=0;x<=8;x++){
        int k=y*9+x;
        v[k]=cw_vertex(x/8.f,y/8.f,0,tint);
        v[k+81]=cw_vertex(x/8.f,y/8.f,1,(SDL_Color){98,78,109,255});
    }
    for(int y=0;y<8;y++)for(int x=0;x<8;x++){
        int k=y*9+x,n=y*8+x;
        if(a->voids&(UINT64_C(1)<<n))continue;
        int corners[3][4]={{k,k+1,k+9,k+10},{k+1,k+10,k+82,k+91},{k+9,k+10,k+90,k+91}};
        for(int side=0;side<3;side++){
            if(side==1 && x<7 && !(a->voids&(UINT64_C(1)<<(n+1))))continue;
            if(side==2 && y<7 && !(a->voids&(UINT64_C(1)<<(n+8))))continue;
            int *c=corners[side];
            ix[count++]=c[0];ix[count++]=c[1];ix[count++]=c[2];
            ix[count++]=c[1];ix[count++]=c[3];ix[count++]=c[2];
        }
    }
    if(SDL_RenderGeometry(cw.r,cw.stage,v,162,ix,count))return 0;
    if(a->voids)for(int y=0;y<8;y++)for(int x=0;x<8;x++){
        int n=y*8+x,k=y*9+x;
        if(a->voids&(UINT64_C(1)<<n))continue;
        int end[]={k+1,k+10,k+9,k},start[]={k,k+1,k+10,k+9};
        const int shift[]={-8,1,8,-1},outer[]={!y,x==7,y==7,!x};
        for(int i=0;i<4;i++)if(outer[i] || (a->voids&(UINT64_C(1)<<(n+shift[i])))){
            SDL_FPoint p=v[start[i]].position,q=v[end[i]].position;
            for(int h=0;h<4;h++){
                cw_color(h==0?0xf2b973:h==1?0x916045:0x382334,255);
                SDL_RenderDrawLineF(cw.r,p.x,p.y+h,q.x,q.y+h);
            }
            for(int j=1;j<9;j+=3){
                float l=j/10.f,r=l+.13f;
                cw_color(CW_INK,255);
                SDL_RenderDrawLineF(cw.r,p.x+(q.x-p.x)*l,p.y+(q.y-p.y)*l,
                                         p.x+(q.x-p.x)*r,p.y+2+(q.y-p.y)*r);
            }
        }
    }
    return 1;
}
static void cw_quad(SDL_FPoint a,SDL_FPoint b,SDL_FPoint c,SDL_FPoint d,int color)
{
    SDL_Color tint={color>>16,color>>8,color,255};
    SDL_Vertex v[]={{a,tint,{0,0}},{b,tint,{0,0}},{c,tint,{0,0}},{d,tint,{0,0}}};
    int order[]={0,1,2,0,2,3};
    SDL_RenderGeometry(cw.r,NULL,v,4,order,6);
}
static void cw_face(int cell,float r,float h,int color)
{
    float x=cell%8,y=cell/8;
    cw_quad(cw_project(x-r,y-r,h),cw_project(x+r,y-r,h),
            cw_project(x+r,y+r,h),cw_project(x-r,y+r,h),color);
}
static void cw_pivot(void)
{
    for(int i=1;i<=5;i++){
        SDL_Point ring[65];cw_color(CW_MINT,185-i*26);
        for(int j=0;j<=64;j++){
            float t=.09817477f*j;
            ring[j]=cw_site(3.5f+.43f*i*cosf(t),3.5f+.43f*i*sinf(t));
        }
        SDL_RenderDrawLines(cw.r,ring,65);
    }
    SDL_Point mid=cw_site(3.5f,3.5f);
    cw_box(mid.x-15,mid.y,31,2,CW_WHITE);cw_box(mid.x,mid.y-10,2,22,CW_WHITE);
}

/* The outer six points run clockwise from the far top corner. Point six
   is the near top corner. The hidden eighth corner is never visible at
   this camera angle. Use the same world units for height and width. */
#define CW_CUBE .74f
static void cw_corners(SDL_FPoint z[7],float x,float y,float base,float size)
{
    float r=size*.5f,h=base+size;
    z[0]=cw_project(x-r,y-r,h);z[1]=cw_project(x+r,y-r,h);
    z[2]=cw_project(x+r,y-r,base);z[3]=cw_project(x+r,y+r,base);
    z[4]=cw_project(x-r,y+r,base);z[5]=cw_project(x-r,y+r,h);
    z[6]=cw_project(x+r,y+r,h);
}

static int cw_cube_hit(TsCwPiece p,int layers,SDL_Point mouse)
{
    SDL_FPoint z[7];
    for(int k=0;k<layers;k++){
        cw_corners(z,p.x,p.y,k*CW_CUBE,CW_CUBE);
        int j=0;
        for(;j<6;j++){
            SDL_FPoint a=z[j],b=z[(j+1)%6];
            if((mouse.x-a.x)*(b.y-a.y)>(mouse.y-a.y)*(b.x-a.x))break;
        }
        if(j==6)return 1;
    }
    return 0;
}
