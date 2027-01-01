/* Random access directly from the audio transport. The file and decoder
   never enter the audio callback. A missed frame costs no catch-up work. */
static void creamery_video_free(Creamery *c)
{
    if(c->reel)SDL_RWclose(c->reel);
    free(c->jpeg);stbi_image_free(c->pixels);
    c->reel=NULL;c->jpeg=NULL;c->pixels=NULL;c->frame=-1;
}
static int creamery_index(Creamery *c,SDL_RWops *f)
{
    char tag[8];
    if(SDL_RWread(f,tag,1,8)!=8 || memcmp(tag,"SESTRAM1",8) ||
       SDL_ReadLE32(f)!=MAX_W || SDL_ReadLE32(f)!=MAX_H ||
       SDL_ReadLE32(f)!=MARCH_FPS || SDL_ReadLE32(f)!=MARCH_COUNT)return 0;
    Uint32 biggest=0;
    c->offsets[0]=SDL_ReadLE32(f);
    if(c->offsets[0]!=24+4*(MARCH_COUNT+1))return 0;
    for(int i=1;i<=MARCH_COUNT;i++){
        Uint32 next=SDL_ReadLE32(f),prev=c->offsets[i-1];
        if(next<=prev || next-prev<32 || next-prev>1024*1024)return 0;
        c->offsets[i]=next;
        biggest=SDL_max(biggest,next-prev);
    }
    if(SDL_RWsize(f)!=c->offsets[MARCH_COUNT])return 0;
    c->jpeg=malloc(biggest);
    return c->jpeg!=NULL;
}
static void creamery_video_load(Creamery *c)
{
    c->frame=-1;
    c->reel=sestra_media("creamery.reel");
    if(c->reel && !creamery_index(c,c->reel))creamery_video_free(c);
}
static void creamery_decode(Creamery *c)
{
    int i=(int)(creamery_seconds()*MARCH_FPS)%MARCH_COUNT;
    if(!c->reel || !creamery_audio_ready() || i==c->frame)return;
    c->frame=i;
    int n=(int)(c->offsets[i+1]-c->offsets[i]),w,h,components;
    Uint8 *frame=NULL;
    if(SDL_RWseek(c->reel,c->offsets[i],RW_SEEK_SET)==c->offsets[i] &&
       SDL_RWread(c->reel,c->jpeg,1,n)==(size_t)n &&
       c->jpeg[0]==0xff && c->jpeg[1]==0xd8 &&
       stbi_info_from_memory(c->jpeg,n,&w,&h,&components) && w==MAX_W && h==MAX_H){
        frame=stbi_load_from_memory(c->jpeg,n,&w,&h,&components,3);
        if(w!=MAX_W || h!=MAX_H){stbi_image_free(frame);frame=NULL;}
    }
    /* Sample each half of the projected frame. The walls follow the
       changing pools of colour independently, with a short afterglow. */
    if(frame)for(int side=0;side<2;side++){
        int sum[3]={0};
        for(int y=10;y<MAX_H;y+=20)for(int x=10+side*MAX_W/2;x<(side+1)*MAX_W/2;x+=20)
            for(int k=0;k<3;k++)sum[k]+=frame[3*(y*MAX_W+x)+k];
        for(int k=0;k<3;k++){
            float level=sum[k]/(27.f*24);
            float a=c->pixels && i!=0?.21f:1;
            c->light[side][k]+=a*(level-c->light[side][k]);
        }
    }
    stbi_image_free(c->pixels);c->pixels=frame;
}

static Color creamery_wash(const Market *m,Color color,float x,float y,float z)
{
    const Creamery *c=&m->creamery;
    if(!c->pixels)return color;
    float d=12.04f-z,h=y-3.3f;
    float amount=.225f/(1.f+.075f*(d*d+h*h));
    float u=.5f+.102f*x;
    const float *a=c->light[0],*b=c->light[1];
    return add_light(color,(int)(amount*(a[0]+u*(b[0]-a[0]))),
                           (int)(amount*(a[1]+u*(b[1]-a[1]))),
                           (int)(amount*(a[2]+u*(b[2]-a[2]))));
}
