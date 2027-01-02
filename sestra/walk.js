'use strict';
const held=new Set(),panel=$('panel'),skyNames=['Sunbreak','Rain','Storm','Mist','Dusk'];
let seen=new Set(),ready=false,quality=0,dirty=true,drag=null,last=0,rendered=-1,frameWait=null,toast=0,canTilt=touch||navigator.maxTouchPoints>0;
let tilt=null,tiltGeneration=0,tiltTimer,prevSpot='',spot=null,chart=null,tiltForward=0,tiltTurn=0;
const show=(id,v)=>$(id).hidden=!v;
const label=(el,s)=>{if(el.textContent!==s)el.textContent=s};
const pad=n=>String(n).padStart(2,'0');
const links=['tape-shop','casting-hall','glasshouse','creamery','ilex','sump','sieve','north','market'];
const invitation=links.indexOf(location.hash.slice(1));
const northInvite=/^#north\/(-?\d{1,4})\/(-?\d{1,4})$/.exec(location.hash);
try{
 const state=JSON.parse(localStorage.getItem('sestra.web.1')||'{}');
 person=state.person===1?1:0;
 seen=new Set((state.visits||[]).filter(k=>places.some(v=>v.name===k)));
}catch{}
function remember(){
 try{localStorage.setItem('sestra.web.1',JSON.stringify({person,visits:Array.from(seen)}))}catch{}
}
function noteVisit(v){
 if(!seen.has(v.name)&&places.includes(v)){seen.add(v.name);remember()}
}
function say(s,time=3650){
 label($('notice'),s);show('notice',true);clearTimeout(toast);toast=setTimeout(()=>show('notice',false),time);
}
function identity(){
 const t=person?'Zoya':'Sasna';
 label($('choose').querySelector('span'),t);label($('identity').querySelector('b'),t);
 $('choose').title='Switch to '+(person?'Sasna':'Zoya');dirty=true;
}
function switchPerson(){person=1-person;identity();remember()}
function sky(){
 weather=(weather+1)%5;
 label($('skyName'),skyNames[weather]);label($('changeSky'),skyNames[weather]);
 $('weather').title=skyNames[weather]+' · Change weather';
 dirty=true;if(!panel.open)say(skyNames[weather],1400);
}
function pickQuality(){
 quality=(quality+1)%3;
 G.scale=quality===0?(G.cpu?.58:1):quality===1?(G.cpu?.32:.59):1.32;
 label($('quality'),'Detail · '+['Auto','Low','High'][quality]);dirty=true;
}
function cameraMode(){
 if(zone){say('Rooms use first person');return}
 third=!third;pitch=third?-.181:-.075;
 say(third?'Third person':'First person',1200);dirty=true;
}
function updateHud(){
 if(!started)return;
 const i=Math.round((player.x-66)/span),j=Math.round(player.z/span);
 const locationName=zone?places[zone-1].name:north?district(i,j):'Low Market';
 label($('district'),locationName);
 const active=!!(goal||moving||tilt);
 if(prevSpot!==String(active)){
   label($('walk').querySelector('span'),active?'Stop':'Walk');
   $('walk').querySelector('use').setAttribute('href',active?'#stop':'#foot');
   prevSpot=String(active);
 }
 show('view',!zone);
 show('weather',!zone);
 spot=null;
 if(!goal&&!north&&!zone)spot=places.find(v=>((v.room||v.gate)&&distance(v)<2.48));
 if(zone||spot||north&&distance({x:66,z:-3.55})<2.4){
   label($('visit'),zone?'Leave '+locationName:north?'Back to Low Market':spot.room?'Enter '+spot.name:'Cross North Arch');
   show('visit',true);
 }else show('visit',false);
 let status='';
 if(goal){
   let d=0,a=player;for(let pt of route){d+=distance(a,pt);a=pt}
   status=goal.name+'  ·  '+Math.ceil(d)+' m';
 }else if(!zone&&!north&&!spot){
   const k=makers.find(m=>distance(m)<3.6);
   if(k)status=k.name+'  ·  '+k.work;
 }else if(north&&!spot&&$('visit').hidden)status=address(i,j);
 label($('enroute'),status);
}
function interact(){
 if(zone||north&&distance({x:66,z:-3.55})<2.4){backToStreet();return}
 if(spot)enter(spot);else if(!zone)say('Walk up to a doorway or choose a stop on the map');
}
function begin(){
 if(started||!ready)return;
 document.body.classList.add('inside');
 show('intro',false);show('hud',true);show('district',true);show('help',true);show('tilt',canTilt);
 started=true;last=performance.now();dirty=true;
 if(!muted)setSound(true);
 noteVisit(places[8]);yaw=0;rest=0;
 if(northInvite){
    north=true;G.dirty=true;
    const i=Number(northInvite[1]),j=Number(northInvite[2]);
    placeAt(66+i*span,j*span,0);say(district(i,j)+'  ·  '+address(i,j));
 }else if(invitation>=0&&invitation<8)startTrip(places[invitation]);
 else say(touch?'Tap Walk and drag to steer, or choose a stop on the map.':'W A S D to walk  ·  Drag to look  ·  M for map',4800);
 updateHud();
}
function walkToggle(){
 if(goal||moving||tilt){halt()}else moving=true;
 updateHud();
}
function closePanel(){
 if(panel.open)panel.close();
 held.clear();last=performance.now();dirty=true;
}
function openPanel(map){
 if(!started)return;
 if(panel.open){closePanel();return}
 document.body.classList.remove('bare');held.clear();disableTilt();drag=null;
 label($('panelLabel'),map?(north?'Northern wards':'Low Market'):'Sestra');
 label($('panelTitle'),map?'Street map':'Walking in Sestra');
 show('settings',!map);show('atlas',map);show('tiltHelp',canTilt);show('keys',!touch);
 panel.classList.toggle('prefs',!map);
 panel.showModal();panel.scrollTop=0;
 if(map)drawMap();
}
function crossings(){
 const a=Math.round((player.x-66)/span),b=Math.round(player.z/span);
 return [[0,1],[1,0],[-1,0],[0,-1],[2,2],[-2,2],[2,-2],[-2,-2]].map(([u,v])=>{
    let i=a+u,j=b+v;
    return {northern:true,x:66+i*span,z:j*span,name:address(i,j),detail:district(i,j)};
 }).concat([{name:'Low Market',return:true}]);
}
function drawMap(){
 const plan=$('plan'),ctx=plan.getContext('2d'),w=plan.clientWidth,h=plan.clientHeight,k=min(2,devicePixelRatio||1);
 plan.width=w*k;plan.height=h*k;ctx.scale(k,k);
 const personAt=zone?places[zone-1]:player;
 const stops=north?crossings():places;
 label($('mapNote'),north?'Walk to a crossing, tap a street, or return to Low Market.':'Pick a stop or tap a street. Your traveler will walk there.');
 const zoom=north?min((w-22)/150,(h-22)/150):min((w-30)/143,(h-24)/78);
 const cx=north?Math.round((player.x-66)/span)*span+66:66,cz=north?Math.round(player.z/span)*span:34;
 const xy=(x,z)=>[w/2+(x-cx)*zoom,h/2-(z-cz)*zoom];
 const pins=stops.map(s=>xy(s.x,s.z));
 if(!north){
   // The visitor, Sump and the shop are only a few metres apart.
   // Keep the three touch targets legible with short leader lines.
   const [x,y]=pins[8];pins[8]=[x,y+12];pins[5]=[x,y-18];pins[0]=[x+24,y-5];
 }
 chart={w,h,zoom,cx,cz,stops,xy,pins};
 ctx.lineWidth=1;ctx.strokeStyle='#304142';ctx.fillStyle='#203031';
 const rect=(x,z,a,b)=>{let [u,v]=xy(x-a/2,z+b/2);ctx.fillRect(u,v,a*zoom,b*zoom);ctx.strokeRect(u,v,a*zoom,b*zoom)};
 if(north){
    const i=Math.round((cx-66)/span),j=Math.round(cz/span);
    for(let m=i-11;m<=i+11;m++)for(let n=j-5;n<=j+5;n++){
       let l=lot(m,n);if(!l.plaza)rect(l.x,l.z,l.w,l.d)
    }
 }else for(const [x,z,a,b] of world.blocks)rect(x,z,a,b);
 if(route.length){
    ctx.strokeStyle='#ffd4a2';ctx.setLineDash([3,3]);ctx.beginPath();ctx.moveTo(...xy(personAt.x,personAt.z));
    for(let v of route)ctx.lineTo(...xy(v.x,v.z));ctx.stroke();ctx.setLineDash([]);
 }
 const controls=$('stops');controls.replaceChildren();
 ctx.textAlign='center';ctx.textBaseline='middle';ctx.font='bold 11px monospace';
 const dot=(x,z,r,c)=>{ctx.fillStyle=c;ctx.beginPath();ctx.arc(x,z,r,0,tau);ctx.fill()};
 stops.forEach((s,j)=>{
   const seenHere=seen.has(s.name),t=document.createElement('button'),n=document.createElement('span');
   n.textContent=pad(j+1);if(seenHere)n.className='visited';
   t.append(n,document.createTextNode(s.name));t.title=s.detail||s.name;t.setAttribute('aria-label',s.name);
   t.onclick=()=>startTrip(s);controls.append(t);
   if(s.return)return;
   const [u,v]=pins[j];
   ctx.strokeStyle='#ebdfba91';ctx.beginPath();ctx.moveTo(u,v);ctx.lineTo(...xy(s.x,s.z));ctx.stroke();
   dot(u,v,9.8,'#0c1110');dot(u,v,8.5,seenHere?'#a2d7cc':'#ffbe86');
   ctx.fillStyle='#0b1414';ctx.fillText(j+1,u,v);
 });
 const [a,b]=xy(personAt.x,personAt.z);ctx.save();ctx.translate(a,b);ctx.rotate(yaw);ctx.scale(.74,.74);
 ctx.beginPath();ctx.moveTo(0,-10);ctx.lineTo(6,7);ctx.lineTo(0,4);ctx.lineTo(-6,7);ctx.closePath();
 ctx.fillStyle='#fcf9eb';ctx.strokeStyle='#172525';ctx.lineWidth=2;ctx.fill();ctx.stroke();ctx.restore();
}
$('plan').onclick=e=>{
 const {w,h,zoom,cx,cz,stops}=chart;
 const pt={x:(e.offsetX-w/2)/zoom+cx,z:(h/2-e.offsetY)/zoom+cz};
 const hits=chart.pins.map(([x,y],j)=>({j,d:hypot(e.offsetX-x,e.offsetY-y)})).filter(t=>t.d<=15);
 if(hits.length){startTrip(stops[hits.sort((a,b)=>a.d-b.d)[0].j]);return}
 if(!north){pt.x=clamp(pt.x,-4,136);pt.z=clamp(pt.z,-4,71)}
 else {pt.x=clamp(pt.x,player.x-82,player.x+82);pt.z=clamp(pt.z,player.z-82,player.z+82)}
 startTrip({...pt,northern:north,name:north?'North walk':'Street walk'});
};
function disableTilt(){
 ++tiltGeneration;clearTimeout(tiltTimer);
 window.removeEventListener('deviceorientation',sensor);
 tilt=null;tiltForward=tiltTurn=0;$('tilt').setAttribute('aria-pressed','false');
}
function sensor(e){
 if(!tilt||!Number.isFinite(e.beta)||!Number.isFinite(e.gamma))return;
 // Rotate the gravity vector into the screen's axes. Reading deltas from
 // the first comfortable pose avoids requiring a flat or upright phone.
 let orient=(screen.orientation?.angle??window.orientation??0)*pi/180;
 let b=e.beta*pi/180,g=e.gamma*pi/180,u=sin(g)*cos(b),v=sin(b),back=cos(b)*cos(g);
 let x=u*cos(orient)+v*sin(orient),y=v*cos(orient)-u*sin(orient);
 let forward=atan2(y,back),lean=Math.asin(clamp(x,-1,1));
 if(tilt.neutral==null||orient!==tilt.angle){
    clearTimeout(tiltTimer);tilt.neutral=forward;tilt.roll=lean;tilt.angle=orient;
    say('Tilt away to walk, toward you to back up. Lean to turn.',4200);
 }
 const axis=(value,dead,range)=>Math.sign(value)*clamp((abs(value)-dead)/range,0,1);
 tilt.forward=axis(wrap(tilt.neutral-forward),.065,.26);
 tilt.turn=axis(lean-tilt.roll,.078,.285);
}
async function toggleTilt(){
 if(tilt){disableTilt();say('Tilt off',1400);return}
 halt();const id=tiltGeneration;
 try{
    const motion=window.DeviceOrientationEvent;
    if(!motion||!isSecureContext)throw Error();
    if(typeof motion.requestPermission==='function'&&await motion.requestPermission()!=='granted')throw Error();
    if(id!==tiltGeneration)return;
    tilt={forward:0,turn:0};$('tilt').setAttribute('aria-pressed','true');
    window.addEventListener('deviceorientation',sensor);
    tiltTimer=setTimeout(()=>{if(tilt&&tilt.neutral==null){disableTilt();say('No tilt sensor found. Tap Walk or open the map.')}},3200);
 }catch{disableTilt();say('Tilt is unavailable. Tap Walk or open the map.')}
}
async function sharePlace(){
 const near=zone?zone-1:north?7:goal&&places.includes(goal)?places.indexOf(goal):places.findIndex(v=>distance(v)<3.4);
 const url=new URL(location.href);url.search='';url.hash=near>=0&&near<8?links[near]:'';
 let title=near>=0&&near<8?places[near].name+' · Sestra':'Low Market · Sestra';
 if(north){
   const target=goal?.northern?goal:player;
   const i=Math.round((target.x-66)/span),j=Math.round(target.z/span);
   if(abs(i)<=9999&&abs(j)<=9999){
      url.hash='north/'+i+'/'+j;title=district(i,j)+' · '+address(i,j)+' · Sestra';
   }
 }
 try{
    if(navigator.share){await navigator.share({title,url:url.href});return}
    await navigator.clipboard.writeText(url.href);say('Link copied  ·  '+title);
 }catch(err){if(err.name!=='AbortError')prompt('Copy this link',url.href)}
}
$('begin').onclick=begin;$('walk').onclick=walkToggle;
$('choose').onclick=$('identity').onclick=switchPerson;
$('sound').onclick=()=>setSound(muted||!consented);
$('share').onclick=sharePlace;$('help').onclick=()=>openPanel(false);
$('map').onclick=()=>openPanel(true);$('close').onclick=closePanel;
$('visit').onclick=interact;$('tilt').onclick=toggleTilt;$('view').onclick=cameraMode;
$('weather').onclick=$('changeSky').onclick=sky;$('quality').onclick=pickQuality;
$('home').onclick=()=>{closePanel();backToStreet();placeAt(0,0,0);say('Low Market  ·  South entrance')};
$('quiet').onclick=()=>{closePanel();document.body.classList.add('bare');say('Tap the street or press H to restore controls',2600)};
$('reroll').onclick=()=>{closePanel();setSound(true);field?.seed();say('New resonances')};
panel.addEventListener('cancel',e=>{e.preventDefault();closePanel()});
panel.addEventListener('click',e=>{if(e.target===panel){const r=panel.getBoundingClientRect();if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)closePanel()}});
addEventListener('resize',()=>{dirty=true;if(panel.open&&!$('atlas').hidden)drawMap()});
canvas.addEventListener('contextmenu',e=>e.preventDefault());
canvas.onpointerdown=e=>{
 if(document.body.classList.contains('bare')){document.body.classList.remove('bare');return}
 if(!ready||drag||panel.open)return;
 drag={x:e.clientX,y:e.clientY,id:e.pointerId};canvas.setPointerCapture(e.pointerId);
};
canvas.onpointermove=e=>{
 if(!drag||drag.id!==e.pointerId)return;
 const dx=e.clientX-drag.x,dy=e.clientY-drag.y;
 if(goal&&hypot(dx,dy)<2)return;
 if(goal)halt();
 yaw-=dx*(touch?.0075:.0056);pitch=clamp(pitch+dy*.0045,zone||!third?-1.28:-.75,zone||!third?1.28:.374);
 drag.x=e.clientX;drag.y=e.clientY;dirty=true;
};
canvas.onlostpointercapture=()=>drag=null;
addEventListener('keydown',e=>{
 if(!ready||e.altKey||e.ctrlKey||e.metaKey)return;
 const k=e.code;
 if(panel.open){if(k==='KeyM')closePanel();return}
 if(e.target.tagName==='BUTTON'&&(k==='Enter'||k==='Space')&&e.target.matches(':focus-visible'))return;
 if(!started){
    if(k==='Enter'||k==='Space'||k==='KeyM'||k==='KeyW'){e.preventDefault();begin();if(k==='KeyM')openPanel(true);if(k==='KeyW')held.add(k)}
    return;
 }
 if(['KeyW','KeyA','KeyS','KeyD','ArrowUp','ArrowDown','ArrowLeft','ArrowRight','ShiftLeft','ShiftRight'].includes(k)){
    e.preventDefault();if(goal||tilt)halt();
    if(!k.startsWith('Arrow')&&!k.startsWith('Shift'))moving=false;
    held.add(k);return;
 }
 if(e.repeat)return;
 let actions={KeyE:interact,KeyV:cameraMode,KeyM:()=>openPanel(true),KeyR:sky,KeyH:()=>document.body.classList.toggle('bare'),KeyN:()=>$('reroll').click(),Space:walkToggle,Slash:()=>openPanel(false),Escape:()=>{halt();document.body.classList.remove('bare')}};
 if(actions[k]){e.preventDefault();actions[k]()}
});
addEventListener('keyup',e=>held.delete(e.code));
addEventListener('blur',()=>{held.clear();drag=null;disableTilt()});
document.addEventListener('visibilitychange',()=>{
 last=performance.now();dirty=true;
 if(document.hidden){held.clear();disableTilt();field?.ctx.suspend().catch(()=>{})}
 else if(field&&!muted)field.ctx.resume().catch(()=>setSound(false));
});
function logic(delta){
 const key=k=>held.has(k)?1:0;
 let turn=key('ArrowRight')-key('ArrowLeft');
 const x=key('KeyD')-key('KeyA'),z=moving?1:max(key('KeyW'),key('ArrowUp'))-max(key('KeyS'),key('ArrowDown'));
 for(let remaining=delta;remaining>.00001;){
    const dt=min(.025,remaining);remaining-=dt;
    now+=dt;
    if(!started)continue;
    if(tilt){
       tiltForward=lerp(tiltForward,tilt.forward,1-exp(-10*dt));tiltTurn=lerp(tiltTurn,tilt.turn,1-exp(-9*dt));
       if(abs(tiltForward)<.008)tiltForward=0;if(abs(tiltTurn)<.008)tiltTurn=0;
    }
    yaw+=dt*(1.96*turn+1.41*tiltTurn);
    const oldZone=zone,oldNorth=north;
    advance(dt,x,z+tiltForward,held.has('ShiftLeft')||held.has('ShiftRight'));
    if(zone!==oldZone||north!==oldNorth)break;
 }
 updateHud();if(field&&!muted)field.update();
}
let meanFrame=0,frames=0;
function paintStreet(t){
 if(frameWait){
    if(gl.clientWaitSync(frameWait,0,0)===gl.TIMEOUT_EXPIRED)return;
    gl.deleteSync(frameWait);frameWait=null;
 }
 if(!dirty){
    if(panel.open||(!started&&(G.cpu||matchMedia('(prefers-reduced-motion:reduce)').matches)))return;
    if(t-rendered<(G.cpu?100:!started?46:touch?28:13))return;
 }
 if(started&&!dirty&&!quality&&rendered>0){
    meanFrame+=min(230,t-rendered);frames++;
    if(frames>=(G.cpu?3:24)){
       const avg=meanFrame/frames;meanFrame=frames=0;
       if(avg>52)G.scale=max(G.cpu?.34:.54,G.scale*(G.cpu?.63:.85));
       else if(avg<26&&!G.cpu&&G.scale<1)G.scale=min(1,G.scale*1.045);
    }
 }
 viewFrame(camera());rendered=t;dirty=false;
 frameWait=gl.fenceSync(gl.SYNC_GPU_COMMANDS_COMPLETE,0);gl.flush();
}
function tick(t){
 const dt=min(.28,max(0,(t-last)/1000));last=t;
 if(!document.hidden&&!gl.isContextLost()){
    if(!panel.open)logic(dt);
    paintStreet(t);
 }
 requestAnimationFrame(tick);
}
function failure(err){
 console.error(err);show('startButtons',false);show('loading',true);show('listen',false);
 label($('loading'),'The 3D street couldn’t open. Try this link in an up-to-date Chrome, Firefox or Safari with WebGL 2 enabled.');
}
canvas.addEventListener('webglcontextlost',e=>{e.preventDefault();halt();say('Graphics paused. Waiting for the browser to restore the street.',10000)});
canvas.addEventListener('webglcontextrestored',()=>location.reload());
(async()=>{
 identity();initRenderer();await loadCity();streetWorks();yaw=.055;
 paintStreet(performance.now());last=performance.now();
 show('loading',false);show('startButtons',true);
 if(northInvite){
   const i=Number(northInvite[1]),j=Number(northInvite[2]);
   label($('intro').querySelector('.overline'),'North wards  /  '+address(i,j));
   label(document.querySelector('h1'),district(i,j));
 }else if(invitation>=0&&invitation<8){
   label($('begin').querySelector('span'),'Start walk');
   label($('intro').querySelector('.overline'),'To '+places[invitation].name);
 }
 ready=true;requestAnimationFrame(tick);
})().catch(failure);
