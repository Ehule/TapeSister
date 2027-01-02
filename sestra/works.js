'use strict';
// Wet plates, pendulums and light written directly on the buildings.
const iron=[.17,.22,.23],rust=[.38,.225,.16],clay=[.36,.33,.28],coal=[.085,.117,.134],
 ochre=[1,.52,.21],ice=[.32,.82,.85],linen=[.93,.85,.68],brick=[.89,.325,.2],inks=[ochre,ice,linen,brick];
function atelier(){
 const v=[],lamps=[];
 function sheet(a,b,c,d,col,m=0,i=149,seed=0){
   const normal=unit(cross(sub(b,a),sub(c,a)));
   function pt(p,u,w){v.push(...p,...(m===4?[u,w,seed]:normal),...col,m,i)}
   pt(a,0,0);pt(b,1,0);pt(c,1,1);pt(a,0,0);pt(c,1,1);pt(d,0,1);
 }
 function box(x,y,z,w,h,d,col,m=0,i=149){
   let pt=(a,b,c)=>scene(x+a*w*.5,y+b*h*.5,z+c*d*.5);
   let a=pt(-1,-1,-1),b=pt(1,-1,-1),c=pt(1,1,-1),e=pt(-1,1,-1),f=pt(-1,-1,1),g=pt(1,-1,1),j=pt(1,1,1),k=pt(-1,1,1);
   sheet(a,b,c,e,col,m,i);sheet(g,f,k,j,col,m,i);sheet(b,g,j,c,col,m,i);sheet(f,a,e,k,col,m,i);
   sheet(e,c,j,k,col,m,i);sheet(f,g,b,a,col,m,i);
 }
 function rail(x,y,z,X,Y,Z,width,color=coal,m=0,i=149){
   const a=scene(x,y,z),b=scene(X,Y,Z),t=unit(sub(b,a)),u=scale(unit(cross(t,abs(t[1])>.98?[1,0,0]:up)),width*.5),l=cross(t,u);
   sheet(sub(a,u),sub(b,u),add(b,u),add(a,u),color,m,i);
   sheet(sub(a,l),sub(b,l),add(b,l),add(a,l),color,m,i);
 }
 function mural(x,y,z,w,h,angle,seed,col){
    const pt=(t,b)=>scene(x+t*w*cos(angle)*.5,y+b*h*.5,z+t*w*sin(angle)*.5);
    sheet(pt(-1,-1),pt(1,-1),pt(1,1),pt(-1,1),col,4,149,seed);
    for(let i of [-1,1])rail(x-w*cos(angle)*.5,y+i*h*.5,z-w*sin(angle)*.5,x+w*cos(angle)*.5,y+i*h*.5,z+w*sin(angle)*.5,.077,iron);
 }
 function halo(x,y,z,r,c){lamps.push([...scene(x,y,z),r,...c])}
 function harp(x,y,z,w,angle,seed,col){
    let rand=rng(seed),a=cos(angle),b=sin(angle),n=16+floor(rand()*32);
    rail(x-w*a/2,y,z-w*b/2,x+w*a/2,y,z+w*b/2,.055);
    for(let i=0;i<n;i++){
      const u=i/n-.5,X=x+a*u*w,Z=z+b*u*w,l=.31+.56*rand()+(.48+.4*cos(u*8+seed))*(.81+.65*sin(u*22+seed));
      rail(X,y,Z,X,y-l,Z,.017,iron);
      let m=.04+rand()*.39;
      rail(X,y-l,Z,X,y-l-m,Z,.025+rand()*.043,rand()>.28?col:linen,5,(seed+i)%148);
      if(!(i%7))halo(X,y-l-.17,Z,.11,scale(col,.36));
    }
 }
 // A different vocabulary for each of the three makers. Open rings, cast
 // teeth and a disintegrating helix. The later tiers are added over time.
 function piece(x,y,z,size,kind,seed,layers=6){
    let rand=rng(seed),col=[ice,ochre,linen][kind],ph=rand()*tau;
    for(let j=0;j<layers;j++){
       let b=y+size*(.19+j*.25),a=j*.6+ph,r=size*(.36+rand()*.48),id=(j+seed)%147;
       if(kind===0){
          let point=t=>[x+cos(t)*r,b+.28*size*sin(2*t+a),z+sin(t)*r];
          for(let i=0;i<25;i++)if(rand()>.135)rail(...point(a+i*.21),...point(a+(i+1)*.21),size*.034,i%5?iron:col,i%5?0:5,id);
       }else if(kind===1){
          for(let i=-2;i<=2;i++){
             const X=x+cos(a)*i*.24*size,Z=z+sin(a)*i*.24*size,H=(.18+rand()*.48)*size;
             rail(X,b,Z,X+.12,b+H,Z-.08,size*.113,i?rust:iron);
             box(X+.12,b+H,Z-.08,.084*size,.087*size,.09*size,col,6,id);
          }
       }else for(let i=0;i<14;i++){
          const t=i*.157+a,l=size*(.26+rand()*.57),X=x+cos(t)*r,Z=z+sin(t)*r;
          rail(X,b,Z,X+sin(t)*l*.31,b+l,Z+cos(t)*l*.34,size*.024,rand()<.36?ice:col,5,id);
       }
       halo(x,b,z,.25,scale(col,.42));
    }
 }
 return {sheet,box,rail,mural,harp,halo,piece,count:()=>v.length/11,done:(cells,fine)=>meshBuffer(new Float32Array(v),false,lamps,cells,fine)};
}
const makers=[
 {name:'Ilex',x:20.7,z:32.5,color:ice,work:'A hinge in the tide'},
 {name:'Sump',x:-1.42,z:8.73,color:ochre,work:'Borrowed measures'},
 {name:'Sieve',x:63,z:18,color:linen,work:'Fine division'}
];
let marketWorks,builds=[],north=false;
function streetWorks(){
 const a=atelier(),cells=[];
 let start=0;
 function sector(x,z,r){
    let end=a.count();
    cells.push([start,end-start,x-66-r,-1,34-z-r,x-66+r,13,34-z+r]);
    start=end;
 }
 // The original signs and shop fronts stay legible. Prints occupy blind
 // end walls, the backs of the upper walks and the old roller shutters.
 const prints=[[5-.21,5.76,11.2,6.2,3.83,1],[10.8,2.52,17.18,7.3,3.52,0],
 [16.75,2.96,34,8.15,4,1],[10.6,2.7,40.26,7.5,3.26,0],[27.32,6.4,12,7.4,5.4,1],
 [40.08,3.37,9,6.3,4.78,1],[33,3.7,49.06,8,4.73,0],[55,4.63,27.23,9.64,5.6,0],
 [70.64,4.4,34,9,5.4,1],[70.68,7.19,55,7.2,6,1],[99,5.1,27.62,9,6.1,0],
 [106.39,4.5,53.86,7.42,5.43,1],[114.69,3.8,11,7,4.3,1],[120,3.6,49.59,9.1,4,0],
 [92.6,6.9,54.5,7.1,4.7,1],[120,6,40.9,8.83,5,0],[-4.65,2.8,35.1,8.27,3.23,1]];
 prints.forEach(([x,y,z,w,h,s],i)=>{a.mural(x,y,z,w,h,s*pi/2,7+i*13,inks[(i+1)%4]);sector(x,z,w/2+.21)});
 for(const [i,[x,y,z,w,s]] of [[0,5.9,15.7,10,0],[22,6.4,21,12,0],[33,6.8,24,14,1],[19,5.55,38,16,0],[66,6.7,29,17,0],[87,6,43,13,0],[110,6.5,28,12,0],[106,6.8,66,12,1],[55,5.6,46,13,1],[66,6.8,66.55,10,0]].entries()){a.harp(x,y,z,w,s*pi/2,i*373+19,inks[i%4]);sector(x,z,w/2+.2)}
 for(const [i,[x,z]] of [[2.1,22],[29.6,33.5],[46,50],[88,18],[103,44],[132,19],[73,66],[18.65,59]].entries()){
   a.piece(x,.17,z,1.13+i%3*.53,i%3,1234+i*905,6+i%4);sector(x,z,3);
 }
 marketWorks=a.done(cells,true);
}
function residentWorks(draw,glow,light){
 const edition=Math.floor(Date.now()/86400000);
 makers.forEach(({x,z,color},i)=>{
   if(compact&&hypot(x-player.x,z-player.z)>(G.cpu?24:42))return;
   const at=scene(x,0,z),p=scene(x+.8,1.65,z+.5);
   const phase=now*.78+i*2.3;
   draw(world.mesh['site'+i],at);draw(world.mesh['maker'+i],at,0,sin(phase*2.7)*(.64+.36*cos(phase)),1,false);
   light(p,scale(color,1.12+.5*sin(phase)));glow(p,.18,color);
   const t=floor(now/13)+i*3+changes[i],cycle=floor(t/10),tier=t%10+1;
   if(builds[i]?.t!==t||builds[i]?.edition!==edition){
      const a=atelier();a.piece(x+.87,.45,z+1.37,.74,i,edition+cycle*147+i*9845,tier);
      builds[i]?.mesh.dispose();builds[i]={mesh:a.done(),t,edition};
   }
   draw(builds[i].mesh,undefined,0,0,1,false);
 });
}
// Beyond the arch, the north wards use stable addresses. Only the surrounding
// blocks occupy GPU memory. A new street can be visited from multiple devices.
const span=26,wards=new Map(),dayStamp=()=>floor(Date.now()/86400000);
const districtNames=['Pale Kilns','Mirror Yard','Lower Spindles','Stillwater','Flint Cut','Cistern Row','The Phosphors','Glass Weir','Half Light','Iron Orchard','North Loom','Silt Works'];
function codeFor(i,j){
 let h=(Math.imul(i,198491317)^Math.imul(j,6542989)^1327411)>>>0;
 h=Math.imul(h^(h>>>16),2246822507);return (h^(h>>>13))>>>0;
}
function district(i,j){return districtNames[codeFor(floor(i/3),floor(j/3))%districtNames.length]}
function address(i,j){return (i<0?-i+'W':i+'E')+' · '+(j<0?-j+'S':j+'N')}
function lot(i,j){
 const seed=codeFor(i,j),r=rng(seed);
 const w=13+r()*5,d=13+r()*5,h=5.6+Math.pow(r(),1.78)*23;
 return {x:66+(i+.5)*span,z:(j+.5)*span,w,d,h,seed,plaza:r()<.154};
}
function construct(i,j,day){
 const {x,z,w,d,h,seed,plaza}=lot(i,j),r=rng(seed^349),a=atelier();
 const X=x-span/2,Z=z-span/2,C=inks[seed%4],side=seed%3,skin=[clay,iron,rust,iron,coal][seed%5];
 if(plaza){
    const ht=6+r()*10;
    for(let dx of [-4,4])for(let dz of [-4,4]){
       a.box(x+dx,ht/2,z+dz,.21,ht,.21,iron);
       a.rail(x+dx,ht,z+dz,x-dx,ht,z+dz,.23,iron);
       a.rail(x+dx,ht,z+dz,x+dx,ht,z-dz,.23,iron);
    }
    a.harp(x,ht,z+4,8,0,seed,C);
    a.piece(x,.16,z,3.5,side,seed,10);
 }else{
    a.box(x,h/2,z,w,h,d,skin);
    a.box(x,h,z,w+.5,.44,d+.5,coal);
    const tower=4+9*r();
    a.box(x+1.2,h+tower*.5,z-1,3+w*r()*.47,tower,d*.53,iron);
    for(let side=0;side<4;side++){
       const flip=side%2,sign=side>1?1:-1,front=flip?d:w;
       function part(q,y,width,height,depth,ink,m=0,of=.05){
          if(flip)a.box(x+sign*(w/2+of),y,z+q,depth,height,width,ink,m,seed%143);
          else a.box(x+q,y,z+sign*(d/2+of),width,height,depth,ink,m,seed%143);
       }
       const skip=side===seed%4||r()<.23;
       part(0,3.42,front+.33,.26,.45,coal);
       for(let q of [-1,1])part(q*(front*.5-.3),h/2,.27,h,.38,iron);
       for(let k=4.95;k<h-.47;k+=2.96){
          if(skip&&k<10)continue;
          part(0,k,front-1.34,1.89,.13,coal);
          for(let n=-2;n<=2;n++){
             let lit=r()>.57;
             part(n*(front-1.4)*.19,k,2.05,1.29,.12,lit?scale(r()<.29?C:ochre,.12+r()*.43):iron,lit?1:0,.122);
          }
       }
       if(skip){
          const high=min(h-.77,9),mSeed=seed%857+side*19;
          a.mural(x+(flip?sign*(w/2+.36):0),high*.57,z+(flip?0:sign*(d/2+.36)),front*.78,high*.79,flip*pi/2,mSeed,C);
       }else{
          part(-2.08,1.55,4.24,3.11,.1,coal);
          part(-2.08,3.09,4.17,.077,.16,C,1,.24);
          for(let m=-3;m<=3;m++)part(m*.24+3,1.48,.093,.52+1.51*r(),.11,scale(C,.75),6,.147);
       }
    }
    if(r()<.73)a.piece(x,h+.1,z+.36*d,2.1,side,seed,8);
 }
 // Each new day contributes another independent plate, up to a week of
 // overlapping material, after which the oldest layer falls away.
 const nr=rng(seed^day);
 if(r()<.68||(!i&&!j))a.harp(X,6.6+r()*4,z,13.2,0,seed,C);
 if(r()<.48)a.harp(x,6.2+r()*3,Z,13,pi/2,seed+1,C);
 const tx=X+2.47,tz=Z+2.36;
 a.piece(tx,.15,tz,1.85,side,seed,6+seed%4);
 for(let k=0;k<7;k++){
    let t=rng((day-k)*275397^seed),angle=t()*tau,ht=2.11+t()*4;
    a.rail(tx+cos(angle)*1.3,.18,tz+sin(angle)*1.3,tx,ht,tz,.027,k===0?linen:C,k<3?5:0,seed%149);
 }
 if(nr()<.56)a.piece(x,.1,Z+2,1.28,(side+1)%3,seed^day,5);
 if(!i&&!j){for(let dx of [-3,3])a.box(66+dx,2.8,-3.55,.2,5.6,.2,iron);a.harp(66,5.64,-3.55,6,0,37,ice)}
 const m=a.done([[0,a.count(),x-66-21,-1,34-z-21,x-66+21,43,34-z+21]]);
 return m;
}
function northScene(draw,light){
 const cx=floor((player.x-66)/span),cz=floor(player.z/span),day=dayStamp();
 const near=new Set(),radius=compact?2:3;
 for(let i=cx-radius;i<=cx+radius;i++)for(let j=cz-radius;j<=cz+radius;j++){
    let key=[i,j,day].join('/');near.add(key);
    if(!wards.has(key)){
       wards.set(key,construct(i,j,day));G.dirty=true;
    }
    draw(wards.get(key));
    let seed=codeFor(i,j),x=66+i*span,z=j*span,phase=now*(.032+.004*(seed%6))+(seed%99);
    if(abs(i-cx)+abs(j-cz)<3){
       let d=(1-cos(phase))*12.3;
       draw(world.mesh['body'+(3+seed%6)],scene(x-.89,0,z+d),sin(phase)>0?0:pi,sin(d*4.6),1,false);
       if((seed%4===0||(!i&&!j))){
          let k=seed%3,at=scene(x-2.24,0,z+6.33);
          draw(world.mesh['site'+k],at);draw(world.mesh['maker'+k],at,0,sin(now*1.89+k),1,false);
          light(scene(x-1.46,1.33,z+6.65),makers[k].color);
       }
    }
 }
 for(let [key,m] of wards)if(!near.has(key)){m.dispose();wards.delete(key)}
}
