'use strict';
const $=id=>document.getElementById(id),pi=Math.PI,tau=2*pi;
const clamp=(x,a,b)=>Math.min(b,Math.max(a,x)), lerp=(a,b,t)=>a+(b-a)*t;
const {sin,cos,atan2,hypot,abs,min,max,floor,sqrt,exp}=Math;
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const sub=(a,b)=>a.map((x,i)=>x-b[i]),add=(a,b)=>a.map((x,i)=>x+b[i]),scale=(a,m)=>a.map(x=>x*m),unit=a=>scale(a,1/max(.0000001,hypot(...a))),up=[0,1,0];
const scene=(x,y,z)=>[x-66,y,34-z],wrap=a=>atan2(sin(a),cos(a));
const rng=s=>()=>((s=Math.imul(s,1664525)+1013904223>>>0)/4294967296);
const canvas=$('street'),touch=matchMedia('(pointer: coarse)').matches;
let gl,world,G,started=false,now=0,weather=0,zone=0,compact=false;
// Keep an index for each street block in descending projected size. This
// lets the low-power path skip distant rivets while retaining the building
// around them, without decoding or downloading a second set of models.
function streetIndex(data,cells){
 const indices=new Uint32Array(data.length/11);
 let out=0;
 const breaks=[1.25,.42,.16,.065,.024,.009,.0036,.0014,.0005,.00012,0];
 const bins=breaks.map(()=>[]);
 const blocks=[];
 for(const [start,n,x0,y0,z0,x1,y1,z1] of cells){
   for(let a=start;a<start+n;a+=3){
     const p=11*a;
     let x=data[p+11]-data[p],y=data[p+12]-data[p+1],z=data[p+13]-data[p+2];
     let u=data[p+22]-data[p],v=data[p+23]-data[p+1],w=data[p+24]-data[p+2];
     const l=y*w-z*v,b=z*u-x*w,c=x*v-y*u;
     let weight=sqrt(l*l+b*b+c*c)*.5;
     if(data[p+9]>.5)weight*=3.6;
     let j=0;while(j<breaks.length-1&&weight<breaks[j])j++;
     bins[j].push(a);
   }
   let at=out,counts=[];
   for(const group of bins){
      for(let t of group){indices[out++]=t;indices[out++]=t+1;indices[out++]=t+2}
      counts.push(out-at);group.length=0;
   }
   blocks.push({at:at*4,counts,x0,y0,z0,x1,y1,z1,x:(x0+x1)/2,y:(y0+y1)/2,z:(z0+z1)/2});
 }
 const buffer=gl.createBuffer();
 gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,buffer);gl.bufferData(gl.ELEMENT_ARRAY_BUFFER,indices,gl.STATIC_DRAW);
 return {buffer,blocks,breaks};
}
function drawStreet(lod,E,planes,flip,shadow,software){
 let visible=[];
 const coarse=flip<0?1.78:1;
 const threshold=(software?(started?.017:.012):.0033)*coarse;
 for(const b of lod.blocks){
   const {x0,y0,z0,x1,y1,z1,x,y,z}=b;
   if(!shadow){
      let outside=false;
      for(const [X,t,Z] of planes){
         let Y=t*flip;
         if(X*((X>0?x1:x0)-E[0])+Y*((Y>0?y1:y0)-E[1]*flip)+Z*((Z>0?z1:z0)-E[2])<0){outside=true;break}
      }
      if(outside)continue;
   }
   // Closest horizontal distance plus a small centre weighting. Long
   // walkways remain visible at the edges of adjacent blocks.
   let near=hypot(max(0,x0-E[0],E[0]-x1),max(0,z0-E[2],E[2]-z1));
   let d=.76*near+.24*hypot(x-E[0],z-E[2]);
   if(!shadow&&d>(software?74:123))continue;
   const size=shadow?(software?.12:.024):(d*threshold)**2;
   let level=0;
   while(level<lod.breaks.length-1&&lod.breaks[level]>size)level++;
   const count=b.counts[level];
   if(count)visible.push([d,b.at,count]);
 }
 visible.sort((a,b)=>a[0]-b[0]);
 for(let [d,at,count] of visible)gl.drawElements(gl.TRIANGLES,count,gl.UNSIGNED_INT,at);
}
function meshBuffer(data,anim=false,lamps=[],cells=[],fine=false){
 const vao=gl.createVertexArray(),buffer=gl.createBuffer();
 gl.bindVertexArray(vao);gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
 gl.bufferData(gl.ARRAY_BUFFER,data,gl.STATIC_DRAW);
 let off=0,len=anim?17:11;
 for(const [i,k] of [3,3,3,1,1,3,3].entries()){
   if(!anim&&i>4)break;
   gl.enableVertexAttribArray(i);gl.vertexAttribPointer(i,k,gl.FLOAT,false,len*4,off*4);off+=k;
 }
 const lod=cells.length&&!fine?streetIndex(data,cells):null;
 gl.bindVertexArray(null);
 return {vao,buffer,n:data.length/len,lamps,cells,lod,dispose(){if(lod)gl.deleteBuffer(lod.buffer);gl.deleteVertexArray(vao);gl.deleteBuffer(buffer)}};
}
async function loadCity(){
 const [added,main]=await Promise.all(['studio.bin','market.bin'].map(async path=>{
    const res=await fetch(D.asset(path));
    if(!res.ok)throw Error(path+' '+res.status);
    return res.arrayBuffer();
 }));
 const ext=await readCity(added,[]);
 world=await readCity(main,ext.park);
 Object.assign(world.mesh,ext.mesh);world.bays=ext.bays;world.blank=ext.blank;
}
async function readCity(payload,park){
 const unzipped=new Blob([payload]).stream().pipeThrough(new DecompressionStream('gzip'));
 const raw=await new Response(unzipped).arrayBuffer(),size=new DataView(raw).getUint32(0,true);
 const page=JSON.parse(new TextDecoder().decode(new Uint8Array(raw,4,size)));
 let p=4+size;const stream=new DataView(raw);
 const take16=()=>{p+=2;return stream.getInt16(p-2,true)};
 for(const [key,info] of Object.entries(page.mesh)){
   const {count:n,scale:s,anim,lamps,cells}=info,step=anim?17:11,v=new Float32Array(step*n);
   for(let k=0;k<3;k++){
     let pos=0;
     for(let j=0;j<n;j++){pos=(pos+take16())<<16>>16;v[j*step+k]=pos/s}
   }
   for(let k=3;k<11;k++)for(let j=0;j<n;j+=3){
     const f=k<6?stream.getInt8(p++)/127:k<9?stream.getUint8(p++)/150:k===9?stream.getInt8(p++):stream.getUint8(p++);
     let o=j*step+k;v[o]=v[o+step]=v[o+step*2]=f;
   }
   if(anim)for(let k=11;k<17;k++)for(let j=0;j<n;j++)v[j*step+k]=stream.getInt8(p++)/263;
   if(key==='market')for(let [a,b] of park)v.fill(0,33*a,33*b);
   const body=key==='body0'||key==='body1';
   const pins=body?lamps.slice(0,7):lamps;
   const model=body?v.subarray(0,8040*17):v;
   page.mesh[key]=meshBuffer(key==='body0'?sasnaClothes(model,pins):model,anim,pins,cells);
   page.mesh[key].clothing=body;
 }
 if(p!==raw.byteLength)throw Error('Mismatched mesh version');return page;
}
function program(vert,frag){
 const p=gl.createProgram();
 for(let [kind,src] of [[gl.VERTEX_SHADER,vert],[gl.FRAGMENT_SHADER,frag]]){
   const s=gl.createShader(kind);gl.shaderSource(s,src);gl.compileShader(s);
   if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(s));
   gl.attachShader(p,s);gl.deleteShader(s);
 }
 gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(p));
 const loc={};for(let i=0;i<gl.getProgramParameter(p,gl.ACTIVE_UNIFORMS);i++){
   const {name}=gl.getActiveUniform(p,i);loc[name.replace('[0]','')]=gl.getUniformLocation(p,name);
 }
 return {p,loc};
}
function target(w,h,depthOnly=false){
 const fbo=gl.createFramebuffer();gl.bindFramebuffer(gl.FRAMEBUFFER,fbo);
 function tex(depth){
   let t=gl.createTexture();gl.bindTexture(gl.TEXTURE_2D,t);
   gl.texStorage2D(gl.TEXTURE_2D,1,depth?gl.DEPTH_COMPONENT24:gl.RGBA8,w,h);
   for(const param of [gl.TEXTURE_MAG_FILTER,gl.TEXTURE_MIN_FILTER])gl.texParameteri(gl.TEXTURE_2D,param,depth?gl.NEAREST:gl.LINEAR);
   for(const param of [gl.TEXTURE_WRAP_S,gl.TEXTURE_WRAP_T])gl.texParameteri(gl.TEXTURE_2D,param,gl.CLAMP_TO_EDGE);
   gl.framebufferTexture2D(gl.FRAMEBUFFER,depth?gl.DEPTH_ATTACHMENT:gl.COLOR_ATTACHMENT0,gl.TEXTURE_2D,t,0);return t;
 }
 let d=tex(true),c=depthOnly?null:tex(false);
 if(depthOnly){gl.drawBuffers([gl.NONE]);gl.readBuffer(gl.NONE)}
 if(gl.checkFramebufferStatus(gl.FRAMEBUFFER)!==gl.FRAMEBUFFER_COMPLETE)throw Error('Framebuffer not ready');
 gl.bindTexture(gl.TEXTURE_2D,null);gl.bindFramebuffer(gl.FRAMEBUFFER,null);
 return {fbo,w,h,tex:depthOnly?d:c,dispose(){gl.deleteTexture(d);if(c)gl.deleteTexture(c);gl.deleteFramebuffer(fbo)}};
}
function initRenderer(){
 gl=canvas.getContext('webgl2',{alpha:false,antialias:false,depth:true,powerPreference:'high-performance'});
 if(!gl)throw Error('WebGL 2 unavailable');
 let dbg=gl.getExtension('WEBGL_debug_renderer_info');
 const cpu=dbg&&/swiftshader|llvmpipe/i.test(gl.getParameter(dbg.UNMASKED_RENDERER_WEBGL));
 compact=touch||cpu;
 const shared=compact?Light.base.replace('precision highp float;', 'precision highp float;\n#define LIGHT_CPU 1'):Light.base;
 G={cpu,shadow:program(Light.projection,'#version 300 es\nprecision highp float;void main(){}'),
  solid:program(Light.projection,shared+Light.surface),sky:program(Light.tri,shared+Light.sky),
  lamp:program(Light.projection,shared+Light.lamp),sunMap:target(cpu?1024:compact?1536:2048,cpu?1024:compact?1536:2048,true),
  lampV:gl.createVertexArray(),lampB:gl.createBuffer(),pulses:new Float32Array(150),lastShadow:-1,scale:cpu?.58:1};
 gl.bindVertexArray(G.lampV);gl.bindBuffer(gl.ARRAY_BUFFER,G.lampB);
 for(let i=0;i<3;i++){gl.enableVertexAttribArray(i);gl.vertexAttribPointer(i,3,gl.FLOAT,false,36,i*12)}
 gl.bindVertexArray(null);
}
function resize(){
 const w=canvas.clientWidth,h=canvas.clientHeight;
 if(!w||!h)return;
 const s=min(devicePixelRatio||1,(compact?1130:1820)/max(w,h))*G.scale;
 let W=max(2,Math.round(w*s)),H=max(2,Math.round(h*s));
 if(W===canvas.width&&H===canvas.height&&G.water)return;
 canvas.width=W;canvas.height=H;G.water?.dispose();
 let k=compact?3:2;gl.activeTexture(gl.TEXTURE0);
 G.water=target(max(2,floor(W/k)),max(2,floor(H/k)));
}
function viewFrame(cam){
 const hasFilm=D.mode===3?D.memory.render():showFilm();
 resize();const w=canvas.width,h=canvas.height;
 let {yaw,pitch,eye}=cam;
 const L=unit([.055,.204,-1]),U=unit(cross(up,L)),B=cross(L,U);
 const F=[sin(yaw)*cos(pitch),sin(pitch),-cos(yaw)*cos(pitch)],S=[cos(yaw),0,sin(yaw)],A=cross(S,F);
 const lens=cam.lens,kx=lens*w/h,origin=zone?[0,0,0]:[60*floor((player.x-36)/60),0,34-60*floor((player.z+30)/60)];
 for(let j=0;j<2;j++){
    gl.activeTexture(gl.TEXTURE4+j);gl.bindTexture(gl.TEXTURE_2D,portraits[j].texture);
 }
 gl.activeTexture(gl.TEXTURE0);
 const batch=[],points=[],hot=[],tints=[];
 function addMesh(m,at=[0,0,0],angle=0,step=0,factor=1,shadow=true){
    if(!m)return;
    if(!shadow&&G.cpu){
       const distance=(at[0]-eye[0])**2+(at[2]-eye[2])**2;
       if(distance>420||((at[0]-eye[0])*F[0]+(at[2]-eye[2])*F[2]<-1.7))return;
    }
    let c=cos(angle),s=sin(angle);
    batch.push({m,at,c,s,step,factor,shadow});
    for(const [x,y,z,r,R,g,b] of m.lamps){
      let X=at[0]+factor*(x*c-z*s),Z=at[2]+factor*(x*s+z*c);
      if((X-eye[0])**2+(Z-eye[2])**2<3800)points.push(X,at[1]+factor*y,Z,r*factor,0,0,R,g,b);
    }
 }
 function glow(p,r,c,core=0){points.push(...p,r,core,0,...c)}
 function light(p,c){if(hot.length<12){hot.push(...p);tints.push(...c)}}
 populate(addMesh,glow,light,cam);
 Dogs.draw(addMesh,glow,light,cam);
 const pulses=G.pulses;
 for(let j=0;j<149;j++)pulses[j]=.18+.16*sin(.61*now+j*4.2)+.07*sin(.11*now+j);
 if(D.mode)D.pulses(pulses);
 let rain=weather===1||weather===2?1:0,dusk=weather===4?.93:0;
 let fog=weather===3?.94:weather===2?.52:.035;
 if(D.mode>1){rain=0;dusk=.94;fog=.29}
 const bolt=D.mode<2&&weather===2?max(0,cos(now*.39-.35))**208*(.32+.25*cos(now*37)):0;
 function use(prg,mirror,mode=0){
    const u=prg.loc;gl.useProgram(prg.p);
    let f=(name,v)=>{if(u[name])gl.uniform1f(u[name],v)},i=(name,v)=>{if(u[name])gl.uniform1i(u[name],v)},
        vec=(name,v)=>{if(u[name])gl.uniform3fv(u[name],v)};
    const flip=v=>mirror?[v[0],-v[1],v[2]]:v;
    vec('origin',origin);vec('E',flip(eye));vec('L',L);vec('U',U);vec('B',B);
    vec('F',mode===1?scale(L,-1):flip(F));vec('S',mode===1?U:flip(S));vec('A',mode===1?B:flip(A));
    if(u.k)gl.uniform2f(u.k,kx,lens);
    f('hasfilm',hasFilm?1:0);f('time',now);f('pointScale',min(1,h/720));f('rain',rain);f('dusk',dusk);f('fog',fog);f('storm',bolt);f('rooms',zone&&zone!==5?1:0);
    i('mode',mode);i('mirrored',+mirror);i('area',D.mode?20+D.mode:zone);f('sweep',34-D.t*D.meter);i('shadowMap',1);i('reflectionMap',2);i('film',3);i('sasna',4);i('zoya',5);i('pairPortraits',6);i('scoutPortraits',7);
    if(u.roomHalf){
       vec('roomHalf',zone>=6?[roomTarget.w/2+.12,3.44,roomTarget.d/2+.12]:[0,0,0]);
       if(zone>=6){
          vec('roomCenter',[0,3.35,-roomTarget.d/2]);
          vec('roomTint',scale(inks[(zone+floorNo)%4],.72));
       }
    }
    i('workCount',hot.length/3);if(hot.length){vec('bench',hot);vec('ember',tints)}
    if(u.pulse)gl.uniform1fv(u.pulse,pulses);
    return u;
 }
 function paint(mirror,depthOnly=false){
    const u=use(depthOnly?G.shadow:G.solid,mirror,depthOnly?1:0);
    const ey=mirror?-eye[1]:eye[1],flip=mirror?-1:1;
    const planes=[add(scale(F,kx),S),sub(scale(F,kx),S),add(scale(F,lens),A),sub(scale(F,lens),A)];
    for(const {m,at,c,s,step,factor,shadow} of batch){
       if(depthOnly&&!shadow)continue;
       if(mirror&&G.cpu&&!shadow&&((at[0]-eye[0])**2+(at[2]-eye[2])**2>100))continue;
       if(u.dye)gl.uniform1i(u.dye,m.clothing?coat:0);
       gl.uniform3fv(u.offset,at);gl.uniform2f(u.turn,c,s);gl.uniform1f(u.stride,step);gl.uniform1f(u.sizeK,factor);
       gl.bindVertexArray(m.vao);
       if(m.lod&&((compact&&G.scale<=1)||G.scale<.68)){
          drawStreet(m.lod,eye,planes,flip,depthOnly,G.cpu||G.scale<.62);continue;
       }
       if(!m.cells.length||depthOnly){gl.drawArrays(gl.TRIANGLES,0,m.n);continue}
       let start=-1,end=-1;
       for(let j=0;j<m.cells.length;j++){
          const [a,b,x0,y0,z0,x1,y1,z1]=m.cells[j];
          let visible=true;
          for(let q=0;q<4;q++){
             const [X,t,Z]=planes[q],Y=t*flip;
             if(X*((X>0?x1:x0)-eye[0])+Y*((Y>0?y1:y0)-ey)+Z*((Z>0?z1:z0)-eye[2])<0){visible=false;break}
          }
          if(visible&&G.cpu&&hypot((x0+x1)/2-eye[0],(z0+z1)/2-eye[2])>36)visible=false;
          if(!visible)continue;
          if(a!==end){if(start>=0)gl.drawArrays(gl.TRIANGLES,start,end-start);start=a}
          end=a+b;
       }
       if(start>=0)gl.drawArrays(gl.TRIANGLES,start,end-start);
    }
 }
 gl.enable(gl.DEPTH_TEST);gl.depthMask(true);gl.disable(gl.BLEND);
 if(G.lastX!==origin[0]||G.lastShadow!==origin[2]||G.lastZone!==zone||G.dirty){
    let sm=G.sunMap;gl.activeTexture(gl.TEXTURE1);gl.bindTexture(gl.TEXTURE_2D,null);
    gl.bindFramebuffer(gl.FRAMEBUFFER,sm.fbo);gl.viewport(0,0,sm.w,sm.h);gl.clear(gl.DEPTH_BUFFER_BIT);paint(false,true);
    G.lastShadow=origin[2];G.lastX=origin[0];G.lastZone=zone;G.dirty=false;
 }
 gl.activeTexture(gl.TEXTURE1);gl.bindTexture(gl.TEXTURE_2D,G.sunMap.tex);
 gl.bindBuffer(gl.ARRAY_BUFFER,G.lampB);gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(points),gl.STREAM_DRAW);
 for(const mirror of (zone&&zone!==5?[false]:[true,false])){
    const rt=G.water;
    gl.activeTexture(gl.TEXTURE2);gl.bindTexture(gl.TEXTURE_2D,mirror?null:rt.tex);
    gl.bindFramebuffer(gl.FRAMEBUFFER,mirror?rt.fbo:null);
    gl.viewport(0,0,mirror?rt.w:w,mirror?rt.h:h);
    gl.clearColor(.055,.057,.061,1);gl.clear(gl.DEPTH_BUFFER_BIT|gl.COLOR_BUFFER_BIT);
    paint(mirror);gl.bindVertexArray(null);
    if(!zone||zone===5){use(G.sky,mirror);gl.drawArrays(gl.TRIANGLES,0,3)}
    gl.enable(gl.BLEND);gl.blendFunc(gl.ONE,gl.ONE);gl.depthMask(false);
    const lights=use(G.lamp,mirror,2);
    gl.uniform3f(lights.offset,0,0,0);gl.uniform2f(lights.turn,1,0);gl.uniform1f(lights.sizeK,1);
    gl.bindVertexArray(G.lampV);gl.drawArrays(gl.POINTS,0,points.length/9);
    gl.disable(gl.BLEND);gl.depthMask(true);
 }
 gl.bindVertexArray(null);gl.activeTexture(gl.TEXTURE0);
}
