'use strict';
// A local version of the City's field synthesis. Nothing is recorded or
// requested from a studio machine. The listener faces the camera's bearing.
let field=null,muted=false,consented=false;
function createField(){
 const Audio=window.AudioContext||window.webkitAudioContext;
 let ctx;
 try{ctx=new Audio({latencyHint:'interactive',sampleRate:48000})}catch{ctx=new Audio()}
 const amp=(v,to)=>{const g=ctx.createGain();g.gain.value=v;g.connect(to);return g};
 const compressor=ctx.createDynamicsCompressor();compressor.threshold.value=-17;compressor.ratio.value=3;compressor.connect(ctx.destination);
 const bus=amp(0,compressor),returnBus=amp(.21,bus);
 const echo=ctx.createDelay();echo.delayTime.value=.33;echo.connect(returnBus);
 const lp=ctx.createBiquadFilter();lp.frequency.value=1700;echo.connect(lp);lp.connect(amp(.46,echo));
 const streams=[];
 function spatial(){
    const pan=ctx.createStereoPanner();pan.connect(bus);pan.connect(echo);
    const gain=amp(0,pan);
    return {gain:gain.gain,pan:pan.pan,in:gain};
 }
 function sine(freq,level,to){
    const source=ctx.createOscillator();source.frequency.value=freq;
    source.connect(amp(level,to));source.start();return source;
 }
 const size=ctx.sampleRate*5,b=ctx.createBuffer(2,size,ctx.sampleRate);
 for(let k=0;k<2;k++){
    let d=b.getChannelData(k);for(let j=0;j<size;j++)d[j]=Math.random()*2-1;
 }
 const noise=ctx.createBufferSource();noise.buffer=b;noise.loop=true;noise.start();
 function filtered(hz,q,type,to){
    let f=ctx.createBiquadFilter();f.frequency.value=hz;f.type=type;f.Q.value=q;noise.connect(f);f.connect(to);return f;
 }
 const airBus=amp(1,bus),wind=amp(.15,airBus),rain=amp(0,airBus),storm=amp(0,airBus);
 const windFilter=filtered(295,.56,'lowpass',wind);
 filtered(1900,.43,'bandpass',rain);filtered(102,.9,'lowpass',storm);
 for(let i=0;i<10;i++){
    const s=spatial();s.shift=.957+Math.random()*.086;
    s.a=sine(70,.38,s.in);s.b=sine(70.42,.23,s.in);
    s.c=sine(211,.087,s.in);s.d=sine(.032+i*.005,.12,s.b.frequency);
    s.shell=filtered(249,11,'bandpass',amp(.28,s.in));streams.push(s);
 }
 let last=-1;
 function target(p,v,s=.15){p.setTargetAtTime(v,ctx.currentTime,s)}
 function seed(){
   for(let s of streams)s.shift=.82+Math.random()*.42;
   last=-1;
 }
 function update(){
   if(D.mode)return;
   const t=ctx.currentTime;if(t-last<.062||!consented||ctx.state!=='running')return;
   last=t;updateLocalSound();
   target(airBus.gain,solo?0:1);
   target(wind.gain,(zone?.065:.191)*(.92+.24*sin(now*.34)));
   target(windFilter.frequency,286+115*cos(now*.151)+93*sin(.23*now));
   target(rain.gain,(weather===1||weather===2||zone===3?1:0)*(zone?.026:.048),.56);
   target(storm.gain,weather===2&&!zone?.86*max(0,cos((now-1.6)*.39-.35))**17:0,.34);
   target(returnBus.gain,zone===4?.62:zone?.37:.13,.6);
   let sources=[];
   if(zone){
      let f=[0,93,55,179,64.8,71,87,162,202,104,77,140][zone];
      sources=[[-2,depth[zone]-2,f,.16],[2,depth[zone]-2,f*1.499,.124],[-2,2,f*2.012,.078],[1.5,4,f*3.03,.056]];
   }else if(north){
      const X=Math.round((player.x-66)/span),Z=Math.round(player.z/span);
      for(let [dx,dz] of [[0,0],[1,0],[-1,0],[0,-1],[0,1]]){
        let i=X+dx,j=Z+dz,k=codeFor(i,j);
        sources.push([68.47+i*span,2.36+j*span,55+k%187,.137]);
      }
   }else{
      sources=makers.map((m,i)=>[m.x,m.z,makerHz(i),.125]);
      sources.push(...world.parked.map(([x,z],i)=>[x,z,[52.4,68.3,89.1][i],.122]));
      sources.push([95,48,64.8,.158],[11,50,211,.082]);
   }
   if(!zone&&!north){
      if(solo)sources=sources.slice(0,3);
      else if(walkers){
         let close=audience.filter(p=>distance(p)<9).sort((a,b)=>distance(a)-distance(b)).slice(0,2);
         for(const p of close)sources.push([p.x,p.z,p.hz,.053]);
      }
   }
   streams.forEach((s,i)=>{
      const item=sources[i];
      if(!item){target(s.gain,0);return}
      const [x,z,hz,volume]=item,dx=x-player.x,dz=z-player.z,d=hypot(dx,dz);
      let f=hz*s.shift;
      target(s.a.frequency,f,.5);target(s.b.frequency,f*(1.002+i*.00066),.5);
      target(s.c.frequency,f*(zone===4?4.107:2.96+.01*i),.68);target(s.shell.frequency,f*3.82,.52);
      target(s.pan,clamp((dx*cos(yaw)-dz*sin(yaw))/max(d,1),-.93,.93));
      const reach=zone?.014:.044;
      target(s.gain,volume*(.79+.21*cos(.42*now+i*3.68))/(1+d*d*reach),.21);
   });
 }
 return {ctx,bus,echo,compressor,update,seed,fade(on){target(bus.gain,on?.71:0,.17)}};
}
function setSound(enable){
 if(enable)try{
    field=field||createField();
    field.ctx.resume().catch(()=>{setSound(false);say('Tap the speaker to retry audio')});
    consented=true;field.fade(!D.mode);
 }catch{say('Audio unavailable in this browser');enable=false}
 muted=!enable;
 if(muted)field?.fade(false);
 if(D.mode){if(enable&&started)D.sound.resume();D.sound.balance()}
 const title=enable?'Mute sound':'Turn sound on';
 $('sound').setAttribute('aria-label',title);$('sound').title=title;
 $('sound').querySelector('use').setAttribute('href',enable?'#volume':'#mute');
}
