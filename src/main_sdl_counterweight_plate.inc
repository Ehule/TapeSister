/* Rigid square plate, in cells. X goes across the view, Z towards the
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

/* UVs are calibrated to the four corners of the existing deck artwork.
   The shaft has its own stationary texture. Only the top face and two
   exposed steel edges enter this mesh. The bevel is a fifth of a cell. */
static SDL_Vertex cw_vertex(float u,float v,int below,SDL_Color tint)
{
    float inv=1/(1-.00978332f*u-.16595406f*v);
    float x=(469+439.0287f*u-443.1446f*v)*inv;
    float y=(28+204.7009f*u+228.8862f*v)*inv;
    SDL_FPoint where=cw_project(8.4f*u-.7f,8.4f*v-.7f,below?-.49f:0);
    return (SDL_Vertex){where,tint,{x/960.f,(y+below*30)/640.f}};
}

static int cw_plate(SDL_Color tint)
{
    enum { N=8, W=N+1 };
    SDL_Vertex verts[W*W+2*W];
    int indices[6*(N*N+2*N)],count=0;
    for(int row=0;row<W;row++){
        float v=row/(float)N;
        for(int col=0;col<W;col++)verts[row*W+col]=cw_vertex(col/(float)N,v,0,tint);
        verts[W*W+row]=cw_vertex(1,v,1,tint);
        verts[W*W+W+row]=cw_vertex(v,1,1,tint);
    }
    for(int row=0;row<N+2;row++)for(int i=0;i<N;i++){
        int a=row*W+i,b=a+1,c=a+W,d=c+1;
        if(row==N){a=i*W+N;b=a+W;c=W*W+i;d=c+1;}
        if(row==N+1){a=N*W+i;b=a+1;c=W*W+W+i;d=c+1;}
        indices[count++]=a;indices[count++]=b;indices[count++]=c;
        indices[count++]=b;indices[count++]=d;indices[count++]=c;
    }
    return SDL_RenderGeometry(cw.r,cw.stage,verts,W*W+2*W,indices,count)==0;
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
