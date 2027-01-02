'use strict';
let recording=null,prepared=null,preparing=false,serial=0;
const encodeText=s=>new TextEncoder().encode(s);
function pcm24(l,r,n=l.length){
 const bytes=new Uint8Array(n*6);
 let j=0;
 function sample(f){
    const v=Math.round(clamp(f,-1,1)*8388607);
    bytes[j++]=v;bytes[j++]=v>>8;bytes[j++]=v>>16;
 }
 for(let i=0;i<n;i++){sample(l[i]);sample(r[i])}
 return bytes;
}
function wav(chunks,rate){
 const head=new Uint8Array(44),v=new DataView(head.buffer),length=chunks.reduce((s,b)=>s+b.length,0);
 head.set(encodeText('RIFF'));head.set(encodeText('WAVEfmt '),8);head.set(encodeText('data'),36);
 v.setUint32(4,36+length,true);v.setUint32(16,16,true);
 v.setUint16(20,1,true);v.setUint16(22,2,true);
 v.setUint32(24,rate,true);v.setUint32(28,rate*6,true);
 v.setUint16(32,6,true);v.setUint16(34,24,true);v.setUint32(40,length,true);
 return new Blob([head,...chunks],{type:'audio/wav'});
}
function saveLink(blob,name){
 const link=document.createElement('a');
 link.href=URL.createObjectURL(blob);link.download=name;link.textContent='Save';link.title=name;
 return link;
}
function putTake(blob,ext,type){
 if(!blob?.size){say('No data captured. Try a longer take.');return}
 const row=document.createElement('div'),title=document.createElement('span');
 const id=++serial,link=saveLink(blob,'Sestra-'+type+'-'+Date.now()+'.'+ext);
 title.textContent=type+' '+pad(id)+'  ·  '+ext.toUpperCase()+'  ·  '+(blob.size/1048576).toFixed(1)+' MB';
 row.className='saved';
 const remove=document.createElement('button');remove.textContent='×';remove.setAttribute('aria-label','Remove take '+id);
 remove.onclick=()=>{if(confirm('Remove this take from this tab?')){URL.revokeObjectURL(link.href);row.remove()}};
 row.append(title,link,remove);
 if(ext!=='png'){
   const player=document.createElement(ext==='wav'?'audio':'video');
   player.controls=player.playsInline=true;player.preload='metadata';player.src=link.href;row.append(player);
 }else{
   const img=document.createElement('img');img.width=54;img.alt='View '+id;img.src=link.href;row.prepend(img);
 }
 $('takes').prepend(row);
 if(!recording){document.body.classList.remove('bare');selectPage(2)}
 else say('View saved  ·  Sound panel',1700);
}
function takePrint(){
 if(!ready||!started)return;
 viewFrame(camera());
 D.memory.collect(canvas);
 canvas.toBlob(b=>putTake(b,'png','Print'),'image/png');
}
function updateCounter(){
 const t=recording;
 show('recLight',!!t);
 if(!t)return;
 const n=floor((performance.now()-t.start)/1000);
 label($('recLight'),t.stopping?'Finishing…':'● '+(t.film?'Film':'Sound')+'  '+pad(floor(n/60))+':'+pad(n%60)+'   Stop');
 if(panel.open&&page===2)label($(t.film?'film':'record'),$('recLight').textContent);
}
function finish(t,blob,ext){
 if(t!==recording)return;
 clearTimeout(t.cut);clearTimeout(t.timeout);recording=null;
 try{field.compressor.disconnect(t.node);t.node.disconnect()}catch{}
 if(t.node.port)t.node.port.close();else if(!t.film)t.node.onaudioprocess=null;
 t.stream?.getTracks().forEach(a=>a.stop());
 updateCounter();
 putTake(blob,ext,t.film?'Film':'Field');
}
function finishPCM(t){
 if(t.chunks.length)finish(t,wav(t.chunks,field.ctx.sampleRate),'wav');
 else finish(t,null);
}
function stopTake(){
 const t=recording;
 if(!t||t.stopping)return;
 t.stopping=true;clearTimeout(t.cut);updateCounter();
 if(t.film){if(t.rec.state!=='inactive')t.rec.stop()}
 else if(t.node.port){t.node.port.postMessage('stop');t.timeout=setTimeout(()=>finishPCM(t),1200)}
 else finishPCM(t);
}
async function record(film=false){
 if(recording){stopTake();return}
 if(preparing)return;
 closePanel();setSound(true);
 if(!field||muted)return;
 preparing=true;
 const ctx=field.ctx,t={chunks:[],film,bytes:0};
 try{
   await ctx.resume();
   if(film){
      if(!window.MediaRecorder||!canvas.captureStream)throw Error();
      const opts=['video/webm;codecs=vp8,opus','video/mp4','video/webm'].find(m=>MediaRecorder.isTypeSupported(m));
      const dest=t.node=ctx.createMediaStreamDestination();
      const stream=t.stream=canvas.captureStream(24);
      stream.addTrack(dest.stream.getAudioTracks()[0]);
      const rec=t.rec=new MediaRecorder(stream,opts?{mimeType:opts,videoBitsPerSecond:3500000}:{});
      rec.ondataavailable=e=>{
         if(e.data.size){t.chunks.push(e.data);t.bytes+=e.data.size}
         if(t.bytes>104857600&&recording===t)stopTake();
      };
      rec.onstop=()=>{
         let mime=t.chunks[0]?.type||rec.mimeType;
         finish(t,new Blob(t.chunks,{type:mime}),mime.includes('mp4')?'mp4':'webm');
      };
      rec.onerror=()=>{if(recording===t)stopTake()};
      field.compressor.connect(dest);rec.start(1000);
   }else{
      if(ctx.audioWorklet&&!prepared)prepared=ctx.audioWorklet.addModule(D.asset('recorder.js')).then(()=>true,()=>false);
      const part=(l,r,n)=>{if(t===recording)t.chunks.push(pcm24(l,r,n))};
      if(await prepared){
         const node=t.node=new AudioWorkletNode(ctx,'sestra-street',{channelCount:2,channelCountMode:'explicit'});
         node.port.onmessage=({data})=>{if(data)part(data[1],data[2],data[0]);else finishPCM(t)};
         node.onprocessorerror=()=>finishPCM(t);
      }else{
         const node=t.node=ctx.createScriptProcessor(4096,2,2);
         node.onaudioprocess=e=>part(e.inputBuffer.getChannelData(0),e.inputBuffer.getChannelData(1));
      }
      field.compressor.connect(t.node);t.node.connect(ctx.destination);
   }
   recording=t;t.start=performance.now();t.cut=setTimeout(stopTake,300000);updateCounter();
   say((film?'Film':'Stereo sound')+'  ·  Tap the red counter to finish',2400);
 }catch(err){
   if(t.node)try{field.compressor.disconnect(t.node);t.node.disconnect()}catch{}
   t.stream?.getTracks().forEach(a=>a.stop());
   say((film?'Film':'Audio')+' recording unavailable in this browser');
 }finally{preparing=false}
}
document.addEventListener('visibilitychange',()=>{if(document.hidden)stopTake()});
