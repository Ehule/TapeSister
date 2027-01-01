/* Sounding Sticks, a closed ferry clerk's booth. All details are in the
   local frame of the outer gauge. Its missing 4 hangs on the return of
   the cord. At eye level the sightline runs through both brass plates. */
static void sticks_letter(Market *m,int number,float x,float y,float z,float d,Color c)
{
    for(int i=0;i<5;i++)for(int j=0;j<7;j++)if(glyph[26+number][i]&(1<<j)){
        float a=x+(i-2.5f)*d,b=y+(2.5f-j)*d;
        face(m,(Vec){a,b,z},(Vec){a+d,b,z},(Vec){a+d,b+d,z},(Vec){a,b+d,z},c);
    }
}

/* Four strips of metal around a real opening. Omit the plate's inside
   edges at the two holes so that small changes in parallax still read. */
static void sticks_gauge(Market *m,float x,float z,float half,float hole,Color brass)
{
    float y=1.55f;
    for(int k=-1;k<=1;k+=2){
        box(m,x+k*(half+hole)*.5f,.846f,z+.007f,half-hole,1.408f,.014f,brass);
        box(m,x,y+.5f*(k-1)*.704f+.5f*(k+1)*hole,z+.007f,2*hole,.704f-hole,.014f,brass);
        box(m,x+k*(half-.009f),.845f,z-.003f,.014f,1.41f,.013f,mix(brass,0xf8c173,92));
    }
}
static void sticks_star(Market *m,float x,float front,float gap,float offset)
{
    if(m->mirror || m->bz>front-.15f)return;
    /* Project the eye's ray through the missing numeral to the back
       gauge. Both openings have finite width, including in reduced detail. */
    /* The star belongs to the listener's position, even in chase view. */
    float depth=front+11.60f-m->quay.z;
    if(depth<.15f)return;
    float error=(x-m->quay.x-3.48f)*gap/depth-offset;
    float u=SDL_clamp(1-error*error/.001024f,0.f,1.f);
    if(u<=0)return;
    Vec p=eye(m,(Vec){x,1.55f,front});
    if(p.z<=.15f)return;
    float s=m->focal/p.z,dx=m->w*.5f+s*p.x,y=m->h*.5f-s*p.y;
    float r=SDL_clamp(.222f*s,5.f,86.f),q=1/(p.z-.058f);
    if(dx< -r || y< -r || dx>=m->w+r || y>=m->h+r)return;
    for(int j=SDL_max(0,(int)(y-r));j<m->h && j<y+r;j++)
        for(int i=SDL_max(0,(int)(dx-r));i<m->w && i<dx+r;i++){
            if(m->inv[j][i]>q)continue;
            float a=(i-dx)/r,b=(j-y)/r,rad=a*a+b*b;
            if(rad>1)continue;
            float haze=218/(1+45*rad);
            float rays=168/(1+7400*a*a+7*b*b)+113/(1+5800*b*b+16*a*a);
            float glow=u*u*(1-rad)*(haze+rays);
            m->rgb[j][i]=add_light(m->rgb[j][i],(int)glow,(int)(glow*.65f),(int)(glow*.285f));
        }
}
static void sticks_dial(Market *m,int notch)
{
    const float z=.155f,gap=.61f;
    /* An eastward step from the chair moves the back sight west.
       The same ratio relates every other seat to the line of light. */
    float offset=(2-notch)*(.22f*gap/(11.60f+z-9.63f));
    box(m,0,.77f,.949f,1.9f,1.68f,.048f,0x181427);
    for(int i=-8;i<=8;i++){
        unsigned n=pattern(171+i);
        box(m,i*.109f,.82f,.91f,.104f,1.5f,.03f,mix(0x311f31,0x593845,n%107));
        if(i%2==0)box(m,i*.109f,2.07f,.883f,.058f,.16f,.015f,0x643c3f);
    }
    box(m,0,.88f,.846f,.80f,1.36f,.025f,0x1c1727);
    /* The narrow return of the back plate masks the lamplight when
       viewed obliquely from the steps beside the counter. */
    box(m,offset,1.518f,z+gap+.031f,.056f,.064f,.009f,0xffdc87);
    sticks_gauge(m,offset,z+gap,.206f,.0145f,0x613442);
    for(int i=-13;i<=13;i++){
        float w=i%4==0?.114f:i%2==0?.067f:.043f;
        box(m,offset-.184f+w*.5f,1.55f+i*.049f,z+gap-.009f,w,.009f,.008f,0xd48d59);
        box(m,offset+.165f,1.55f+i*.049f,z+gap-.009f,.032f,.007f,.008f,0x996050);
    }
    /* Wood and glass either side of the slot. The awning and posts
       are bright enough to find from the far end of the walk. */
    for(int side=-1;side<=1;side+=2){
        for(int i=0;i<3;i++){
            float x=side*(.354f+.217f*i);
            for(int j=0;j<3;j++){
                float y=.832f+.48f*j;
                box(m,x,y,.295f,.211f,.469f,.033f,0x142031);
                for(int l=0;l<6;l++){
                    unsigned n=pattern(i*9+j*83+41*side+l);
                    Color sky=mix(0x21304b,0x716080,(j*6+l)*9+n%14);
                    if(j==2)sky=mix(sky,0xff9d61,(l+1)*(6-i)*5);
                    box(m,x,y+.009f+l*.074f,.269f,.198f,.074f,.012f,sky);
                }
                for(int l=0;l<3;l++){
                    unsigned n=pattern(i*99+31*j+4*l+12*side);
                    box(m,x-.079f+.002f*(n%72),y+.037f+.109f*l,.258f,.007f,.039f+.001f*(n%93),.004f,0x9a8c9e);
                }
            }
            box(m,x+side*.111f,.803f,.24f,.026f,1.5f,.051f,0x305253);
        }
        for(int l=0;l<2;l++)
            box(m,.579f*side,1.29f+.48f*l,.213f,.695f,.047f,.044f,0x3e5557);
        box(m,.261f*side,.833f,.261f,.092f,1.413f,.17f,0x182235);
        box(m,.247f*side,.847f,.164f,.056f,1.396f,.036f,0x4a6b64);
        box(m,.226f*side,.847f,.142f,.012f,1.396f,.009f,0x89ad89);
        box(m,.881f*side,.812f,.204f,.044f,1.48f,.044f,0xac7c50);
        /* Distinctive joints and nail holes in the sill. */
        for(int k=0;k<3;k++){
            float x=side*(.351f+.215f*k);
            disc(m,x,1.31f,.18f,.012f,0x975941);
            disc(m,x,1.312f,.175f,.005f,0xd09061);
        }
    }
    sticks_gauge(m,0,z,.113f,.0175f,0x193337);
    for(int i=-4;i<=4;i++){
        float y=1.55f+i*.148f;
        if(i){
            box(m,.011f,y-.064f,z-.012f,.121f,.128f,.018f,0x8e5941);
            box(m,.011f,y-.059f,z-.023f,.113f,.119f,.006f,0xc28655);
            sticks_letter(m,i+4,.011f,y,z-.031f,.012f,0x342031);
        }else{
            for(int k=-1;k<=1;k+=2){
                box(m,.011f,y+.064f*k,z-.012f,.121f,.007f,.011f,0x996344);
                disc(m,.082f,y+.049f*k,z-.02f,.007f,0xb98053);
            }
        }
        for(int j=-2;j<=2;j++){
            float d=j==0?.049f:.027f;
            box(m,-.099f+d*.5f,y+.0296f*j,z-.009f,d,.006f,.009f,j==0?0xffd18b:0xb9845c);
        }
    }
    for(int i=0;i<5;i++){
        float x=(i-2)*.071f;
        box(m,x,.863f,.075f,.044f,.042f,.034f,0x382133);
        box(m,x,.873f,.054f,.028f,.022f,.011f,0x97745d);
    }
    box(m,(notch-2)*.071f,.86f,.047f,.046f,.049f,.022f,0xffb458);
    box(m,(notch-2)*.071f,.876f,.032f,.056f,.012f,.009f,0xffec9c);
    sticks_star(m,0,z,gap,offset);
}

/* The lost numeral counterbalances the inner gauge. A hollow stave
   behind the plate brings the sound of the water up to the counter. */
static void sticks_weight(Market *m,int notch)
{
    float x=.738f,y=.184f+notch*.109f;
    float t=quay_crest(atomic_load(&quay_head),notch);
    float sway=t<.24f?.041f*sinf(42.f*t)*(1.f-t/.24f):0;
    box(m,x,.056f,.181f,.245f,.704f,.145f,0x442837);
    for(int k=-1;k<=1;k+=2)
        box(m,x+.109f*k,.056f,.097f,.018f,.697f,.03f,0x9c604a);
    box(m,x,2.161f,.154f,.12f,.099f,.154f,0x2c1826);
    disc(m,x,2.211f,.066f,.081f,0x472b34);
    disc(m,x,2.211f,.063f,.068f,0xba885a);
    disc(m,x,2.211f,.060f,.044f,0x935a43);
    disc(m,x,2.211f,.057f,.017f,0xf4cc91);
    x-=.072f;
    box(m,x,.86f,.029f,.011f,1.353f,.013f,0xc99663);
    box(m,x+.005f,.86f,.026f,.004f,1.353f,.004f,0xeecb88);
    face(m,(Vec){x-.006f,.86f,.024f},(Vec){x+.006f,.86f,.024f},
           (Vec){x+.006f+sway,y+.065f,.024f},(Vec){x-.006f+sway,y+.065f,.024f},0xeecb88);
    x+=sway;
    box(m,x,y+.058f,.033f,.021f,.028f,.027f,0x5b333c);
    box(m,x,y-.064f,.037f,.121f,.128f,.019f,0x7e5032);
    box(m,x,y-.059f,.024f,.113f,.119f,.007f,0xebaa67);
    sticks_letter(m,4,x,y,.018f,.012f,0x382235);
}
static void sounding_sticks(Market *m,int notch)
{
    const float x=-3.48f,z=11.60f;
    model(m,x,z,0);
    box(m,0,0,1.599f,2.036f,2.68f,1.292f,0x231e31);
    /* Cut away the central volume in front of the clerk's desk. */
    box(m,0,0,.562f,2.02f,.775f,.803f,0x381e33);
    box(m,0,.055f,.145f,2.07f,.108f,.177f,0x254241);
    box(m,0,.763f,.501f,2.12f,.079f,.926f,0x583246);
    box(m,0,.831f,.425f,2.09f,.032f,.763f,0x835244);
    for(int i=-9;i<=9;i++){
        Color paint=mix(0x442138,0x96474c,pattern(i+241)%124);
        box(m,.104f*i,.163f,.15f,.099f,.59f,.081f,paint);
        if(i%2==0)box(m,.104f*i+.041f,.166f,.105f,.006f,.562f,.014f,0x824044);
    }
    for(int i=-2;i<=2;i+=4){
        float side=.5f*i;
        box(m,.989f*side,.043f,.239f,.175f,2.707f,.23f,0x254347);
        box(m,1.012f*side,.122f,.142f,.069f,2.457f,.072f,0x43716b);
        box(m,1.038f*side,.122f,.097f,.013f,2.45f,.022f,0x74a38c);
        box(m,.979f*side,.742f,.137f,.246f,.105f,.166f,0x678476);
        box(m,.987f*side,2.228f,.135f,.236f,.145f,.19f,0x49736b);
        section(m,side*.983f,1.924f,.074f,.052f,.072f,.236f,.72f,0x643a30);
        box(m,side*.982f,1.966f,.054f,.091f,.147f,.061f,0xffb067);
        box(m,side*.982f,1.982f,.021f,.042f,.103f,.012f,0xffe7a2);
        section(m,side*.983f,2.114f,.078f,.083f,.034f,.079f,.82f,0x304b4d);
    }
    for(int k=0;k<2;k++){
        float side=k?1.f:-1.f;
        model(m,x+side*1.017f,12.801f,-side*1.57079633f);
        box(m,0,.02f,0,2.122f,2.73f,.064f,0x232337);
        if(m->bz>0)continue;
        box(m,0,.124f,-.051f,2.086f,.828f,.061f,0x264446);
        for(int j=-5;j<=5;j++){
            Color scuff=mix(0x343247,0x692f43,pattern(j+441)%153);
            box(m,.173f*j,.19f,-.089f,.166f,.623f,.035f,scuff);
        }
        for(int j=-2;j<=2;j++){
            box(m,j*.337f,.985f,-.056f,.314f,1.37f,.051f,0x513a54);
            box(m,j*.337f,2.23f,-.086f,.303f,.157f,.017f,0xae6b52);
            for(int l=0;l<8;l++)box(m,j*.337f,1.036f+l*.151f,-.086f,.32f,.129f,.02f,
                mix(0x232237,0x5f5771,25*l+pattern(j+253)%27));
        }
        for(int j=-1;j<=1;j+=2)
            box(m,j*.888f,.14f,-.069f,.096f,2.54f,.10f,0x446860);
        box(m,0,.875f,-.079f,2.054f,.081f,.13f,0x6a8774);
        box(m,0,2.405f,-.073f,2.064f,.077f,.13f,0x815744);
    }
    model(m,x,z,0);
    box(m,0,.17f,2.243f,1.816f,2.42f,.081f,0x324c53);
    for(int i=-5;i<=5;i++)
        box(m,i*.157f,.884f,2.289f,.139f,1.39f,.014f,0x483648);
    box(m,0,2.251f,.573f,2.126f,.473f,.843f,0x442738);
    box(m,0,2.276f,.14f,2.207f,.066f,.155f,0x875c43);
    box(m,0,2.33f,.141f,2.172f,.037f,.195f,0xd6925c);
    marquee(m,0,2.392f,.135f,.026f,"NIGHT FERRY",0xffce87);
    /* Folded copper roof and slender standing seams. */
    box(m,0,2.649f,1.15f,2.33f,.152f,2.294f,0x153039);
    box(m,0,2.67f,1.15f,2.342f,.027f,2.295f,0x72a089);
    for(int k=0;k<4;k++){
        model(m,x,12.75f,k*1.57079633f);
        for(int i=-4;i<=4;i++){
            float l=(i-.5f)*.247f,r=l+.244f;
            Color green=mix(0x265057,0x518479,pattern(i+101*k)%173);
            face(m,(Vec){l,2.803f,-1.106f},(Vec){r,2.803f,-1.106f},
                   (Vec){r*.29f,3.237f,-.321f},(Vec){l*.29f,3.237f,-.321f},green);
            face(m,(Vec){l,2.803f,-1.106f},(Vec){l+.011f,2.803f,-1.106f},
                   (Vec){(l+.011f)*.29f,3.237f,-.321f},(Vec){l*.29f,3.237f,-.321f},0x7b9981);
        }
    }
    model(m,x,12.75f,0);
    box(m,0,3.228f,0,.68f,.055f,.68f,0x533c40);
    box(m,0,3.284f,0,.51f,.118f,.51f,0xd29156);
    box(m,0,3.403f,0,.62f,.072f,.62f,0x29414a);
    model(m,x,z,0);
    if(m->bz<.24f && !m->mirror){
        sticks_dial(m,notch);
        sticks_weight(m,notch);
    }
    world(m);
}
