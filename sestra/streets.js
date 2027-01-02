'use strict';
const player={x:0,z:0,yaw:0,pose:0,dist:0},cat={x:.315,z:-1.319,yaw:0,dist:0,pose:0,delay:0,path:[],intent:null};
const places=[
 {name:'Tape Shop',x:8,z:3.5,room:1,detail:'Reels & felt'},
 {name:'Casting Hall',x:55,z:4.5,room:2,detail:'Pipe organ'},
 {name:'Glasshouse',x:11,z:48.5,room:3,detail:'Rain on glass'},
 {name:'The Creamery',x:95,z:46.5,room:4,detail:'Projection room'},
 ...makers.map((m,i)=>({name:m.name,x:m.x+.48,z:m.z-2.6,artist:i,detail:m.work})),
 {name:'North Arch',x:66,z:68,gate:true,detail:'Beyond the market'},
 {name:'Low Market',x:0,z:0,detail:'South entrance'}
];
const half=[0,4.65,5.85,5.45,3.3],depth=[0,8.6,11.3,10.6,12];
let yaw=0,pitch=-.181,person=0,third=true,moving=false,route=[],goal=null,rest=0,grid;
const distance=(v,b=player)=>hypot(v.x-b.x,v.z-b.z);
const rot=(a,b,k)=>a+wrap(b-a)*k;
function walkable(x,z,margin=.36){
 if(D.mode)return D.safe(x,z,margin);
 if(zone>=5)return indoorClear(x,z,margin);
 if(upper)return abs(x)<3.25&&z>.4&&z<5.7;
 if(zone){
   const h=half[zone],d=depth[zone];
   if(abs(x)>h-margin||z<margin||z>d-margin)return false;
   const things=zone===4?[[-1.4,6.55,.45,3.1],[1.4,6.55,.45,3.1],[-3.085,6.55,1.05,3.1],[-3.225,10.32,.76,1.6],[-2.14,3.79,1.24,.59],[2.26,3.35,1.26,.72]]:
    [[-2.14,4.52,.93,.78],[2.14,5.34,.93,.78],[0,d-1.38,3.15,.91],[-h+.65,2.38,1.25,1.65],[h-.68,3,1.31,2.06],[-h+1,d-1.01,1.32,1.31],[h-1.05,d-1,1.38,1.31]];
   return !things.some(([a,b,w,l])=>abs(x-a)<w/2+margin&&abs(z-b)<l/2+margin);
 }
 if(north){
   const l=lot(floor((x-66)/span),floor(z/span));
   return l.plaza||abs(x-l.x)>l.w/2+margin||abs(z-l.z)>l.d/2+margin;
 }
 if(abs(x+1.165)<.489+margin&&abs(z-2.05)<.38+margin)return false;
 if(x< -4.5||x>136.5||z< -4.5||z>71.3)return false;
 for(const [a,b,w,d] of world.blocks)if(abs(x-a)<w/2+margin&&abs(z-b)<d/2+margin)return false;
 for(const [a,b,k] of world.parked){
   let u=x-a,v=z-b;
   if(abs(u*cos(k)-v*sin(k))<1.17+margin&&abs(v*cos(k)+u*sin(k))<2.27+margin)return false;
 }
 return true;
}
function lineFree(a,b,m=.36){
 let n=Math.ceil(distance(a,b)*5);
 for(let i=1;i<=n;i++)if(!walkable(lerp(a.x,b.x,i/n),lerp(a.z,b.z,i/n),m))return false;
 return true;
}
// Half-metre routing in the founding city. The streamed wards use a moving
// metre grid so a trip's memory cost never depends on distance from home.
function streetGrid(){
 let d=north?1:2,w=north?181:285,h=north?181:155;
 let X=north?Math.round(player.x)-90:-5,Z=north?Math.round(player.z)-90:-5;
 let open=new Uint8Array(w*h);
 function spot(k){return {x:X+(k%w)/d,z:Z+floor(k/w)/d}}
 for(let j=1;j<h-1;j++)for(let i=1;i<w-1;i++)open[j*w+i]=+walkable(X+i/d,Z+j/d,.56);
 function nearest(a,start){
   let x=Math.round((a.x-X)*d),z=Math.round((a.z-Z)*d);
   let best=-1,score=Infinity;
   for(let rad=0;rad<=15;rad++){
      for(let j=max(1,z-rad);j<=min(z+rad,h-2);j++)for(let i=max(1,x-rad);i<=min(w-2,x+rad);i++){
         if(abs(j-z)!==rad&&abs(i-x)!==rad)continue;
         let k=j*w+i;if(!open[k])continue;
         let pt=spot(k),s=distance(a,pt);
         if(s<score&&(!start||lineFree(a,pt,.28))){best=k;score=s}
      }
      if(best>=0)return best;
   }
   return -1;
 }
 return function(a,b){
    if(lineFree(a,b,.42))return [b];
    let from=nearest(a,true),to=nearest(b,false);
    if(from<0||to<0)return [];
    const prev=new Int32Array(w*h),q=new Int32Array(w*h);
    let head=0,tail=0;q[tail++]=from;prev[from]=-1;
    const steps=[w,-w,1,-1,w+1,w-1,-w+1,-w-1];
    while(head<tail&&!prev[to]){
       let k=q[head++];
       for(let t of steps){
          let g=k+t;
          if(!open[g]||prev[g])continue;
          if(abs(t)!==1&&abs(t)!==w){
             let v=t>0?w:-w;
             if(!open[k+v]||!open[g-v])continue;
          }
          prev[g]=k;q[tail++]=g;
       }
    }
    if(!prev[to])return [];
    const raw=[];
    for(let i=to;i!==-1;i=prev[i])raw.push(spot(i));
    if(walkable(b.x,b.z,.4)&&lineFree(raw[0],b,.38))raw.unshift(b);
    let out=[],pos=a,idx=raw.length;
    while(idx){
       let far=idx-1;
       for(let j=idx-2;j>=0;j--){if(!lineFree(pos,raw[j],.4))break;far=j}
       pos=raw[far];out.push(pos);idx=far;
    }
    return out;
 };
}
function trip(a,b){
 if(!north&&!grid)grid=streetGrid();
 return (north?streetGrid():grid)(a,b);
}
function halt(){
 D.auto=false;
 tour=false;reverse=false;moving=false;route=[];goal=null;held.clear();disableTilt();
}
function backToStreet(){
 if(zone){
    const v=roomTarget;roomTarget=null;zone=0;ride=0;upper=benchSeat=false;floorNo=0;exhibit?.dispose();exhibit=null;placeAt(v.x,v.z,pi);
 }else if(north){
    north=false;G.dirty=true;
    for(let m of wards.values())m.dispose();
    wards.clear();placeAt(66,66,pi);
 }
}
function placeAt(x,z,a){
 halt();resetLens();yaw=a;pitch=zone?(zone===4?.17:zone===5?-.17:.026):-.181;
 Object.assign(player,{x,z,yaw:a,pose:0});resetCat();rest=0;
}
function enter(venue){
 halt();noteVisit(venue);closePanel();
 if(venue.van!==undefined){board(venue.van);return}
 if(venue.gate){
    north=true;G.dirty=true;placeAt(66,0,0);
    say('North of Low Market  ·  Pick another crossing on the map');
 }else if(venue.room){
    arrive(venue);
 }else if(venue.return){
    backToStreet();say('Low Market  ·  North Arch');
 }else{
    yaw=player.yaw=0;pitch=-.148;
    say(venue.name+(venue.detail?'  ·  '+venue.detail:''));
 }
}
function startTrip(v){
 if(D.mode)D.leave();
 halt();closePanel();resetLens();
 if(!dismount())return;
 if(zone||north&&!v.northern)backToStreet();
 if(v.return){say('Low Market  ·  North Arch');return}
 if(v.van!==undefined){
    if(person===2){person=0;identity();remember()}
    const side=exitPosition(v.van,.59);
    if(!side){say('No space at the doors. Reset van parking on the map.');return}
    v={...v,...side};
 }
 route=trip(player,v);
 if(!route.length){say('Choose another spot on the street');return}
 goal=v;rest=0;resetGuide();
}
function advance(dt,dx,dz,sprint){
 if(D.auto){D.pilot(dt);return}
 if(D.seat&&(dx||dz))D.sit();
 const p=player,X=p.x,Z=p.z;
 if(route.length){
    const pt=route[0],d=distance(pt),k=min(d,(tour?paces[pace]:north?5.7:4.45)*dt);
    if(d>.001){
       let a=atan2(pt.x-p.x,pt.z-p.z);
       yaw=rot(yaw,a,1-exp(-4.25*dt));pitch=lerp(pitch,-.172,1-exp(-2*dt));
       p.x+=sin(a)*k;p.z+=cos(a)*k;
    }
    if(d<=k+.001){
       p.x=pt.x;p.z=pt.z;route.shift();
       if(!route.length){if(tour)nextLeg();else enter(goal);return}
    }
 }else if(dx||dz){
   let speed=dt*(zone&&zone!==5?1.84:sprint?6:paces[pace])/max(1,hypot(dx,dz));
   const heading=orbit??yaw;
   let mx=(dx*cos(heading)+dz*sin(heading))*speed,mz=(dz*cos(heading)-dx*sin(heading))*speed;
   if(walkable(p.x+mx,p.z))p.x+=mx;
   if(walkable(p.x,p.z+mz))p.z+=mz;
 }
 const traveled=hypot(p.x-X,p.z-Z);
 if(traveled>.00001){
   p.yaw=rot(p.yaw,atan2(p.x-X,p.z-Z),1-exp(-14*dt));p.dist+=traveled;rest=0;
 }else rest+=dt;
 p.pose=lerp(p.pose,traveled>.00001?sin(p.dist*4.22):0,1-exp(-26*dt));
 if(!zone){
    if(D.mode){if(person!==2)followCat(dt,traveled);return}
    if(!north&&p.z>=69&&abs(p.x-66)<1.46&&p.z>Z){enter(places[7]);return}
    if(!north)for(let v of places)if(distance(v)<1.98)noteVisit(v);
    if(person!==2)followCat(dt,traveled);
 }
}
function resetGuide(){cat.path=[];cat.intent=null;cat.delay=0;cat.retry=0}
// Leave the outside tracks for the dogs. The cat can still break away to guide.
function catPlace(speed=0){
 const a=player.yaw,pack=Dogs.walking();
 const fold=pack?Dogs.fold():0;
 const x=pack?.315+.116*fold:.87,b=pack?1.319+.468*fold-min(.686,speed*.132):.69;
 return {x:player.x+x*cos(a)-b*sin(a),z:player.z-x*sin(a)-b*cos(a)};
}
function resetCat(){
 resetGuide();
 let a=player.yaw;
 Object.assign(cat,catPlace());
 if(!walkable(cat.x,cat.z,.19)){cat.x=player.x;cat.z=player.z}
 cat.yaw=a;cat.pose=0;
}
function followCat(dt,walked){
 let p=player,c=cat,d=distance(c),a=p.yaw;
 if(!D.mode&&!north&&!c.intent&&rest>15&&!goal&&!moving&&d<4){
    let choices=places.slice(0,8).filter(v=>distance(v)>5).sort((a,b)=>(seen.has(a.name)-seen.has(b.name))*300+distance(a)-distance(b));
    for(const v of choices){
       const path=trip(c,v);
       if(path.length){c.path=path;c.intent=v;c.delay=0;break}
    }
    if(!c.intent)rest=0;
 }
 if(c.intent){
   if(distance(c.intent)<2.3||goal||d>11&&walked||c.delay>11){
      resetGuide();rest=0;
   }else if(d>5.7||!c.path.length){
      c.delay+=dt;c.pose*=exp(-10*dt);c.yaw=rot(c.yaw,atan2(p.x-c.x,p.z-c.z),1-exp(-3.8*dt));return;
   }else c.delay=0;
 }
 let target=catPlace(walked/max(dt,.001));
 if(!walkable(target.x,target.z,.21))target=p;
 c.retry-=dt;
 if(!c.intent&&c.retry<=0){
    c.retry=.42;
    if(lineFree(c,target,.18))c.path=[];
    else if(D.mode){if(d>4.2){resetCat();return}}
    else if(!north||d>2)c.path=trip(c,p);
 }
 if(c.path.length)target=c.path[0];
 let gap=distance(c,target);
 if(gap<.11&&c.path.length)c.path.shift();
 if(gap<.105||(!c.path.length&&!c.intent&&target===p&&gap<.61)){c.pose*=exp(-11*dt);return}
 let h=atan2(target.x-c.x,target.z-c.z),k=min(gap,dt*(c.intent?2.37:c.path.length?4.92:min(7.36,6.4*gap)));
 const tx=c.x+sin(h)*k,tz=c.z+cos(h)*k;
 if(walkable(tx,tz,.15)){c.x=tx;c.z=tz;c.dist+=k}else c.retry=min(c.retry,.15);
 c.pose=lerp(c.pose,sin(c.dist*7.66),1-exp(-26*dt));
 c.yaw=rot(c.yaw,h,1-exp(-10*dt));
}
function camera(){
 const p=player,wide=canvas.clientWidth/canvas.clientHeight;
 const lens=clamp(.585*max(1,1.1/Math.pow(wide,.47)),.585,.88);
 if(D.seat)return {eye:scene(player.x,1.16,player.z),yaw,pitch,lens,show:false};
 if(zone)return roomCamera(lens);
 if(car!==null)return vanCamera(lens);
 const catView=person===2;
 const angle=yaw;
 // A wide viewport has less ground below the walker. Include the cat's
 // trailing feet without changing portrait, first person or close-up views.
 const group=started&&third&&!closeup&&!catView&&Dogs.walking()?clamp((wide-.77)*3.3,0,1):0;
 let b=third?(closeup?(catView?1.08:1.535):catView?2.13:3.71+.354*group)*zoom:0;
 const focus=closeup?(catView?.36:person?1.825:1.761):catView?.43:1.375-.249*group;
 const first=catView?.445:1.67;
 if(third){
    for(let t=.1;t<b;t+=.066)if(!walkable(p.x-t*sin(angle),p.z-t*cos(angle),.09)){b=max(.03,t-.09);break}
 }
 let k=clamp((b-.3)/.69,0,1);
 let h=max(.19,lerp(first,focus,k)-b*Math.tan(pitch));
 const eye=scene(p.x-b*sin(angle),h,p.z-b*cos(angle));
 return {eye,yaw:angle,pitch,lens:closeup?clamp(.435/max(.535,wide),.413,.748):lens,show:b>(catView?.36:.52)};
}
function populate(draw,glow,light,cam){
 if(zone){roomScene(draw,glow,light,cam);return}
 if(D.mode)D.art.render(draw,glow,light,cam);
 else if(north)northScene(draw,light);
 else{
    draw(world.mesh.market);draw(marketWorks);residentWorks(draw,glow,light);mobileScene(draw,glow,light,cam);
    world.paths.forEach(([x,z,dx,dz,k],i)=>{
       let len=hypot(dx,dz),period=len/(1.04+.104*(i%5)),half=period+3.85+(i%4);
       let t=(now+k*2*half)%(2*half),out=t<half,q=t%half,v=min(q/period,1),pos=out?v:1-v;
       let X=x+dx*pos,Z=z+dz*pos;
       for(let [a,b,f] of world.parked){
          const u=abs(cos(f)),v=abs(sin(f)),w=1.17*u+2.27*v,d=1.17*v+2.27*u;
          const side=dx?Z-b:X-a,near=(dx?d:w)+.46-abs(side);
          if(near<=0)continue;
          const t=clamp(1-(abs(dx?X-a:Z-b)-(dx?w:d)-.42)/2.1,0,1);
          const shift=(side<0?-1:1)*near*t*t*(3-2*t);
          if(dx)Z+=shift;else X+=shift;
       }
       audience[i].x=X;audience[i].z=Z;
       let offset=scene(X,0,Z);
       if(cam.encounter&&Z<9)return;
       if(hypot(X-player.x,Z-player.z)>(compact?36:62)||hypot(offset[0]-cam.eye[0],offset[2]-cam.eye[2])<.77)return;
       const dir=atan2(dx,dz)+(out?0:pi),idle=q>period;
       let look=dir;
       if(idle){
          let m=makers.reduce((a,b)=>distance(a,{x:X,z:Z})<distance(b,{x:X,z:Z})?a:b);
          look=rot(dir,atan2(m.x-X,m.z-Z),min(1,(q-period)*2));
       }
       draw(world.mesh['body'+(3+i%6)],offset,look,idle?0:sin(len*pos*4.78)*(out?1:-1),1,false);
    });
 }
 if(car!==null||cam.encounter)return;
 if(cam.show){
   const here=scene(player.x,0,player.z);
   draw(world.mesh['body'+person],here,player.yaw,player.pose,1,false);
   if(person<2)draw(portraits[person].mesh,here,player.yaw,0,1,false);
 }
 if(person===2||D.seat)return;
 if(distance(cat)<28){
    draw(world.mesh.body2,scene(cat.x,0,cat.z),cat.yaw,cat.pose,1,false);
    if(cat.intent)glow(scene(cat.x,.49,cat.z),.094,ochre);
 }
}
