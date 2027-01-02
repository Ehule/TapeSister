'use strict';
(()=>{
 const el=$,hash=['','before-the-distance','fx-underground','sanctuary'];
 const keyName=e=>e.name+' '+pad(e.id);
 const routes=e=>e.send.map((v,i)=>v?D.channels[i]+' · '+Math.round(v*100)+'%':'').filter(Boolean).join('   /   ');
 const deck=()=>D.events[D.trace-1];
 let outside=0,mapped=null,drawn=-1,savedThird=true,seatFrom=null;
 const b=(id,fn)=>el(id).onclick=fn;
 const mood=()=>{document.body.dataset.level=D.mode;document.body.classList.toggle('inDistance',!!D.mode)};
 function setup(){
   D.memory.setup();D.path.setup();
   const n=hash.indexOf(location.hash.slice(1));
   if(location.protocol==='file:')show('share',false);
   const preview=n>0?n:window.sestraBundle&&!window.dogsBundle&&!location.hash?1:0;
   if(preview){
     D.preview=true;D.mode=preview;mood();D.sound.prepare();
     document.title=D.title[preview]+' · Sestra';
     label(document.querySelector('#intro .overline'),'Unmade Light  /  Movement I');
     label(document.querySelector('h1'),D.title[D.mode]);
     label(el('begin').querySelector('span'),preview===1?'Walk the score':preview===2?'Go below':'Enter room');
     show('intoPlant',preview!==2);weather=4;
     if(preview===3){placeAt(66,-6.05,0);pitch=.076}
     else if(preview===2){placeAt(66,1,0);pitch=.01}
     else{placeAt(66,220*D.meter-6,0);pitch=.04}
   }
   const sel=el('whichCard');sel.add(new Option('All 23 placements',0));
   for(const e of D.events)sel.add(new Option(keyName(e)+'   /   '+D.stamp(e.start)+'   /   '+routes(e),e.id));
   sel.onchange=()=>{D.trace=+sel.value;D.flow();map();dirty=true};
   b('intoPlant',()=>{D.mode=2;begin()});
   b('toDistrict',()=>go(1));b('toPlant',()=>go(2));b('toChapel',()=>go(3));b('memoryDoor',()=>go(3));
   b('backMarket',leave);b('liftFx',liftFloor);
   b('follow',D.startAuto);
   b('chamber',()=>D.mode===3?go(2):go(3));
   b('playhead',()=>D.sound.play(!D.playing));
   b('far',()=>blend(0));b('near',()=>blend(1));
   el('blend').oninput=e=>blend(+e.target.value/100);
   el('scrub').oninput=e=>{D.scrub=true;D.t=+e.target.value;D.flow();dirty=true;hud()};
   el('scrub').onchange=()=>{D.scrub=false;D.sound.seek(+el('scrub').value)};
   el('scrub').onpointercancel=()=>{D.scrub=false;D.sound.seek(+el('scrub').value)};
   for(const id of ['blend','scrub'])el(id).onpointerup=e=>e.target.blur();
   b('toStart',()=>jump(0));b('toOverlap',()=>jump(220));
   b('toCard',()=>visitCard(deck()));b('toLine',()=>{const e=deck();if(!e)return;visitMachine(D.units[e.bus?5:0]);D.sound.seek(midpoint(e));blend(.88)});
   b('allCards',()=>{D.trace=0;D.flow();map()});
   b('home',()=>D.mode?leave():home());
   addEventListener('hashchange',()=>{
      let mode=hash.indexOf(location.hash.slice(1));
      if(started&&mode>0)go(mode);else if(started&&D.mode&&mode===0)leave();
   });
   mood();blend(0);
 }
 function midpoint(e){return (e.start+min(e.end,318))*.5}
 function blend(v){
    D.blend=v;el('blend').value=100*v;
    el('blend').style.setProperty('--pct',(100*v)+'%');
    el('far').classList.toggle('bright',v<.5);el('near').classList.toggle('bright',v>=.5);
    if(v&&field&&!D.sound.available)D.sound.samples();
 }
 function jump(t){
   closePanel();D.sound.seek(t);D.trace=0;D.flow();
   if(D.mode===1){const was=D.auto;placeAt(66,t*D.meter,0);pitch=-.055;D.auto=was}
   if(!D.playing)D.sound.play(true);
 }
 function mark(){
   if(location.protocol!=='file:')try{history.replaceState(null,'',location.pathname+location.search+(D.mode?'#'+hash[D.mode]:''))}catch{}
   document.title=D.title[D.mode]+' · Sestra';mood();
   show('transport',!!D.mode);show('switches',!!D.mode);
   show('guide',true);show('notice',false);
   lastAction='';G.dirty=true;dirty=true;
 }
 function go(mode,first=false){
   const entering=!D.mode||first;
   if(!mode){leave();return}
   if(entering){
      outside=first?0:weather;
      savedThird=third;dismount(true);backToStreet();
      D.home=first?{x:0,z:0,a:0}:{x:player.x,z:player.z,a:yaw};
      stopMaster();D.trace=0;
   }else if(D.mode===1)D.street={x:player.x,z:player.z,a:yaw};
   else if(D.mode===2)D.below={x:player.x,z:player.z,a:yaw};
   closePanel();halt();D.preview=false;D.mode=mode;D.seat=false;
   if(entering){weather=4;D.t=mode===1?0:220;D.flow()}
   mark();label(el('skyName'),skyNames[weather]);label(el('changeSky'),skyNames[weather]);
   if(mode===1){
      const q=!entering&&D.street;
      placeAt(q?q.x:66,q?q.z:D.t*D.meter,q?q.a:0);pitch=-.063;
   }else if(mode===2){
      const q=!entering&&D.below;
      placeAt(q?q.x:66,q?q.z:.25,q?q.a:0);pitch=-.045;
   }else{
      D.memory.init();
      placeAt(66,-6.1,0);pitch=.071;
   }
   if(entering){
      if(!field&&!muted)setSound(true);
      D.sound.prepare();D.sound.seek(D.t);D.sound.play(true);
      if(mode===1)D.auto=true;
      updateLocalSound(true);
   }
   if(mode===1&&entering)say('Autopilot follows the light. Tap Stop to take over.',3500);
   if(mode===2)say('Amber · Pedal 24     /     Teal · Pedal 03',2800);
   if(mode===3)say('Take a seat or walk around the room.',2400);
   updateHud();
 }
 function leave(){
   if(!D.mode)return;
   D.path.finish();closePanel();D.mode=0;D.seat=false;show('tilt',canTilt);D.trace=0;D.auto=false;D.below=D.street=null;
   third=savedThird;D.sound.leave();weather=outside;mark();
   label(el('skyName'),skyNames[weather]);label(el('changeSky'),skyNames[weather]);
   const q=D.home||{x:0,z:0,a:0};
   placeAt(q.x,q.z,q.a);show('stops',true);show('distanceTools',false);
   label(el('toDistrict'),'Before The Distance');
   updateHud();updateLocalSound(true);say('Low Market',1800);
 }
 function sit(){
    if(D.seat){D.seat=false;placeAt(seatFrom.x,seatFrom.z,seatFrom.yaw);pitch=.07}
    else{
       seatFrom={x:player.x,z:player.z,yaw};
       const s=player.x<66?-1:1;placeAt(66+s*1.73,-2.08,-s*.116);
       D.seat=true;pitch=.204;
    }
    dirty=true;updateHud();
 }
 function liftFloor(){go(D.mode===1?2:1)}
 function visitCard(e){
    if(!e)return;
    go(1);D.trace=e.id;D.sound.seek(midpoint(e));blend(.83);
    let x=e.x-e.side*3.03,z=e.z-e.half-3.2;
    if(!D.safe(x,z,.42)){x=e.x-e.side*2.72;z=e.z}
    placeAt(x,z,atan2(e.x-x,e.z-z));pitch=e.tier?.36:.11;
    say(keyName(e)+'  ·  '+routes(e));updateHud();
 }
 function visitMachine(v){
    if(D.mode!==2)go(2);else closePanel();
    const x=v.x>66?66.62:v.x<66?65.38:66;
    let z=v.z+(v.z<0?3.6:-3.6);
    placeAt(x,z,atan2(v.x-x,v.z-z)-(third?.33:0));pitch=.06;
    say(D.channels[v.b]+'   /   '+v.full+'   ·   '+v.detail,4100);dirty=true;
 }
 function interact(){
    if(D.mode===3){if(player.z< -8.6&&abs(player.x-66)<2.3)go(2);else sit();return}
    if(D.mode===2&&player.z< -4.5){go(3);return}
    if(D.mode===1){go(2);return}
    const v=D.closest();say(D.channels[v.b]+'   /   '+v.full+'   ·   '+v.detail,3600);
 }
 function hud(){
    const {t,mode,auto,playing,trace}=D;
    label(el('position'),D.stamp(t));
    const pause=el('playhead');label(pause,playing?'Ⅱ':'▶');pause.setAttribute('aria-label',playing?'Pause music':'Play music');
    if(!D.scrub)el('scrub').value=t;
    el('scrub').style.setProperty('--pct',t/3.18+'%');
    label(el('liftFx'),mode===1?'↓ FX':'↑ Street');
    label(el('follow'),mode===3?(D.seat?'Stand':'Sit'):'Autopilot');
    el('follow').setAttribute('aria-pressed',String(mode===3?D.seat:auto));
    label(el('chamber'),mode===3?'FX hall':'Sanctuary');
    show('weather',mode===1);show('recover',false);show('collect',false);show('visit',false);
    show('view',!D.seat);show('face',!D.seat);show('swap',closeup&&!D.seat);
    const v=mode===2&&auto?D.units[D.legOrder[D.leg]]:D.closest();
    let status=mode===3?'':mode===2?D.channels[v.b]+'   /   '+v.name:trace?keyName(deck())+'   /   '+routes(deck()):D.active+' active  ·  '+(auto?'On the score':keyName(v));
    if(mode===2&&trace)status=keyName(deck())+'  →  '+status;
    const exit=mode===3&&player.z< -8.6&&abs(player.x-66)<2.3;
    const door=mode===2&&abs(player.x-61.55)<2.75&&player.z< -9;
    const lift=mode===1&&abs(player.x-63.1)<2&&abs(player.z-28*Math.round((player.z+10)/28)+10)<2;
    if(!auto&&(door||exit||lift)){
       show('visit',true);label(el('visit'),exit?'Return to FX':door?'Enter sanctuary':'Take lift');
       status='';
    }
    label(el('enroute'),status);
    if(mode===3&&D.seat)show('tilt',false);else show('tilt',canTilt);
 }
 function panelView(n){
    const active=!!D.mode;
    if(active){
       label(el('panelLabel'),'Unmade Light  /  I');
       if(n===0)label(el('panelTitle'),D.title[D.mode]);
    }
    show('cityTools',!active);show('distanceHelp',active);show('reroll',!active);show('changeSky',D.mode<2);
    label(el('home'),active?'Low Market':'South entrance');
    show('distanceTools',active);show('stops',!active);show('tour',!active);show('pace',!active);
    label(el('toDistrict'),active?'Street':'Before The Distance');
    for(const [i,id] of ['toDistrict','toPlant','toChapel'].entries())el(id).classList.toggle('active',i+1===D.mode);
    if(n===2){D.memory.init();D.path.menu()}
 }
 function map(controls=true){
   if(!controls&&performance.now()-drawn<135)return;
   drawn=performance.now();
   const mode=D.mode,canvas=el('plan'),e=deck(),ctx=canvas.getContext('2d'),s=min(2,devicePixelRatio||1);
   const w=canvas.clientWidth,h=canvas.clientHeight;if(!w||!h)return;
   canvas.width=w*s;canvas.height=h*s;ctx.scale(s,s);
   const X=mode===1?36:13,Z=mode===1?[-10,258]:mode===2?[-14,78]:[-12,12];
   const xy=(x,z)=>[10+(w-20)*(z-Z[0])/(Z[1]-Z[0]),8+(h-16)*(x-66+X)/(2*X)];
   const points=[];
   function line(from,to,color,width=1){ctx.strokeStyle=color;ctx.lineWidth=width;ctx.beginPath();ctx.moveTo(...from);ctx.lineTo(...to);ctx.stroke()}
   function dot([u,v],r,c){ctx.beginPath();ctx.arc(u,v,r,0,tau);ctx.fillStyle=c;ctx.fill()}
   ctx.font='11px monospace';ctx.textAlign='center';ctx.textBaseline='middle';
   if(mode===1){
      for(const v of D.events){
         const [u,y]=xy(v.x,v.z0),[l]=xy(v.x,v.z1),col=D.hex[v.bus],r=max(2,(h-24)/16);
         const Y=y-r*.45+v.tier*r*.29;
         ctx.fillStyle=col;ctx.globalAlpha=e&&v!==e?.14:.38+.5*v.level;ctx.fillRect(u,Y,l-u,r*.61);
         ctx.globalAlpha=1;ctx.strokeStyle=col;ctx.strokeRect(u,Y,l-u,r*.61);
         if(v===e)ctx.fillRect(u,Y,l-u,r*.61);
         points.push([v,(u+l)/2,Y+r*.33]);
      }
      line(xy(32,D.t*D.meter),xy(100,D.t*D.meter),'#8bcbff',2);
   }else if(mode===2){
      for(const ids of [[0,1,2,3,4,8],[5,6,7,8],[8,9,10,11,12]]){
         for(let i=1;i<ids.length;i++){
            const a=D.units[ids[i-1]],b=D.units[ids[i]];
            line(xy(a.x,a.z),xy(b.x,b.z),D.hex[a.b],2);
         }
      }
      for(const v of D.units){
         const [x,y]=xy(v.x,v.z);
         points.push([v,x,y]);const a=!e||v.b===5||e.send[v.b]>0;
         dot([x,y],10,'#081415');dot([x,y],8.3,a?D.hex[v.b]:'#49575a');
         ctx.fillStyle='#0a1012';ctx.fillText(v.i+1,x,y);
      }
   }else{
      for(let j=0;j<8;j++){
         const pt=k=>xy(66+11.7*sin(k*pi/4-pi/8),11.7*cos(k*pi/4-pi/8));
         line(pt(j),pt(j+1),j===0?'#ffce9f':'#986463',j===0?4:2);
      }
      ctx.fillStyle='#dbbda3';ctx.fillText('Light well',w/2,h/2-17);
      for(const k of [-1,1])line(xy(66+k*1.2,-2.8),xy(66+k*5.3,-2.8),'#a48c77',5);
   }
   let p=xy(player.x,player.z);
   line(p,[p[0]+cos(yaw)*14,p[1]+sin(yaw)*14],'#fffcea',2);dot(p,6,'#101819');dot(p,4,'#fffaed');
   mapped={points,w,h,Z,X,xy};
   if(!controls)return;
   el('whichCard').value=D.trace;
   label(el('mapNote'),mode===1?'Tap a ribbon to visit its card. Blue marks the moving score.':mode===2?'Choose a machine to stand beside it. Amber and teal meet at Compressor 15.':'The three panels face the benches. Choose Sound to add pictures.');
   label(el('routeInfo'),e?keyName(e)+' · Lane '+(e.lane+1)+' · '+D.stamp(e.start)+' – '+D.stamp(min(318,e.end))+'   /   '+routes(e):'Trace one card to isolate its light and listen to it up close.');
   show('traceTools',!!e);
   const list=el('stations');list.replaceChildren();show('stations',mode===2);
   if(mode===2)for(const v of D.units){
      const btn=document.createElement('button'),n=document.createElement('span');
      n.textContent=pad(v.i+1);n.style.color=D.hex[v.b];btn.append(n,document.createTextNode(v.name));
      btn.title=v.detail;btn.onclick=()=>visitMachine(v);list.append(btn);
   }
 }
 function mapClick(ev){
   if(!mapped)return;
   if(D.mode===3){closePanel();sit();return}
   const {points,w,Z}=mapped;
   const k=points.map(([v,x,y])=>({v,d:hypot(x-ev.offsetX,y-ev.offsetY)})).sort((a,b)=>a.d-b.d)[0];
   if(D.mode===2){if(k)visitMachine(k.v);return}
   const z=lerp(...Z,(ev.offsetX-10)/(w-20));
   const hits=points.filter(([v,x,y])=>z>=v.z0&&z<=v.z1&&abs(y-ev.offsetY)<9).sort((a,b)=>abs(a[2]-ev.offsetY)-abs(b[2]-ev.offsetY));
   if(hits.length)visitCard(hits[0][0]);else jump(clamp(z/D.meter,0,317));
 }
 function key(k,e){
    if(panel.open)return ['KeyJ','KeyU'].includes(k);
    if(k==='KeyI'||k==='KeyZ')openPanel(2);
    else if(k==='KeyL')liftFloor();
    else if(k==='KeyJ')D.startAuto();
    else if(k==='Home')leave();
    else if(k==='KeyB')blend(D.blend>.5?0:1);
    else if(k==='KeyV'&&D.seat)sit();
    else if(k==='KeyR'&&D.mode>1)return true;
    else if(k==='Escape'&&D.seat)sit();
    else return ['F8','F9','F10','KeyN','End','KeyP','KeyU'].includes(k);
    return true;
 }
 Object.assign(D,{go,hash,setup,leave,panel:panelView,hud,map,mapClick,sit,interact,key});
})();
