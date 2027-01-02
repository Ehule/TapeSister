'use strict';
// Movement I. Stream the actual stereo bounce, then mix in card loops from
// the Mosaic sources. A single transport drives the two spaces and the light.
D.sound=(()=>{
 const audio=new Audio();
 audio.preload='metadata';audio.loop=true;audio.playsInline=true;
 let engine=null,opened=false,failed=false,loading=false,seq=0;
 const mixer={rms:0,available:false};
 function prepare(){
    if(opened)return;
    opened=true;audio.src=D.asset('distance/movement.mp3');
    audio.addEventListener('error',()=>{failed=true;if(D.mode)say('Recording unavailable. The score will keep moving.')});
 }
 const active=()=>D.mode&&D.playing&&!muted;
 function level(g,v,k=.072){g.gain.setTargetAtTime(v,engine.ctx.currentTime,k)}
 function offset(e,t,b){
   const dt=max(0,t-e.start)*e.speed,n=b.duration,lead=1543/44100;
   return dt<n?dt:lead+(dt-n)%(n-lead);
 }
 function silence(){
   if(!engine)return;
   for(const v of engine.voices){
     if(!v.source)continue;
     const old=v.source;
     old.onended=()=>old.disconnect();old.stop();v.source=null;
   }
 }
 async function samples(){
    if(loading||mixer.available)return;
    loading=true;
    try{
       const res=await fetch(D.asset('distance/glass.mp3'));if(!res.ok)throw Error('glass');
       const bank=await engine.ctx.decodeAudioData(await res.arrayBuffer());
       let j=0;
       const rate=bank.sampleRate;
       engine.buffers=D.sources.map(([n])=>{
          const start=Math.round(j/44100*rate);j+=n;
          const end=Math.round(j/44100*rate);
          if(end>bank.length+128)throw Error('short bank');
          const b=engine.ctx.createBuffer(1,end-start,rate);
          b.copyToChannel(bank.getChannelData(0).subarray(start,end),0);
          const ch=b.getChannelData(0),length=ch.length;
          // Light tapers remove clicks at the loop wrap.
          for(let i=0;i<rate*.009;i++){const f=i/(rate*.009);ch[i]*=f;ch[Math.round(rate*1543/44100)+i]*=f;ch[length-1-i]*=f}
          return b;
       });
       mixer.available=true;
    }catch(err){if(D.mode)say('The card sounds couldn’t load. Keeping the stereo mix.')}
    finally{loading=false}
 }
 function create(){
    if(!field||engine)return;
    const ctx=field.ctx;
    const gain=(value,to)=>{const g=ctx.createGain();g.gain.value=value;g.connect(to);return g};
    const out=gain(0,field.compressor),macro=gain(0,out),micro=gain(0,out);
    const tap=ctx.createMediaElementSource(audio),meter=ctx.createAnalyser();
    meter.fftSize=1024;tap.connect(meter);meter.connect(macro);
    const left=gain(1,micro),right=gain(1,micro);
    // Proximity sends suggest the two plants. These are listening effects,
    // independent of the full TapeSister render on the Macro side.
    const echo=ctx.createDelay(1);echo.delayTime.value=.348;
    const filter=ctx.createBiquadFilter();filter.frequency.value=2700;
    const water=gain(0,echo);left.connect(water);echo.connect(filter);filter.connect(gain(.42,echo));filter.connect(micro);
    const fire=ctx.createWaveShaper();
    fire.curve=Float32Array.from({length:1024},(_,i)=>Math.tanh(7*(i/511.5-1))*.25);
    const heat=gain(0,fire);right.connect(heat);fire.connect(micro);
    const voices=D.events.map(e=>{
       const p=ctx.createStereoPanner();p.connect(e.bus?right:left);
       return {p,g:gain(0,p),e,source:null};
    });
    engine={ctx,meter,out,macro,micro,voices,water,heat,data:new Float32Array(meter.fftSize)};
    samples();
 }
 function balance(){
    const on=!!active();
    if(engine)level(engine.out,on?.69:0,.035);
    if(field)field.fade(!D.mode&&!muted);
 }
 function resume(){
    prepare();create();balance();
    if(!D.playing||!D.mode||!field||failed)return;
    field.ctx.resume().catch(()=>{});
    if(abs(audio.currentTime-D.t)>.26)audio.currentTime=D.t;
    const id=++seq;
    audio.play().catch(e=>{
       if(id!==seq||!D.mode||failed||e.name==='AbortError')return;
       D.playing=false;balance();say('Tap Play to start the recording.');
    });
 }
 function play(on){
    D.playing=on;
    if(on){if(!field)setSound(true);resume()}
    else{seq++;audio.pause();balance();silence()}
 }
 function seek(sec){
    D.t=clamp(sec,0,317.98);
    if(opened&&!failed)audio.currentTime=D.t;
    silence();D.flow();
    if(D.mode===1&&D.auto){player.z=D.t*D.meter;resetCat()}
    dirty=true;
 }
 function leave(){
    play(false);silence();balance();
 }
 function clock(dt){
    if(D.playing){
       if(opened&&!failed&&field){
          const t=audio.currentTime;
          if(!audio.seeking&&!D.scrub){
            if(t+.5<D.t)silence();
            D.t=min(317.999,t);
          }
       }else D.t=(D.t+dt)%D.len;
    }
    D.flow();
 }
 function update(){
    if(!engine)return;
    const {ctx,voices,meter,data,macro,micro,water,heat,buffers}=engine;
    meter.getFloatTimeDomainData(data);
    let power=0;for(const s of data)power+=s*s;
    mixer.rms=min(1,sqrt(power/data.length)*2.4);
    if(!active())return;
    const mix=mixer.available?D.blend:0;
    level(macro,.94*cos(mix*pi*.5));
    if(!mixer.available)return;
    const plant=D.mode===2;
    level(water,plant?.61/(1+.011*distance(D.units[2])**2):D.mode===3?.28:.035);
    level(heat,plant?1.3/(1+.03*distance(D.units[7])**2):0);
    // The listener may walk away from the timeline. On the street the
    // nearest point on each ribbon remains audible even outside its event.
    let localPower=0;
    for(const v of voices){
       const e=v.e,b=buffers[e.ref];
       let x=e.x,z=clamp(player.z,e.z0,e.z1),lift=e.base*.38,gain;
       if(plant){
          const targets=D.units.filter(m=>m.b===e.bus||m.b===5||e.send[m.b]>0);
          const near=targets.reduce((a,c)=>distance(a)<distance(c)?a:c);
          x=near.x;z=near.z;lift=0;
          gain=1.5*e.amp*(e.send[near.b]||1);
       }else if(D.mode===3){
          const k=e.send.slice(2).indexOf(max(...e.send.slice(2)));
          x=66+(k-1)*6;z=10;lift=0;gain=e.amp*1.7;
       }else gain=.075+.48*sqrt(e.gain)+.28*e.amp;
       const dx=x-player.x,dz=z-player.z,d=hypot(dx,dz,lift);
       gain*=1/(1+(d/(plant?5:D.mode===3?11:4.2))**2);
       if(D.trace)gain=e.id!==D.trace?0:.32;
       const pan=clamp(.38*e.pan+.74*(dx*cos(yaw)-dz*sin(yaw))/max(1,d),-.94,.94);
       v.pan=pan;v.level=gain;localPower+=gain*gain;
       const waiting=D.t<e.start;
       if(v.source&&waiting!==v.waiting){v.source.stop();v.source.disconnect();v.source=null}
       v.waiting=waiting;
       if(!v.source&&gain>.0008&&mix>.0001){
          const source=v.source=ctx.createBufferSource();
          source.buffer=b;source.loop=true;source.loopStart=1543/44100;source.loopEnd=b.duration;
          source.playbackRate.value=e.speed;
          source.connect(v.g);
          v.g.gain.value=0;
          source.start(0,offset(e,D.t>=e.start?D.t:e.start+D.t,b));
       }
       if(v.source){
          level(v.g,gain,.095);
          v.p.pan.setTargetAtTime(pan,ctx.currentTime,.09);
       }
    }
    // A gentle gain ride keeps a distant lane audible between dense passages.
    level(micro,sin(mix*pi*.5)*min(2.75,.83/sqrt(localPower+.065)),.11);
 }
 Object.assign(mixer,{prepare,resume,seek,update,clock,play,leave,balance,samples,voices:()=>engine?.voices,buffers:()=>engine?.buffers,transport:audio});
 return mixer;
})();
