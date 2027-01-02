'use strict';
// UV landmarks are picked on the original pixel poses. The near cheek,
// eyelid, lip and nose have independent contours so the head can be seen
// from the side. No camera-facing plane or floating portrait.
const portraits=[],wardrobes=['Original','Oxide','Verdigris','Ash'];
let coat=0,zoom=1,closeup=false,orbit=null;
async function loadPortraits(){
 await Promise.all(['sasna','zoya'].map(async (name,i)=>{
   const pic=new Image();pic.src=D.asset(name+'.png');await pic.decode();
   const texture=gl.createTexture();gl.activeTexture(gl.TEXTURE0);gl.bindTexture(gl.TEXTURE_2D,texture);
   gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,pic);
   gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE);
   gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);
   gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);
   gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);
   gl.generateMipmap(gl.TEXTURE_2D);
   portraits[i]={texture,mesh:portrait(i)};
 }));
}
function portrait(z){
 const v=[],size=z?[636,540]:[585,525];
 function triangle(a,b,c,material=7+z){
   let n=unit(cross(sub(b.p,a.p),sub(c.p,a.p)));
   for(let h of [a,b,c])v.push(...h.p,...n,...h.col,material,149);
 }
 function quad(a,b,c,d,m){triangle(a,b,c,m);triangle(a,c,d,m)}
 function pixel(x,y,d,u,r,k=1){return {p:[x,y,-d],col:[u/size[0],r/size[1],k]}}
 function strip(rows,m){
   for(let i=1;i<rows.length;i++)for(let j=1;j<rows[i].length;j++)
     quad(rows[i-1][j-1],rows[i-1][j],rows[i][j],rows[i][j-1],m);
 }
 // Cross sections, in metres. Last three parameters locate the median
 // line, the outer cheek and the end of the hair on the source sheet.
 const profiles=z?[
 [2.112,.014,-.006,.04,119,464,366,296],
 [2.101,.098,-.01,.109,95,466,337,258],
 [2.071,.174,-.015,.155,105,482,284,182],
 [2.03,.201,-.018,.196,143,500,273,152],
 [1.988,.219,-.019,.218,172,517,287,149],
 [1.95,.222,-.015,.213,196,527,300,160],
 [1.91,.216,-.006,.196,225,534,331,168],
 [1.874,.208,-.004,.187,248,535,355,184],
 [1.845,.197,-.006,.184,270,534,364,196],
 [1.812,.187,-.007,.178,294,531,362,204],
 [1.791,.183,-.006,.178,308,531,361,212],
 [1.774,.179,-.006,.183,324,534,361,222],
 [1.745,.174,-.003,.185,348,537,361,242],
 [1.722,.167,.001,.184,368,542,369,262],
 [1.706,.159,.008,.176,380,542,375,292],
 [1.688,.151,.018,.176,393,539,381,325],
 [1.676,.142,.026,.18,406,537,392,357],
 [1.658,.127,.033,.166,423,534,418,377],
 [1.641,.112,.044,.159,438,530,442,399],
 [1.612,.091,.058,.154,455,524,463,437],
 [1.597,.056,.087,.15,466,519,478,469],
 [1.591,.009,.106,.117,470,510,490,487]
 ]:[
 [2.136,.025,-.022,.05,20,304,276,255],
 [2.12,.138,-.019,.134,35,312,228,201],
 [2.073,.196,-.017,.177,48,318,211,166],
 [2.029,.221,-.008,.202,91,323,192,151],
 [1.98,.232,-.004,.214,121,333,177,144],
 [1.945,.236,-.003,.222,141,348,164,138],
 [1.926,.229,-.003,.212,150,355,187,145],
 [1.91,.212,-.012,.193,165,368,241,153],
 [1.881,.2,-.01,.189,181,371,247,158],
 [1.862,.214,-.002,.212,194,373,239,157],
 [1.825,.22,-.006,.215,218,372,232,147],
 [1.795,.22,-.009,.212,239,372,229,139],
 [1.767,.216,-.01,.202,255,372,228,134],
 [1.742,.209,-.01,.198,271,372,223,136],
 [1.723,.205,-.005,.21,284,371,215,138],
 [1.69,.202,.014,.235,306,371,215,145],
 [1.659,.196,.033,.244,324,371,221,151],
 [1.62,.188,.055,.259,348,370,225,163],
 [1.545,.173,.101,.299,395,374,241,211],
 [1.456,.136,.17,.323,447,372,270,271],
 [1.395,.096,.205,.335,481,372,305,305],
 [1.349,.044,.245,.334,504,369,331,331],
 [1.334,.004,.269,.308,509,361,348,348]
 ];
 for(let s of [-1,1]){
  let rows=profiles.map(([y,r,base,nose,t,c,e,h])=>{
    const ring=[];
    for(let j=0;j<=20;j++){
      let f=j/20,a=f*pi*.5,l=sin(a),x=r*l,d=base+(nose-base)*cos(a);
      const bump=(Y,V,X)=>exp(-(((y-Y)/V)**2)-(x/X)**2);
      d+=z?.058*bump(1.737,.037,.035)+.018*bump(1.779,.068,.023)+.012*bump(1.676,.023,.058):.055*bump(1.753,.039,.046)+.017*bump(1.819,.046,.17);
      if(z&&y<1.99)d+=.012*exp(-(((x-.096)/.047)**2)-(((y-1.746)/.036)**2));
      let u=c+(e-c)*l;
      if(z){
         u+=4*sin(2*a)+16*exp(-(((t-305)/24)**2))*sin(pi*l);
         if(y<1.767&&y>1.707)u+=(1-l)**5*(y>1.725?26:12);
         if(y<1.708&&y>1.645)u+=6*(1-l);
      }else if(y>=1.926){
         // The little red heart crosses the fold of the knitted hat.
         u=c+(s<0?1:-1)*min(125,c-e+44)*l;
         if(y>=2.11)u=c+(s<0?1:-1)*l*65;
      }
      if(f>.64){
         const edge=!z&&y>=1.926&&s<0?414:h;
         u=lerp(u,edge,(f-.64)/.36);
      }
      ring.push(pixel(s*x,y,d,u,t));
    }
    for(let j=1;j<=9;j++){
       let a=j*pi/18,l=cos(a),d=base-r*(z?1.08:1)*sin(a);
       let u=z?lerp(h,242,j/9):y>=1.926?172:lerp(h,148,j/9);
       ring.push(pixel(s*r*l,y,d,u,t,.58));
    }
    return ring;
  });
  strip(rows);
 }
 // The ends of the curls, the knot and the porcelain flowers are modeled
 // separately from the face. They cast their own silhouette during an orbit.
 function form(x,y,d,rx,ry,rz,col,m=3,n=12){
    const rows=[];
    for(let k=0;k<=8;k++){
       let b=(k/8-.5)*pi,row=[];
       for(let j=0;j<=n;j++){
          let t=j*tau/n;row.push({p:[x+rx*cos(t)*cos(b),y+ry*sin(b),-d-rz*sin(t)*cos(b)],col});
       }
       rows.push(row);
    }
    strip(rows,m);
 }
 const hair=z?[.064,.029,.043]:[.185,.078,.058];
 form(0,1.83,-.114,.211,.222,.153,hair);
 if(z){
   form(.022,1.846,-.244,.228,.211,.174,hair);
   for(let i=0;i<11;i++){
      let a=tau*i/11;
      form(.026+.182*cos(a),1.854+.153*sin(a),-.222-.033*cos(a*3),.099,.099,.13,scale(hair,1.56+.39*sin(a*3)));
   }
   for(let [x,y,d,r] of [[.243,1.79,-.074,.08],[.225,1.682,-.116,.061],[.162,1.826,-.361,.069],[.098,1.736,-.39,.046]]){
      // Wrap the porcelain from her original hairpin over a fluted dome.
      const rows=[],heading=atan2(x,d+.19);
      for(let j=0;j<=6;j++){
         const row=[],u=j/6;
         for(let k=0;k<=36;k++){
            const a=k*tau/36,da=u*(.9+.1*cos(a*9)),side=da*cos(a),top=da*sin(a);
            const depth=.39*(1-u*u)+.106*cos(a*9)*u;
            let X=x+r*(cos(heading)*side+sin(heading)*depth),D=d+r*(-sin(heading)*side+cos(heading)*depth);
            row.push(pixel(X,y+r*top,D,96+71*side,330-69*top));
         }
         rows.push(row);
      }
      strip(rows,8);
      form(x-.011*sin(heading),y,d-.011*cos(heading),.51*r,.69*r,.49*r,[.36,.29,.235],1,9);
   }
 }else{
   for(let j=-5;j<=5;j++){
     let rows=[];
     for(let k=0;k<=13;k++){
       let f=k/13,x=j*(.037+.014*f)+.024*sin(j*3+f*12),y=1.93-f*(.57+.07*cos(j*3)),d=-.183+.0073*j*j-.138*f+.028*sin(j+f*9),r=.058*(1-.8*f**4),row=[];
       for(let t=0;t<=8;t++){
          let a=t*pi/4;row.push({p:[x+r*cos(a),y,-d+r*sin(a)],col:scale(hair,1.02+.38*cos(a+f*3)+.18*sin(j))});
       }
       rows.push(row);
     }
     strip(rows,3);
   }
   form(0,1.994,-.081,.229,.14,.19,[.085,.061,.097]);
 }
 return meshBuffer(new Float32Array(v));
}
function switchCoat(){
 coat=(coat+1)%wardrobes.length;label($('coat'),wardrobes[coat]);dirty=true;remember();
}
function resetLens(){
 if(closeup||orbit!==null)yaw=orbit??player.yaw;
 closeup=false;orbit=null;pitch=third?-.181:-.066;zoom=1;
 dirty=true;
}
function face(){
 if(zone||car!==null)return;
 if(closeup){resetLens();return}
 halt();third=true;orbit=player.yaw;closeup=true;zoom=1;yaw=wrap(orbit+pi+.16);pitch=-.048;dirty=true;
}
function changeZoom(delta){
 if(zone||!third)return;
 zoom=clamp(zoom*exp(delta),closeup?.68:.37,closeup?3:2.15);dirty=true;
}
