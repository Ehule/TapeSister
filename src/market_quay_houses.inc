/* A press on the south bank cuts holes in a sheet of paper on the north.
   The cuts are symmetric about the spine, so the sheet can be read either way. */
static void quay_stroke(Market *m,Vec a,Vec b,float w,Color c)
{
    float x=b.x-a.x,y=b.y-a.y;
    float d=w/fmaxf(.0001f,hypotf(x,y));
    face(m,(Vec){a.x-y*d,a.y+x*d,a.z},(Vec){a.x+y*d,a.y-x*d,a.z},
           (Vec){b.x+y*d,b.y-x*d,b.z},(Vec){b.x-y*d,b.y+x*d,b.z},c);
}
static void quay_sheet(Market *m,float z,float base,float size)
{
    const Quay *q=&m->quay;
    box(m,0,base-.092f,z+.064f,4.44f*size,size*3.14f+.19f,.118f,0x21172b);
    box(m,0,base,z,4.25f*size,size*3.14f,.023f,0xe1d1af);
    int now=m==city?quay_stripe():-1;
    for(int s=-1;s<=1;s+=2){
        for(int k=0;k<12;k++){
            float x=s*size*(.107f+k*.16f);
            int open=quay_bit(q,k);
            Color ink=open?0x1c2030:0x786556;
            float v=1.52f+.17f*sinf(k*1.25f)+.08f*k;
            Vec p={s*.034f*size,base+size*(.46f+.11f*k),z-.025f};
            float w=size*(open?.032f:.009f);
            for(int j=1;j<=9;j++){
                float t=j/9.f;
                Vec b={t*x,base+size*(.46f+.11f*k+(v-.46f-.11f*k)*t+
                              .25f*sinf(t*5+.59f*k)*t),z-.032f};
                quay_stroke(m,p,b,w*(1.15f-.50f*t),ink);
                if(j>=3 && j<=8){
                    unsigned n=pattern(193*k+j);
                    float length=(.06f+.013f*(n%24))*size;
                    Vec r={b.x+s*.10f*size,b.y+length,b.z-.003f};
                    quay_stroke(m,b,r,w*.48f,ink);
                    if(open && j%2)quay_stroke(m,r,(Vec){r.x+s*.11f*size,r.y-.05f*size,r.z},w*.31f,ink);
                }
                p=b;
            }
            if(open){
                disc(m,p.x,p.y,z-.042f,.069f*size,0x341e2e);
                disc(m,p.x,p.y,z-.049f,.033f*size,now==k?0xff9239:0xd8bc92);
            }
            box(m,x,base+.151f*size,z-.032f,.097f*size,(open?.12f:.045f)*size,.016f,
                  now==k?0xf56932:open?0x332134:0xb59879);
        }
    }
    box(m,0,base+.34f*size,z-.05f,.025f*size,2.44f*size,.01f,0x32232c);
    disc(m,0,base+2.77f*size,z-.06f,.088f*size,0xb95432);
}
static void quay_press(Market *m)
{
    for(int s=-1;s<=1;s+=2){
        for(int j=0;j<2;j++)box(m,s*1.62f,.018f,4.75f+j*1.24f,.19f,1.12f,.22f,0x291c28);
        box(m,s*1.62f,1.14f,5.65f,.24f,1.95f,.22f,0x315459);
        box(m,s*1.62f,1.25f,5.475f,.102f,1.67f,.15f,0xd28b54);
        section(m,s*1.62f,3.04f,5.65f,.19f,.11f,.18f,1,0xda9854);
    }
    box(m,0,1.03f,5.4f,3.74f,.16f,1.8f,0x296463);
    box(m,0,1.20f,5.4f,3.66f,.05f,1.72f,0xd18852);
    box(m,0,1.27f,5.18f,2.82f,.034f,1.36f,0xddbf96);
    box(m,0,2.73f,5.72f,3.26f,.18f,.32f,0x224348);
    box(m,0,2.93f,5.70f,3.24f,.064f,.21f,0xc4915e);
    box(m,0,1.32f,5.01f,3.01f,.21f,.245f,0x151420);
    float lift=.24f*sinf(m->quay.action*3.141593f);
    for(int i=0;i<12;i++){
        float x=(i-5.5f)*.222f;
        int active=i==quay_stripe(),open=quay_bit(&m->quay,i);
        float height=open?.72f:1.08f;if(active)height+=lift;
        box(m,x,2.72f-height,5.58f,.067f,height,.14f,0x695040);
        box(m,x,2.69f-height,5.54f,.178f,.29f,.27f,active?0xffc652:open?0x76c3ad:0x55303a);
        box(m,x,1.10f,4.43f,.163f,.16f,.12f,active?0xffc652:open?0x76c3ad:0x391b31);
    }
    for(int j=0;j<8;j++){
        float a=3.14159265f*(j/4.f+.12f*lift);
        quay_stroke(m,(Vec){1.64f,1.69f,4.34f},(Vec){1.64f+.46f*cosf(a),1.69f+.46f*sinf(a),4.34f},.022f,0xeca967);
    }
    disc(m,1.64f,1.69f,4.39f,.53f,0xcb8c49);
    disc(m,1.64f,1.69f,4.36f,.467f,0x232634);
    disc(m,1.64f,1.69f,4.32f,.123f,0xf9c477);
    box(m,1.2f,1.65f,4.13f,.091f,.096f,.45f,0xb5653b);
    for(int s=-1;s<=1;s+=2)for(int j=0;j<8;j++){
        box(m,s*2.89f,j*.395f+.012f,7.59f,1.76f,.36f,.64f,j%2?0x834b38:0x603542);
        box(m,s*2.89f,j*.395f+.17f,7.23f,.43f,.08f,.12f,0xde9969);
    }
    quay_sheet(m,7.82f,1.01f,.76f);
}
/* Eight drivers in a room that can barely hold them. The light sits in
   the torn edge of the material, while the centre keeps its shadow. */
static void quay_coals(Market *m)
{
    Quay *q=&m->quay;
    for(int i=0;i<8;i++){
        int s=i<4?1:-1;
        float x=s*(i%4==3?2.30f:3.54f),z=i%4==3?7.43f:1.60f+(i%4)*2.06f;
        box(m,x,.02f,z,.93f,2.33f,.62f,0x141220);
        box(m,x,.087f,z-.321f,.81f,2.18f,.02f,0x362236);
        for(int j=0;j<2;j++){
            float y=.62f+j;
            disc(m,x,y,z-.348f,.378f,0x100c1a);
            disc(m,x,y,z-.356f,.317f,0x513034);
            disc(m,x,y,z-.367f,.282f,0x21111d);
            disc(m,x,y,z-.375f,.121f,0xa84827);
        }
        box(m,x,2.06f,z-.36f,.12f,.042f,.03f,0xff6b24);
    }
    section(m,0,.014f,5.3f,1.62f,1.51f,.29f,1,0x403043);
    section(m,0,.305f,5.3f,1.42f,1.33f,.066f,1,0xc54820);
    section(m,0,.37f,5.3f,1.28f,.68f,.27f,1,0x190f1d);
    const float phase=m->time*.27f;
    float span=.61f+.126f*q->aperture;
    disc(m,0,1.93f,5.60f,1.54f,0x080a18);
    for(int i=0;i<72;i++){
        const float a=i*.08726646f,b=a+.085f;
        float e=.063f*sinf(5*a+phase)+.033f*cosf(9*a-2*phase);
        float u=span+.24f+e,v=u-.16f-.07f*sinf(3*a+phase);
        float d=5.20f+.12f*sinf(4*a-phase);
        unsigned n=pattern(i+15);
        const Color hot=mix(0xec3e15,0xffd157,(int)(n%109+q->aperture*42));
        for(int j=0;j<4;j++){
            float x=j==0?v-.082f*(n%4):j==1?v:j==2?u:u+.16f;
            float y=j==0?v:j==1?u:j==2?u+.16f:1.55f+.053f*(n%4);
            float k=j==3?.15f:.041f;
            face(m,(Vec){cosf(a)*x,1.93f+sinf(a)*x,d},(Vec){cosf(b)*x,1.93f+sinf(b)*x,d},
                (Vec){cosf(b+k)*y,1.93f+sinf(b+k)*y,d-.11f},(Vec){cosf(a+k)*y,1.93f+sinf(a+k)*y,d-.11f},
                j==0?0xa52a17:j==1?hot:j==2?0xd44b25:mix(0x281522,0x954124,n%161));
        }
        if(n%4==0)box(m,1.44f*cosf(a),1.93f+1.44f*sinf(a),d-.31f,.056f,.07f,.44f,0xada09c);
    }
    for(int i=0;i<630 && !m->mirror;i++){
        unsigned n=pattern(i+39);
        float v=fmodf(n%1024*.00097656f+m->time*(.05f+.00035f*(n%260)),1);
        float a=.091f*i+phase;
        quay_point(m,(Vec){(span+.33f*v)*sinf(a),.45f+3.61f*v,5.29f+cosf(a)*1.07f},
                    (n%6)?0xec6121:0xffd65a,.003f+.001f*(n%7));
    }
}
static void quay_tea(Market *m)
{
    for(int j=0;j<5;j++){
        float x=-3.19f+j*1.61f;
        box(m,x,0,7.63f,1.57f,1,.68f,j%2?0x5b483d:0x764039);
        box(m,x,.78f,7.25f,.36f,.065f,.07f,0xcc9759);
    }
    box(m,0,1,7.6f,8.1f,.094f,.84f,0xefca96);
    for(int j=0;j<3;j++){
        float y=1.71f+j*.73f;
        box(m,0,y,7.78f,7.53f,.07f,.43f,0x281c28);
        for(int i=-6;i<=6;i++){
            unsigned n=pattern(7+j*27+i);
            float r=.08f+.012f*(n%7);
            section(m,i*.54f,y+.08f,7.78f,r,r*.87f,.17f+.023f*(n%10),1,
                    n%3?mix(0x62604d,0x67afa3,n%187):0xd38547);
        }
    }
    section(m,0,.02f,5.42f,1.03f,.56f,.13f,1,0x443341);
    section(m,0,.15f,5.42f,.21f,.31f,.76f,1,0xac6237);
    section(m,0,.91f,5.42f,1.24f,1.23f,.13f,1,0x873d33);
    section(m,0,1.04f,5.42f,1.24f,1.23f,.042f,1,0xfbbe69);
    section(m,0,1.085f,5.42f,.41f,.24f,.084f,1,0x7f451b);
    for(int i=0;i<36;i++){
        float a=.174532925f*i;
        taper(m,(Vec){.23f*sinf(a),1.168f,5.42f+.23f*cosf(a)},
           (Vec){.55f*sinf(a),1.664f,5.42f+.55f*cosf(a)},.035f,.053f,1,i%3?0xe69836:0xffce76);
    }
    section(m,0,1.51f,5.42f,.48f,.52f,.142f,1,0x995116);
    section(m,0,1.661f,5.42f,.53f,.53f,.018f,1,0xe9a950);
    section(m,0,1.682f,5.42f,.471f,.47f,.012f,1,0x712e1c);
    for(int s=-1;s<=1;s+=2){
        float x=s*.74f;
        section(m,x,1.1f,4.97f,.193f,.193f,.024f,1,0xe8be9b);
        section(m,x,1.13f,4.97f,.073f,.112f,.177f,1,0x529991);
        section(m,x,1.31f,4.97f,.093f,.093f,.008f,1,0x633524);
        disc(m,x+s*.114f,1.23f,4.97f,.053f,0xffedc3);
    }
    for(int s=-1;s<=1;s+=2){
        box(m,s*1.92f,.50f,5.23f,.74f,.117f,.76f,0x8c523c);
        box(m,s*2.24f,.69f,5.23f,.111f,.67f,.77f,0x61373a);
        for(int j=0;j<4;j++)box(m,s*(1.65f+(j%2)*.56f),.022f,4.97f+(j/2)*.52f,.083f,.512f,.078f,0x342335);
    }
    for(int j=0;j<270;j++){
        float t=fmodf(.0131f*j+.24f*m->time,1);
        unsigned n=pattern(j);
        float x=(n%47-23.f)*.008f+.16f*sinf(7*t+m->time*1.16f)*t;
        quay_point(m,(Vec){x,1.696f+1.46f*t,5.34f+.009f*(n%33)},
              mix(m->quay.tea?0xfff0c0:0xaa8e72,0x715441,(int)(239*t)),.005f);
    }
}
static void quay_house(Market *m,int side,int bank)
{
    int kind=bank?(side<0?Q_GALLERY:Q_KITCHEN):(side<0?Q_PRESS:Q_HEARTH);
    float z=7+32*bank;
    Color wall=kind==Q_PRESS?0x2c4755:kind==Q_GALLERY?0x696985:kind==Q_KITCHEN?0x854937:0x422232;
    Color trim=kind==Q_PRESS?0x77f6d6:kind==Q_GALLERY?0xc5c1ef:kind==Q_KITCHEN?0xffcc66:0xff7241;
    const char *name=kind==Q_PRESS?"THE PRESS":kind==Q_GALLERY?"AGENT GALLERY":kind==Q_KITCHEN?"LATE KITCHEN":"EIGHTFOLD";
    model(m,side*5.4f,z,side*1.5707963f);
    float dist=hypotf(m->bx,m->bz-3.8f);
    int close_up=dist<15 && !m->mirror;
    float h=kind==Q_HEARTH?5.25f:kind==Q_KITCHEN?3.91f:4.5f;
    const Color steel=0x1c1628;
    box(m,0,0,8.1f,8.47f,h,.16f,wall);
    box(m,0,3.09f,.0f,8.46f,h-3.09f,.17f,wall);
    for(int s=-1;s<=1;s+=2){
        box(m,s*4.2f,0,4,.175f,h,8.24f,wall);
        box(m,s*2.94f,0,0,2.54f,3.10f,.18f,wall);
        box(m,s*1.71f,0,0,.132f,3.19f,.55f,steel);
        box(m,s*1.70f,.07f,-.30f,.044f,3.10f,.065f,trim);
        box(m,s*2.97f,.61f,-.11f,2.1f,2.16f,.11f,steel);
        for(int i=0;i<4;i++)for(int j=0;j<4;j++)
            box(m,s*(2.236f+i*.49f),.708f+j*.49f,-.184f,.454f,.46f,.045f,
               mix(wall,trim,pattern(i*13+j*67+kind)%183+(j>2?57:0)));
        for(int j=0;j<5;j++){
            float b=j*2.012f;
            box(m,s*4.185f,0,b,.34f,h,.15f,steel);
            if(j<4){
                box(m,s*4.31f,1.01f,b+1,.048f,1.87f,1.51f,steel);
                box(m,s*4.35f,1.09f,b+1,.043f,1.68f,1.36f,mix(trim,wall,60+pattern(j+side)%134));
                box(m,s*4.39f,1.09f,b+1,.08f,1.68f,.064f,steel);
                box(m,s*4.39f,2.16f,b+1,.08f,.064f,1.46f,steel);
                if(close_up){
                    box(m,s*4.016f,1.0f,b+1,.15f,2.15f,1.60f,steel);
                    box(m,s*3.93f,1.12f,b+1,.048f,1.88f,1.4f,mix(trim,wall,kind==Q_HEARTH?227:129));
                    for(int r=-1;r<2;r++){
                        box(m,s*3.885f,1.12f,b+1+r*.34f,.046f,1.88f,.04f,steel);
                        box(m,s*3.885f,2.07f+r*.466f,b+1,.046f,.045f,1.45f,steel);
                    }
                }
            }
        }
        float peak=h+(kind==Q_KITCHEN?.39f:1.60f);
        face(m,(Vec){4.56f*s,h,-.39f},(Vec){0,peak,-.39f},(Vec){0,peak,8.49f},(Vec){4.56f*s,h,8.49f},s<0?0x201c33:0x3a3046);
        for(int j=0;j<2;j++){
            float a=j*8.1f;
            face(m,(Vec){s*4.44f,h,a},(Vec){0,peak,a},(Vec){0,h,a},(Vec){0,h,a},wall);
            quay_stroke(m,(Vec){s*4.51f,h,a-.36f},(Vec){0,peak,a-.36f},.083f,steel);
        }
        if(close_up){
            for(int j=0;j<5;j++){
                float b=j*1.84f+.285f;
                quay_stroke(m,(Vec){s*4.1f,h-.17f,b},(Vec){0,peak-.14f,b},.078f,steel);
                if(s>0)box(m,0,h-.24f,b,8.24f,.14f,.18f,steel);
            }
            box(m,s*2.94f,2.79f,-.29f,2.44f,.085f,.59f,steel);
            for(int j=0;j<6;j++)box(m,s*(2.02f+.36f*j),.16f,-.13f,.051f,.34f,.04f,trim);
        }
        for(int j=0;j<2;j++){
            float b=1.56f+4.75f*j;
            box(m,s*2.19f,2.90f,b,.029f,h-2.90f,.03f,steel);
            quay_lamp(m,s*2.19f,2.79f,b,.164f,trim);
        }
    }
    box(m,0,3.085f,-.20f,3.52f,.15f,.64f,steel);
    box(m,0,3.065f,-.47f,3.35f,.043f,.085f,trim);
    box(m,0,h-.112f,-.087f,8.77f,.162f,.39f,steel);
    box(m,0,h-.067f,-.299f,8.55f,.047f,.038f,trim);
    if(dist<26)marquee(m,0,3.286f,-.144f,kind==Q_KITCHEN?.049f:.065f,name,trim);
    if(kind!=Q_KITCHEN){
        disc(m,0,h+.49f,-.047f,.47f,steel);
        disc(m,0,h+.49f,-.058f,.344f,trim);
        box(m,0,h+.09f,-.087f,.054f,.79f,.04f,steel);
        box(m,0,h+.49f,-.087f,.84f,.052f,.042f,steel);
    }
    if(kind==Q_HEARTH || kind==Q_PRESS){
        float height=kind==Q_HEARTH?6.46f:3.8f;
        section(m,2.64f,h,6.7f,.59f,.359f,height,1,wall);
        for(int j=0;j<3;j++)
            section(m,2.64f,h+height-1.63f+.69f*j,6.7f,.459f,.471f,.16f,1,j==2?trim:steel);
    }
    if(close_up){
        /* Sunken dado, joining strips and a row of brass hooks. */
        for(int s=-1;s<=1;s+=2){
            for(int j=0;j<12;j++){
                box(m,s*4.068f,.012f,.38f+j*.66f,.092f,.712f,.63f,
                    mix(wall,steel,76+pattern(j+kind)%100));
                box(m,s*4.02f,.49f,.38f+j*.66f,.04f,.037f,.047f,0xce8b58);
            }
            box(m,s*4.009f,.73f,4.04f,.112f,.077f,7.9f,0x9b6d4e);
            box(m,s*3.99f,.036f,4.04f,.126f,.15f,7.95f,steel);
            for(int j=0;j<10;j++){
                float x=s*(2.29f+j*.179f);
                box(m,x,0,7.986f,.164f,3.86f,.048f,mix(wall,steel,44+pattern(j)%100));
            }
        }
    }
    if(close_up || (dist<23 && fabsf(m->bx)<5.2f && !m->mirror)){
        if(kind==Q_PRESS)quay_press(m);
        else if(kind==Q_HEARTH)quay_coals(m);
        else if(kind==Q_KITCHEN)quay_tea(m);
        else{
            box(m,0,.018f,7.71f,7.74f,4.16f,.36f,0x42374c);
            quay_sheet(m,7.42f,.35f,1.104f);
            for(int i=-1;i<2;i++)box(m,i*2.88f,3.98f,7.23f,1.48f,.06f,.13f,0xffdd9a);
            for(int j=0;j<12;j++){
                float x=(j-5.5f)*.58f;
                box(m,x,0,7.18f,.28f,.081f,.36f,quay_bit(&m->quay,j)?0xffbb54:0x191b37);
            }
        }
    }
    world(m);
}
/* Two incomplete surveys of the same absent building. The foreground
   colonnade and the tower drift apart just enough to walk between them. */
static void quay_square(Market *m)
{
    int count=m->mirror?1900:m->quality==LITE?5400:12800;
    for(int i=0;i<count;i++){
        unsigned n=pattern(i+728),a=pattern(n);
        int b=n&1;
        if(m->quay.scan==1+b)continue;
        float u=(a%901)*.00111111f,v=((a>>11)%796)*.00125786f;
        float x=(u-.5f)*7.86f,y=v*4.65f,z=b?42.3f:38.64f;
        float j=((n>>11)%1000)*.001f;
        if(i%11<2){
            int k=i%7;
            x=k*1.206f-3.62f+.096f*(j-.5f);y=v*4.3f;
            z+=u*.14f;
        }else if(i%11<5){
            y=(1+i%3)*2.08f-.05f+.09f*j;
            if(y>5)y=5.11f-.177f*fabsf(x)+.13f*j;
            z+=v*.176f;
        }else if(i%11<8){
            x=(u-.5f)*1.81f;
            y=4.8f+v*2.59f;
            z+=1.07f;
            if(i%3==0){x=cosf(6.283f*u)*.55f;y=6.23f+sinf(6.283f*u)*.55f;}
            else if(i%3==1)y=8.82f-1.60f*fabsf(x);
            else if(fabsf(x)<.82f && v<.91f)continue;
        }else{
            float q=fmodf(u*6,1);
            if(y<1.8f && q>.12f && q<.88f)continue;
            if(y>2.4f && y<3.83f && q>.17f && q<.83f)continue;
            if(n%5<2)z+=j*3.3f;
        }
        float d=.037f+j*j*j*j*.343f;
        x+=d*(.74f*sinf(m->time*.63f+u*15+v*3)+j-.45f);
        y+=d*(.86f*cosf(m->time*.41f+i*.013f));
        z+=b?.12f:-.12f;
        Color color=b?mix(0x948399,0xffcb89,a%256):mix(0x507fac,0x99f9ed,a%256);
        quay_point(m,(Vec){x,y,z},color,i%59?.0089f:.027f);
    }
}
static void quay_boat(Market *m)
{
    float z=m->quay.boat;
    float y=.021f+.033f*sinf(m->time*1.62f);
    box(m,0,y-.55f,z,2.75f,.52f,3.76f,0x18465a);
    box(m,0,y-.282f,z,2.83f,.096f,3.83f,0xcc522d);
    for(int i=-6;i<=6;i++)
        box(m,i*.21f,y-.045f,z,.203f,.05f,3.71f,i%2?0x845346:0x955747);
    for(int s=-1;s<=1;s+=2){
        box(m,s*1.347f,y+.015f,z,.096f,.22f,3.73f,0x255162);
        box(m,s*1.327f,y+.799f,z,.09f,.074f,3.73f,0xc68554);
        box(m,s*1.056f,y+.24f,z,.396f,.141f,2.32f,0x5a2f31);
        for(int i=-2;i<=2;i++){
            box(m,s*1.335f,y+.1f,z+i*.86f,.07f,.70f,.07f,0x21192c);
            if(i==2 || i==-2){
                box(m,s*1.312f,y+.86f,z+i*.86f,.118f,.38f,.118f,0x464258);
                quay_lamp(m,s*1.312f,y+1.284f,z+i*.86f,.104f,s*i>0?0xa6f6ca:0xff864a);
            }
        }
    }
}
static void quay_bridge(Market *m)
{
    for(int s=-1;s<=1;s+=2){
        float x=15.95f+s*1.59f;
        box(m,x,-.394f,23,.19f,.38f,18,0x554666);
        box(m,x,.963f,23,.061f,.076f,18,0xadb6b3);
        for(int i=0;i<=12;i++){
            float z=14+i*1.5f;
            box(m,x,0,z,.08f,1.03f,.08f,0x241d32);
            if(i%2==1)box(m,x,.904f,z,.14f,.182f,.14f,0xdcb270);
        }
        for(int i=0;i<2;i++){
            float z=16+14*i;
            box(m,x,-.465f,z,.30f,5.19f,.28f,0x342538);
            box(m,x,4.50f,z,.38f,.23f,.37f,0xd97939);
            quay_lamp(m,x,4.93f,z,.197f,0xffba82);
        }
        quay_chain(m,(Vec){x,4.42f,16},(Vec){x,4.42f,30},2.71f,24,1);
        float z=23+s*7;
        box(m,15.95f,4.18f,z,3.32f,.19f,.19f,0x2a2438);
        for(int j=-3;j<=3;j++){
            float len=1.05f+.28f*(j+3);
            float x0=15.95f+.339f*j;
            box(m,x0,4.12f-len*.49f,z,.022f,len*.49f,.02f,0x84694e);
            section(m,x0,4.12f-len*.58f,z,.081f,.082f,len*.23f,1,
                    m->quay.drone?0xffcc68:0x6b5163);
        }
    }
}
static void quay_models(Market *m)
{
    world(m);
    for(int k=0;k<2;k++){
        float z=k*32;
        box(m,0,-.61f,z+7,36,.59f,14,0x28243a);
        float coast=k?32:14;
        for(int j=-6;j<=6;j++){
            if(!j || (!k && j==-1) || j==5)continue;
            float x=j*2.89f;
            section(m,x,-.53f,coast,.153f,.138f,1.04f,1,0x352735);
            section(m,x,.38f,coast,.165f,.17f,.098f,1,j%3?0xf4b677:0x69d6bf);
        }
        for(int s=-1;s<=1;s+=2)quay_house(m,s,k);
        for(int j=0;j<3;j++){
            float u=z+3.24f+j*3.84f;
            quay_chain(m,(Vec){-5.57f,4.48f,u},(Vec){5.57f,4.22f,u},.66f+.28f*j,22,1);
        }
        for(int i=0;i<2;i++){
            float x=(i?1:-1)*2.04f;
            box(m,x,0,coast,.143f,2.84f,.135f,0x292235);
            quay_lamp(m,x,2.916f,coast,.159f,0xffc676);
            for(int j=0;j<3;j++)box(m,x,.131f+.192f*j,coast,.158f,.08f,.151f,0xffdc9b);
        }
    }
    model(m,0,.128f,3.14159265f);
    for(int s=-1;s<=1;s+=2)box(m,s*1.59f,0,0,.34f,3.61f,.3f,0x252135);
    marquee(m,0,3.124f,0,.068f,"EAST LINE",0xffd78e);world(m);
    quay_square(m);quay_flock(m);
    if(m->cz<45){sounding_sticks(m,m->quay.notch);world(m);}
    quay_boat(m);quay_bridge(m);
}
