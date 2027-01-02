'use strict';
// A visitor can attach their own Sestra media to this tab. Read named
// members only. No network requests, paths, persistent media or zip extraction.
const carriers=[[-1.36,12.98],[3.76,22.1],[21.86,17.12],[32.1,31.8],[43.12,42.8],[22.83,56.6],[65.1,18.45],[67.41,45],[88.81,24.8],[93.3,46.3],[110.8,42.39],[121.55,3.26]];
const patchKey='sestra.light.1',jackNames=['Pedal 24','Pedal 03','HR 37','HR 38','HR 39'];
let album=null,packBusy=false,mediaNote='',wantWash=true,selectedCard=-1,master=-1;
let reelTexture=null,decoded=-1,videoPending=false,glass=[];
const decoder=new TextDecoder(),bits=n=>n.toString(2).split('1').length-1;
function valid(value){if(!value)throw Error('Unrecognized Sestra media')}
async function packIndex(input){
 const members=new Map(),names=['sestra-i.dat','creamery.pcm','creamery.reel','quay.pcm'];
 for(const file of input){
    if(names.includes(file.name)){members.set(file.name,async limit=>file.slice(0,limit));continue}
    if(!file.name.toLowerCase().endsWith('.zip'))continue;
    const end=new DataView(await file.slice(-65557).arrayBuffer());
    let at=end.byteLength-22;
    while(at>=0&&end.getUint32(at,true)!==0x06054b50)at--;
    valid(at>=0);
    const offset=end.getUint32(at+16,true),size=end.getUint32(at+12,true),n=end.getUint16(at+10,true);
    valid(n<=4096&&size<8000000&&offset+size<=file.size);
    let v=new DataView(await file.slice(offset,offset+size).arrayBuffer());
    for(let i=0,k=0;i<n;i++){
       valid(v.getUint32(k,true)===0x02014b50);
       const m=v.getUint16(k+10,true),a=v.getUint32(k+20,true),b=v.getUint32(k+24,true),len=v.getUint16(k+28,true),start=v.getUint32(k+42,true);
       const name=decoder.decode(new Uint8Array(v.buffer,k+46,len)).split('/').pop();
       k+=46+len+v.getUint16(k+30,true)+v.getUint16(k+32,true);
       if(!names.includes(name)||b>540000000||a>540000000||![0,8].includes(m))continue;
       members.set(name,async limit=>{
          const local=new DataView(await file.slice(start,start+30).arrayBuffer());
          valid(local.getUint32(0,true)===0x04034b50);
          const pos=start+30+local.getUint16(26,true)+local.getUint16(28,true);
          valid(pos+a<=file.size);
          if(!m)return file.slice(pos,pos+min(b,limit));
          const data=file.slice(pos,pos+a).stream().pipeThrough(new DecompressionStream('deflate-raw'));
          // Only the front of the album is PCM. Skip the project archive.
          let remaining=min(b,limit);
          const capped=data.pipeThrough(new TransformStream({
             transform(chunk,c){
                const len=min(remaining,chunk.length);
                if(len)c.enqueue(chunk.subarray(0,len));
                remaining-=len;if(!remaining)c.terminate();
             }
          }));
          const blob=await new Response(capped).blob();
          valid(blob.size===min(b,limit));return blob;
       });
    }
 }
 return members;
}
async function readAlbum(blob){
 const head=new DataView(await blob.slice(0,5000000).arrayBuffer());
 const name=(k,n)=>decoder.decode(new Uint8Array(head.buffer,k,n)).split('\0')[0];
 valid(name(0,8)==='SESTRA13');
 const cards=carriers.map(([x,z],i)=>({x,z,i,name:name(8+i*12,12),need:0,lane:-1,found:false,placed:false,wires:0}));
 let k=152,order=[];
 const word=()=>{const a=head.getInt32(k,true);k+=4;return a};
 for(let j=0;j<23;j++){
    const [id,lane,start,length,gain,tune,pan,fi,fo,mask]=Array.from({length:10},word),c=cards[id];
    valid(c&&lane>=0&&lane<12&&mask>=1&&mask<32&&(!order[lane]||order[lane]===c));
    c.lane=lane;c.need|=mask;order[lane]=c;
 }
 let saved=[];
 try{saved=JSON.parse(localStorage.getItem(patchKey)||'[]')||[]}catch{}
 for(const c of cards){
    const count=word();
    valid(/^[A-Z]{1,11}$/.test(c.name)&&c.lane>=0&&count>=12000&&count<=192000);
    const buf=c.buffer=field.ctx.createBuffer(1,count,24000),out=buf.getChannelData(0);
    let peak=1;
    for(let n=0;n<count;n++,k+=2){out[n]=head.getInt16(k,true);peak=max(peak,abs(out[n]))}
    for(let n=0;n<count;n++)out[n]*=min(1,n/4180,(count-n)/4180)/peak;
    const entry=saved[c.i];
    if(entry?.[0]===c.name){
       c.found=!!entry[1];c.placed=c.found&&!!entry[2];c.wires=c.placed?(entry[3]&c.need):0;
    }
 }
 const span=318*48000*4;
 valid(cards.reduce((n,c)=>n+bits(c.need),0)===24&&blob.size>=k+span*2);
 return {cards,order,mix:[blob.slice(k,k+span),blob.slice(k+span,k+2*span)]};
}
function pcmBlob(data,rate=48000){
 const header=new Uint8Array(44),v=new DataView(header.buffer);
 header.set(encodeText('RIFF'));header.set(encodeText('WAVEfmt '),8);header.set(encodeText('data'),36);
 v.setUint32(4,data.size+36,true);v.setUint32(16,16,true);v.setUint16(20,1,true);v.setUint16(22,2,true);
 v.setUint32(24,rate,true);v.setUint32(28,4*rate,true);v.setUint16(32,4,true);v.setUint16(34,16,true);
 v.setUint32(40,data.size,true);return new Blob([header,data],{type:'audio/wav'});
}
function makeTrack(data,rate){
 const el=new Audio(),ctx=field.ctx,source=ctx.createMediaElementSource(el),bus=ctx.createGain();
 el.preload='auto';el.loop=true;el.src=URL.createObjectURL(pcmBlob(data,rate));
 bus.gain.value=0;source.connect(bus);bus.connect(field.bus);
 return {el,source,bus,level:-1,blocked:false};
}
function setTrack(track,level){
 if(!track||track.level===level)return;
 track.level=level;
 const p=track.bus.gain,t=field.ctx.currentTime;
 p.setTargetAtTime(level,t,.2);
 if(level&&track.el.paused){
    track.el.play().then(()=>{track.blocked=false},()=>{track.blocked=true});
 }else if(!level&&!track.el.paused)track.el.pause();
}
async function readReel(blob){
 let h=new DataView(await blob.slice(0,17308).arrayBuffer());
 valid(decoder.decode(new Uint8Array(h.buffer,0,8))==='SESTRAM1'&&h.getUint32(8,true)===960&&h.getUint32(12,true)===540&&h.getUint32(16,true)===24&&h.getUint32(20,true)===4320);
 const offsets=Array.from({length:4321},(_,j)=>h.getUint32(24+j*4,true));
 valid(offsets[0]===17308&&offsets[4320]===blob.size&&offsets.every((v,i)=>!i||v>offsets[i-1]&&v-offsets[i-1]<1048577));
 return {blob,offsets};
}
function showFilm(){
 if(zone!==4||!album?.reel||!album.cream||!window.createImageBitmap)return false;
 const pack=album,index=floor(pack.cream.el.currentTime*24)%4320;
 if(decoded!==index&&!videoPending){
    const {offsets,blob}=pack.reel;videoPending=true;
    createImageBitmap(blob.slice(offsets[index],offsets[index+1],'image/jpeg')).then(img=>{
       try{
          if(pack!==album||img.width!==960||img.height!==540)return;
          if(!reelTexture)reelTexture=gl.createTexture();
          gl.activeTexture(gl.TEXTURE3);gl.bindTexture(gl.TEXTURE_2D,reelTexture);
          gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR);
          gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE);
          gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);
          gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,img);
          gl.activeTexture(gl.TEXTURE0);decoded=index;
       }finally{img.close()}
    }).catch(()=>{if(pack===album)pack.reel=null}).finally(()=>videoPending=false);
 }
 if(decoded>=0){gl.activeTexture(gl.TEXTURE3);gl.bindTexture(gl.TEXTURE_2D,reelTexture);gl.activeTexture(gl.TEXTURE0)}
 return decoded>=0;
}
function detach(){
 if(!album)return;
 for(const track of album.tracks){
    track.el.pause();track.source.disconnect();track.bus.disconnect();URL.revokeObjectURL(track.el.src);
    track.el.removeAttribute('src');track.el.load();
 }
 for(const c of album.cards){if(c.voice){c.voice.stop();c.voice.disconnect();c.pan.disconnect()}}
 if(reelTexture)gl.deleteTexture(reelTexture);
 reelTexture=null;decoded=-1;album=null;selectedCard=master=-1;mediaNote='';
 mediaUI();updateHud();dirty=true;
}
async function loadPack(files){
 if(!files.length||packBusy)return;
 packBusy=true;setSound(true);
 try{
    valid(field);mediaNote='Opening local media…';mediaUI();
    const entries=await packIndex(files);
    valid(entries.has('sestra-i.dat'));
    const p=await readAlbum(await entries.get('sestra-i.dat')(127000000));
    p.tracks=[];p.members=entries;
    detach();album=p;
    p.bg=makeTrack(p.mix[0]);p.tracks.push(p.bg);p.bg.el.currentTime=12+Math.random()*280;
    wantWash=true;mediaNote='Movement I attached. Venue media opens when you arrive.';
    updateLocalSound(true);dirty=true;
 }catch(e){
    mediaNote='Choose the original Sestra-Content-Pack.zip or sestra-i.dat. If ZIP is unavailable, select the extracted media files together.';
 }finally{packBusy=false;mediaUI();$('packFile').value=''}
}
async function venueMedia(pack,kind){
 const names=pack.members;
 try{
    if(kind===4&&names.has('creamery.pcm')){
       const pcm=await names.get('creamery.pcm')(34560000);
       if(pack!==album)return;valid(pcm.size===34560000);
       pack.cream=makeTrack(pcm);pack.tracks.push(pack.cream);updateLocalSound(true);
       if(names.has('creamery.reel')){
          const reel=await readReel(await names.get('creamery.reel')(320000000));
          if(pack!==album)return;
          pack.reel=reel;dirty=true;
       }
    }else if(kind===5&&names.has('quay.pcm')){
       const bytes=await names.get('quay.pcm')(23040000);
       if(pack!==album)return;valid(bytes.size===23040000);
       pack.quay=[];
       for(let i=0;i<5;i++){
          const t=makeTrack(bytes.slice(i*4608000,(i+1)*4608000),24000);
          pack.quay.push(t);pack.tracks.push(t);
       }
    }
 }catch{if(pack===album)mediaNote='Venue media unavailable. The local listening board is still attached.'}
 finally{if(pack===album)mediaUI()}
}
function updateLocalSound(force=false){
 const p=album;if(!p)return;
 const ctx=field.ctx,t=ctx.currentTime;
 if(!force&&p.last!==undefined&&t-p.last<.079)return;
 p.last=t;
 if((zone===4||zone===5)&&!p['tried'+zone]){p['tried'+zone]=true;venueMedia(p,zone)}
 const open=!D.mode&&!zone&&!north&&!solo&&wantWash&&master<0&&(!panel.open||page!==4);
 setTrack(p.bg,master===0?.85:open?.17+.009*p.cards.filter(c=>c.placed).length:0);
 setTrack(p.tour,master===1?.85:0);
 setTrack(p.cream,zone===4&&!solo&&master<0?.64:0);
 p.quay?.forEach((v,i)=>{
    const [x,z]=[[-10,7],[10,7],[0,23],[-10,39],[10,39]][i];
    const d=hypot(x-player.x,z-player.z);
    setTrack(v,zone===5&&!solo&&master<0&&d<20?.44/(1+.018*d*d):0);
 });
 for(const c of p.cards){
    const dx=c.x-player.x,dz=c.z-player.z,d=distance(c);
    if(!open||d>18){
       if(c.voice){c.voice.stop(t+.28);c.vol.gain.setTargetAtTime(0,t,.06);c.voice=null}
       continue;
    }
    if(!c.voice){
       const src=c.voice=ctx.createBufferSource(),vol=c.vol=ctx.createGain(),pan=c.pan=ctx.createStereoPanner();
       vol.gain.value=0;src.buffer=c.buffer;src.loop=true;src.playbackRate.value=.93+.056*(c.i%3);
       src.connect(vol);vol.connect(pan);pan.connect(field.bus);src.start(0,(p.bg.el.currentTime+c.i*.55)%src.buffer.duration);
       src.onended=()=>{src.disconnect();vol.disconnect();pan.disconnect()};
    }
    c.vol.gain.setTargetAtTime(.24*(1-d/18)/(1+.057*d*d),t,.16);
    c.pan.pan.setTargetAtTime(clamp((dx*cos(yaw)-dz*sin(yaw))/max(d,.34),-1,1),t,.17);
 }
}
function mediaUI(){
 label($('packNote'),mediaNote||'Optional · Choose your own Sestra-Content-Pack.zip. Media stays in this tab. Only your board progress is remembered here.');
 show('lightTools',!!album);
 label($('attach'),album?'Change pack':'Open local pack');$('attach').disabled=packBusy;
 label($('wash'),wantWash?'Street mix on':'Street mix off');
}
function shuffleLight(){
 if(album&&master<0)album.bg.el.currentTime=10+Math.random()*297;
}
function wash(){
 if(!album)return;
 wantWash=!wantWash;setSound(true);updateLocalSound(true);mediaUI();
}
function saveBoard(){
 try{localStorage.setItem(patchKey,JSON.stringify(album.cards.map(c=>[c.name,c.found,c.placed,c.wires])))}catch{mediaNote='Board progress lasts for this tab.'}
}
function closeFragment(){
 if(!album||zone||north||car!==null||goal)return;
 return album.cards.find(c=>!c.found&&distance(c)<2.36);
}
function sampleCard(c){
 setSound(true);
 const ctx=field.ctx,g=ctx.createGain(),s=ctx.createBufferSource();
 g.gain.value=.41;s.buffer=c.buffer;s.connect(g);g.connect(field.bus);s.start(0,0,2.95);
 g.gain.setTargetAtTime(0,ctx.currentTime+2.57,.1);
 s.onended=()=>{s.disconnect();g.disconnect()};
}
function recover(){
 const c=closeFragment();if(!c)return;
 c.found=true;selectedCard=c.i;saveBoard();sampleCard(c);dirty=true;
 say(c.name+'  ·  '+album.cards.filter(v=>v.found).length+' of 12  ·  Sound → Score');
}
function drawGlass(draw,glow){
 if(!album)return;
 if(!glass.length)for(const found of [false,true]){
    const a=atelier();
    for(let j=-2;j<=2;j++){
       const x=66+.11*j,h=.51-.06*abs(j);
       a.rail(x,.025,34,x,.96,34,.009,rust);
       a.box(x,.97+.065*sin(j),34,.075,h,.021,found?[.1,.61,.46]:[.99,.79,.41],1);
    }
    glass.push(a.done());
 }
 for(const c of album.cards){
    if(distance(c)>32)continue;
    draw(glass[+c.found],scene(c.x,.04+.069*sin(now+c.i),c.z),.26*now+c.i,0,1,false);
    if(!c.found)glow(scene(c.x,1.39,c.z),.135,ochre);
 }
}
function scorePanel(message=''){
 if(!album)return;
 updateLocalSound(true);
 const a=album.cards,c=a[selectedCard],placed=a.filter(v=>v.placed).length,wires=a.reduce((s,v)=>s+bits(v.wires),0);
 label($('counts'),a.filter(v=>v.found).length+'/12 found  ·  '+placed+' placed  ·  '+wires+'/24 leads');
 const list=$('available'),step=$('patch'),f=list.querySelector(':focus')?.textContent;
 list.replaceChildren();step.replaceChildren();
 function choice(parent,text,action,selected=false,disabled=false){
    const b=document.createElement('button');b.textContent=text;b.onclick=action;
    b.setAttribute('aria-pressed',String(selected));b.disabled=disabled;parent.append(b);return b;
 }
 for(const v of a)if(v.found){
    const b=choice(list,v.name+(v.wires===v.need?' ✓':''),()=>{selectedCard=v.i;sampleCard(v);scorePanel()},v===c);
    if(f===b.textContent)b.focus({preventScroll:true});
 }
 let help='Look for gold glass under the first bridge. Get close, then tap Recover or press E.';
 if(c?.found){
    if(!c.placed){
       help='Match '+c.name+' to its row by ear. Tap a row to hear it, then place the card.';
       choice(step,'Hear '+c.name,()=>sampleCard(c));
       choice(step,'Place card',()=>{
          if(aRow===c.lane){c.placed=true;saveBoard();sampleCard(c);scorePanel()}
          else label($('boardHelp'),'Try another row. '+c.name+' is still selected.');
       });
       for(let lane=0;lane<12;lane++)choice(step,'Row '+pad(lane+1),()=>{aRow=lane;sampleCard(album.order[lane]);scorePanel()},aRow===lane,album.order[lane].placed);
    }else{
       help=c.wires===c.need?'All leads connected for '+c.name+'.':'Connect '+c.name+' to its matching jacks.';
       jackNames.forEach((name,j)=>{
          const bit=1<<j;
          if(c.need&bit)choice(step,name+(c.wires&bit?' ✓':''),()=>{c.wires|=bit;saveBoard();sampleCard(c);scorePanel()},!!(c.wires&bit));
       });
    }
 }else if(a.some(v=>v.found))help='Choose a recovered fragment to begin.';
 if(placed===12&&wires===24){
    help='The patch is complete. Listen to either version from the pack.';
    ['Album','Tour'].forEach((name,i)=>choice(step,master===i?'Stop '+name:name,()=>{
       setSound(true);
       if(i===1&&!album.tour){album.tour=makeTrack(album.mix[1]);album.tracks.push(album.tour)}
       master=master===i?-1:i;
       if(master===i)(i?album.tour:album.bg).el.currentTime=0;
       updateLocalSound(true);scorePanel();
    },master===i));
 }
 label($('boardHelp'),message||help);
}
let aRow=-1;
function stopMaster(){
 if(master<0)return;
 master=-1;updateLocalSound(true);
}
function inspectScore(){if(album)openPanel(4);else openPanel(2)}
function setupPack(){
 $('attach').onclick=()=>{if(!field)setSound(true);$('packFile').click()};
 $('packFile').onchange=e=>loadPack(Array.from(e.target.files));
 $('scoreButton').onclick=inspectScore;$('returnMix').onclick=()=>selectPage(2);
 $('wash').onclick=wash;$('detach').onclick=detach;$('recover').onclick=recover;
 $('resumeMedia').onclick=()=>{
    if(!album)return;
    setSound(true);
    for(const track of album.tracks)track.level=-1;
    updateLocalSound(true);closePanel();
 };
 panel.addEventListener('close',()=>{stopMaster();updateLocalSound(true)});mediaUI();
}
