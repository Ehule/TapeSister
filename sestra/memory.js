'use strict';
// Memory chamber. The artwork is a live texture shared by three recessed panels.
// Imported images stay in RAM. Only first-party, packaged plates load remotely.
D.memory=(()=>{
 const canvas=document.createElement('canvas'),ctx=canvas.getContext('2d',{alpha:false});
 const W=canvas.width=1024,H=canvas.height=576;
 const own=[],city=[];
 let tex,last=-1,air=0,breath=0,cut=0,index=0,useCity=true,begin=false;
 function count(){
   label($('imageCount'),city.filter(Boolean).length+' city views  ·  '+own.length+' personal images in this tab');
   $('clearImages').disabled=!own.length;
   $('cityImages').disabled=!own.length;
   $('cityImages').setAttribute('aria-pressed',String(useCity));
   label($('cityImages'),useCity?'City views on':'City views off');
 }
 function init(){
   if(begin)return;
   begin=true;
   for(let i=0;i<12;i++){
     const im=new Image();
     im.onload=()=>{city[i]=im;count();last=-1};
     im.src=D.asset('distance/plate'+pad(i)+'.jpg');
   }
 }
 function collect(img){
   const c=document.createElement('canvas'),sc=min(1,1440/max(img.width,img.height));
   c.width=max(1,Math.round(img.width*sc));c.height=max(1,Math.round(img.height*sc));
   c.getContext('2d').drawImage(img,0,0,c.width,c.height);
   own.unshift(c);
   if(own.length>32)own.pop();
   index=0;last=-1;air=0;count();
 }
 async function importSet(files){
   let done=0;
   for(const f of Array.from(files).slice(0,32)){
      if(!/^image\/(jpeg|webp|png|avif|gif)$/i.test(f.type))continue;
      try{const im=await createImageBitmap(f,{imageOrientation:'from-image'});collect(im);im.close();done++}catch{}
   }
   $('importImages').value='';count();if(!done)label($('imageCount'),'Choose JPEG, PNG, AVIF, GIF or WebP files.');
 }
 function imagePlate(im,b,w,shift,blend='screen'){
   if(!im)return;
   const s=max(W/im.width,H/im.height)*w,x=(W-im.width*s)/2+shift,y=(H-im.height*s)/2;
   ctx.globalCompositeOperation=blend;ctx.globalAlpha=clamp(b,0,1);
   ctx.drawImage(im,x,y,im.width*s,im.height*s);
 }
 function render(){
   init();gl.activeTexture(gl.TEXTURE3);
   if(!tex){
      tex=gl.createTexture();gl.bindTexture(gl.TEXTURE_2D,tex);
      for(const k of [gl.TEXTURE_WRAP_S,gl.TEXTURE_WRAP_T])gl.texParameteri(gl.TEXTURE_2D,k,gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR);
   }else gl.bindTexture(gl.TEXTURE_2D,tex);
   if(last>=0&&now-last<.083)return true;
   let dt=last<0?0:min(.35,now-last);last=now;
   // Use smoothed send envelopes for the long plate changes. The live
   // RMS of the master moves the exposure even inside sustained chords.
   const [,,focus,pulse,media]=D.levels, rms=D.sound.rms;
   if(!D.playing)dt=0;
   breath=lerp(breath,focus*.75+rms*.6,1-exp(-dt*1.8));
   cut+=dt*(.09+.38*pulse);
   air+=dt*(.027+.056*media);
   const pool=own.concat(useCity||!own.length?city.filter(Boolean):[]);
   if(air>=1){air-=1;index++}
   const a=pool[index%pool.length],b=pool[(index+1)%pool.length];
   const u=air*air*(3-2*air),light=.44+.53*breath;
   ctx.globalAlpha=1;ctx.globalCompositeOperation='source-over';
   const shade=ctx.createLinearGradient(0,0,0,H),hue=340+20*sin(cut*.112);
   shade.addColorStop(0,'hsl('+hue+',32%,12%)');
   shade.addColorStop(.51,'hsl('+hue+',47%,22%)');
   shade.addColorStop(1,'#13121d');
   ctx.fillStyle=shade;ctx.fillRect(0,0,W,H);
   imagePlate(a,(1-u)*light,1.025+.11*air,6*cos(cut*.18));
   imagePlate(b,u*light,1.135-.11*air,5*sin(cut*.22));
   for(let j=0;j<5;j++){
      const top=H*(.12+.18*j+.042*sin(.34*cut+j*2.4));
      ctx.save();ctx.beginPath();ctx.rect(0,top,W,4+10*pulse);ctx.clip();
      imagePlate(j%2?a:b,.28*pulse,1.06,24*cos(cut+j),'lighten');ctx.restore();
   }
   ctx.globalCompositeOperation='source-over';ctx.globalAlpha=1;
   gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,canvas);
   return true;
 }
 function setup(){
   $('importButton').onclick=()=>$('importImages').click();
   $('importImages').onchange=e=>importSet(e.target.files);
   $('clearImages').onclick=()=>{own.length=0;useCity=true;count();last=-1};
   $('cityImages').onclick=()=>{useCity=!useCity;count();last=-1};
   count();
 }
 return {collect,render,init,setup};
})();
D.asset=name=>window.sestraBundle?.[name]||name;
