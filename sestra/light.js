// Sestra • Low Market / WebGL 2 edition of the City shaders
const Light={
tri: `#version 300 es
precision highp float;
precision highp int;
precision highp sampler2D;
out vec2 uv;
void main(){
 vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
 uv=p;
 gl_Position=vec4(p*2.-1.,.999999,1.);
}
`,
projection: `#version 300 es
precision highp float;
precision highp int;
precision highp sampler2D;
layout(location=0)in vec3 P;layout(location=1)in vec3 N;layout(location=2)in vec3 C;
layout(location=3)in float M;layout(location=4)in float I;
uniform vec3 origin;uniform vec3 E,F,S,A; uniform float time,pointScale;uniform vec2 k;uniform float pulse[150];
uniform vec3 offset; uniform vec2 turn;uniform float stride;uniform float sizeK;
layout(location=5)in vec3 stepL;layout(location=6)in vec3 stepR;
vec3 spun(vec3 a){return vec3(a.x*turn.x-a.z*turn.y,a.y,a.z*turn.x+a.x*turn.y);}
uniform int mode,dye;
out vec3 p,n,col;out float m,v;flat out float coverage;
void main(){
 coverage=M>=10.?M-(M>=12.?12.:10.):1.;
 p=offset+sizeK*spun(P+stepL*max(0.,-stride)+stepR*max(0.,stride));n=M>3.5?N:spun(N);col=C;m=M<10.?M:float(M>=12.);v=pulse[clamp(int(I+.5),0,149)];
 if(dye>0&&M==3.&&P.y<1.59&&P.y>.18&&C.b>C.g*.99&&C.b>C.r*.42&&max(C.r,C.b)<.39){
   vec3 tint=dye==1?vec3(.54,.195,.105):dye==2?vec3(.098,.42,.385):vec3(.54,.493,.438);
   col=tint*(.32+1.56*max(C.r,C.b));
 }
 if(M<-.5){
   float flex=.025*sin(P.y*2.73+P.z*1.75+.43*time+I)+.016*v;
   p+=N*flex;
 }
 if(M>4.5 && M<5.5){
  float sway=sin(.9*time+.53*p.x+.49*p.z+I*.6);
  p.x+=.049*sway;p.y+=.068*sin(1.12*time+I+.2*p.z);
  col*=.72+.25*sway+.15*cos(p.y*8.+time*2.);
 }
 vec3 d=p-E;float z=dot(d,F);
 gl_Position=vec4(dot(d,S)/k.x,dot(d,A)/k.y,z*1.00062-.138,z);
 if(mode==1)gl_Position=vec4(dot(p-origin,S)/100.,dot(p-origin,A)/100.,dot(p-origin,F)/114.,1.);
 if(mode==2){v=N.y>.5?2.0:v;}
 if(mode==2)gl_PointSize=pointScale*clamp((1.6+v)*N.x*2100./max(1.,z),3.,140.);
}
`,
base: `#version 300 es
precision highp float;
precision highp int;
precision highp sampler2D;
uniform sampler2D shadowMap,reflectionMap,film,sasna,zoya,pairPortraits,scoutPortraits;
uniform float rain,dusk,fog,storm,rooms,hasfilm;uniform int area;
uniform int workCount;uniform float sweep;
uniform vec3 bench[4],ember[4];
uniform vec3 roomCenter,roomHalf,roomTint;
vec3 workLight(vec3 p,vec3 N){
 vec3 spill=vec3(0);
 for(int i=0;i<workCount;i++){
    vec3 d=bench[i]-p;
    float r=dot(d,d);
    float facing=max(0.,dot(N,d)*inversesqrt(r+.014));
    spill+=ember[i]*(.22+facing)*max(0.,1.-.085*r)/(.28+2.5*r);
 }
 return spill;
}
vec3 grade(vec3 c){
 vec3 dim=mix(vec3(1.),vec3(.55,.68,.78),rain)*mix(vec3(1.),vec3(.24,.35,.56),dusk);
 return c*(dim+vec3(.8,.86,1.)*storm);
}
uniform vec3 origin;uniform vec3 E,F,S,A,L,U,B;uniform vec2 k;uniform float time;
out vec4 color;
float hash(vec2 p){vec3 q=fract(p.xyx*.1031); q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float noise(vec2 p){
 vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
 return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
float cloud(vec2 p){
 mat2 w=mat2(1.81,1.08,-1.08,1.81);float r=0.,a=.54;
 #ifdef LIGHT_CPU
 const int layers=3;
 #else
 const int layers=5;
 #endif
 for(int i=0;i<layers;i++){r+=noise(p)*a;p=w*p+71.;a*=.49;}return r;
}
vec3 haze(vec3 d){
 if(area==22)return vec3(.037,.066,.078);
 if(area==23)return vec3(.096,.063,.078);
 float t=pow(max(0.,dot(d,L)),5.);
 return mix(vec3(.65,.72,.73),vec3(1.,.72,.44),(.88-rain*.64)*t);
}
float shadow(vec3 p){
 if(any(greaterThan(abs(p-origin),vec3(98.))))return .78;
 p-=origin;
 vec2 q=vec2(dot(p,U),dot(p,B))/200.+.5;
 float z=.5-dot(p,L)/228.-.00031;
 #ifdef LIGHT_CPU
 return smoothstep(-.0011,.00015,texture(shadowMap,q).r-z);
 #else
 float s=0.;
 for(int j=0;j<4;j++){
  vec2 x=(vec2(j%2,j/2)-.5)*.00059;
  s+=smoothstep(-.0007,0.,texture(shadowMap,q+x).r-z);
 }return s*.25;
 #endif
}
float grain(){return (hash(gl_FragCoord.xy)-.5)*.027;}
`,
sky: `
in vec2 uv;
uniform int mirrored;
vec3 sky(vec3 d){
 vec3 mist=haze(d);
 float a=length(d-L);
 float t=smoothstep(.0,.62,d.y);
 vec3 c=mix(mix(mist,vec3(.95,.57,.43),.33),vec3(.105,.235,.32),pow(t,.55));
 float x=d.x/(1.+abs(d.z)*.26);
 vec2 w=d.xz/(abs(d.y)+.06);
 float m=cloud(w*vec2(.68,1.55)+vec2(time*.0019,2.4));
 c+=.30*vec3(.98,.74,.58)*smoothstep(.39,.76,m)*smoothstep(.0,.4,d.y);
 c+=vec3(.40,.25,.1)*exp(-a*6.)+vec3(1.4,1.28,.94)*(1.-smoothstep(.062,.063,a));
 vec2 ridge=normalize(d.xz+vec2(.0001))*2.8;
 for(int i=0;i<3;i++){
   float q=cloud(ridge*(1.7+float(i)*.55)+float(i)*13.1);
   float top=.017+(q*q)*(.34-float(i)*.088);
   vec3 fog=mix(mist,vec3(.095,.185,.22),.19+float(i)*.15);
   c=mix(c,mix(fog,mist,.71*exp(-max(.0,d.y)*35.)),1.-smoothstep(top-.0016,top,d.y));
 }
 return mix(c,mist,rain*.46+fog*.41);
}
void main(){
 vec2 st=uv*2.-1.;
 vec3 d=normalize(F+S*st.x*k.x+A*st.y*k.y);
 if(d.y>=-.0001||mirrored==1){
    vec3 clr=area>=22?vec3(.038,.049,.058):grade(sky(d));
    if(area==21&&d.y>.005){
       vec3 p=E+d*(11.8-E.y)/d.y;
       float strand=noise(vec2(p.x*.57,time*.28));
       float gap=abs(p.z-sweep+.52*sin(p.x*.61+time*.34)+.27*strand);
       clr+=vec3(.33,.89,1.)*(exp(-gap*9.)+exp(-gap*.51)*(.28+.62*strand))*smoothstep(.005,.105,d.y);
    }
    color=vec4(clr+grain(),1.);return;
 }
 float t=-E.y/d.y;vec3 p=E+d*t;
 vec2 q=p.xz;float r=length(q);
 float scale=min(1.,19./t);
 float rip=noise(q*vec2(4,14)+vec2(0.,.26*time))-.5;
 float tiny=noise(q*vec2(13,50)-.36*time)-.5;
 float soft=sin(q.x*1.4+q.y*4.-time*.57);
 vec2 off=vec2(soft*.002+rip*.006,rip*.016+tiny*.012*scale+soft*.0028);
 off*=1.+rain*.95;vec3 ref=texture(reflectionMap,uv+off*scale).rgb;
 float loc=cloud(q*.24);
 float grit=noise(q*87.);
 vec3 under=mix(vec3(.045,.126,.153),vec3(.248,.293,.285),loc);
 float sh=shadow(p);
 float fresnel=clamp(pow(1.+d.y,3.)+.12,.06,.89);
 if(area==0||area>=21){
    vec2 st=p.xz*vec2(.75,.51);vec2 a=fract(st)-.5;
    float joint=smoothstep(.472,.49,max(abs(a.x),abs(a.y)));
    float rust=cloud(st*.42);
    under=mix(vec3(.125,.162,.161),vec3(.351,.248,.195),rust);
    under*=.71+.29*grit-joint*.28;
    fresnel*=.48+.52*smoothstep(.32,.52,rust+.22*rain);
    fresnel=mix(.95*fresnel,.95, .15*rain);
    if(abs(q.x)<4.6)fresnel*=1.20;
    fresnel=min(fresnel,.94);
 }
 if(area>=22){
    float seam=step(.495,abs(fract(q.x*.61)-.5))+step(.495,abs(fract(q.y*.53)-.5));
    vec3 slab=area==23?vec3(.158,.125,.113):vec3(.081,.113,.124);
    float z=area==23?length(q-vec2(0.,34.)):0.;
    vec3 val=slab*(.78+.19*grit+.19*loc-.12*seam);
    val=mix(val,ref,area==23?.17:min(.77,.25+.61*fresnel));
    if(area==23)val+=vec3(.26,.19,.136)*exp(-.097*z*z)*(.82+.32*loc);
    val+=workLight(p,vec3(0,1,0))*.71;
    color=vec4(val+grain(),1.);return;
 }
 float silt=smoothstep(.53,.66,loc+tiny*.042);
 vec3 dry=vec3(.263,.222,.19)*(.46+.54*grit)*(.58+.69*sh);
 vec3 c=mix(grade(under*(.68+.24*sh+rip*.09+tiny*.06)),ref,fresnel);
 c=mix(c,grade(dry),silt*smoothstep(.0,.33,-d.y));
 c+=vec3(.87,.76,.58)*smoothstep(.882,.94,grit)*.105*sh;
 c+=vec3(.27,.11,.025)*pow(max(0.,dot(L,reflect(d,normalize(vec3(off.y*3.,1.,off.x*8.))))),42.)*sh;
 c=mix(c,grade(haze(d)),smoothstep(52.-fog*31.,166.-fog*90.,t));
 c+=workLight(p,vec3(0,1,0))*.48;
 if(area==21)c+=vec3(.14,.62,.87)*(.46*exp(-abs(p.z-sweep)*1.3)+.9*exp(-abs(p.z-sweep)*18.));
 // Thin boundary ripple
 if(area==6)c+=vec3(.16,.29,.26)*(1.-smoothstep(0.,.26,abs(r-57.)))*(.55+tiny);
 color=vec4(c+grain(),1.);
}
`,
surface: `
in vec3 p,n,col;in float m,v;flat in float coverage;
// Original procedural wall prints. The strips of missing emulsion and the
// filament field move independently of the structure they are printed on.
vec3 printWall(vec2 uv,float seed,vec3 ink){
 vec2 q=uv*2.-1.;
 float f=fract(seed*.77);
 vec2 z=q*vec2(1.26,.92);
 float t=time*.105+.7*seed;
 float dust=hash(floor(uv*vec2(318.,233.))+floor(t*12.));
 float band=noise(vec2(floor(z.y*112.),floor(t*2.)));
 z.x+=(band-.48)*.29*step(.56,band);
 float peel=cloud(z*3.2+seed+sin(t)*.29);
 float wood=cloud(z*vec2(8.,2.)+seed);
 float glow=0.;
 vec3 matter=mix(vec3(.014,.031,.045),vec3(.10,.088,.073),peel);
 float edge=max(abs(q.x),abs(q.y));
 if(mod(seed,3.)<1.){
   for(int i=0;i<8;i++){
     float a=float(i)*.075+.045*sin(t+float(i));
     float line=length(z*vec2(.77,1.22)+vec2(.33*sin(seed),.082*cos(4.*z.x+t)+.06*sin(seed*2.)));
     glow+=.67*(1.-smoothstep(.001,.013,abs(line-.11-a-.066*wood)));
   }
   glow+=smoothstep(.56,.7,peel)*.67;
 }else if(mod(seed,3.)<2.){
   vec2 p=z+vec2(.28*sin(seed),.22*cos(seed));
   for(int k=0;k<13;k++){
     float x=float(k)*.061;
     float s=.57*sin((p.x+x)*2.4+t)+.23*sin(5.*p.x-seed*.3)+x-.42;
     glow+=.47*(1.-smoothstep(.001,.016,abs(p.y-s)));
   }
   glow+=.45*smoothstep(.53,.7,wood);
 }else{
   for(int j=0;j<7;j++){
     float a=float(j)*.157+f;
     vec2 p=mat2(cos(a),sin(a),-sin(a),cos(a))*z;
     float strip=(1.-smoothstep(.012,.035,abs(p.y-.5+float(j)*.16+.14*sin(t+p.x*6.+a*9.))));
     glow+=strip*(1.-smoothstep(.16,1.17,abs(p.x)+.15*wood));
   }
   glow+=.35*step(.56,peel);
 }
 float rub=smoothstep(.20,.6,peel+.145*dust);
 vec3 col=mix(matter,ink,clamp(glow*rub,0.,1.3));
 col+=vec3(.93,.83,.66)*step(.985,dust)*smoothstep(.33,.72,wood);
 col+=.13*vec3(.32,.7,.7)*smoothstep(.57,.66,wood);
 col*=.85+.2*dust;
 return mix(col,vec3(.02,.034,.039),smoothstep(.94,.994,edge));
}

// The last component of a sister's UV carries a feathered mask. Give the
// portrait margins and the untinted coat the same warm and cool street light.
vec3 shortCoat(vec3 base,vec3 norm,vec3 d,vec3 edge,float shine){
  float key=dot(norm,normalize(vec3(.43,.8,.43)));
  float sky=smoothstep(-.5,.86,norm.y);
  vec3 light=base*vec3(.96,.965,1.08)*(.727+.345*key+.16*sky);
  light+=vec3(.062,.043,.027)*pow(max(key,0.),4.);
  light+=edge*shine*.48;
  light+=vec3(.098,.079,.082)*pow(max(0.,dot(reflect(d,norm),normalize(vec3(-.45,.89,.38)))),13.);
  return light+vec3(.008,.009,.019);
}
void main(){
 vec3 d=normalize(p-E);
 if(m>8.6 && m<9.9){
   vec3 norm=normalize(n);
   if(dot(norm,d)>0.)norm=-norm;
   vec3 fleck=vec3(.79,.76,.82);
   float shine=pow(clamp(1.+dot(norm,d),0.,1.),3.7);
   float rt=smoothstep(-.25,.32,norm.x);
   vec3 edge=mix(vec3(.085,.29,.57),vec3(.87,.37,.11),rt);
   float smoke=hash(floor(gl_FragCoord.xy*.68))-.5;
   vec3 value;
   if(m<9.1){
     value=(m<8.9?texture(pairPortraits,col.xy/vec2(1024.,1536.)):texture(scoutPortraits,col.xy/vec2(1024.,1536.))).rgb*min(col.z,1.);
     value*=(.97+.07*norm.y);
     value+=edge*.19*shine+vec3(.01,.005,.008);
     if(m<8.9&&col.z>1.5){
       bool pasha=col.z<3.5;
       vec3 pigment=pasha?vec3(.317,.255,.249):vec3(.276,.224,.215);
       float w=clamp(col.z-(pasha?2.:4.),0.,1.);
       value=mix(shortCoat(pigment,norm,d,edge,shine),value,w);
     }
   }else if(m<9.35||m>9.7){
     value=col;
     if(m>9.7){
        float w=dot(norm,normalize(vec3(.35,.75,.48)));
        value*=.63+.36*w;
        value+=vec3(.17,.115,.082)*pow(max(0.,dot(reflect(d,norm),normalize(vec3(.37,.98,.32)))),19.);
        value+=edge*.155*shine;
     }
   }else if(m<9.4){
     value=shortCoat(col,norm,d,edge,shine);
   }else{
     vec2 fxy=vec2(p.x+p.z*.63,p.y+p.z*.31);
     float fuzz=hash(floor(fxy*550.));
     float stripes=noise(vec2(fxy.x*77.,fxy.y*25.)+noise(fxy*28.)*2.6);
     value=col;
     if(m>9.5)value+=vec3(.25,.125,.054)*smoothstep(.39,.76,stripes+.16*fuzz);
     float coatL=dot(norm,normalize(vec3(.43,.8,.43)));
     value*=vec3(.91,.93,1.)*(.68+.4*coatL+.14*fuzz);
     value+=.074*pow(max(coatL,0.),3.);
     value+=edge*shine*.61;
     value+=vec3(.082,.068,.076)*pow(max(0.,dot(reflect(d,norm),normalize(vec3(-.45,.89,.38)))),12.);
     value+=.012*vec3(.32,.34,.86);
   }
   if(m<9.1||m>9.35) value+=.16*min(vec3(.86),workLight(p,norm));
   color=vec4(value+.014*smoke,1.); return;
 }
 if(m>6.5){
   vec4 texel=m<7.5?texture(sasna,col.xy):texture(zoya,col.xy);
   vec3 hue=m<7.5?vec3(.18,.077,.044):vec3(.088,.041,.055);
   vec3 ink=mix(hue,texel.rgb,texel.a);
   // Both halves of the sculpt come from a three-quarter view.
   // Centre the look within the original lids when they meet.
   if(m>7.5){
     vec2 xy=col.xy*vec2(636.,540.);
     vec2 q=xy-vec2(470.,307.);
     float y=q.y-q.x*.19;
     float offset=q.x<4.?q.x+1.:min(2.,5.-(q.x-4.)*1.44);
     vec2 st=vec2(482.+offset,306.+y+offset*.19);
     vec3 iris=texture(zoya,st/vec2(636.,540.)).rgb;
     if(q.x>4.&&offset> -11.)iris=texture(zoya,vec2(485.,306.+y)/vec2(636.,540.)).rgb;
     float weight=1.-smoothstep(.8,1.1,length(vec2(q.x/32.,y/15.2)));
     ink=mix(ink,iris,weight);
   }
   float facing=abs(dot(normalize(n),normalize(vec3(.48,.75,.56))));
   vec3 value=ink*(.92+.18*facing)*col.z+.016;
   value=mix(value,grade(value),.28);
   float air=1.-exp(-pow(length(p-E)/(53.-fog*26.),1.58));
   color=vec4(mix(value,grade(haze(d)),air)+grain(),1.);
   return;
 }
 if(m>3.5){
    float rr=length(p-E);
    vec3 ink=col;
    if(m<4.5){ink=printWall(n.xy,n.z,col);}
    else if(m<5.5){ink=col*(1.28+v*.56);}
    else {ink=col*(.83+.29*sin(time*1.5+p.y*4.5));}
    float mist=1.-exp(-pow(rr/(54.-fog*25.),1.58));
    color=vec4(mix(ink,grade(haze(d)),mist*(1.-rooms*.91))+grain(),1.);
    return;
 }
 vec3 dN=normalize(n),N=faceforward(dN,d,n);
 float r=length(p-E);
 vec2 xy=(p.xz+vec2(p.y*.29,p.y*1.066));
 #ifdef LIGHT_CPU
 float patina=noise(xy*2.1);
 float stain=hash(floor(vec2((p.x+p.z)*71.,p.y*1.3)))-.5;
 #else
 float patina=noise(xy*2.1)*.75+noise(xy*10.)*.22;
 float stain=noise(vec2((p.x+p.z)*71.,p.y*1.3))-.5;
 #endif
 vec3 albedo=col*(.71+.41*patina+stain*.137);
 albedo=mix(albedo,vec3(.58,.25,.12),.31*smoothstep(.57,.79,patina)*smoothstep(.14,.35,col.r));
 float light=shadow(p+N*.049);
 if(m<-.5){
   float holes=cloud(xy*4.7+vec2(stain*.31,.15));
   #ifndef LIGHT_CPU
   if(holes>.705)discard;
   #endif
   albedo=mix(albedo,vec3(.25,.071,.02),.75*smoothstep(.558,.712,holes));
 }
 float ndl=max(dot(N,L),0.);
 float spec=pow(max(0.,dot(reflect(d,N),L)),15.)*(m>2.5?.065:1.);
 vec3 lit=vec3(.47,.62,.72)*(.78+.36*N.y)+vec3(1.,.735,.49)*light*(.19+ndl*.93);
 vec3 c=albedo*lit+vec3(.57,.43,.27)*light*spec+.055*abs(dot(N,vec3(.2,.6,.45)));
 c+=pow(1.-max(.0,-dot(d,N)),4.)*vec3(.105,.16,.17);
 c*=mix(.51,1.,smoothstep(-.2,1.65,p.y));
 if(m<-.5){c+=vec3(.29,.13,.041)*light*abs(dot(N,L));}
 if(area==0||area==5){
    #ifdef LIGHT_CPU
    float tarnish=patina;
    #else
    float tarnish=cloud(xy*1.48+vec2(stain*.13,0.));
    #endif
    c*=.82+.23*noise(xy*220.)+.13*tarnish;
    c=mix(c,vec3(.265,.129,.071),.26*smoothstep(.64,.83,tarnish));
    c+=.047*vec3(.45,.68,.61)*pow(1.-max(0.,-dot(N,d)),2.);
 }
 if(rooms>0.){
   c=albedo*(vec3(.536,.453,.361)+.19*abs(N.y))+.04*vec3(.53,.55,.46);
   c+=albedo*vec3(.33,.39,.41)*smoothstep(.0,.7,sin(p.z*2.2+p.y*1.1));
   if(area==4){
     vec3 beam=vec3(.57,.32,.18)*smoothstep(-5.,5.,p.y);
     c+=beam*pow(max(0.,sin((p.z-p.y*.46)*1.003)),5.)*.44;
     c+=.27*albedo*(hasfilm>.5?texture(film,vec2(.25+step(0.,p.x)*.5,.57)).rgb:vec3(.62,.46,.37));
   }
 }else c=grade(c);
 if(roomHalf.y>0.){
   vec3 q=p-roomCenter;
   if(all(lessThan(abs(q),roomHalf))){
      vec3 panes=q/(2.*roomHalf);
      float sunward=.46+.38*panes.x+.27*panes.y;
      vec2 bar=fract(vec2((panes.z+panes.y*.08+panes.x*.15)*12.,(panes.y+.39*panes.x)*4.));
      float lattice=smoothstep(.02,.095,min(bar.x,bar.y))*smoothstep(.01,.095,min(1.-bar.x,1.-bar.y));
      float sunbeam=lattice*smoothstep(.175,.51,sunward)*(1.-.85*dusk)*(1.-.62*rain);
      float pool=.5+.5*sin(.24*time+2.6*q.z+q.x*.14);
      c+=albedo*(vec3(.31,.43,.46)+roomTint*.49);
      c+=(.12+albedo)*mix(vec3(1.,.74,.47),roomTint,.35)*sunbeam*(.36+.54*pool);
      c+=roomTint*.048*min(1.,r/8.);
   }
 }
 if(area==22)c=albedo*(vec3(.51,.64,.68)*(.78+.41*abs(N.y))+.21*max(0.,N.z))
    +vec3(.087,.17,.209)*pow(1.-abs(dot(N,d)),3.)+.044*patina;
 if(area==23)c=albedo*(vec3(.8,.68,.61)+.39*abs(N.y))*(.61+.61*smoothstep(.1,10.,p.y));
 c+=workLight(p,N)*(.24+albedo);
 if(m>2.5){
    // Local diffuse fill lets the face read in the shade of the upper walk.
    vec3 bounce=col*(.53+.26*max(0.,dot(N,normalize(vec3(.15,.55,.64)))));
    c=mix(c,bounce,.21)+.025*col;
 }else if(m>.5)c=col*(1.15+v*.98)+vec3(.12);
 if(m>1.15&&m<1.45)c=col*(.145+1.72*v)+vec3(.021+.067*v);
 if(area==23&&m>1.5&&m<2.5){
    float y=clamp((6.88-p.y)/5.71,0.,1.);
    bool centre=p.z<23.4;
    float x=centre?p.x/8.973+.5:fract(.5+atan(p.x,34.-p.z)*1.27324);
    vec2 st=vec2(x,y);
    float clouding=noise(st*10.+time*.009);
    float f=centre?fract((x-.006)*3.):x;
    float edge=smoothstep(-.02,.123,min(min(f,1.-f),min(y,1.-y))+.027*clouding);
    vec3 plate=texture(film,clamp(st,0.,1.)).rgb;
    float band=smoothstep(.47,.55,y+.056*clouding+.021*sin(time*.15+p.x*.31));
    vec3 pigment=mix(vec3(.139,.052,.072),vec3(.048,.054,.092),band);
    if(!centre)pigment+=col*(.6+.25*clouding);
    c=mix(pigment,plate*(.74+.43*clouding),edge*(centre?.91:.205));
    c+=.02*stain+grain();
 }else if(m>1.5&&m<2.5){
    vec2 uv=vec2(p.x/6.6+.5,(5.15625-p.y)/3.7125);
    if(hasfilm>.5)c=texture(film,uv).rgb;
    else{
       float h=cloud(uv*vec2(4.,2.)+time*.02);
       float grove=cloud(vec2(uv.x*11.,time*.011));
       float f=(1.-smoothstep(.00,.003,abs(uv.y-.57-.07*sin(uv.x*13.+time*.18)-grove*.13)));
       c=mix(vec3(.046,.117,.14),vec3(.96,.61,.32),smoothstep(.3,.73,h))*mix(.5,1.,grove)+.28*f; c=mix(c,printWall(uv,19.,vec3(.94,.6,.28)),.59);
    }
 }
 float h=1.-exp(-pow(r/(52.-fog*27.),1.58)*(.91+.26*exp(-abs(p.y))));
 c=mix(c,grade(haze(d)),h*(1.-rooms*.91));
 float scatter=pow(max(.0,dot(L,d)),7.);
 if(scatter>.03 && rooms<.5&&area<22){
   float a=0.;
   #ifdef LIGHT_CPU
   const int taps=3;
   #else
   const int taps=6;
   #endif
   for(int i=0;i<taps;i++){
     vec3 x=E+d*((float(i)+hash(gl_FragCoord.xy))/float(taps)*min(42.,r));
     float z=.5-dot(x-origin,L)/228.;
     a+=step(z,texture(shadowMap,vec2(dot(x-origin,U),dot(x-origin,B))/200.+.5).r);
   }
   c+=grade(vec3(.91,.54,.27))*a*(.234/float(taps))*scatter*smoothstep(1.,26.,r);
 }
 if(rain>.5&&rooms<.5){
   vec2 a=gl_FragCoord.xy*vec2(.38,.036);
   a.x+=a.y*.62;
   a.y+=time*29.;
   c+=vec3(.13,.16,.19)*step(.976,hash(floor(a)))*(1.-fract(a.y))*smoothstep(0.,6.,r);
 }
 color=vec4(c+grain(),1.);
}
`,
lamp: `
in vec3 col; in float v;
void main(){
 float r=length(gl_PointCoord-.5)*2.;
 if(v>1.6){
   float inner=1.-smoothstep(.061,.132,r);
   color=vec4(col*exp(-r*4.)*1.46+inner*(vec3(.59)+.36*col),1.);return;
 }
 color=vec4(col*(.15+.55*v)*exp(-r*5.)*(1.-smoothstep(.65,1.,r)),1);
}
`
};
// A single opaque pass for remote desktops. Keep the same world-space
// geometry, sun, light sweep and actor textures. Static grain also compresses
// better than per-frame dither on a remote screen.
Light.road = `
in vec3 p,n,col;in float m,v;flat in float coverage;
void main(){
 vec3 d=p-E; float r2=dot(d,d);
 vec3 N=normalize(n);N=dot(N,d)>0.?-N:N;
 float sh=shadow(p+N*.036);
 vec3 light=vec3(.43,.56,.69)*(.82+.34*N.y)
    +vec3(1.,.735,.52)*sh*(.21+.94*max(0.,dot(N,L)));
 float fleck=hash(floor((p.xz+p.y*vec2(.29,1.07))*67.))-.5;
 vec3 c=col*light*(.96+.165*fleck)+.048*abs(dot(N,vec3(.26,.68,.39)));
 c*=.56+.44*smoothstep(-.22,1.62,p.y);
 if(rooms>.5)c=col*(vec3(.54,.47,.42)+.23*abs(N.y))+.035;
 if(area==22)c=col*vec3(.68,.81,.9)*(.61+.36*abs(N.y))+.028;
 if(area==23)c=col*vec3(.85,.77,.65)*(.78+.25*abs(N.y));
 if(m>2.5)c+=col*.097;
 if(m>.5&&m<1.5)c=m>1.15?col*(.145+1.72*v):col*(1.15+v*1.94)+.12;
 if(m>3.5)c=col*(m<5.5?1.28+v*.56:.83+.29*sin(time*1.5+p.y*4.5));
 if(area>=21)c+=workLight(p,N)*(.26+col);
 c=grade(c);
 vec3 ray=d*inversesqrt(max(.0001,r2));
 float sun=max(0.,dot(ray,L));sun*=sun;sun*=sun;
 c+=vec3(.24,.135,.055)*sun*sun*smoothstep(12.,525.,r2)*(1.-rooms)*float(area<22);
 float mist=r2/(r2+2310.-fog*1790.)*(1.-rooms*.94);
 vec3 air=area>=22?vec3(.068,.065,.081):mix(vec3(.62,.70,.74),vec3(1.,.73,.45),sun*.87);
 if(rain>.5&&rooms<.5){
   vec2 a=gl_FragCoord.xy*vec2(.38,.036);a.x+=a.y*.62;a.y+=time*29.;
   c+=vec3(.12,.14,.18)*step(.977,hash(floor(a)))*(1.-fract(a.y));
 }
 color=vec4(mix(c,grade(air),mist),1.);
}
`;
Light.horizon = `
in vec2 uv;
uniform vec3 tracks[4];
void main(){
 vec2 st=uv*2.-1.;
 vec3 d=normalize(F+S*st.x*k.x+A*st.y*k.y);
 float beam=max(0.,dot(L,d));beam*=beam;beam*=beam;
 vec3 mist=mix(vec3(.62,.7,.74),vec3(1.,.73,.45),.87*beam);
 if(d.y>-.0001){
    if(area>=22){color=vec4(.038,.049,.058,1.);return;}
    float rad=length(d-L);
    vec3 c=mix(mix(mist,vec3(.95,.57,.43),.31),vec3(.105,.235,.32),sqrt(smoothstep(.0,.62,d.y)));
    vec2 ridge=d.xz/(length(d.xz)+.001);
    float roll=noise(ridge*vec2(8.,5.));
    c=mix(c,mist*.67,(1.-smoothstep(.062,.066,d.y-.16*roll))*.85);
    c+=vec3(.55,.315,.138)*exp(-rad*6.)+vec3(1.4,1.28,.94)*(1.-smoothstep(.062,.064,rad));
    if(area==21&&d.y>.005){
       vec3 a=E+d*(11.8-E.y)/d.y;
       float gap=abs(a.z-sweep+.52*sin(a.x*.61+time*.34));
       c+=vec3(.33,.89,1.)*(exp(-gap*9.)+.6*exp(-gap*.51))*smoothstep(.005,.105,d.y);
    }
    color=vec4(grade(mix(c,mist,rain*.46+fog*.41)),1.);return;
 }
 float r=-E.y/d.y;vec3 p=E+d*r; vec2 q=p.xz;
 float grain=hash(floor(q*77.));
 vec2 tile=fract(q*vec2(.75,.51))-.5;
 float seam=smoothstep(.45,.49,max(abs(tile.x),abs(tile.y)));
 float sheen=noise(q*vec2(.9,.51));
 float sun=max(0.,dot(L,vec3(d.x,-d.y,d.z)));
 sun*=sun;sun*=sun;sun*=sun;sun*=sun;
 vec3 base=mix(vec3(.126,.157,.17),vec3(.314,.227,.184),sheen);
 if(area>=22)base=area==23?vec3(.177,.123,.109):vec3(.097,.129,.145);
 float light=shadow(p);
 vec3 c=base*(.64+light*.28+grain*.23-seam*.21);
 if(area<22){
    c+=vec3(.68,.39,.175)*sun*sun*(.27+.7*rain)*(.26+grain*.34+light*.42);
    c+=vec3(.055,.077,.105)*(.2+sheen)*(.31+rain);
 }
 for(int i=0;i<4;i++){
    vec2 offset=q-tracks[i].xy;
    float w=clamp(1.-dot(offset,offset)*tracks[i].z,0.,1.);
    c*=1.-.55*w*w;
 }
 if(area>=21)c+=workLight(p,vec3(0.,1.,0.))*.46;
 if(area==21)c+=vec3(.14,.62,.87)*(.46*exp(-abs(p.z-sweep)*1.3)+.9*exp(-abs(p.z-sweep)*18.));
 if(area==23)c+=vec3(.22,.154,.088)*exp(-.097*dot(q-vec2(0.,34.),q-vec2(0.,34.)));
 if(area<22)c=mix(c,mist,smoothstep(38.-fog*25.,118.-fog*69.,r));
 color=vec4(grade(c),1.);
}
`;
