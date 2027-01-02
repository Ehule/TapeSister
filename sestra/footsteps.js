'use strict';
// A walk is an arrangement. Keep a position log and a separate, editable
// Mosaic score. The ordinary field recorder remains available for a full mix.
D.path=(()=>{
 let run=null,serial=0;
 const round=x=>Math.round(x*10000)/10000;
 function menu(){
    label($('pathRecord'),run?'Finish path':'Record path');
    show('pathWork',!!D.mode||!!run||!!$('pathTakes').children.length);
    show('pathRecord',!!D.mode||!!run);
 }
 async function save(r){
    const name='Sestra-Walk-'+r.time;
    const z=zipStore(),put=(k,v)=>z.add(name+'/'+k,v);
    const lines=r.events.filter(ev=>ev.length>=.11);
    if(!lines.length){say('Walk a little longer and try again.');return}
    const src=[],events=[],lookup=new Map();
    for(const line of lines){
       const {id,start,length,sum,pan,n}=line,e=D.events[id-1];
       if(!lookup.has(id)){
          const i=src.length;
          lookup.set(id,i);
          const rate=RATE,frames=Math.round(rate*6);
          const buffer=r.buffers[e.ref],data=buffer.getChannelData(0);
          // Bake just the transposition into each source. All placement,
          // duration, fades, pan and level remain editable in Mosaic.
          const step=e.speed*buffer.sampleRate/rate,lead=1543*buffer.sampleRate/44100;
          const out=new Float32Array(frames);
          for(let k=0;k<frames;k++){
             let pos=k*step;
             if(pos>=data.length)pos=lead+(pos-data.length)%(data.length-lead);
             const j=floor(pos);
             out[k]=lerp(data[j],data[(j+1)%data.length],pos-j);
          }
          src.push({name:e.name+' '+pad(e.id),frames,card:id,transpose:e.tune});
          await put('project-data/mosaic-'+String(i).padStart(3,'0')+'.wav',wav([pcm24(out,out)],rate));
          await new Promise(resolve=>setTimeout(resolve,10));
       }
       events.push([lookup.get(id),start,min(6,length),pan/n,clamp(sum/n*1.44,.025,.62),min(.11,length/4),min(.39,length/3)].map(round));
    }
    await put(name+'.tsr',Uint8Array.from(atob(world.blank),c=>c.charCodeAt(0)));
    await put('manifest.txt','TAPESISTER_PROJECT 2\nproject='+name+'.tsr\npage_count=1\nactive_page=0\nrecord_bank=0\nmosaic=1\nsister_tracker=0\n');
    await put('project-data/mosaic.tsm',mosaic(src,events,r.markers));
    await put('Walk.json',JSON.stringify({version:1,work:'Before The Distance',columns:['elapsed','score','place','x','z','bearing','micro','cards'],sources:src,events,markers:r.markers,path:r.path},null,1));
    await put('Readme.txt','Sestra / Before The Distance\n\nUnzip the folder and open '+name+'.tsr in TapeSister. Go to Mosaic. Keep project-data next to the project.\n\nThe two strongest nearby card voices shape this arrangement. The sources include their original transpositions. Positions, times and the local mix are in Walk.json. This score omits the stereo master and the master processing.\n');
    const link=saveLink(z.finish(),name+'.zip');
    const row=document.createElement('div');row.className='saved';
    row.append('Walk '+pad(++serial)+'   /   '+events.length+' cards   ·   '+D.stamp(r.elapsed),link);
    $('pathTakes').prepend(row);menu();
    if(!recording)openPanel(2);
    else say('Path saved in Sound');
 }
 function finish(){
    if(!run)return;
    const r=run;run=null;show('pathCounter',false);menu();
    save(r).catch(e=>{console.error(e);say('Couldn’t build the Mosaic project.')});
 }
 function begin(){
    if(run){finish();return}
    if(!D.sound.available||muted){
       setSound(true);D.sound.samples();
       if(!D.sound.available){say('Loading card sounds. Tap Record path again in a moment.');closePanel();return}
    }
    closePanel();D.sound.play(true);
    run={time:Date.now(),elapsed:0,mode:0,last:-1,markers:[],path:[],events:[],held:new Map(),buffers:D.sound.buffers()};
    show('pathCounter',true);label($('pathCounter'),'● Path · Stop');menu();
 }
 function step(dt){
    const r=run;if(!r||!D.playing||muted||panel.open)return;
    r.elapsed+=dt;
    const t=r.elapsed;
    if(t-r.last<.19)return;
    r.last=t;
    label($('pathCounter'),'● Path '+D.stamp(t)+' · Stop');
    const pick=D.sound.voices().filter(v=>v.level>.001).sort((a,b)=>b.level-a.level).slice(0,2);
    const newRoom=D.mode!==r.mode;
    if(newRoom&&r.markers.length<16)r.markers.push([round(t),D.title[D.mode]]);
    r.mode=D.mode;
    r.path.push([round(t),round(D.t),D.title[D.mode],round(player.x),round(player.z),round(yaw),D.blend,pick.map(v=>v.e.id)]);
    const next=new Map();
    for(const v of pick){
       const id=v.e.id;let line=r.held.get(id);
       if(!line||newRoom||t-line.start>=5.74){
          line={id,start:t,n:0,sum:0,pan:0,length:0};r.events.push(line);
       }
       line.n++;line.sum+=v.level;line.pan+=v.pan;line.length=t-line.start+.21;
       next.set(id,line);
    }
    r.held=next;
    if(t>317.78||r.events.length>=240)finish();
 }
 function setup(){
    $('pathRecord').onclick=begin;$('pathCounter').onclick=finish;
    document.addEventListener('visibilitychange',()=>{if(document.hidden)finish()});
 }
 return {setup,step,menu,finish};
})();
