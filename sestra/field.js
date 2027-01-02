'use strict';
// Each collected card is a small reproducible description until the visitor
// asks for a project. The performance and the export share the same voice.
const audience=[],changes=[0,0,0],streetPieces=[],findKey='sestra.cards.1',RATE=48000;
let solo=false,walkers=true,finds=[],reelMesh,working=false,ringing=[],inMemory=false;
const makerHz=i=>[176,78.5,233][i]*(1+.023*(changes[i]%8));
const reel={x:-1.54,z:4.4,name:'South entrance',full:true};
function setupField(){
 try{
   const state=JSON.parse(localStorage.getItem(findKey)||'{}');
   changes.forEach((v,i)=>changes[i]=clamp(Number(state.turn?.[i])|0,0,100000));
   finds=(state.items||[]).filter(f=>f&&typeof f.name==='string'&&Number.isInteger(f.seed)&&f.hz>25&&f.hz<550&&Number.isInteger(f.artist)&&f.artist>=0&&f.artist<3).slice(0,16);
 }catch{}
 world.paths.forEach((p,i)=>audience.push({x:p[0],z:p[1],name:'Walker '+pad(i+1),id:100+i,hz:83+codeFor(i,5)%180,artist:i%3}));
 for(const [i,[x,z]] of [[2.1,22],[29.6,33.5],[46,50],[88,18],[103,44],[132,19],[73,66],[18.65,59]].entries()){
    streetPieces.push({x,z,id:20+i,artist:i%3,hz:65+codeFor(i,23)%211,name:'Street work '+pad(i+1)});
 }
 const a=atelier();
 a.box(66,.48,34,.43,.96,.26,iron);a.box(66,1.12,34,.78,.53,.18,rust);
 for(const x of [65.82,66.18]){
    for(let i=0;i<18;i++){
       let u=i*tau/18,v=u+tau/18;
       a.rail(x+.149*cos(u),1.17+.149*sin(u),33.872,x+.149*cos(v),1.17+.149*sin(v),33.872,.023,linen,1);
       if(i%6===0)a.rail(x,1.17,33.87,x+.141*cos(u),1.17+.141*sin(u),33.87,.021,ochre,1);
    }
    a.halo(x,1.17,33.86,.082,ochre);
 }
 reelMesh=a.done();
}
function showRelics(draw,glow){
 draw(reelMesh,scene(reel.x,0,reel.z));
 glow(scene(reel.x,.93,reel.z-.14),.1+.032*sin(now*3),ochre);
}
function saveFinds(){
 try{localStorage.setItem(findKey,JSON.stringify({items:finds,turn:changes}));inMemory=false}catch{inMemory=true}
}
function imprint(obj){
 let artist=obj.artist??0;
 let seed=codeFor(obj.id||0,dayStamp()+changes[artist]*13);
 return {seed,artist,name:obj.name,hz:obj.hz||makerHz(artist),full:!!obj.full};
}
function nearest(body){
 let best,d=Infinity;
 for(let a of body){
    let r=distance(a);if(r<d){best=a;d=r}
 }
 return best;
}
function bench(i){return {...makers[i],id:i+1,artist:i,name:makers[i].name+' / '+makers[i].work}}
function currentFind(far=false){
 if(!started||car!==null||ride)return null;
 if(zone>=6){
    if(floorNo&&player.z<3.64&&abs(player.x)<2.36)return imprint({name:roomTarget.name,id:zone*112,artist:zone%3,full:true});
    const {w,d}=roomTarget;
    let works=Array.from({length:4},(_,i)=>{
       let id=zone*8+floorNo*4+i;
       return {x:w*.247*(i%2?1:-1),z:d*(i<2?.273:.727),id:300+id,name:roomTarget.name+' / '+(floorNo*4+i+1),artist:id%3,hz:83+codeFor(id,4)%170};
    });
    const pick=nearest(works);
    if(distance(pick)<3.3||far)return imprint(pick);
    return null;
 }
 if(zone)return far||player.z>depth[zone]*.56?imprint({name:roomTarget.name,id:zone*14+inspection,artist:zone%3}):null;
 if(north){
    let i=Math.round((player.x-66)/span),j=Math.round(player.z/span),id=codeFor(i,j);
    if(far||hypot(player.x-68.47-i*span,player.z-2.36-j*span)<3.5)
       return imprint({id,name:district(i,j)+' '+address(i,j),artist:id%3,hz:55+id%187});
    return null;
 }
 if(distance(reel)<2.42)return imprint(reel);
 const w=nearest(makers);
 if(distance(w)<3.45)return imprint(bench(makers.indexOf(w)));
 const p=nearest(streetPieces);
 if(distance(p)<2.72)return imprint(p);
 const walker=nearest(audience);
 if(walker&&distance(walker)<1.83&&(walker.x-player.x)*sin(yaw)+(walker.z-player.z)*cos(yaw)>.05)return imprint(walker);
 return far?imprint(bench(makers.indexOf(w))):null;
}
function collectHere(){
 const f=currentFind();
 if(!f){say('Stand near a work, face a walker or look for the brass reels.');return}
 finds=[f,...finds.filter(v=>v.seed!==f.seed||v.name!==f.name)].slice(0,16);saveFinds();
 disableTilt();selectPage(2);$('findHint').scrollIntoView({block:'nearest'});
 $('finds').firstElementChild?.scrollIntoView({block:'nearest'});
}
let lastZip;
function updateStudio(){
 const f=currentFind(),w=f||currentFind(true);
 label($('atWork'),w?.name||'Street resonances');
 label($('workshops'),solo?'City mix':'Workshop solo');
 label($('listeners'),walkers?'Walkers on':'Walkers off');
 label($('record'),recording?'Stop take':'Record sound');label($('film'),recording?'Stop take':'Record film');
 label($('pick'),f?.full?'Take composition':'Take card');$('pick').disabled=!f;
 label($('findHint'),(f?f.name+'  ·  ':zone>=6?'Look for the reel upstairs. ': 'Look for twin brass reels at the south entrance. ')+(finds.length?'Last 16 finds '+(inMemory?'in this tab.':'on this device.')+' Unzip the project, then open the .tsr in TapeSister.':'Approach a work or face a walker to take a card.'));
 const container=$('finds');container.replaceChildren();
 for(const f of finds){
    const row=document.createElement('div'),label=document.createElement('span'),button=document.createElement('button');
    row.className='saved';label.textContent=f.name+'  ·  '+(f.full?'14 cards':'1 card');button.textContent='Make ZIP';
    button.onclick=async()=>{
       if(working)return;
       working=true;button.disabled=true;button.textContent='Making…';
       try{
          const [data,name]=await project(f);const link=saveLink(data,name+'.zip');
          if(lastZip){
             URL.revokeObjectURL(lastZip.link.href);lastZip.link.replaceWith(lastZip.button);
             lastZip.button.disabled=false;lastZip.button.textContent='Make ZIP';
          }
          lastZip={f,link,button};link.textContent='Save ZIP';
          if(row.isConnected)button.replaceWith(link);else updateStudio();
       }catch(e){console.warn(e);button.textContent='Retry ZIP';button.disabled=false}
       finally{working=false}
    };
    row.append(label,lastZip?.f===f?lastZip.link:button);container.append(row);
 }
}
function sourceFor(f,n=0){
 const rand=rng(f.seed+n*60379),b=Array.from({length:8},rand);
 return {name:n?makers[(f.artist+n)%3].name+' / '+(n+1):f.name,b,hz:f.hz*[1,.753,1.496,.506,1.126][n],artist:(f.artist+n)%3,seed:f.seed+n,frames:Math.round(RATE*(10.8+3.4*b[7]))};
}
function soundBody(s,preview=false){
 const n=preview?min(s.frames,RATE*5):s.frames,l=new Float32Array(n),r=new Float32Array(n);
 const b=s.b,hz=s.hz,step=(s.frames/RATE-2.4)/8;
 let rand=rng(s.seed+7511),air=0,phase=0,c=0,excite=0,next=0,k=0,peak=.000001;
 const ratio=[2.071,1.468,3.012][s.artist]+b[1]*.097;
 const filt=1-exp(-tau*hz*1.7/RATE),fade=exp(-(1.13+2.7*b[3])/RATE);
 let pressure=0,pan=0,bow=0,warp=0;
 for(let i=0;i<n;i++){
    let t=i/RATE;
    if(t>=next&&k<8){excite=b[k]*.7+.3;next=step*(k+1)+.2*step*b[(k+3)%8];k++}
    if(!(i%64)){
       pan=.38*sin(t*(.28+.47*b[4])+b[0]*tau);
       bow=.54+.31*sin(t*(1.4+b[2])+b[6]*tau);
       warp=hz*tau/RATE*(1+.002*sin(t*.63)+.005*excite);
    }
    excite*=fade;pressure+=(excite-pressure)*.00053;
    phase+=warp;c+=warp*ratio;
    air+=filt*(rand()*2-1-air);
    const env=min(1,t/.06,(n-i)/RATE/(preview?.44:1.8));
    const low=sin(phase*.5017)*(.075+.142*bow),mid=sin(phase+.26*sin(c))*(.126+.22*pressure);
    const high=sin(c)*(.21*pressure+.064*bow)+air*(.17+.5*b[5])*pressure;
    const near=(low+mid+high)*(1-pan),far=(low+.81*mid+sin(phase*1.003)*.061+.74*high)*(1+pan);
    l[i]=(near+(i>11711?.22*r[i-11711]:0))*env;r[i]=(far+(i>15473?.25*l[i-15473]:0))*env;
    peak=max(peak,abs(l[i]),abs(r[i]));
 }
 for(let i=0;i<n;i++){l[i]*=.46/peak;r[i]*=.46/peak}
 return [l,r];
}
function ring(mode){
 setSound(true);if(!field||muted)return;
 let f=currentFind(true)||imprint(bench(0)),i=f.artist;
 if(mode===2){
    let j=(i+1+(sin(yaw)<0?1:0))%3;
    changes[i]++;changes[j]+=2;saveFinds();
    say(makers[i].name+' → '+makers[j].name+'  ·  Local pulse');
    f=imprint(bench(j));
 }else say(mode?'Three voices  ·  '+makers[i].name:f.name);
 const ctx=field.ctx;
 for(const node of ringing)try{node.stop()}catch{}
 ringing=[];
 let when;
 for(let n=0;n<(mode===1?3:1);n++){
    const s=sourceFor(n?imprint(bench((i+n)%3)):f),[l,r]=soundBody(s,true);
    const b=ctx.createBuffer(2,l.length,RATE),node=ctx.createBufferSource(),g=ctx.createGain();
    b.copyToChannel(l,0);b.copyToChannel(r,1);node.buffer=b;
    g.gain.value=mode===1?.37:.55;node.connect(g);g.connect(field.bus);g.connect(field.echo);
    if(!n)when=ctx.currentTime+.04;
    node.start(when+n*1.52);ringing.push(node);node.onended=()=>{node.disconnect();g.disconnect()};
 }
}

// TapeSister project v2 with a v14 Mosaic page and independent PCM stems.
function planCards(src){
 if(src.length===1)return {events:[[0,0,src[0].frames/RATE,0,1,.022,.32]],markers:[[0,'Found']]};
 const beat=3.63+src[0].b[2]*1.07+.17*src[0].artist,events=[];
 const order=src.map((_,i)=>i),random=rng(src[0].seed);
 for(let i=4;i>0;i--){let j=floor(random()*(i+1));[order[i],order[j]]=[order[j],order[i]]}
 for(const [section,steps] of [[0,1.55,3.1],[4,4.52,5.4,6.5,7.2,8.26,9.2],[10.1,11.5,13.2,15.1]].entries()){
    steps.forEach((pos,k)=>{
       const i=order[(k+section)%5],m=src[i],b=m.b;
       const t=pos*beat+(pos?b[(k+2)%8]*.68:0),len=m.frames/RATE*(section===1?.68+.32*b[4]:1);
       const pan=((k+section)%2?1:-1)*(.11+.56*b[k%8]);
       events.push([i,t,len,pan,.48+.19*b[6],.02+b[0]*(section===1?.23:1.2),1.36+b[5]*2.11].map(x=>Math.round(x*10000)/10000));
    });
 }
 return {events,markers:[[0,'The approach'],[beat*4,'Passing'],[beat*10,'Residue']]};
}
function mosaic(src,events,markers){
 const hex=(text,n)=>Array.from(encodeText(text).slice(0,n-1),k=>k.toString(16).padStart(2,'0')).join('').padEnd(n*2,'0');
 const rows=['TAPESISTER_MOSAIC 14','SETTINGS 0 1 1','SPACING 1',...Array(5).fill('VIEW 0 0 0 0 0'),'LOOP 0 0'];
 for(let j=0;j<16;j++){
    const [t,name]=markers[j]||[0,''];
    rows.push('MARKER '+(+!!name)+' '+t.toFixed(6)+' '+hex(name,32));
 }
 rows.push('VOLUME 257',...Array(257).fill('1'));
 events.forEach(([i,t,len,pan,gain,fi,fo],j)=>{
    rows.push('PATTERN 0',[j+1,i,t,len,24+132*i,110,0,src[i].frames,0,0,0,1,gain,
       60,0,60,0,0,0,0,hex(src[i].name,64),0,0,pan,fi,fo].join(' '),'ROUTE 0 0 0'+' 0'.repeat(66),'EQ 0 0');
 });
 return rows.join('\n')+'\n';
}
const crcTable=Uint32Array.from({length:256},(_,c)=>{
 for(let i=0;i<8;i++)c=(c>>>1)^((c&1)?0xedb88320:0);return c;
});
function zipStore(){
 const files=[],index=[];let size=0,count=0;
 function header(n){
    const a=new Uint8Array(n),d=new DataView(a.buffer);
    return [a,(i,v)=>d.setUint16(i,v,true),(i,v)=>d.setUint32(i,v,true)];
 }
 async function add(name,content){
    const blob=new Blob([content]),key=encodeText(name);
    const data=new Uint8Array(await blob.arrayBuffer());
    let crc=-1;for(let i=0;i<data.length;i++)crc=(crc>>>8)^crcTable[(crc^data[i])&255];
    const [h,u,v]=header(30),[c,U,V]=header(46);
    v(0,0x04034b50);u(4,20);u(6,2048);u(12,33);v(14,~crc);
    v(18,data.length);v(22,data.length);u(26,key.length);
    V(0,0x02014b50);U(4,20);c.set(h.subarray(4),6);V(42,size);
    files.push(h,key,blob);index.push(c,key);
    size+=30+key.length+data.length;count++;
 }
 function finish(){
    const [h,u,v]=header(22);
    v(0,0x06054b50);u(8,count);u(10,count);v(12,index.reduce((n,b)=>n+b.length,0));v(16,size);
    return new Blob([...files,...index,h],{type:'application/zip'});
 }
 return {add,finish};
}
async function project(f){
 const name='Sestra-'+makers[f.artist].name+'-'+f.seed.toString(36);
 const zip=zipStore(),add=(k,v)=>zip.add(name+'/'+k,v);
 const src=Array.from({length:f.full?5:1},(_,n)=>sourceFor(f,n));
 const {events,markers}=planCards(src);
 await add(name+'.tsr',Uint8Array.from(atob(world.blank),c=>c.charCodeAt(0)));
 await add('manifest.txt','TAPESISTER_PROJECT 2\nproject='+name+'.tsr\npage_count=1\nactive_page=0\nrecord_bank=0\nmosaic=1\nsister_tracker=0\n');
 await add('project-data/mosaic.tsm',mosaic(src,events,markers));
 await add('Origin.json',JSON.stringify({title:f.name,edition:'Low Market / Web',sources:src,events,markers},null,2));
 await add('Readme.txt',f.name+'\nSestra    /    Low Market\n\nUnzip this folder. Open '+name+'.tsr in TapeSister and go to Mosaic.\nKeep the project-data directory with the project. Listen.wav is a stereo reference.\n');
 const length=Math.ceil(max(...events.map(e=>e[1]+e[2]))*RATE)+1;
 const left=new Float32Array(length),right=new Float32Array(length);
 for(const [i,m] of src.entries()){
    await new Promise(resolve=>setTimeout(resolve,12));
    const [l,r]=soundBody(m);
    await add('project-data/mosaic-00'+i+'.wav',wav([pcm24(l,r)],RATE));
    for(const [index,t,d,pan,g,fi,fo] of events){
       if(index!==i)continue;
       let start=Math.round(t*RATE),n=min(l.length,Math.round(d*RATE)),gl=g*sqrt(min(1,1-pan)),gr=g*sqrt(min(1,1+pan));
       for(let j=0;j<n;j++){
          let edge=min(1,j/(fi*RATE),(n-j)/(fo*RATE));
          left[j+start]+=l[j]*gl*edge;right[j+start]+=r[j]*gr*edge;
       }
    }
 }
 await add('Listen.wav',wav([pcm24(left,right)],RATE));
 return [zip.finish(),name];
}
