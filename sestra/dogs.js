'use strict';
// The dogs live in street coordinates, as do their sound sources.
// Only the selected walk setting persists. The "tape" is an in-memory catch.
const Dogs=(()=>{
 const invited=location.hash==='#dogs'||(window.dogsBundle&&!location.hash);
 let tex=[],foley=null,audioReady=null,clips,mesh=null,lights=[],built=-1,live=null,session=null;
 let record=null,voices=[],cooldown=16,counter=0,nearLast=false,clock=0,choice=0,lastArea='',lastX=999,lastZ=999;
 const sisters=[{side:-1,kind:1},{side:1,kind:2}],origin={x:-1.165,z:2.05};
 const choices=['Walk with both','Walk with Pasha','Walk with Olga','Walk without dogs'];
 const plaza=()=>!zone&&!north&&car===null&&!D.mode;
 const here=()=>plaza()&&distance(origin)<4.5;
 const available=()=>!zone&&car===null&&D.mode<=1;
 const deployed=()=>started&&available()&&!!tex.length;
 const onMarket=()=>plaza()&&distance(origin)<19;
 const didLoad=()=>tex.length===2;
 async function load(){
   async function art(name){
     const img=new Image();img.src=D.asset(name+'.webp');await img.decode();
     const t=gl.createTexture();gl.activeTexture(gl.TEXTURE0);gl.bindTexture(gl.TEXTURE_2D,t);
     gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,img);
     gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);
     gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);
     gl.generateMipmap(gl.TEXTURE_2D);return t;
   }
   try{tex=await Promise.all(['pair','scouts'].map(art))}catch(error){console.warn('Companion textures',error)}
   try{let response=await fetch(D.asset('tag.mp3'));if(response.ok)foley=await response.arrayBuffer()}catch{}
 }
 function decode(){
   if(!field||!foley||audioReady)return;
   const ctx=field.ctx;
   audioReady=ctx.decodeAudioData(foley.slice(0)).then(f=>{
     const sr=f.sampleRate;const samples=f.getChannelData(0);
     function slice(a,b){
       const from=Math.round(a*sr),n=Math.round((b-a)*sr),clip=ctx.createBuffer(1,n,sr);
       clip.getChannelData(0).set(samples.subarray(from,from+n));return clip;
     }
     clips={dry:slice(0,3),tags:slice(3,4.6),clack:slice(4.6,5.04),reel:slice(5.04,6.55)};
   }).catch(error=>console.warn('Tape sound',error));
 }
 function play(buf,gain,pan=0,rate=1,delay=0){
   if(!buf||!field||muted||solo||D.mode)return;
   const {ctx,bus,echo}=field,o=ctx.createBufferSource(),g=ctx.createGain(),p=ctx.createStereoPanner();
   o.buffer=buf;o.playbackRate.value=rate;g.gain.value=gain;p.pan.value=pan;
   o.connect(g);g.connect(p);p.connect(bus);p.connect(echo);
   o.onended=()=>{voices=voices.filter(v=>v!==o);o.disconnect();p.disconnect();g.disconnect()};
   voices.push(o);o.start(ctx.currentTime+delay);return p;
 }
 function stop(){for(let o of voices){try{o.stop()}catch{}}voices=[]}
 // Sound moves more slowly here so the pitch bend of a dog at a gallop is perceptible.
 function capture(path,listener,action){
   if(!clips)return;
   let sr=clips.dry.sampleRate,buf=field.ctx.createBuffer(2,Math.round(sr*2.82),sr);
   const l=buf.getChannelData(0),r=buf.getChannelData(1),dry=clips.dry.getChannelData(0);
   let cs=cos(listener.a),sn=sin(listener.a);
   for(let i=0;i<l.length;i++){
     const t=i/sr-1.41,x=path.x-listener.x+t*path.vx,z=path.z-listener.z+t*path.vz;
     const dist=hypot(x,z,action?1.18:.94),pan=clamp((x*cs-z*sn)/dist,-.97,.97);
     let q=(1.5+t-(dist-1.18)/52)*sr,j=floor(q);
     if(j<0||j>=dry.length-1)continue;
     let amp=clamp(1.55/dist,0,1)*clamp((1.41-abs(t))*3,0,1);
     let sample=lerp(dry[j],dry[j+1],q-j)*amp;
     l[i]=sample*sqrt(.5-.5*pan); r[i]=sample*sqrt(.5+.5*pan);
   }
   return buf;
 }
 function age(){return performance.now()/1000}
 document.addEventListener('visibilitychange',()=>{ if(!live)return; if(document.hidden)live.hide=age();else if(live.hide!=null){live.epoch+=age()-live.hide;live.hide=null} });
 function start(s){
   stop();live={...s,epoch:age(),was:-.01,time:0};built=-1;
 }
 function kick(){
   let b=live;if(!b)return;
   const t=b.time, hit=u=>t>=u&&b.was<u;
   if(clips&&b.kind==='scene'){
      if(hit(.92))play(clips.tags,.13,-.54);
      if(hit(3.26)){
        record=capture(b,{x:b.x,z:b.z,a:0},true);
        play(record,.71);
      }
      if(hit(5.85))play(clips.reel,.077,.32);
      if(hit(7.12))play(clips.clack,.44,.26);
      if(hit(6.407))play(record,.53,0,.5);
      if(hit(11.5))play(clips.tags,.085,.43);
   }else if(clips&&b.kind==='pass'){
      if(hit(.05)){
       const tape=capture(b,{x:player.x,z:player.z,a:yaw},false);
       if(tape)record=tape;
       play(tape,.66);
      }
   }else if(clips&&b.kind==='replay'){
      if(hit(.08))play(clips.reel,.064,-.23);
      if(hit(.942))play(clips.clack,.4,-.28);
      if(hit(.33))play(record,.59,0,.5);
   }
   b.was=t;
 }
 function clearShot(){
   if(!session)return;
   session=null;document.body.classList.remove('dogsScene');show('skipDogs',false);
   live=null;stop();dirty=true;built=-1;cooldown=26;nearLast=here();
 }
 function meet(pair=false){
   if(!didLoad()){say('The dogs could not load. Reopen this walk to try again.');return}
   closePanel();dismount(true);D.leave();backToStreet();placeAt(0,0,0);third=true;dirty=true;
   if(!muted)setSound(true);
   decode();session=pair?'pair':'scouts';show('notice',false);show('skipDogs',true);document.body.classList.add('dogsScene');
   if(pair)start({kind:'pair',duration:9});else start({kind:'scene',x:-.52,z:.777,vx:7,vz:.114,duration:13});
   updateHud();
 }
 function replay(){
   if(!here()||live)return;
   if(!field||muted)setSound(true);
   decode();
   if(!record){meet();return}
   start({kind:'replay',duration:6.1});say('Boris  ·  Half speed',1500);
 }
 function setup(){
   if(!didLoad()){show('dogsRow',false);return}
   try{choice=clamp(parseInt(localStorage.getItem('sestra.companions.1'),10)||0,0,3)}catch{}
   const btn=$('withDogs');
   function write(){label(btn,choices[choice]);btn.setAttribute('aria-label',choices[choice])}
   btn.onclick=()=>{choice=(choice+1)%4;try{localStorage.setItem('sestra.companions.1',choice)}catch{}write();lastArea='';dirty=true;built=-1};
   write();
   $('meetDogs').onclick=()=>meet(false);$('meetPair').onclick=()=>meet(true);$('hearBoris').onclick=replay;$('skipDogs').onclick=clearShot;
   if(invited){
     label(document.querySelector('#intro .overline'),'Low Market  /  South entrance');
     label(document.querySelector('h1'),'Boris & Grisha');
     label($('begin').querySelector('span'),'Meet the dogs');
   }
   document.addEventListener('keydown',e=>{if(session&&e.code!=='F2'&&e.code!=='F3')clearShot()},true);
   document.addEventListener('pointerdown',e=>{if(session&&e.target===canvas)clearShot()},true);
   $('panel').addEventListener('close',()=>{built=-1});
 }
 // Four ground contacts in street space. Each stance keeps the paw on its
 // landing point. The shoulder, wrist, stifle and hock solve towards it.
 function footwork(d,dt,travel,turn){
   const pace=travel/dt, pivot=.235*abs(turn)/dt;
   d.speed=lerp(d.speed,pace,1-exp(-15*dt));
   const speed=max(d.speed,pivot*.73);
   const walking=pace+pivot>.05;
   d.settle=walking?.45:max(0,d.settle-dt);
   d.w=lerp(d.w,min(1,speed/.88),1-exp(-12*dt));
   const trot=clamp((speed-1.19)/1.04,0,1), stride=(.565+.261*speed)*(d.kind===1?1.023:.982);
   const duty=min(.643,.455/stride);
   // Finish the recovery stroke on stopping instead of freezing a raised leg.
   const freq=max(speed/stride,d.settle>0?1.32:0);
   d.phase=(d.phase+dt*freq)%1;
   d.trot=lerp(d.trot,trot,1-exp(-7*dt));
   const co=cos(d.facing),si=sin(d.facing);
   for(let i=0;i<4;i++){
      const side=i&1?1:-1,back=i>1;
      const f=d.feet[i], x=side*(back?.084:.096)*(d.kind===2?.95:1);
      const z=back?-.242:.21;
      const q=(d.phase+(i&1)*.5+(back?.222+.278*d.trot:0))%1;
      const step=clamp((q-duty)/(1-duty),0,1);
      const toe=sin(pi*step),swing=step*step*(3-2*step);
      const length=min(2.23,speed/max(.01,freq));
      // At both ends of the swing the paw is moving back at ground speed.
      const forward=z+clamp(length*(swing+.5*duty-q),-.26,.256);
      let px=x+side*.013*toe*d.w,pz=forward;
      const lift=(back?.069:.085)*toe*toe*d.w*(.75+.25*d.trot);
      if(f.planted){
         const dx=f.wx-d.x,dz=f.wz-d.z;
         const hold=q<duty?1:1-clamp(step/.32,0,1);
         const ax=si*dz-co*dx,az=co*dz+si*dx;
         px=lerp(px,x+side*clamp(side*(ax-x),-.043,.072),hold);
         pz=lerp(pz,z+clamp(az-z,-.261,.258),hold);
      }
      if(q<duty&&!f.planted){
         f.wx=d.x-co*px+si*pz;f.wz=d.z+si*px+co*pz;
      }
      f.planted=q<duty||(f.planted&&step<.32);
      f.x=px;f.z=pz;f.y=lift;f.curl=toe*toe*(1-step)*d.w;
      if(d.settle===0){
        f.planted=false;
        f.x=lerp(px,x,1-exp(-9*dt));f.z=lerp(pz,z,1-exp(-9*dt));
        f.y=0; f.curl=0;
      }
   }
 }
 const enabled=d=>choice===0||choice===d.kind;
 function goalFor(d,dt,reset){
   const s=d.side,c=cos(player.yaw),f=sin(player.yaw);
   function offset(x,z){return {x:player.x+s*x*c+z*f,z:player.z-s*x*f+z*c}}
   // Look a body length ahead. Round an obstruction on the inside of
   // the turn before asking the longer-range planner for a route.
   const clear=(x,z)=>{const a=offset(x,z);return walkable(a.x,a.z,.236)};
   const ahead=s>0?.534:.192;
   const pinch=!clear(1.015,ahead)||!clear(1.015,ahead+.79);
   if(reset)d.tucked=0;
   if(pinch)d.tucked=1;
   else if(d.tucked&&clear(1.015,-1.143)&&clear(1.015,-.513))d.tucked=0;
   d.fold=reset?d.tucked:lerp(d.fold,d.tucked,1-exp(-dt*9));
   if(d.fold>.002){
     const a=offset(lerp(1.015,.351,d.fold),lerp(ahead,s>0?.857:-.702,d.fold));
     if(walkable(a.x,a.z,.206))return a;
   }
   // Stagger at heel. A narrow passage changes the pair to single file.
   for(let [x,z] of [[1.015,ahead],[.863,-.38],[.667,-.83],[.19,s>0?-2.28:-1.26],[-.46,s>0?-1.19:-2.19],[.35,1.06]]){
     const a=offset(x,z);
     if(walkable(a.x,a.z,.211)&&(person===2||distance(a,cat)>.896))return a;
   }
   return player;
 }
 function moveTo(d,x,z){
   if(!walkable(x,z,.182))return false;
   d.x=x;d.z=z;return true;
 }
 function walk(d,dt,reset){
   let target=goalFor(d,dt,reset);
   if(reset||distance(d)>10||d.blocked>3){
     Object.assign(d,{x:target.x,z:target.z,facing:player.yaw,phase:d.side<0?.04:.351,
       w:0,trot:0,speed:0,vx:0,vz:0,settle:0,feet:[{},{},{},{}],blocked:0,trail:[],think:0});
   }
   d.oldX=d.x;d.oldZ=d.z;
   if(abs(lastX-player.x)+abs(lastZ-player.z)>.00001||reset)d.pause=0;
   else d.pause+=dt;
   // Once the walker has stopped, keep a good spot, even if a preferred
   // flank lies on the other side of a wall or the cat starts a guided walk.
   if(d.pause>1.05&&distance(d)<2.9){
     d.trail=[];d.vx=d.vz=0;d.blocked=0;return;
   }
   d.think-=dt;
   if(d.think<=0){
     d.think=.25;
     if(lineFree(d,target,.185))d.trail=[];
     else if(!D.mode&&!north)d.trail=trip(d,target);
     else d.trail=[];
   }
   while(d.trail.length&&distance(d,d.trail[0])<.17)d.trail.shift();
   if(d.trail.length)target=d.trail[0];
   const dx=target.x-d.x,dz=target.z-d.z,gap=hypot(dx,dz);
   let k=gap>(target===player?.82:.026)?min(8.6,7.22/gap):0;
   let vx=k*dx,vz=k*dz;
   // Steer round a companion before contact, including on a U-turn.
   function yieldTo(p,r){
     let x=d.x-p.x,z=d.z-p.z,h=hypot(x,z);
     if(h>r+.26||h<.001)return;
     x/=h;z/=h;
     const approaching=max(0,-vx*x-vz*z);
     const pressure=clamp(1+(r-h)/.26,0,1)*approaching+max(0,r-h)*9;
     vx+=pressure*x;vz+=pressure*z;
     if(approaching>1&&h<r+.125){
       const slide=vx*z-vz*x>=0?1:-1;
       vx+=slide*z*.28*pressure;vz-=slide*x*.28*pressure;
     }
   }
   yieldTo(player,d.fold>.32?.702:.825);
   if(person!==2)yieldTo(cat,.971);
   if(!reset&&choice===0)yieldTo(sisters[2-d.kind],1.055);
   const ease=1-exp(-22*dt);
   d.vx=lerp(d.vx,vx,ease);d.vz=lerp(d.vz,vz,ease);
   let nx=d.x+d.vx*dt,nz=d.z+d.vz*dt;
   if(moveTo(d,nx,nz))d.blocked=0;
   else {
     if(!moveTo(d,nx,d.z))moveTo(d,d.x,nz);
     d.think=min(.123,d.think);d.blocked+=dt;
   }
 }
 function separate(d,p,space,canMove){
   const dx=d.x-p.x,dz=d.z-p.z,gap=hypot(dx,dz);
   if(gap>=space)return;
   const ux=gap>.001?dx/gap:d.side,uz=gap>.001?dz/gap:0;
   const offset=space-gap+.0001;
   if(moveTo(d,d.x+ux*offset,d.z+uz*offset))return;
   // A wall can make a radial correction impossible. Slide along it instead.
   for(let i=1;i<=16;i++){
     const a=(i&1?1:-1)*((i+1)>>1)*.026*d.side,c=cos(a),s=sin(a);
     if(moveTo(d,p.x+space*(ux*c-uz*s),p.z+space*(uz*c+ux*s)))return;
   }
   if(canMove&&walkable(p.x-ux*offset,p.z-uz*offset,.158)){
     p.x-=ux*offset;p.z-=uz*offset;
   }
 }
 function follow(dt){
   if(!deployed()){lastArea='';return}
   const area=D.mode*2+Number(north)+1;
   const reset=area!==lastArea||hypot(lastX-player.x,lastZ-player.z)>6;
   if(reset&&live&&!session){live=null;stop()}
   for(let d of sisters)if(enabled(d))walk(d,dt,reset);
   for(let n=0;n<2;n++)for(let d of sisters)if(enabled(d)){
     separate(d,player,.732,false);
     if(choice===0)separate(d,sisters[2-d.kind],.963,true);
     if(person!==2)separate(d,cat,.915,true);
   }
   for(let d of sisters)if(enabled(d)){
     const shift=dt*8.2;
     const delta=hypot(d.x-d.oldX,d.z-d.oldZ);
     if(delta>shift&&!reset){
       const u=shift/delta;
       const x=lerp(d.oldX,d.x,u),z=lerp(d.oldZ,d.z,u);
       // A straight chord around a corner can cut through solid scenery.
       if(!moveTo(d,x,z)&&!moveTo(d,d.oldX,z)&&!moveTo(d,x,d.oldZ)){
         d.x=d.oldX;d.z=d.oldZ;
       }
     }
     const dx=d.x-d.oldX,dz=d.z-d.oldZ,step=hypot(dx,dz);
     const old=d.facing,travel=step/dt;
     const look=atan2(player.x-d.x,player.z-d.z);
     const angle=travel>.17?atan2(dx,dz):d.pause>1.94?rot(player.yaw,look,.62):player.yaw;
     d.glance=lerp(reset?0:d.glance,(d.pause>1.94||travel>.17)?clamp(wrap(old-(travel>.17?angle:look)),-.61,.61):0,1-exp(-6*dt));
     const rate=travel>.17?11.4:4.25;
     d.facing+=clamp(wrap(angle-old)*(1-exp(-rate*dt)),-dt*6.1,dt*6.1);
     footwork(d,dt,step,d.facing-old);
   }
   lastArea=area;lastX=player.x;lastZ=player.z;
 }
 function pass(){
   const a=yaw,dir=(counter++%2===0?1:-1),u=cos(a)*dir,v=-sin(a)*dir;
   // Look for an open stretch across the listener's route, away from shop walls and vans.
   for(let lead of [1.1,1.7,.62,2.63]){
     let x=player.x+lead*sin(a),z=player.z+lead*cos(a);
     let low=0,high=0;
     while(low>-11&&walkable(x+u*(low-.27),z+v*(low-.27),.12))low-=.27;
     while(high<11&&walkable(x+u*(high+.27),z+v*(high+.27),.12))high+=.27;
     if(high<2.15||low> -2.15)continue;
     start({kind:'pass',x,z,vx:u*7,vz:v*7,low,high,duration:2.97});cooldown=36+Math.random()*42;return;
   }
   cooldown=4;
 }
 function step(dt){
   if(!didLoad()||!started)return;
   decode();clock+=dt;
   if(!deployed()){
     if(live||session||voices.length){clearShot();live=null;stop()}
     lastArea='';show('hearBoris',false);return;
   }
   const near=here();
   if(!plaza()&&live){stop();clearShot();live=null}
   if(live){
     live.time=age()-live.epoch;
     kick();
     if(live.time>=live.duration){
        if(session){clearShot();say('Map  ·  Change walking companions',2350)}
        live=null;built=-1;
     }
   }else if(plaza()){
     if(near&&!nearLast)cooldown=min(3.48,cooldown);
     cooldown-=dt;
     if(cooldown<=0&&!closeup)pass();
   }
   nearLast=near;
   show('hearBoris',near&&!live&&!goal&&!moving&&!closeup);
   label($('hearBoris'),record?'Boris · Play tape':'Meet Boris');
 }
function shotAt(t){
 const {cos,sin,PI,exp,sqrt}=Math;
 let e=-.821, z=5.27;
 const s=(a,b)=>{let f=Math.min(1,Math.max(0,(t-a)/(b-a)));return f*f*(3-2*f)};
 let c={t,time:220+t,mode:0,night:.437,rain:.435,fog:.23,hero:false,p:[0,4,0,0],at:243+t,lens:.292,opening:.83,level:.77,practical:[]};
 function shot(eye,look,lens,opening,bonus=0){
    if(t<2.4||t>=3.8){eye[0]-=.52;look[0]-=.52}else{eye[0]+=.072;look[0]+=.072}eye[2]-=3.25; look[2]-=3.25;let r=Math.sqrt(eye.reduce((a,n,j)=>a+(n-look[j])**2,0));return Object.assign(c,{eye,look,lens,opening,focus:r+bonus});
 }
 if(t<2.4) {
    const u=t/2.4;
    return shot([e+.173-.31*u,.801+.123*u,z-1.32+.517*u],[e+.139-.217*u,.79+.123*u,z-.072],.247,.86,-.044);
 }
 if(t<3.8){
    let u=(t-2.4)/1.4;
    return shot([-1.96+.14*u,.47,3.19],[-1.728,.526-.11*u,4.531],.312,.78,-.026);
 }
 if(t<5.6) {
    let u=s(3.8,5.6);
    return shot([-1.3+2.4*u,.42-.16*sin(PI*u),1.4],[-1.15+2.3*u,.492,4.62],.356,.27,-.21);
 }
 if(t<7.7666) {
    let u=s(5.6,7.8);
    return shot([-.32-.11*u,.938-.176*u,4.21+.205*u],[-.662+.079*u,.784-.012*u,5.147],.288,.85,-.009);
 }
 if(t<10.9) {
    const u=s(7.766,10.9);
    return shot([-.44+.458*u,.296+.16*u,2.2],[-.521+.67*u,.501,4.631],.39,.3,-.1);
 }
 const u=s(10.9,13);
 return shot([.129+.16*u,.681-.121*u,2.704+.38*u],[.11,.526,4.62],.314,.51,-.192)
}
 function camera(){
   if(!session||!live)return;
   if(session==='pair'){
     const t=live.time,ratio=canvas.clientWidth/canvas.clientHeight;
     const a=t<2.95?-1:t<5.9?1:0;
     const x=a*.301+.048*sin(1.27*t);
     const y=(a?.504:.438)+.041*sin(1.56*t);
     const focal=a?.306:.705;
     return {eye:scene(x,y,a?-.294:-.63),yaw:-.02*sin(t),pitch:a?.094:.011,lens:focal/clamp(ratio,.49,1.31),show:false,encounter:true}
   }
   const c=shotAt(live.time),[x,y,z]=sub(c.look,c.eye),r=canvas.clientWidth/canvas.clientHeight;
   return {eye:scene(...c.eye),yaw:atan2(x,z),pitch:atan2(y,hypot(x,z)),lens:c.lens*16/9/clamp(r,.48,1.25),show:false,encounter:true}
 }
 function portraitsAt(t){
    const b=Math.sin(t*2.4),u=Math.max(0,Math.sin((t-.79)*1.91))**6;
    return [{kind:1,x:-.305,z:.898,a:.026,head:.091*b,tilt:.084*Math.cos(t*3.4),nose:-.078-.13*u,lean:.161*u},
            {kind:2,x:.305,z:.891,a:-.035,head:-.084*b,tilt:.314*Math.sin(t*2.86)*Math.exp(-((t-4.7)**2))+.06*b,nose:-.047}]
 }
 function actors(){
    let dogs=[];
    for(let d of sisters){
      if(!enabled(d)||!d.feet)continue;
      const awake=d.w,quiet=1-awake,smell=quiet*(d.kind===1?.93:0)*max(0,sin(clock*1.48))**5;
      dogs.push({kind:d.kind,x:d.x,z:2.05-d.z,a:pi-d.facing,
       phase:d.phase,awake,time:clock,trot:d.trot,feet:d.feet,
       lean:smell,head:d.glance+quiet*.208*sin(clock*.87+d.kind),tilt:quiet*(d.kind===2?.184:.058)*cos(clock*1.61),nose:-smell*.56+quiet*.139})
    }
    if(live?.kind==='pass'){
      const t=live.time-1.46,d=7*t;
      if(d>=live.low+.19&&d<=live.high-.22)dogs.push({x:live.x+live.vx*t,z:2.05-live.z-live.vz*t,a:atan2(live.vx,-live.vz),run:t*3.59,head:-.09,sprint:true})
    }
    if(live?.kind==='replay'){
      const t=.5*(live.time-3.15);
      if(abs(t)<.55)dogs.push({x:-.52+t*7,z:1.273-.114*t,a:pi/2+.041,head:-.11,run:t*3.59,sprint:true,echo:true})
    }
    return dogs;
 }
 function draw(add,glow,light,cam){
    if(!didLoad())return;
    for(let i=0;i<2;i++){gl.activeTexture(gl.TEXTURE6+i);gl.bindTexture(gl.TEXTURE_2D,tex[i])}
    gl.activeTexture(gl.TEXTURE0);
    if(!deployed())return;
    const lite=G.remote&&!session&&!closeup;
    // Avoid rebuilding animals and the tape deck behind the camera. Audio
    // and foot placement still run at the normal simulation rate.
    const visible=(x,z,r)=>!lite||(x-66-cam.eye[0])*sin(cam.yaw)-(34-z-cam.eye[2])*cos(cam.yaw)>-r;
    let bo=onMarket()&&visible(origin.x,origin.z,1.42),mode=live?.kind,tm=live?.time||0;
    if(!bo&&!live&&choice===3)return;
    if(built<0||now-built>=(live||sisters.some(d=>enabled(d)&&d.settle>0)?.001:.04)||!mesh){
       lights=[];let t=mode==='scene'?tm:mode==='replay'?5.92+tm*1.04:mode==='pass'?tm+3.21:.5+.39*sin(now*1.75);
       const dogs=session==='pair'?portraitsAt(tm):session?null:actors().filter(d=>visible(d.x,2.05-d.z,1.06));
       let data=puppets({t,bo,lite,detail:!!session,level:live?.86:.19,dogs},(...a)=>lights.push(a),light);
       if(!mesh){mesh=meshBuffer(data);mesh.art=true}
       else{
         gl.bindBuffer(gl.ARRAY_BUFFER,mesh.buffer);gl.bufferData(gl.ARRAY_BUFFER,data,gl.DYNAMIC_DRAW);mesh.n=data.length/11;
       }
       built=now;
    }
    for(let v of lights)glow(...v);
    if(mesh.n)add(mesh);
 }
 function tracks(cam){
   const data=new Float32Array(12);
   for(let i=0;i<4;i++)data[3*i+2]=1;
   data[0]=data[3]=data[6]=data[9]=1e5;
   function put(i,p,r){data[i*3]=p.x-66;data[i*3+1]=34-p.z;data[i*3+2]=r}
   if(cam.show)put(0,player,person===2?5:1.47);
   if(person!==2&&!cam.encounter&&!D.seat)put(1,cat,5.5);
   if(deployed()&&!cam.encounter)for(let d of sisters)if(enabled(d)&&d.feet)put(1+d.kind,d,3.92);
   return data;
 }
 return {invited,load,tracks,setup,step,follow,draw,here,meet,camera,fold:()=>enabled(sisters[0])?sisters[0].fold||0:0,walking:()=>didLoad()&&choice!==3&&available()};
})();
