'use strict';
// The score is in seconds. X is the lane, Z is time, Y separates overlaps.
// The terminal positions and wet amounts come from the two saved pedalboards.
const D = (()=>{
 const {cards:rows,sources,env,chains}=distanceScore;
 const len=318, meter=.78, origin=66;
 const rms=sources.map(([,q])=>Array.from(atob(q),v=>v.charCodeAt(0)/320));
 const palette=[[1,.49,.146],[.245,.92,.78],[.35,.61,1],[1,.215,.39],[.72,.4,1],[.77,.92,.99]];
 const channels=['24','03','HR 37','HR 38','HR 39','Main'];
 const hex=['#ffbd70','#93ecdd','#79b5f9','#fc859b','#c393f8','#e7e6cf'];
 const state={mode:0,t:220,playing:false,auto:false,seat:false,trace:0,active:0,levels:[0,0,0,0,0,0],blend:0,
  len,meter,origin,hex,channels,palette,sources,home:null,preview:false,
  title:['Low Market','Before The Distance','FX underground','Sanctuary'],scrub:false};
 const events=[];
 for(const [j,[name,ref,lane,start,dur,tune,gain,pan,fi,fo,...send]] of rows.entries()){
   const id=j+1,end=start+dur,side=lane<6?-1:1;
   const x=origin+side*(5.6+5.25*(side<0?5-lane:lane-6));
   const z0=start*meter,z1=min(end,len)*meter;
   const tier=events.filter(e=>e.lane===lane&&e.start<end&&e.end>start).reduce((k,e)=>max(k,e.tier+1),0);
   const z=lerp(z0,z1,.52),h=4.5+7.5*sqrt(gain)+1.6*sin(ref*7.1);
   const half=min((z1-z0)*.44,5.1+dur*.034);
   events.push({id,name,ref,lane,start,dur,end,tune,gain,pan,fi,fo,send,x,z,z0,z1,side,h,half,tier,base:tier*(h+1.2),
     speed:2**(tune/12),bus:send[1]?1:0,amp:0,level:0});
 }
 const units=[];
 function machine(name,b,x,z,detail,kind=name,full=name){
   units.push({i:units.length,name,b,x:x+origin,z,detail,kind,full});
 }
 const names=['LFO','Shimmer','Delay','Slammer','Reverb','Shimmer','Grain','Distortion'];
 for(let b=0,j=0;b<2;b++)chains[b].forEach(([name,wet,gain],i)=>{
   const short=names[j++];
   machine(short,b,b?4.7:-4.7,7+i*(b?16:8),wet+'% mix  ·  '+gain+' dB',short,name);
 });
 machine('Comp 15',5,-4.7,48,'20∶1  ·  −21.8 dB  ·  5 ms / 380 ms','Comp','Compressor 15');
 machine('Main',5,4.7,53,'Compressor 15 → Main → EQ');
 machine('EQ',5,-4.7,58,'5 bands  ·  30.4 Hz high-pass','EQ','Master EQ');
 machine('Limiter',5,4.7,63,'78% to main speakers');
 machine('Output',5,0,71,'Stereo  ·  pair 1','Output','Main speakers');
 machine('Focus',2,-7.5,-5,'Held Light  ·  130%');
 machine('Pulse',3,0,-9,'Fault Lines  ·  170%');
 machine('Media',4,7.5,-5,'Recollection  ·  180%');
 const stamp=t=>floor(t/60)+':'+String(floor(t%60)).padStart(2,'0');
 function flow(){
   const {t,trace,levels}=state;
   levels.fill(0);state.active=0;
   const k=t*256/600,l=floor(k),vol=lerp(env[l],env[l+1],k-l);
   const fade=clamp((len-t)/18,0,1),tail=fade*fade*(3-2*fade);
   for(const e of events){
      const dt=t-e.start,raw=dt*44100*e.speed,n=sources[e.ref][0];
      e.amp=e.level=0;
      if(dt<0||dt>=e.dur||t>=len||(trace&&trace!==e.id))continue;
      const data=rms[e.ref],q=(raw<n?raw:1543+(raw-n)%(n-1543))/n*data.length,j=floor(q);
      const v=lerp(data[j],data[(j+1)%data.length],q-j);
      e.amp=min(1,dt/(e.fi||.01),(e.dur-dt)/(e.fo||.01))*e.gain*vol*tail;
      const a=e.amp*v*sqrt(1-abs(e.pan)*.5);
      e.level=min(1,(9*a)**.37);
      for(let i=0;i<5;i++)levels[i]+=(e.send[i]*a)**2;
      state.active++;
   }
   levels[5]=levels[0]+levels[1];
   for(let i=0;i<6;i++)levels[i]=min(1,(sqrt(levels[i])*9)**.37);
 }
 function safe(x,z,r){
   const dx=abs(x-origin);
   if(state.mode===3)return dx<10.9-r&&abs(z)<10.9-r&&dx+abs(z)<15.45-1.42*r&&
     !(abs(dx-3.25)<2.1+r&&abs(z+2.8)<.38+r);
   if(state.mode===2)return dx<11.56-r&&z> -12.5+r&&z<74.8-r&&
     !units.some(m=>abs(x-m.x)<(m.kind==='Output'?3.2:1.95)+r&&abs(z-m.z)<1.88+r);
   return dx<34.9-r&&z> -9+r&&z<len*meter+7-r&&
    !events.some(e=>!e.tier&&abs(e.x-x)<1.91+r&&abs(e.z-z)<e.half+r);
 }
 function closest(){
   let best=null,near=Infinity;
   if(state.mode===3)return null;
   for(const v of state.mode===2?units:events){
     const d=state.mode===2?distance(v):hypot(player.x-v.x,max(0,abs(player.z-v.z)-v.half),v.base*.2);
     if(d<near){near=d;best=v}
   }
   return best;
 }
 const legOrder=[0,1,2,3,4,8,9,10,11,12,7,6,5,15,14,13];
 function startAuto(){
   const m=state.mode;
   if(state.auto){halt();return}
   halt();resetLens();
   if(m===3){state.sit();return}
   if(m===1){placeAt(66,meter*state.t,0);pitch=-.073}
   else {placeAt(66,-1,0);state.leg=0;state.wait=0;pitch=-.06}
   state.auto=true;state.sound.play(true);dirty=true;
 }
 function pilot(dt){
   const p=player,ox=p.x,oz=p.z;
   if(state.mode===1){
     p.z=state.t*meter;
     if(abs(oz-p.z)>3)resetCat();
   }else{
     const v=units[legOrder[state.leg]],leg=state.leg,target=leg===9?65.35:leg===10?43:leg===13?-1.1:leg===14?-4.85:leg===15?-1.1:v.z-2.35;
     const dir=target-p.z;
     const stop=abs(dir)<.05;
     const turn=stop||abs(dir)<4?atan2(v.x-p.x,v.z-p.z)-(third?.31:0):dir<0?pi:0;
     yaw=rot(yaw,turn,1-exp(-1.86*dt));pitch=lerp(pitch,-.045,1-exp(-dt));
     if(!stop)p.z+=clamp(dir,-dt*3.05,dt*3.05);
     else if((state.wait+=dt)>3.6){
        state.leg++;state.wait=0;
        if(state.leg===legOrder.length){state.auto=false;state.go(3);return}
     }
   }
   const d=hypot(p.x-ox,p.z-oz);
   p.yaw=rot(p.yaw,state.mode===1?0:yaw,1-exp(-7*dt));p.dist+=d;
   p.pose=lerp(p.pose,d>1e-5?sin(4.22*p.dist):0,1-exp(-22*dt));
   if(person!==2)followCat(dt,d);
 }
 function pulses(q){
   for(const e of events)q[e.id]=e.level;
   for(let i=0;i<6;i++)q[50+i]=state.levels[i];
 }
 Object.assign(state,{events,units,legOrder,stamp,flow,pulses,safe,closest,startAuto,pilot});
 flow();return state;
})();
