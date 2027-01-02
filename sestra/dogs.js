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
 function walk(d,dt,reset){
   const turn=player.yaw,side=d.side;
   const movingFast=distance({x:lastX,z:lastZ})>.0001;
   const offset=(s,b)=>({x:player.x+s*cos(turn)-b*sin(turn),z:player.z-s*sin(turn)-b*cos(turn)});
   let target=offset(side*(side>0?.89:.84),side>0?.016:.36);
   if(!walkable(target.x,target.z,.215))target=offset(side*.36,.9);
   if(!walkable(target.x,target.z,.17))target=player;
   if(reset||distance(d)>10||d.blocked>3){
     Object.assign(d,{x:target.x,z:target.z,facing:turn,phase:0,w:0,blocked:0,trail:[],think:0});
   }
   if(d.think<=0){
     d.think=.37;
     if(lineFree(d,target,.18))d.trail=[];
     else if(!D.mode&&!north)d.trail=trip(d,player);
     else d.trail=[];
   }else d.think-=dt;
   if(d.trail.length&&distance(d,d.trail[0])<.15)d.trail.shift();
   if(d.trail.length)target=d.trail[0];
   let dx=target.x-d.x,dz=target.z-d.z;
   let gap=hypot(dx,dz),step=min(7.64*dt,gap*(1-exp(-7.6*dt)));
   let go=gap>(target===player?.55:.062),running=false;
   if(go){
     let nx=d.x+step*dx/gap,nz=d.z+step*dz/gap;
     if(walkable(nx,nz,.158)){
       d.x=nx;d.z=nz;d.phase+=step*7.62;d.facing=rot(d.facing,atan2(dx,dz),1-exp(-13*dt));running=true;d.blocked=0;
     }else{d.think=min(.16,d.think);d.blocked+=dt}
   }else{
     d.blocked=0;
     const toPlayer=atan2(player.x-d.x,player.z-d.z);
     d.facing=rot(d.facing,rest>1.86&&!movingFast?toPlayer:turn,1-exp(-3.6*dt))
   }
   d.w=lerp(d.w,running?1:0,1-exp(-18*dt));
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
   const area=[D.mode,north].join('.');
   const reset=area!==lastArea||hypot(lastX-player.x,lastZ-player.z)>6;
   if(reset&&live&&live.kind!=='scene'){live=null;stop()}
   for(let d of sisters)if(choice===0||choice===d.kind)walk(d,dt,reset);
   lastArea=area;lastX=player.x;lastZ=player.z;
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
      if((choice!==0&&choice!==d.kind)||!Number.isFinite(d.x)||distance(d)<.325)continue;
      const phase=d.phase,awake=d.w,quiet=1-awake,smell=quiet*(d.kind===1?.65:0)*max(0,sin(clock*1.48))**5;
      dogs.push({kind:d.kind,x:d.x,z:2.05-d.z,a:pi-d.facing,
       step:sin(phase)*awake,lift:cos(phase)*awake,bob:.015*awake*(.5-.5*cos(phase*2)),
       lean:smell,head:quiet*.28*sin(clock*.87+d.kind),tilt:quiet*(d.kind===2?.184:.058)*cos(clock*1.61),nose:-smell*.56+quiet*.139})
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
    let bo=onMarket(),mode=live?.kind,tm=live?.time||0;
    if(!bo&&!live&&choice===3)return;
    if(built<0||now-built>=(live?1/60:touch?1/25:1/36)||!mesh){
       lights=[];let t=mode==='scene'?tm:mode==='replay'?5.92+tm*1.04:mode==='pass'?tm+3.21:.5+.39*sin(now*1.75);
       let data=puppets({t,bo,detail:!!session,level:live?.86:.19,dogs:session==='pair'?portraitsAt(tm):session?null:actors()},(...a)=>lights.push(a),light);
       if(!mesh)mesh=meshBuffer(data);
       else{
         gl.bindBuffer(gl.ARRAY_BUFFER,mesh.buffer);gl.bufferData(gl.ARRAY_BUFFER,data,gl.DYNAMIC_DRAW);mesh.n=data.length/11;
       }
       built=now;
    }
    for(let v of lights)glow(...v);
    if(mesh.n)add(mesh);
 }
 return {invited,load,setup,step,draw,here,meet,camera};
})();
