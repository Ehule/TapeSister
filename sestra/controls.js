'use strict';
let page=0,lastAction='',perfStart=0,perfFrames=0,actualFPS=0;
const pointsDown=new Map();
const modals=['atlas','rides','mixer','settings'],tabs=['stroll','destinations','listenTab','toolsTab'];
function selectPage(n){
 if(n!==4)stopMaster();show("board",n===4);page=n;clearInput();sampleAt=0;
 label($('panelLabel'),north?'Northern wards':'Sestra  /  Low Market');
 label($('panelTitle'),['Street map','Vans & rooms','Listening tools','Walking in Sestra','Unmade Light'][n]);
 for(let j=0;j<4;j++){
    show(modals[j],j===n);$(tabs[j]).classList.toggle('on',j===n);
    $(tabs[j]).setAttribute('aria-pressed',String(j===n));
 }
 panel.classList.toggle('prefs',n===3);
 show('tiltHelp',canTilt);show('keys',!touch);show('roomControls',zone===4);
 show('faceMenu',!zone&&car===null);show('identity',car===null);
 show('coat',person!==2);
 label($('seat'),benchSeat?'Stand up':'Take a seat');label($('rail'),upper?'Back to floor':'Upper rail');
 if(!panel.open)panel.showModal();
 panel.scrollTop=0;
 if(n===0){drawMap();label($('tour'),tour?'Stop city walk':'Continuous walk')}
 if(n===1){
    const buttons=$('addresses');buttons.replaceChildren();
    [...cabins,...halls].forEach((v,j)=>{
       const b=document.createElement('button'),span=document.createElement('span');
       span.textContent=pad(j+1);b.setAttribute('aria-label',v.name);
       b.append(span,document.createTextNode(v.name));b.onclick=()=>startTrip(v);buttons.append(b);
    });
 }
 if(n===2){updateStudio();mediaUI()}
 if(n===4)scorePanel();
 D.panel(n);
}
function openPanel(map){
 if(!started)return;
 const n=map===true?0:map===false?3:map;
 if(panel.open&&page===n){closePanel();return}
 if(car!==null){speed=swipe=steer=0;moving=reverse=false}
 disableTilt();document.body.classList.remove('bare');show('notice',false);
 selectPage(n);
}
function nearbyAction(){
 if(goal||car!==null||ride)return null;
 if(zone){
    if(liftHere())return [floorNo?'Lift down':'Lift up',lift];
    if(ferryHere())return ['Ride ferry',useFerry];
    if(zone===4)return [upper?'Back to floor':benchSeat?'Stand up':'Leave Creamery',()=>upper||benchSeat?creamery():backToStreet()];
    if(zone===5&&abs(player.x)>5&&player.x<0&&min(abs(player.z-7),abs(player.z-39))<4)return ['Change print',cyclePlate];
    return ['Street',backToStreet];
 }
 if(north)return distance({x:66,z:-3.55})<2.4?['Low Market',backToStreet]:null;
 const van=nearCar();
 if(van!==-1)return ['Board van',()=>board(van)];
 let place=[...places.slice(0,4),river,...halls,places[7]].find(s=>distance(s)<2.46);
 if(place)return [place.gate?'Cross North Arch':'Enter '+place.name,()=>enter(place)];
 return null;
}
function interact(){
 if(D.mode){D.interact();return}
 if(car!==null){dismount();return}
 if(closeFragment()){recover();return}
 const a=nearbyAction();if(a)a[1]();
 else if(currentFind())collectHere();
 else say('Move closer to a van, doorway or artwork');
}
function updateHud(){
 if(!started)return;
 const i=Math.round((player.x-66)/span),j=Math.round(player.z/span);
 const driving=car!==null,active=!!(goal||moving||tilt||reverse||D.auto||manualWalk());
 label($('district'),D.mode?D.title[D.mode]:driving?cabNames[car]:zone?roomTitle():north?district(i,j):'Low Market');
 const action=[active,driving,reverse,zone,closeup,D.mode].join('/');
 if(action!==lastAction){
    lastAction=action;
    label($('walk').querySelector('span'),driving?(active?'Brake':'Drive'):(active?'Stop':'Walk'));
    $('walk').querySelector('use').setAttribute('href',active?'#stop':driving?'#vanIcon':'#foot');
    document.body.classList.toggle('driving',driving);
    show('drivebar',driving);show('view',!zone||zone===5);show('weather',!zone||zone===5);
    show('swap',closeup&&!zone&&!driving);show('face',!zone&&!driving);$('face').setAttribute('aria-pressed',String(closeup));
    $('face').setAttribute('aria-label',closeup?'Reset camera':'Face close-up');
    $('backward').classList.toggle('active',reverse);
 }
 if(D.mode){D.hud();updateCounter();return}
 const a=nearbyAction();
 const fragment=closeFragment();show('recover',!!fragment);show('visit',!!a);if(a)label($('visit'),a[0]);
 const f=!fragment&&!goal&&!driving&&!ride&&!closeup?currentFind():null;
 show('collect',!!f);if(f)label($('collect'),f.full?'Take composition':'Take card');
 let status='';
 if(driving){
    status=(speed<0?'R  ':'')+Math.round(abs(speed)*3.6)+' km/h';
    if(braking)status='Braking';
 }else if(goal){
    let d=0,a=player;for(let pt of route){d+=distance(a,pt);a=pt}
    status=tour?'City walk  ·  '+paceLabels[pace]:goal.name+'  ·  '+Math.ceil(d)+' m';
 }else if(!zone&&!north&&!a&&!closeup){
    const k=makers.find(m=>distance(m)<3.6);
    if(k)status=k.name+'  ·  '+k.work;
 }else if(north&&!a)status=address(i,j);
 else if(ride)status=rideFrom===16?'Northbound':'Southbound';
 label($('enroute'),status);
 updateCounter();
}
function cyclePlate(){inspection=(inspection+1)%3;buildInside();say(['Fold','Porcelain','Light study'][inspection]);ring(0)}
function recordFrame(t){
 perfFrames++;
 if(t-perfStart>1100){
    const rate=1000/(t-perfStart),refresh=refreshCount*rate;
    actualFPS=perfFrames*rate;perfFrames=refreshCount=0;perfStart=t;
    if(!$('meter').hidden)label($('meter'),actualFPS.toFixed(1)+' fps  /  '+canvas.width+' × '+canvas.height+(G.cpu?'  /  software':'  /  WebGL 2')+(G.remote?'  /  Remote':'')+'\n'+player.x.toFixed(1)+'  ·  '+player.z.toFixed(1)+' m  /  '+refresh.toFixed(1)+' browser ticks/s');
 }
}
function hush(){
 document.body.classList.toggle('bare');
 if(!document.body.classList.contains('bare'))say('Controls on',1050);
}
function toggleSolo(){solo=!solo;closePanel();say(solo?'Workshops only':'City mix')}
function reroll(){
 closePanel();if(!field)setSound(true);
 field?.seed();shuffleLight();say('New street resonances');
}
function toggleDrive(){
 advanceClock(performance.now());dirty=true;
 if(car!==null){if(reverse||tilt||moving||manualWalk())brake();else{moving=true;braking=false}updateHud()}
 else walkToggle();
}
function advancePerson(){
 if(car!==null)return;
 switchPerson();show('coat',person!==2);dirty=true;
}
function goMapNumber(n){
 if(!n){startTrip(places[7]);return}
 let v=page===1?[...cabins,...halls][n-1]:chart?.stops[n-1];
 if(v)startTrip(v);
}
function tapForCamera(){
 if(!zone&&car===null){
    if(orbit!==null&&!closeup){resetLens();return}
    face();updateHud();
 }
}
for(let n=0;n<tabs.length;n++)$(tabs[n]).onclick=()=>selectPage(n);
const handlers={
 swap:advancePerson,face:tapForCamera,faceMenu:()=>{closePanel();tapForCamera()},studio:()=>openPanel(2),coat:switchCoat,walk:toggleDrive,identity:advancePerson,
 backward:()=>{if(reverse){brake();return}disableTilt();moving=false;braking=false;reverse=true},
 brake,getout:()=>dismount(),home,park:parkAll,tour:loopWalk,pace:choosePace,quay:()=>startTrip(river),
 rail:()=>{closePanel();creamery('rail')},seat:()=>{closePanel();creamery('seat')},
 strike:()=>{closePanel();ring(0)},reply:()=>{closePanel();ring(1)},pulse:()=>{closePanel();ring(2)},
 workshops:toggleSolo,seed:reroll,reroll,record:()=>record(false),recLight:()=>record(false),film:()=>record(true),
 snapshot:takePrint,prints:()=>{closePanel();takePrint()},listeners:()=>{walkers=!walkers;updateStudio()},
 collect:collectHere,pick:()=>{closePanel();collectHere()}
};
for(const [id,fn] of Object.entries(handlers))$(id).onclick=fn;
let spacing=0;
function clearInput(){
 clearKeys();drag=null;swipe=spacing=0;
 for(const id of pointsDown.keys())if(canvas.hasPointerCapture(id))canvas.releasePointerCapture(id);
 pointsDown.clear();
}
function pinchGap(){const [p,q]=pointsDown.values();return p&&q?distance(p,q):0}
canvas.onpointerdown=e=>{
 if(document.body.classList.contains('bare')){document.body.classList.remove('bare');return}
 if(!ready||panel.open)return;
 if(started)canvas.focus({preventScroll:true});
 if(e.button===1){resetLens();e.preventDefault();return}
 const p={x:e.clientX,z:e.clientY,id:e.pointerId,from:e.clientX};pointsDown.set(e.pointerId,p);canvas.setPointerCapture(e.pointerId);
 if(pointsDown.size>1){spacing=pinchGap();drag=null;return}
 drag=p;
};
canvas.onpointermove=e=>{
 let p=pointsDown.get(e.pointerId);if(!p)return;
 if(e.pointerType==='mouse'&&!e.buttons){releasePointer(e);return}
 const dx=e.clientX-p.x,dy=e.clientY-p.z;
 p.x=e.clientX;p.z=e.clientY;
 if(pointsDown.size>1){
    const d=pinchGap();if(spacing>7&&d>7)changeZoom(Math.log(spacing/d));spacing=d;return;
 }
 if(!drag)return;
 if(goal&&hypot(dx,dy)<2)return;
 if(goal)halt();
 if(car!==null){
   if(abs(speed)>.04||moving||reverse||tilt){
      swipe=clamp((e.clientX-drag.from)/max(44,innerWidth*.12),-1,1);
   }else carOrbit-=dx*.006;
   pitch=clamp(pitch+dy*.003,-.68,.04);
 }else{
   yaw-=dx*(touch?.0075:.0056);
   pitch=clamp(pitch+dy*.0045,zone||!third?-1.28:-.75,zone||!third?1.28:.374);
 }
 dirty=true;
};
function releasePointer(e){
 if(!pointsDown.delete(e.pointerId))return;
 if(drag?.id===e.pointerId)drag=null;
 if(pointsDown.size===1){drag=pointsDown.values().next().value;drag.from=drag.x}
 spacing=0;swipe=0;
}
canvas.onpointerup=canvas.onpointercancel=canvas.onlostpointercapture=releasePointer;
canvas.addEventListener('wheel',e=>{if(!started)return;e.preventDefault();changeZoom(clamp(e.deltaY,-250,250)*.00095)},{passive:false});
function cameraNudge(amount){
 if(car!==null){carOrbit+=amount;return}
 if(!zone&&third&&orbit===null)orbit=player.yaw;
 yaw=wrap(yaw+amount);dirty=true;
}
// Some remote clients only supply the translated key, with no physical code.
function controlCode(e){
 if(e.code&&e.code!=='Unidentified')return e.code;
 const k=e.key;
 if(/^[a-z]$/i.test(k))return 'Key'+k.toUpperCase();
 if(/^\d$/.test(k))return 'Digit'+k;
 return ({' ':'Space',Spacebar:'Space',Shift:'ShiftLeft',Esc:'Escape',Left:'ArrowLeft',Right:'ArrowRight',Up:'ArrowUp',Down:'ArrowDown','/':'Slash',',':'Comma','.':'Period'})[k]||k;
}
addEventListener('keyup',e=>{
 const k=controlCode(e);if(!held.has(k))return;
 advanceClock(performance.now());held.delete(k);dirty=true;updateHud();
});
addEventListener('keydown',e=>{
 if(!ready||e.altKey||e.ctrlKey||e.metaKey)return;
 const k=controlCode(e);
 if(e.target.tagName==='INPUT'||e.target.tagName==='SELECT')return;
 if(!started){
    if(e.target.tagName==='BUTTON'&&(k==='Enter'||k==='Space'))return;
    if(['Enter','Space','KeyM','KeyW','F1'].includes(k)){e.preventDefault();begin();if(k==='KeyM'||k==='F1')openPanel(true);if(k==='KeyW')pressKey(k)}
    return;
 }
 if(e.repeat||held.has(k)){if(held.has(k)||k==='Space'||k.startsWith('Arrow'))e.preventDefault();return}
 if(D.mode&&D.key(k,e)){e.preventDefault();return}
 if(k==='F2'){e.preventDefault();record(e.shiftKey);return}
 if(panel.open){
    if(k==='F1'||k==='KeyM')closePanel();
    else if(k==='Tab'&&!e.shiftKey&&(page===0||page===1)&&document.activeElement===$('close'))selectPage(1-page);
    else if((page===0||page===1)&&/^Digit\d$/.test(k))goMapNumber(+k.slice(-1));
    else if(k==='KeyU'&&album)wash();
    else if(k==='KeyI'&&page===4)closePanel();
    else if(k==='KeyJ')loopWalk();
    else if(k==='KeyC')switchCoat();
    else if(k==='KeyZ'||k==='F3')selectPage(2);
    else if(page===0&&['KeyI','KeyS','KeyV'].includes(k))startTrip(places[4+['KeyI','KeyS','KeyV'].indexOf(k)]);
    else return;
    e.preventDefault();return;
 }
 if(e.target.tagName==='BUTTON'&&k==='Enter')return;
 if(k==='KeyX'&&zone===5){e.preventDefault();cyclePlate();return}
 if(['KeyW','KeyA','KeyS','KeyD','ArrowUp','ArrowDown','ArrowLeft','ArrowRight','ShiftLeft','ShiftRight'].includes(k)){
    e.preventDefault();advanceClock(performance.now());
    if(goal||tilt||D.auto)halt();
    if(['KeyW','KeyS','ArrowUp','ArrowDown'].includes(k)){moving=false;reverse=false}
    if(car!==null&&k.startsWith('Shift'))brake();
    pressKey(k);updateHud();return;
 }
 let actions={
    KeyE:interact,KeyV:cameraMode,F5:cameraMode,KeyC:advancePerson,KeyM:()=>openPanel(true),F1:()=>openPanel(true),KeyR:sky,
    KeyH:hush,F12:hush,KeyN:reroll,End:reroll,Space:toggleDrive,Slash:tapForCamera,Comma:()=>cameraNudge(-pi/8),Period:()=>cameraNudge(pi/8),
    KeyU:()=>creamery('rail'),KeyP:()=>creamery('seat'),KeyJ:loopWalk,KeyB:toggleSolo,KeyI:inspectScore,KeyZ:collectHere,
    F3:()=>openPanel(2),F8:()=>ring(0),F9:()=>ring(1),F10:()=>ring(2),Backquote:()=>show('meter',$('meter').hidden),
    Escape:()=>{if(document.body.classList.contains('bare'))hush();else if(zone)backToStreet();else if(car!==null)brake();else{halt();resetLens()}},
    Home:home
 };
 if(actions[k]){e.preventDefault();actions[k]()}
});
