'use strict';
// The furnace, organ pipes, glass and gallery are built in metres in the
// same coordinate system as Low Market. The floor is Sestra's reflection pass.
D.art=(()=>{
 const colors=D.palette,brass=[.62,.391,.18],bronze=[.34,.191,.107],gun=[.139,.184,.206],deep=[.056,.072,.095],glaze=[.047,.21,.243];
 const steam=[.87,.69,.43],cool=[.335,.75,1],ash=[.61,.53,.44];
 const sets=[],pipes=[],movingParts=[];
 let a,rand;
 function ring(x,y,z,r,w,c,m=0,id=149,axis=0,n=32,start=0,span=tau){
   const point=t=>[x+(axis===2?0:cos(t)*r),y+(axis===1?0:sin(t)*r),z+(axis===0?0:axis===2?cos(t)*r:sin(t)*r)];
   let prev=point(start);
   for(let k=1;k<=n;k++){let q=point(start+span*k/n);a.rail(...prev,...q,w,c,m,id);prev=q}
 }
 // A faceted cylinder with an optional taper and copper top.
 function drum(x,y,z,r,h,c,m=0,id=149,r2=r,n=16){
    let pt=(t,Y,R)=>scene(x+R*cos(t),Y,z+R*sin(t));
    for(let i=0;i<n;i++){
       let s=tau*i/n,t=tau*(i+1)/n;
       a.sheet(pt(s,y,r),pt(t,y,r),pt(t,y+h,r2),pt(s,y+h,r2),c,m,id);
       a.sheet(pt(s,y+h,r2),pt(t,y+h,r2),scene(x,y+h,z),scene(x,y+h,z),c,m,id);
    }
 }
 function cage(x,y,z,h,r,metal=bronze){
   for(const s of [-1,1])for(const q of [-1,1]){
     const X=x+s*r,Z=z+q*r*.72;
     a.box(X,y+h/2,Z,.12,h,.12,metal);
     for(const yy of [y+.13,y+h-.11])a.box(X,yy,Z,.22,.14,.22,brass);
   }
   for(const Y of [y,y+h])a.box(x,Y,z,r*2+.4,.16,r*1.44+.4,gun);
 }
 function kiln(m){
   const {x,z,b,i,kind}=m,c=colors[b],id=50+b;
   const accent=(v=1)=>scale(c,v);
   const led=(X,Y,Z,r,w=.045,axis=0,k=1)=>ring(X,Y,Z,r,w,accent(k),1.25,id,axis);
   const post=(X,Z,h,R=.118)=>{
      drum(X,.5,Z,R,h,gun,0,149,R,8);
      for(let f of [.58,h+.3])drum(X,f,Z,R*1.45,.13,brass,0,149,R*1.45,8);
   };
   // Cast feet, bolted deck, numbered lamp slots and service ladder.
   a.box(x,.2,z,3.76,.41,3.36,deep);a.box(x,.446,z,3.66,.105,3.25,brass);
   a.box(x,.55,z,3.59,.16,3.18,gun);
   for(const side of [-1,1]){
     a.box(x,.24,z+side*1.686,3.42,.057,.04,accent(),1.25,id);
     for(let k=-4;k<=4;k++)a.box(x+k*.36,.36,z+side*1.688,.044,.039,.038,ash);
     a.box(x+side*1.89,.19,z,.04,.06,3.05,accent(),1.25,id);
   }
   for(let j=0;j<4;j++)a.box(x-1.54+.19*j,.642,z-1.38,.1,.025,.19,accent(i+1&1<<j?1:.15),1.25,id);
   if(kind==='LFO'||kind==='Main'||kind==='Focus'){
      for(let k of [-1,1]){post(x+1.61*k,z,2.33);a.rail(x+k*1.61,2.72,z,x,2.72,z,.18,brass)}
      drum(x,.62,z,.63,.3,bronze);
      for(const Z of [z-.42,z+.42]){
         ring(x,2.7,Z,1.65,.205,bronze);led(x,2.7,Z,1.53,.052);
         ring(x,2.7,Z,.46,.22,brass);led(x,2.7,Z,.32,.085,0,1.5);
         for(let j=0;j<28;j++){
            const t=tau*j/28;
            a.rail(x+cos(t)*1.67,2.7+sin(t)*1.67,Z,x+cos(t)*1.82,2.7+sin(t)*1.82,Z,.126,j%4?brass:ash);
         }
      }
      a.box(x,2.7,z,.4,.4,1.27,c,1.25,id);
      const prev=a;a=atelier();
      for(let j=0;j<9;j++){
         const t=tau*j/9;
         a.rail(66+.34*cos(t),2.7+.34*sin(t),34,66+1.53*cos(t+.38),2.7+1.53*sin(t+.38),34,.145,j%3?brass:c,j%3?0:1.25,id);
      }
      movingParts.push({base:m,mesh:a.done(),type:'wheel'});a=prev;
   }else if(kind==='Shimmer'||kind==='EQ'){
      for(let j=-4;j<=4;j++){
         const X=x+j*.36,h=kind==='EQ'?3.5:2.1+2.95*(1-abs(j)/5);
         drum(X,.66,z,.159,h,brass,0,149,.151,10);
         for(let k of [1,h+.42])drum(X,k,z,.182,.125,bronze,0,149,.182,10);
         for(const s of [-1,1])a.box(X,.72+h*.5,z+s*.165,.056,.83*h,.03,j%2?cool:c,1.25,id);
         if(kind==='EQ')a.box(X,1.2+1.84*rand(),z-.23,.306,.22,.18,linen);
         else drum(X,h+.62,z,.201,.18,ice,1.25,id,.14,9);
      }
      for(let s of [-1,1]){ring(x,2.6,z+s*.46,1.54,.098,bronze);led(x,2.6,z+s*.43,1.42,.03)}
   }else if(kind==='Delay'){
      cage(x,.64,z,3.95,1.37);
      drum(x,.79,z,1.15,2.14,glaze);drum(x,2.93,z,1.18,.075,cool,1.25,id);
      for(let k=0;k<9;k++)led(x,.86+k*.42,z,1.14,.036,1,.4);
      for(let j=0;j<14;j++){let t=tau*j/14;a.rail(x+cos(t)*1.16,.87,z+sin(t)*1.16,x+cos(t)*1.16,4.39,z+sin(t)*1.16,.04,brass)}
      drum(x,4.46,z,.55,.62,bronze,0,149,.29);
   }else if(kind==='Grain'){
      cage(x,.65,z,4.42,1.46);
      for(let j=0;j<18;j++){
         let t=tau*j/18;
         for(let s of [-1,1])a.rail(x+cos(t)*.13,2.86,z+sin(t)*.13,x+cos(t)*1.32,2.86+s*2.03,z+sin(t)*1.32,.033,j%3?bronze:c,j%3?0:1.25,id);
      }
      for(let s of [-1,1]){led(x,2.86+s*2.02,z,1.34,.098,1);led(x,2.86+s*.16,z,.21,.077,1)}
   }else if(kind==='Reverb'||kind==='Distortion'){
      const furnace=kind==='Distortion',n=furnace?3:8;
      if(furnace){
         drum(x,4.01,z,1.23,1.56,bronze,0,149,.55);drum(x,5.57,z,.54,2.35,gun);
         for(let f=0;f<4;f++)drum(x,5.69+.61*f,z,.61,.1,brass);
         drum(x,.7,z,1.13,.32,[1,.16,.017],1.25,id);
      }
      for(let j=0;j<n;j++){
         let Z=z-1.34+2.68*j/(n-1),r=1.53-.18*cos(j/(n-1)*tau);
         for(let k of [-1,1])a.box(x+r*k,1.54,Z,.19,1.92,.18,bronze);
         ring(x,2.5,Z,r,.24,brass,0,149,0,24,0,pi);
         ring(x,2.5,Z-.04,r-.126,.064,furnace?[1,.25,.05]:c,1.25,id,0,24,0,pi);
      }
   }else if(kind==='Slammer'||kind==='Comp'||kind==='Limiter'){
      cage(x,.66,z,4.2,1.48);
      drum(x,.72,z,1.11,.64,bronze);drum(x,1.36,z,1.21,.14,c,1.25,id);
      for(let s of [-1,1]){post(x+1.37*s,z,4.25);a.box(x+s*1.37,2.62,z-.13,.044,3.66,.034,c,1.25,id)}
      const prev=a;a=atelier();
      drum(66,1.55,34,1.18,.68,brass);drum(66,2.23,34,.61,2.66,gun);
      for(let k=0;k<6;k++)drum(66,2.36+k*.26,34,.71,.084,c,1.25,id);
      movingParts.push({base:m,mesh:a.done(),type:'press'});a=prev;
      ring(x,4.78,z-1.29,.71,.11,brass);led(x,4.78,z-1.32,.62);
      a.rail(x,4.61,z-1.33,x+.32,5.13,z-1.33,.08,linen,1);
   }else if(kind==='Output'){
      for(const s of [-1,1]){
         let X=x+s*1.68;
         a.box(X,2.93,z,2.88,5.16,2.45,deep);
         for(const [h,r] of [[2.05,1.21],[4.19,.68]]){
            ring(X,h,z-1.24,r,.19,brass);led(X,h,z-1.285,r-.14);
            led(X,h,z-1.341,r*.39,.13);ring(X,h,z-1.29,r*.7,.12,gun);
         }
      }
   }else if(kind==='Pulse'){
      a.box(x,2.51,z,3.7,2,.74,deep);
      for(let k=-18;k<18;k++){
         const wave=j=>2.48+1.05*exp(-abs(j)*.26)*sin(j*1.1);
         a.rail(x+k*.094,wave(k),z+.39,x+(k+1)*.094,wave(k+1),z+.39,.082,c,1.25,id);
      }
      for(let s of [-1,1])post(x+s*1.46,z,3.11);
   }else{
      a.box(x,2,z,2.49,1.8,1.46,gun);drum(x,.64,z,.79,.69,brass);
      for(let s of [-1,1]){
         let X=x+s*.82;
         ring(X,3.42,z,.83,.18,bronze);led(X,3.42,z,.71,.1);led(X,3.42,z,.19,.1);
         for(let k=0;k<7;k++)a.rail(X,3.42,z,X+.72*cos(k*.898),3.42+.72*sin(k*.898),z,.056,brass);
      }
      a.box(x,2,z+.84,1.55,.62,.4,c,1.25,id);
   }
 }
 function circuit(b,vertices){
    let length=0;const pieces=[];
    for(let i=1;i<vertices.length;i++){
       const p=vertices[i-1],q=vertices[i],d=hypot(...sub(p,q));
       if(!d)continue;
       a.rail(...p,...q,.125,scale(colors[b],.69),1.25,50+b);
       for(const s of [-1,1])a.rail(p[0],p[1]+s*.105,p[2],q[0],q[1]+s*.105,q[2],.062,brass);
       a.box(...q,.24,.28,.24,bronze);
       pieces.push({p,q,d,start:length});length+=d;
    }
    pipes.push({b,length,pieces});
 }
 function underground(){
    for(const s of [-1,1]){
       const x=66+s*12.31;
       a.box(x,4.35,31,.81,8.7,89,gun);
       for(let j=0;j<6;j++){
          let X=x-s*(.55+.22*(j%3)),y=2.3+j*1.03;
          a.rail(X,y,-12,X,y,75,.32,j%2?bronze:deep);
       }
       for(let k=0;k<18;k++){
         let z=-10+5*k;
         a.box(x-s*.31,3.87,z,.81,7.74,.41,deep);
         a.box(x-s*.8,3.29,z,.22,1.5,.22,k%3?steam:ice,1);
         a.halo(x-s*1.05,3.5,z,.32,k%3?ochre:ice);
         a.rail(66+2.49*s,.034,z-2.48,66+2.49*s,.034,z+2.48,.042,brass);
       }
       for(let j=0;j<42;j++){
         let z=-10+2*j;
         a.box(66+2.49*s,.019,z,.33,.024,.051,scale(z<44?colors[s===1?1:0]:linen,.38),1);
       }
    }
    // Barrel roof, circular skylights and iron ribs.
    for(let j=0;j<24;j++){
      let t=j*pi/24,v=(j+1)*pi/24;
      const pt=(t,z)=>scene(66+12.4*cos(t),6.3+5.8*sin(t),z);
      a.sheet(pt(t,-13),pt(t,76),pt(v,76),pt(v,-13),j%2?gun:deep);
    }
    for(let z=-11;z<76;z+=8){
      for(let j=0;j<26;j++){
         let t=j*pi/26,u=(j+1)*pi/26;
         a.rail(66+11.84*cos(t),5.61+5.89*sin(t),z,66+11.84*cos(u),5.61+5.89*sin(u),z,.41,bronze);
      }
      for(let s of [-1,1]){
         a.rail(66+s*2.5,11.23,z,66+s*2.5,6.9,z,.038,brass);
         a.box(66+s*2.5,6.89,z,.61,.24,.61,brass);
         a.box(66+s*2.5,6.65,z,.46,.31,.46,steam,1);
         a.halo(66+s*2.5,6.4,z,.27,ochre);
      }
      a.rail(63.35,7.34,z,68.65,7.34,z,.087,gun);
    }
    for(let z of [-13,75.55])a.box(66,6.6,z,25.4,13.2,.59,deep);
    // Recessed door beyond the optical sends leads into the sanctuary.
    a.box(61.55,2.28,-12.59,3.8,4.56,.14,bronze);
    a.box(61.55,2.13,-12.49,3.52,4.26,.16,deep);
    for(const d of [-1,0,1])a.box(61.55+d*1.62,2.13,-12.39,.045,4.24,.028,steam,1);
    ring(61.55,2.73,-12.37,.81,.071,brass,1);
    a.halo(61.55,2.7,-12.22,.46,steam);
    for(let r of [3.4,4.15,4.64])ring(66,4.7,75.14,r,.1,ice,1.25,55);
    for(const m of D.units)kiln(m);
    for(let k=0;k<2;k++){
       const x=66+(k?4.7:-4.7);
       const path=[[66+(k?.31:-.31),11.4,1.2],[66+(k?.31:-.31),5.5,1.2],[x,5.5,1.2],[x,2.35,1.2],[x,2.35,4.67]];
       for(let j=0;j<(k?3:5);j++){
          const z=7+j*(k?16:8);
          path.push([x,2.35,z],[x,2.35,z+2.4],[x,1.4,z+2.8],[x,1.4,z+(k&&j<2?12.9:4.85)]);
          if(z<39)path.push([x,2.35,z+(k?13.35:5.35)]);
       }
       path.push([x,3.9,44.5],[66,3.9,44.5]);
       circuit(k,path);
    }
    const trunk=[[66,3.9,44.5],[61.3,3.9,45],[61.3,2.55,48]];
    for(let i=8;i<12;i++){
       const {x,z}=D.units[i],v=D.units[i+1];
       trunk.push([x,2.55,z+2.17],[x,4.88,z+2.55],[v.x,4.88,z+2.55],[v.x,2.55,v.z-2.3],[v.x,2.55,v.z]);
    }
    circuit(5,trunk);
    for(let j=0;j<3;j++){
       const {x,z}=D.units[13+j];
       circuit(j+2,[[65+j,10.85,-1],[65+j,6.4+j*.54,-1],[x,6.4+j*.54,-1],[x,4,z],[x,2.54,z]]);
    }
 }
 function district(){
    const groups=[];
    for(const e of D.events){
       const {x,z,h,base:y,tier,half,id,z0,z1,side}=e,b=e.bus,c=colors[b],s=-side;
       const start=a.count(),Y=y+.19;
       a.box(x,.027,(z0+z1)/2,.089,.027,z1-z0,scale(c,.62),1.25,id);
       // Sound ribbons bridge the open spaces between the cast towers.
       a.rail(x,Y+h*.74,z0,x,Y+h*.74,z1,.067,c,1.25,id);
       for(const Z of [z0,z1]){
          a.rail(x,0,Z,x,Y+h*.74,Z,.083,bronze);
          a.rail(x,.13,Z,x,2.9,Z,.084,c,1.25,id);
       }
       if(tier||e.name==='HALO'||e.name==='FRICTION'){
          a.box(x,Y+.27,z,3.62,.46,half*1.91,gun);
          for(let k=0;k<3;k++){
            a.piece(x,Y+1.09,z+(k-1)*half*.51,1.68,(id+k)%3,id*88+k,8);
            for(let q of [1.31,1.5,2.28])ring(x,Y+2.89,z+(k-1)*half*.51,q,.051,c,1.25,id,0,24);
          }
          for(const v of [-1,1])a.box(x+v*1.8,Y+.595,z,.052,.18,half*1.93,c,1.25,id);
          if(tier)for(let v of [-1,1])a.rail(x,0,z+v*half*.84,x,Y+.15,z+v*half*.84,.104,bronze);
       }else{
          a.box(x,Y+h*.5,z,3.73,h,half*2,id%2?gun:clay);
          for(const v of [-1,1]){
             const Z=z+v*(half+.011);
             a.mural(x,Y+3.82,Z,3.2,4.67,0,id*2+4,c);
             a.box(x,Y+h*.76,Z,3.4,.083,.085,c,1.25,id);
             for(let k=-1;k<=1;k++)a.box(x+k*1.15,Y+.68,Z,.77,1.25,.08,deep);
          }
          a.box(x,Y+h,z,4.08,.36,half*2+.31,deep);
          a.box(x,Y+h+.2,z,4.06,.062,half*2+.29,c,1.25,id);
          for(let k=-half+.77;k<half-.3;k+=1.44){
             const f=rand()*.85+.15;
             for(let j=0;j<h-1.36;j+=1.5){
                a.box(x+s*1.876,Y+.89+j,z+k,.063,.875,.92,deep);
                a.box(x+s*1.917,Y+.89+j,z+k,.045,.644,.61,scale(c,(.21+.64*f)*(rand()>.26?1:.12)),1.25,id);
             }
             a.rail(x+s*1.948,.11,z+k-.61,x+s*1.948,h+1.14,z+k-.61,.068,bronze);
          }
          a.harp(x,h+2.38,z,half,pi/2,id*412,c);
          for(let v of [-1,1])a.rail(x,h,z+v*half*.5,x,h+2.38,z+v*half*.5,.09,bronze);
       }
       groups.push([start,a.count()-start,x-69,0,33-z1,x-63,Y+h+7,35-z0]);
    }
    for(let Z=-10;Z<270;Z+=14){
       const start=a.count();
       for(let s of [-1,1]){
          const x=66+s*3;
          a.rail(x,0,Z,x,4.84,Z,.082,bronze);a.rail(x,4.84,Z,x-s*.68,4.84,Z,.11,brass);
          a.box(x-s*.65,4.44,Z,.134,.82,.137,steam,1);a.halo(x-s*.65,4.21,Z,.21,ochre);
          for(let k=0;k<3;k++){
             let X=66+s*(38+9*k),h=6+rand()*23;
             a.box(X,h/2,Z,6.7,h,12,rand()<.6?gun:clay);
             for(let z=-5;z<6;z+=2)for(let y=2;y<h-1;y+=2.7)if(rand()<.54)a.box(X-s*3.36,y,Z+z,.07,.64,1.05,scale(steam,.43),1);
          }
          // Cast arcade and hanging wind chimes along the time axis.
          if((Z+10)%28===0){
             const X=66+s*2.93;
             if(s<0){
               for(let j=0;j<3;j++)a.rail(X-.37,1.62+j*.26,Z,X,1.39+j*.26,Z,.076,ice,1);
               for(let j=0;j<3;j++)a.rail(X+.37,1.62+j*.26,Z,X,1.39+j*.26,Z,.076,ice,1);
               ring(X,.04,Z,.88,.044,ice,1,149,1,18);
             }
             a.rail(X,0,Z,X,8.2,Z,.156,iron);a.rail(X,7.74,Z,66,8.97,Z,.134,bronze);
             a.harp(66+s*1.46,7.42,Z,2.45,0,122+Z+s,s<0?ochre:ice);
          }
          a.rail(66+s*1.81,.028,Z,66+s*1.81,.028,Z+14,.042,steam,1);
          for(let j=0;j<7;j++)a.box(66+s*1.81,.023,Z+j*2,.44,.021,.044,ash);
       }
       groups.push([start,a.count()-start,-64,-.4,19-Z,64,38,41-Z]);
    }
    return groups;
 }
 function sanctuary(){
    // Eight masonry planes, projected triptych, cut brass benches and high oculus.
    const R=11.38/cos(pi/8),pt=(k,y,r=R)=>scene(66+r*sin(k*pi/4-pi/8),y,r*cos(k*pi/4-pi/8));
    for(let k=0;k<8;k++){
       a.sheet(pt(k,0),pt(k+1,0),pt(k+1,10),pt(k,10),[.238,.193,.192]);
       a.sheet(pt(k,10),pt(k+1,10),pt(k+1,11.9,3.63),pt(k,11.9,3.63),ash);
       a.box(66+R*sin(k*pi/4-pi/8),4.81,R*cos(k*pi/4-pi/8),.18,9.64,.18,deep);
       const panel=(u,v,y0,y1,c,m=0,r=R-.24)=>{
          const q=(t,y)=>add(scale(pt(k,y,r),1-t),scale(pt(k+1,y,r),t));
          a.sheet(q(u,y0),q(v,y0),q(v,y1),q(u,y1),c,m);
       };
       panel(.002,.998,.086,.117,bronze);
       panel(.002,.998,9.59,9.65,scale(steam,.61),1);
       if(k===4){
          panel(.3,.7,.01,4.24,deep);panel(.34,.66,.04,3.96,[.065,.048,.043],0,R-.28);
          panel(.499,.501,.01,3.99,steam,1,R-.31);continue;
       }
       if(k===0){
          for(let j=0;j<3;j++){
            const u=.031+j*.318;
            panel(u-.006,u+.302,1.12,6.94,deep);
            panel(u,u+.296,1.17,6.88,linen,2,R-.302);
          }
       }else{
          panel(.08,.92,1.16,6.93,deep);
          panel(.086,.914,1.22,6.87,[k%2?.25:.108,.064,.092],2,R-.29);
       }
    }
    drum(66,11.85,0,4.39,.2,[.94,.858,.713],1,149,4.39,48);
    for(let j=0;j<8;j++)ring(66,11.36+j*.055,0,3.12+j*.116,.126,brass,0,149,1,40);
    for(let s of [-1,1]){
       const x=66+s*3.25;
       a.box(x,.55,-2.8,4.14,.127,.77,bronze);
       for(let v of [-1,1])a.box(x+v*1.66,.253,-2.8,.125,.506,.61,gun);
    }
    for(let r of [2.95,3.04,7.22])ring(66,.018,0,r,.019,brass,0,149,1,72);
 }
 function make(mode){
    rand=rng(174205);a=atelier();
    const groups=[null,district,underground,sanctuary][mode]();
    sets[mode]=a.done(groups);a=null;
 }
 function render(draw,glow,light,cam){
   const t=D.t,mode=D.mode;
   if(!sets[mode])make(mode);
   draw(sets[mode]);
   const dot=(x,y,z,r,c,q=1)=>{if(hypot(player.x-x,player.z-z)<46)glow(scene(x,y,z),r,scale(c,q),1)};
   if(mode===3){
      light(scene(66,2.7,0),[3.5,2.8,2.1]);
      for(let i=0;i<3;i++)light(scene(63+i*3,3.1,10.4),scale([.48,.226,.16],.25+D.levels[i+2]));
      for(let j=0;j<37;j++)dot(66+3*sin(j*33.2+t*.04),5.2+4*sin(j*24+t*.094),2*cos(j*14+t*.028),.014,steam,.33);
      return;
   }
   if(mode===1){
      const beam=D.t*D.meter;
      // A crest of charged particles marks the playhead overhead.
      for(let j=-46;j<=46;j++){
         const phase=.25*j+.68*t;
         dot(j*.16+66,3.35+.48*cos(phase)+.28*sin(.39*t+j*.056),beam+.36*sin(phase),.045+.021*cos(j*.4),cool,1.54);
         if(!(j%2))dot(j*.16+66,3.42+.33*sin(phase*.96),beam+.12*cos(phase),.035,ice,.94);
      }
      for(let i=-30;i<=30;i++){
         const y=6.14+.61*sin(i*.28+t*.42);
         dot(66+i,y,beam,.129,cool,1.45);
         if(!(i%4))dot(66+i,.16,beam,.092,cool,1.75);
      }
      for(let e of D.events){
         if(e.level<.015)continue;
         let z=clamp(beam,e.z0,e.z1),col=colors[e.bus];
         dot(e.x,2.82+e.base,z,.308,col,e.level*2);
         if(abs(e.x-player.x)<12)light(scene(e.x-2*e.side,1.68,z),scale(col,e.level*2.11));
      }
      light(scene(66,1.65,beam),[.15,.8,1.5]);return;
   }
   const order=D.units.slice().sort((a,b)=>distance(a)-distance(b));
   for(let m of order){
      const {x,z,b,kind,i}=m,d=distance(m),p=D.levels[b],c=colors[b];
      if(d>37)continue;
      const lum=.24+p*1.58;
      const heat=kind==='Distortion';
      const col=heat?[1,.189,.044]:c;
      light(scene(x,1.44,z-2.15),scale(col,lum*1.84));glow(scene(x,2.21,z-.57),.33,scale(col,lum*1.16));
      dot(x,.41,z-1.79,.082,col,lum);
      if(kind==='Grain'||heat){
         const n=(compact?60:115);
         for(let j=0;j<n;j++){
            const k=(j*.618033+t*(heat?.58:.189))%1;
            const r=(.24+.7*abs(cos(j*1.3)))*(heat?1.06-k:2.49*abs(k-.49));
            const a=j*4.54+t*1.88;
            dot(x+r*cos(a),heat?1.13+3.02*k:4.86-k*3.94,z+r*sin(a),heat?.069:.039,heat?[1,.12+.62*(1-k),.038]:c,(1-k*.54)*lum*1.75);
         }
      }else if(kind==='Delay'||kind==='Reverb'){
         for(let j=0;j<44;j++){
            let u=j*tau/44,s=.2+(t*.63)%.89;
            dot(x+s*cos(u),2.92+.124*sin(t*2+j*.147),z+s*sin(u),.045,cool,lum);
         }
      }else if(kind==='LFO'||kind==='Main'||kind==='Focus'){
         for(let j=0;j<5;j++)dot(x+1.18*cos(j*1.257-t),2.7+1.18*sin(j*1.257-t),z-.48,.088,c,lum*1.54);
      }else if(kind==='Shimmer'){
         for(let j=0;j<24;j++)dot(x+1.43*cos(j*83),1.08+((t*.72+j*.76)%3.92),z+.68*sin(j*3),.038,cool,lum);
      }
   }
   for(const {mesh,base:m,type} of movingParts){
      const k=D.levels[m.b],press=type==='press',y=press?.13+.84*(.5+.5*sin(2.21*t+m.i)):0;
      draw(mesh,scene(m.x,y,m.z),press?0:t*.54,0,1,false);
   }
   for(const {b,length,pieces} of pipes){
      const k=D.levels[b];if(k<.005)continue;
      const c=colors[b],step=length/Math.ceil(length/4.9);
      for(let u=(t*3.16+b*.29)%step;u<length;u+=step){
         const {p,q,d,start}=pieces.find(v=>u<v.start+v.d)||pieces.at(-1);
         const [x,y,z]=p.map((f,j)=>lerp(f,q[j],(u-start)/d));
         dot(x,y+.068,z-.08,.138+k*.051,c,k*2.04+.41);
      }
   }
 }
 return {render};
})();
