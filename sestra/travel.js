'use strict';
// City coordinates match the desktop walker and the native building plans.
let car=null,speed=0,steer=0,braking=false,carOrbit=0,swipe=0,reverse=false,walkingView=true;
let floorNo=0,boatZ=16,ride=0,rideFrom=0,benchSeat=false,upper=false,roomTarget=null;
let tour=false,leg=0,pace=1,lastStall=0,inspection=0,detailMap=false;
const cabNames=['Market van','Canal van','South van'],colors=['Copper','Patina','Mulberry'];
const paceLabels=['Slow','Walk','Jog','Run'],paces=[1.15,2.91,4.2,6];
const galleries=['Bell Loft','Rain Archive','The Long Thread','Ash Exchange','Dry Dock','Listening House'];
const promenade=[[0,6],[0,23],[22,23],[22,1],[66,1],[66,67],[0,67],[0,45],[22,45],[22,23],[0,23],[0,1]];
const halls=[],cabins=[],figures=[],parkedStart=[];
const river={name:'Bell Quay',x:121,z:4.5,room:5,detail:'Night ferry'};
function setupTravel(){
 for(const [i,n] of [7,30,6,29,28,37].entries()){
    const [x,z,w,d]=world.blocks[n];
    halls.push({x,z:z-d/2-1.5,room:6+i,name:galleries[i],detail:'Two floors  ·  Lift at the far door',w,d});
    half[6+i]=w/2;depth[6+i]=d;
 }
 half[5]=18;depth[5]=46;
 world.parked.forEach((t,i)=>{parkedStart.push(t.slice());cabins.push({name:cabNames[i],van:i,detail:colors[i]})});
 for(let i=0;i<3;i++){
    const a=atelier();
    // A silhouette inside a lit bay, in local metres.
    a.box(66,.93,34,.39,.65,.19,coal);a.box(66,1.41,34,.24,.29,.21,coal);
    a.rail(66-.14,1.17,34,66-.36,.91,34,.118);
    a.rail(66+.14,1.17,34,66+.37,1.03,34,.118);
    a.rail(66+.37,1.03,34,66+.5,1.14+i*.16,34,.082);
    a.rail(66-.36,.91,34,66-.41,1.03+i*.08,34,.098);
    a.halo(66+.48,1.14+i*.16,34,.029,ochre);figures.push(a.done());
 }
}
function roomFor(n){return n===5?river:n>=6?halls[n-6]:places[n-1]}
function roomTitle(){return zone>=6?roomTarget.name+(floorNo?' · Upper':' · Ground'):zone===5&&ride?'Night Ferry':roomTarget?.name||''}
function vanGap(i,p=player){
 const [x,z,a]=world.parked[i],X=p.x-x,Z=p.z-z;
 return hypot(max(0,abs(X*cos(a)-Z*sin(a))-1.17),max(0,abs(X*sin(a)+Z*cos(a))-2.27));
}
function nearCar(){
 if(north||zone||person===2)return -1;
 return world.parked.findIndex((v,j)=>vanGap(j)<1.85);
}
function exitPosition(i,m=.43){
 const [x,z,a]=world.parked[i];
 for(let side of [-1,1])for(let f of [.78,0,-1,1.66,-1.66]){
   let X=x+cos(a)*side*1.93+sin(a)*f,Z=z-sin(a)*side*1.93+cos(a)*f;
   if(walkable(X,Z,m))return {x:X,z:Z};
 }
 for(let f of [3.12,-3.12]){
   let X=x+sin(a)*f,Z=z+cos(a)*f;if(walkable(X,Z,m))return {x:X,z:Z};
 }
 return null;
}
function board(i){
 if(car!==null||zone||north)return;
 if(person===2){say('Switch to Sasna or Zoya to drive');return}
 halt();resetLens();walkingView=third;third=true;car=i;
 speed=steer=swipe=carOrbit=0;reverse=braking=false;
 const [x,z,a]=world.parked[i];Object.assign(player,{x,z,yaw:a});yaw=a;pitch=-.21;
 grid=null;resetGuide();prevSpot='';
 say(cabNames[i]+'  ·  '+(touch?'Tap Drive, then drag to steer.':'W / S to drive  ·  A / D to steer  ·  Shift to brake'));
}
function dismount(force=false){
 if(car===null)return true;
 if(!force&&abs(speed)>.25){brake();say('Braking  ·  Get out once still');return false}
 const at=exitPosition(car);
 if(!at&&!force){say('Pull into an open area to get out');return false}
 const a=player.yaw;
 car=null;speed=steer=swipe=carOrbit=0;reverse=braking=false;third=walkingView;prevSpot='';
 placeAt(at?.x??0,at?.z??0,a);return true;
}
function brake(){held.clear();braking=true;moving=reverse=false;disableTilt()}
function vanFits(X,Z,a){
 const s=sin(a),c=cos(a),w=1.17,d=2.27;
 let u=w*abs(c)+d*abs(s),v=w*abs(s)+d*abs(c);
 if(X-u< -4.8||X+u>136.85||Z-v< -4.8||Z+v>71.64)return false;
 for(const [x,z,W,D] of world.blocks){
    if(abs(x-X)>=W/2+u||abs(z-Z)>=D/2+v)continue;
    if(abs((x-X)*c-(z-Z)*s)<w+abs(c)*W/2+abs(s)*D/2&&abs((x-X)*s+(z-Z)*c)<d+abs(s)*W/2+abs(c)*D/2)return false;
 }
 for(let k=0;k<3;k++)if(k!==car){
    let [x,z,b]=world.parked[k],clear=false,cs=abs(cos(b-a)),sn=abs(sin(b-a));
    for(let f of [a,b]){
       let dx=x-X,dz=z-Z;
       if(abs(dx*cos(f)-dz*sin(f))>=w*(1+cs)+d*sn||abs(dx*sin(f)+dz*cos(f))>=d*(1+cs)+w*sn)clear=true;
    }
    if(!clear)return false;
 }
 return true;
}
function drive(dt,fwd,turn,shift){
 const v=world.parked[car];let [x,z,a]=v;
 const approach=(a,b,d)=>a+clamp(b-a,-d,d);
 if(reverse)fwd=-1;
 const slowing=braking||shift;
 let wanted=slowing?0:clamp(fwd,-1,1)*(fwd<0?4.5:10);
 speed=approach(speed,wanted,dt*(slowing?13:fwd*speed<0?9:fwd?5.1:3.3));
 if(abs(speed)<.001)braking=false;
 steer=approach(steer,clamp(turn+swipe,-1,1),dt*4.7);
 if(!drag)swipe*=exp(-7*dt);
 const ds=speed*dt,da=ds*steer*(.358-.009*abs(speed)),X=x+ds*sin(a+da/2),Z=z+ds*cos(a+da/2);
 if(abs(ds)>.00001){
    if(vanFits(X,Z,a+da)){v[0]=X;v[1]=Z;v[2]=wrap(a+da);grid=null}
    else{speed=0;moving=reverse=false;if(now>lastStall+2){lastStall=now;say('Blocked  ·  Brake or reverse',1400)}}
 }
 if(abs(speed)>.04)carOrbit*=exp(-3.6*dt);
 yaw=v[2]+carOrbit;Object.assign(player,{x:v[0],z:v[1],yaw:v[2]});
}
function vanCamera(lens){
 let [x,z,a]=world.parked[car],b=max(4.15,(6.55+clamp((.95-canvas.clientWidth/canvas.clientHeight)*4.3,0,2.23))*zoom);
 if(!third)return {eye:scene(x+.5*sin(a),1.795,z+.5*cos(a)),yaw:a+carOrbit,pitch:clamp(pitch+.14,-.8,.7),lens:max(.67,lens),show:false};
 // Cut the boom short at walls, clearing the roof if the van backs into a corner.
 for(let t=2.65;t<b;t+=.21){
    const X=x-sin(yaw)*t,Z=z-cos(yaw)*t;
    if(world.blocks.some(([u,v,w,d,H])=>H>2&&abs(u-X)<w/2+.08&&abs(v-Z)<d/2+.08)){b=max(2.61,t-.27);break}
 }
 let h=max(3.58+max(0,6.7-b)*.43,2.09-b*Math.tan(pitch));
 return {eye:scene(x-b*sin(yaw),h,z-b*cos(yaw)),yaw,pitch:min(pitch,atan2(2.24-h,b)),lens:max(lens,.65,clamp(1.87/(max(2.75,b-2.13)*canvas.clientWidth/canvas.clientHeight),.65,1.13)),show:true};
}
function mobileScene(draw,glow,light,cam){
 world.parked.forEach(([x,z,a],j)=>{
   if(car===j&&!third)return;
   const here=scene(x,0,z);draw(world.mesh['rig'+j],here,a,0,1,false);
   if(car===j){
     for(let side of [-1,1]){
       const lamp=(u,y,v)=>scene(x+u*cos(a)+v*sin(a),y,z-u*sin(a)+v*cos(a));
       glow(lamp(side*.79,1.02,2.25),.23,linen);
       glow(lamp(side*.94,.89,-2.28),braking||abs(speed)<.1?.31:.17,speed<0?linen:brick);
       light(lamp(side*.81,.65,3.55),scale(ochre,1.72));
     }
   }
 });
 for(let [x,y,z,ux,uy,uz,vx,vy,vz,R,g,b,w,h,seed] of world.bays){
   const a=cam.eye[0]-x,c=cam.eye[2]-z;
   if(a*vx+c*vz<=0||a*a+c*c>(compact?600:1300)||seed%4===0)continue;
   let turn=sin(now*.41+seed)*.14;
   draw(figures[floor(now*.76+seed)%3],[x+turn*ux,y-h*.37,z+turn*uz],atan2(vx,-vz),0,.93,false);
 }
 showRelics(draw,glow);drawGlass(draw,glow);
}
function arrive(v){
 roomTarget=v;floorNo=0;upper=benchSeat=false;inspection=0;ride=0;boatZ=16;
 zone=v.room;buildInside();
 placeAt(0,zone===5?11.4:1.05,0);say(v.name+'  ·  '+v.detail);
}
function indoorClear(x,z,r){
 if(zone===5){
    if(z<.38||z>45.64||abs(x)>17.72)return false;
    if(z>13.72&&z<32.28&&(x<14.65||x>17.22))return false;
    if(z>11.32&&z<14.18&&x> -4.93&&x< -2.02)return false;
    let a=abs(x),d=min(abs(z-7),abs(z-39));
    if(d<4.5&&a>5.08&&a<13.81){
       if(d>3.88||a>13.16||a<5.74&&d>1.52)return false;
       if(z<14&&(x<0&&a>9.55&&a<12.06&&d<2.11||x>0&&hypot(x-10.7,d)<1.98))return false;
       if(z>32&&(x>0&&(a>9.33&&a<12.30&&d<2.65||a>12.44)||x<0&&a>12.41))return false;
    }
    return true;
 }
 const {w,d}=roomTarget;
 return abs(x)<=w/2-.17-r&&abs(z-d/2)<=d/2-.17-r&&
    (abs(z-d/2)>=r+.12||abs(x)<1.32-r)&&hypot(abs(x)-w*.247,abs(z-d/2)-d*.227)>=.73+r;
}
let exhibit=null;
function buildInside(){
 exhibit?.dispose();exhibit=null;
 if(zone<5)return;
 const a=atelier();
 if(zone===5){
    a.mural(66-13.25,1.86,34+39,5.3,2.5,pi/2,34+inspection,ochre);
    a.mural(66-13.25,1.86,34+7,4.8,2.45,pi/2,67+inspection,ice);
 }else{
    const {w,d}=roomTarget;
    for(let k=0;k<8;k++){
       let x=w*.247*(k%2?1:-1),z=d*(k%4<2?.273:.727),id=zone*8+k,f=k<4?0:1;
       a.piece(66+x,.82+f*3.34,34+z,.63+(id%4)*.088,id%3,dayStamp()+id*734,6);
    }
    a.mural(66,4.97,34.41,min(6,w*.55),2.46,0,zone*7,inks[zone%4]);
    // Neighbouring facades seen across the light well through both tiers.
    for(let j of [-1,1]){
       const sx=66+j*(w/2+9);
       for(let k=-2;k<=2;k++){
         let sz=34+d/2+k*8;
         a.box(sx,5.3,sz,4,13,7.6,k%2?iron:clay);
         for(let level=0;level<4;level++)for(let n=-1;n<=1;n++)
           a.box(sx-j*2.08,level*2.76+1.12,sz+n*2,.1,1.48,1.35,(zone+k+n+level)%3?coal:scale(ochre,.63),1);
       }
    }
 }
 exhibit=a.done();
}
function roomScene(draw,glow,light,cam){
 if(zone===5){
    draw(world.mesh.quay);draw(world.mesh.ferry,[0,.037*sin(now*1.66),-boatZ],0,0,1,false);
    light([0,1.34,23-boatZ],ochre);
    if(cam.show){
       let here=[player.x,.42,23-player.z];
       draw(world.mesh['body'+person],here,player.yaw,player.pose,1,false);
       if(person<2)draw(portraits[person].mesh,here,player.yaw,0,1,false);
    }
    draw(exhibit,[0,.42,23]);
 }else if(zone>=6){
    draw(world.mesh['loft'+(zone-6)]);draw(exhibit);draw(reelMesh,[0,3.34,-.95],pi);
    for(let k=0;k<4;k++){
       let x=roomTarget.w*.247*(k%2?1:-1),z=roomTarget.d*(k<2?.273:.727);
       const a=(zone*8+floorNo*4+k)%3;
       light([x,1.49+floorNo*3.34,-z],scale(makers[a].color,1.25+.51*sin(now*.84+k)));
    }
 }
 else draw(world.mesh['room'+zone]);
}
function roomCamera(lens){
 if(zone===5){
    let d=third&&!ride?3.13*zoom:0;
    for(let t=.2;t<d;t+=.12)if(!indoorClear(player.x-t*sin(yaw),player.z-t*cos(yaw),.18)){d=t-.18;break}
    if(d<.6)d=0;
    let eye=[player.x-d*sin(yaw),.42+(person===2?.54:1.61)+d*.221,23-player.z+d*cos(yaw)];
    return {eye,yaw,pitch,lens:max(lens,.61),show:d>.61};
 }
 if(upper)return {eye:[player.x,7.363,-player.z],yaw,pitch,lens:max(lens,.68),show:false};
 return {eye:[player.x,(benchSeat?1.12:person===2?.55:1.64)+3.34*floorNo,-player.z],yaw,pitch,lens:max(lens,.65),show:false};
}
function ferryHere(){
 return zone===5&&abs(player.x)<2.57&&((player.z>9.81&&player.z<14)||(player.z>32&&player.z<35.63));
}
function useFerry(){
 halt();rideFrom=player.z<20?16:30;boatZ=rideFrom;ride=.001;player.x=0;player.z=boatZ;
 yaw=rideFrom===16?0:pi;pitch=-.16;
}
function sail(dt){
 ride+=dt;let t=min(1,ride/11.8);
 boatZ=lerp(rideFrom,46-rideFrom,t*t*(3-2*t));player.z=boatZ;
 if(t>=1){
    ride=0;player.z=boatZ>20?33.52:12.5;say(boatZ>20?'North landing  ·  Gallery to the left':'South landing  ·  Press to the right');
 }
}
function liftHere(){return zone>=6&&abs(player.x)<2.24&&player.z>roomTarget.d-2.62}
function lift(){
 if(!liftHere()){say('Walk through the central opening to the far door');return}
 halt();floorNo=1-floorNo;yaw=pi;pitch=-.1;player.yaw=yaw;
 say(floorNo?'Upper gallery  ·  A composition waits at the far wall':'Ground gallery');
}
function creamery(mode){
 if(zone!==4)return;
 halt();const next=mode==='rail'?!upper:!benchSeat;
 upper=next&&mode==='rail';benchSeat=next&&mode==='seat';
 yaw=0;pitch=upper?-.568:benchSeat?.27:.165;
 if(upper){player.x=0;player.z=5.67}
 if(benchSeat){player.x=0;player.z=4.15}
 say(upper?'Upper rail':benchSeat?'Listening seat':'Floor');
}
function loopWalk(){
 if(tour){halt();closePanel();return}
 parkAll();leg=0;tour=true;nextLeg();say('Continuous walk  ·  Stop or steer to take over');
}
function nextLeg(){
 for(let t=0;t<promenade.length;t++){
    const [x,z]=promenade[leg];leg=(leg+1)%promenade.length;
    const g={x,z,name:'City walk'};
    if(distance(g)<.35)continue;
    route=trip(player,g);
    if(route.length){goal=g;return}
 }
 halt();say('No clear street ahead');
}
function home(){
 closePanel();dismount(true);backToStreet();placeAt(0,0,0);say('Low Market  ·  South entrance');
}
function parkAll(){
 home();world.parked=parkedStart.map(v=>v.slice());grid=null;resetCat();say('Vans returned to the original stops');
}
function choosePace(){pace=(pace+1)%paces.length;label($('pace'),'Pace · '+paceLabels[pace]);remember()}
