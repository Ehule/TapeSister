// Local coordinates: x to the right, y up, z toward the camera.
'use strict';
// Shared streaming vertex buffer. No retained animation frames.
const pawData=new Float32Array(1100000);
function puppets(k,lamp,light){
 let used=0;const verts=pawData, T=k.t,R=rng(17), ivory=[.93,.81,.65],nightcoat=[.077,.06,.098],brindle=[.217,.136,.115];
 const floorZ=2.05, S=(x,y,z)=>scene(x,y,floorZ-z);
 let base=[-.52,0,0], yaw=0, m=9.8, ghost=0;
 const pos=([x,y,z])=>[x*cos(yaw)+z*sin(yaw)+base[0],y+base[1],-x*sin(yaw)+z*cos(yaw)+base[2]];
 // Hot path on phones. Transform directly into the GPU stream without
 // allocating a normal, position or UV array for each emitted vertex.
 function tri(a,b,c,clr,material=m){
   const dx=b[0]-a[0],dy=b[1]-a[1],dz=b[2]-a[2];
   const ex=c[0]-a[0],ey=c[1]-a[1],ez=c[2]-a[2];
   const i=dy*ez-dz*ey,j=dz*ex-dx*ez,l=dx*ey-dy*ex;
   const inv=1/max(.0000001,sqrt(i*i+j*j+l*l)),co=cos(yaw),si=sin(yaw);
   const nx=(i*co+l*si)*inv,ny=j*inv,nz=(l*co-i*si)*inv;
   for(let index=0;index<3;index++){
     let v=index===0?a:index===1?b:c;
     const x=v[0]*co+v[2]*si+base[0],y=v[1]+base[1],z=v[2]*co-v[0]*si+base[2];
     verts[used++]=x-66;verts[used++]=y;verts[used++]=34-floorZ+z;
     verts[used++]=nx;verts[used++]=ny;verts[used++]=nz;
     if(ghost>0){
       const scan=.5+.5*sin(290*y+T*7.6);
       const f=.08+.26*abs(ny)+.45*scan+.16*cos(x*5-T*11);
       verts[used++]=(.024+.07*f)*ghost;verts[used++]=(.27+.65*f)*ghost;verts[used++]=(.41+.63*f)*ghost;
       verts[used++]=9.2;
     }else{
       const offset=v.length>3?3:0,colour=offset?v:clr;
       verts[used++]=colour[offset];verts[used++]=colour[offset+1];verts[used++]=colour[offset+2];verts[used++]=material;
     }
     verts[used++]=0;
   }
 }
 function panel(a,b,c,d,col,type){tri(a,b,c,col,type);tri(a,c,d,col,type)}
 function join(rows,col,type){
   for(let i=1;i<rows.length;i++) for(let j=1;j<rows[i].length;j++)panel(rows[i-1][j-1],rows[i-1][j],rows[i][j],rows[i][j-1],col,type);
 }
 function box(x,y,z,w,h,l,col,mat=9.8){
   let ps=[];for(let pm of [-1,1])for(let qm of [-1,1])for(let rm of [-1,1])ps.push([x+pm*w/2,y+qm*h/2,z+rm*l/2]);
   for(const [a,b,c,d] of [[0,1,3,2],[4,6,7,5],[0,4,5,1],[2,3,7,6],[1,5,7,3],[0,2,6,4]]) panel(ps[a],ps[b],ps[c],ps[d],col,mat);
 }
 function pipe(path,col,mat=m,N=10){
   let axis=[1,0,0];
   if(!k.detail)N=min(N,7);let rings=path.map((h,i)=>{
     let ray=unit(sub(path[min(i+1,path.length-1)].slice(0,3),path[max(0,i-1)].slice(0,3)));
     if(hypot(...ray)<.1)ray=[0,0,1];
     if(abs(ray[0])>.996&&i===0) axis=[0,1,0];
     let tangent=unit(cross(ray,axis));axis=unit(cross(tangent,ray));
     let pts=[];
     for(let j=0;j<=N;j++){
        let a=j/N*tau;
        const q=h[3]*cos(a),r=(h[4]??h[3])*sin(a);
        pts.push([h[0]+axis[0]*q+tangent[0]*r,h[1]+axis[1]*q+tangent[1]*r,h[2]+axis[2]*q+tangent[2]*r]);
     }
     return pts;
   });
   join(rings,col,mat)
 }
 function blob(x,y,z,w,h,l,col,mat=m,D=10){
   if(!k.detail)D=6;
   let rings=[];for(let i=0;i<=6;i++){
     let a=pi*(i/6-.5),r=cos(a),pts=[];
     for(let j=0;j<=D;j++){let b=j/D*tau;pts.push([x+w*r*sin(b),y+h*sin(a),z+l*r*cos(b)])}
     rings.push(pts)
   }join(rings,col,mat);
 }
 function lightAt(x,y,z,r,col,core=0){lamp(S(...pos([x,y,z])),r,col,core)}
 function disc(x,y,z,r,d,col,mat=9.8,n=22){pipe([[x,y,z-d*.5,0],[x,y,z-d*.5,r],[x,y,z+d*.5,r],[x,y,z+d*.5,0]],col,mat,n)}
 // Iris shaped distressed wood flight case & warm portable tape recorder.
 const night=[.068,.064,.092],ink=[.028,.031,.043],brass=[.95,.59,.24],rust=[.61,.25,.103],aqua=[.25,1.18,1.25],bright=[1.62,.32,.12],teak=[.38,.187,.091];
 const q=-.422,b=.482,z=.176;
 if(k.bo){
 const cx=-.645;
 box(cx,.23,-.001,.97,.448,.716,night);
 for(let j=0;j<5;j++){
   box(cx,.041+.09*j,.361,.929,.085,.023,scale(teak,.88+R()*.3));
   box(cx,.455,.288-j*.144,.966,.029,.14,scale(teak,1+R()*.3));
 }
 for(let x of [-1.081,-.21]){
   box(x,.235,.375,.06,.46,.04,night);
   for(let y of [.043,.405]){
     box(x,y,.396,.078,.039,.016,brass);disc(x,y,.407,.008,.009,ink);
   }
 }
 box(cx,.451,.378,.98,.023,.04,rust);

 const moving=.23+max(0,T-1.65)*.55+clamp(T-3,0,2.25)*2.05-clamp(T-6.14,0,.86)*5.73+max(0,T-7.45)*.87;
 box(q,b+.143,z,.38,.287,.161,[.81,.294,.094]);box(q,b+.143,z+.082,.349,.263,.02,ink);
 box(q,b+.143,z+.094,.316,.251,.006,[.185,.105,.069]);
 box(q,b+.018,z-.012,.343,.049,.141,night);
 for(let s of [-1,1]){
    const x=q+.082*s,y=b+.184;
    box(q+.177*s,b+.143,z+.083,.012,.282,.014,brass);
    disc(x,y,z+.104,.077,.019,night);disc(x,y,z+.119,.071,.013,brass);disc(x,y,z+.131,.021,.014,night);
    disc(x,y,z+.14,.009,.011,ivory);
    for(let j=0;j<3;j++){
      let a=moving*tau+j*tau/3;
      disc(x+.043*cos(a),y+.043*sin(a),z+.127,.017,.004,ink,9.8,10);
    }
 }
 box(q,b+.057,z+.105,.31,.088,.016,ink);
 for(let i=0;i<10;i++)box(q+.062,b+.028+i*.006,z+.121,.147,.002,.009,teak);
 disc(q-.114,b+.046,z+.122,.024,.009,brass);disc(q-.114,b+.046,z+.128,.017,.006,night);
 for(let j=0;j<5;j++){
    const amt=(k.level>.05||T>1.6)?.009+.022*(.5+.5*sin(17*T+j*2))*k.level:.004;
    box(q-.075+.014*j,b+.032+amt*.5,z+.116,.007,amt,.012,aqua,9.2);
 }
 const play=T>7.13;let lampTint=play?aqua:bright;
 box(q-.110,b+.295,z+.031,.073,play?.012:.021,.052,lampTint,9.2);
 lightAt(q-.11,b+.302,z+.031,.047,scale(lampTint,.77));
 lightAt(q-.08,b+.067,z+.151,.07,[.02,.22,.22]);
 }
 // Head volume. Each ring uses portrait landmarks for the brows, nose bridge, lips, cheeks.
 function face(isB,center,turn,roll,pitch,earSpin,kind=0){
   // y, left, right, center, front to skull, half thickness at back
   const sec=kind===1?[
    [91,296,354,327,28,39],[99,266,382,331,61,63],[122,229,409,337,79,86],[143,215,420,344,94,99],
    [160,217,427,349,98,106],[183,224,431,355,103,114],[199,227,430,362,106,111],[224,234,424,367,108,111],
    [244,247,421,369,109,102],[269,259,415,372,108,93],[288,294,404,367,101,72],[300,325,387,362,91,45]
   ]:kind===2?[
    [118,665,730,697,28,39],[132,624,776,694,62,73],[155,610,799,685,86,96],[181,602,797,679,95,107],
    [194,599,789,671,98,109],[211,601,781,668,99,106],[236,604,779,656,103,110],[251,604,778,649,107,104],
    [273,612,763,647,108,93],[292,616,747,652,103,69],[309,629,716,655,97,44],[317,651,686,666,83,35]
   ]:isB?[
    [144,692,785,743,22,38],[150,680,799,744,39,56],[166,667,813,747,61,72],
    [185,660,822,749,76,77],[207,661,823,751,79,78],[223,662,823,751,77,78],
    [235,670,821,752,77,78],[252,677,814,755,80,75],[265,686,810,756,81,71],
    [281,693,801,756,79,63],[292,703,794,757,77,57],[301,716,781,756,72,46],[305,737,764,756,67,28]
   ]:[
    [124,263,351,311,26,34],[132,231,385,314,47,64],[146,215,410,316,74,84],
    [169,203,427,321,95,96],[188,203,429,323,101,102],[207,205,425,323,96,100],
    [221,210,423,326,99,98],[240,215,419,330,103,97],[260,225,411,334,101,91],
    [276,241,402,337,100,81],[293,254,391,339,94,78],[306,283,379,340,92,71],[315,321,362,341,83,65]];
   const cy=kind===1?193:kind===2?209:isB?222:220, u=kind?.00109:isB?.00095:.00096,faceMat=kind?8.78:9;
   function pt(X,Y,D,U,V,K=1,flutter=0){
      let x=X*u,y=(cy-Y)*u,z=D*u;
      let r=roll+flutter,yy=y*cos(r)+x*sin(r);x=x*cos(r)-y*sin(r);
      y=yy*cos(pitch)+z*sin(pitch);z=z*cos(pitch)-yy*sin(pitch);
      return [center[0]+cos(turn)*x+sin(turn)*z,center[1]+y,center[2]+cos(turn)*z-sin(turn)*x,U,V,K]
   }
   let rows=sec.map(([y,x0,x1,h,d,back])=>{
      let arr=[];
      const cuts=k.detail?32:16;for(let i=0;i<=cuts;i++){
       let a=(i/cuts-.5)*pi,w=sin(a),X=(x1-x0)*.5*w,tx=h+w*((w<0?h-x0:x1-h))*(1+(isB?.47:.275)*(1-w*w)*exp(-(((y-(isB?264:264))/27)**2))),a2=abs(X);
       let dist=(d-4)*cos(a)+4;
       let bump=(mx,sy,h)=>exp(-(((y-h)/sy)**2)-(a2/mx)**3.3);
       dist+=kind?76*bump(67,55,kind===1?231:250)+13*bump(41,26,kind===1?217:244):isB?49*bump(47,43,269)+9*bump(30,16,255):83*bump(67,48,274)+22*bump(34,21,257);
       arr.push(pt(X,y,dist,tx,y,1));
      }return arr
   });
   join(rows,null,faceMat);
   const coat=kind?[.271,.223,.21]:isB?brindle:nightcoat,form=isB?9.59:9.43;
   const back=sec.map(([y,x0,x1,h,d,dep])=>Array.from({length:16},(_,i)=>{
      let a=i/15*pi;return pt(.5*(x1-x0)*cos(a),y,4-dep*sin(a),1,1).slice(0,3);
   }));join(back,coat,form);
   for(let a of [0,sec.length-1]){
     const centerPoint=pt(0,sec[a][0]+(a?0:-3),0,1,1).slice(0,3);
     let ring=rows[a].concat(back[a]).map(p=>p.slice(0,3));
     for(let j=0;j<ring.length;j++)tri(centerPoint,ring[j],ring[(j+1)%ring.length],coat,form)
   }
   // ear cartilages have separate rims and move around the base
   const ears=kind===1?[
    [[69,236,259],[76,196,270],[91,186,282],[104,185,266],[119,183,243],[134,203,232],[143,213,225]],
    [[74,395,432],[79,384,444],[87,369,452],[95,370,455],[109,387,453],[122,404,442],[136,419,428]]
   ]:kind===2?[
    [[96,613,652],[105,591,655],[118,578,652],[134,564,634],[150,560,613],[164,550,599],[174,554,569]],
    [[101,746,766],[107,734,793],[122,731,820],[142,766,843],[161,790,858],[181,825,862],[198,848,855]]
   ]:isB?[
    [[60,643,654],[71,632,665],[97,626,684],[127,625,698],[149,632,710],[170,641,687],[188,654,674]],
    [[54,823,838],[69,811,852],[93,794,863],[123,781,869],[153,782,854],[168,801,838],[188,812,832]]
    ]:[
    [[92,108,157],[99,116,207],[111,143,235],[125,153,256],[145,162,245],[167,184,222],[185,204,217]],
    [[87,453,513],[97,426,487],[107,395,473],[126,369,457],[145,387,450],[166,402,438],[186,407,421]]];
   for(let side=0;side<2;side++){
     const a=side?1:-1;
     const strips=ears[side].map(([y,x0,x1],j)=>Array.from({length:9},(_,i)=>{
       let tx=lerp(x0,x1,i/8),f=(1-j/(ears[side].length-1)),x=tx-(kind===1?336:kind===2?705:isB?744:315);
       if(kind){
         // Fold the back edge into the skull. The tip can still flick independently.
         let inward=side?1:kind===2?.81:.912;
         return pt(x*inward*(.85+.18*f),y+13,31+22*cos(i*pi/4)+f*(earSpin*a*22+18),tx,y,1,a*f*earSpin*.13)
       }
       return pt(x,y,21+16*cos(i*pi/4)+earSpin*a*44*f+13*f*f,tx,y,1,a*f*earSpin*.29)
     }));
     join(strips,null,faceMat);
     const backE=strips.map(row=>row.map(o=>[o[0]-.011*sin(turn),o[1],o[2]-.011*cos(turn)]));
     join(backE,coat,form);
     for(let j of [0,8])for(let i=1;i<strips.length;i++)panel(strips[i-1][j].slice(0,3),strips[i][j].slice(0,3),backE[i][j],backE[i-1][j],coat,form);
   }
 }
 function smooth(a,b,t=T){let v=clamp((t-a)/(b-a),0,1);return v*v*(3-2*v)}
 function beat(c,d,t=T){return exp(-(((t-c)/d)**2))}
 function toes(x,y,z,sz,col,isB=false){
   blob(x,y+sz*.5,z,sz,sz*.64,sz*1.34,col);
   if(k.detail)for(let j=-1;j<=1;j++)blob(x+j*sz*.59,y+.34*sz,z+sz*(1.02-.24*j*j),.389*sz,.428*sz,.64*sz,isB&&j==0?ivory:scale(col,.88),9.42,6)
 }
 function ring(x,y,z,r,clr,radius,w=1){
   let arr=[];for(let j=0;j<=32;j++){let a=tau*j/32;arr.push([x+w*r*sin(a),y+r*cos(a),z,radius])}pipe(arr,clr,9.2,4)
 }
 // Boris watches the left entrance. One paw starts playback.
 if(k.bo!==false){
   base=[-1.341,.469,.025];m=9.59;
   let breathe=.0038*sin(T*4.25), turn=-.095-.31*smooth(1.51,2.23)+.83*smooth(4.29,4.93)-.25*smooth(5.67,6.58)-.63*smooth(7.5,8.15)+.91*smooth(8.42,9.87)-.33*smooth(10.18,10.92)+.21*smooth(11.45,11.87);
   let tilt=.045+.253*beat(1.22,.28)+.087*smooth(1.69,2.2)-.12*smooth(4.28,4.72)-.212*beat(6.12,.36)+.303*beat(11.78,.4);
   let twitch=.28*sin(T*2.34)+.69*beat(1.058,.065)-.83*beat(1.208,.058)-.52*beat(4.56,.106)+.8*beat(5.39,.08)+.79*beat(10.34,.081);
   const press=smooth(6.25,7.10)*(1-smooth(7.78,8.65)),nod=beat(7.19,.245),reach=smooth(5.82,6.95)*(1-smooth(8.15,9.01)),lift=.09*beat(6.72,.264)+.079*beat(8,.21);
   let neckX=.13*reach+.028*sin(turn),noseY=.454+breathe-.027*nod+.016*beat(1.38,.4);
   let headPt=[neckX,noseY,.059+.021*reach];
   pipe([[0,.048,-.133,.046],[0,.1,-.093,.098],[0,.16,-.057,.095],[.017*reach,.255,-.01,.093],[neckX*.43,.314,.011,.096],[neckX*.73,.374,.025,.067],[neckX,.453,.048,.057]],brindle,m,16);
   blob(.025*reach,.268+breathe,.029,.102,.102,.079,brindle);
   let patch=[[.419,.041,.102,294],[.375,.048,.116,335],[.347,.063,.114,367],[.319,.077,.117,393],[.29,.087,.124,415],[.265,.092,.128,436],[.227,.074,.115,463],[.186,.051,.082,490],[.164,.042,.058,505]].map(([h,w,d,v])=>Array.from({length:15},(_,i)=>{let u=(i-7)/7;return [neckX*smooth(.21,.44,h)+w*u,h,d-w*(1-sqrt(1-u*u)),733+u*w*926,v,1]}));join(patch,null,9);
   for(let s of [-1,1]){
     blob(s*.081,.099,-.073,.059,.083,.083,brindle);
     pipe([[s*.093,.128,-.054,.042],[s*.107,.04,-.039,.028],[s*.117,.026,.027,.016]],brindle)
     toes(s*.11,.006,.045,.026,ivory,true)
     let qx=s*.067+.039*reach;
     let x=s<0?-.066:.066+.214*press,y=s<0?.005:.005+.306*press+lift,z=.161+(s>0?.043*press:0);
     let hy=s<0?.138:.138+.179*press+lift*.7;
     pipe([[qx,.333,.025,.022],[qx,.284,.041,.048],[qx*.85+.017*press,.222+.05*(s>0?press:0),.045,.04],[lerp(qx,x,.39),hy,.077,.023],[x,y+.035,z-.021,.017],[x,y+.012,z,.019]],brindle)
     toes(x,y,z,.024,ivory,true)
   }
   let tail=[];for(let i=0;i<12;i++){
    let f=i/11;tail.push([-.057-.248*f,.061-.044*sin(f*2.3)+f*f*(.018+.031*sin(8*T)),-.119+.198*f*f+.053*f*sin(T*3),.019-.013*f])
   }pipe(tail,brindle,m,7);
   face(true,headPt,turn,tilt,-.074-.415*beat(6.91,.42)+.095*beat(1.32,.38),twitch);
   if(T>7.14&&T<10.8){
     let time=T-7.14;
     for(let j=0;j<3;j++){
       let t=time-.17*j;
       if(t>0&&t<1.36)ring(.4,.208,.276,.08+t*.86,scale(aqua,(1-t/1.36)*.8),.0025*(1.36-t));
     }
   }
   base=[0,0,0];
 }
 // A full extension, forefoot landing, tucked suspension and hind push-off.
 // Positions for one side, staggered in time to give a rotary gallop.
 const sprintFrames=[
   [.29,.36,.485,.208,.36,.225, -.275,.408,-.501,.293,-.47,.358],
   [.284,.321,.499,.092,.412,.157, -.278,.399,-.437,.255,-.423,.343],
   [.252,.298,.397,.018,.325,.088, -.24,.379,-.309,.222,-.38,.315],
   [.218,.306,.164,.003,.183,.078, -.205,.363,-.087,.168,-.27,.22],
   [.189,.327,-.04,.008,.029,.094, -.167,.349,.073,.115,-.12,.159],
   [.153,.367,-.108,.14,-.011,.138, -.138,.356,.15,.076,-.001,.154],
   [.143,.417,-.032,.227,.093,.169, -.114,.357,.13,.017,-.041,.125],
   [.153,.438,.065,.258,.173,.212, -.134,.342,.005,.004,-.167,.092],
   [.209,.432,.197,.236,.281,.238, -.179,.326,-.208,.011,-.345,.102],
   [.254,.401,.352,.212,.357,.236, -.234,.351,-.408,.096,-.458,.182],
   [.294,.385,.436,.248,.354,.258, -.275,.393,-.509,.217,-.498,.296]];
 function cycle(a){let j=(a-floor(a))*sprintFrames.length,f=floor(j);return sprintFrames[f].map((q,i)=>lerp(q,sprintFrames[(f+1)%sprintFrames.length][i],j-f))}
 function dog(d){
   let {x,z,a=0,run=0,step=0,bob=0,lean=0,head=0,tilt=0,nose=0,kind=0}=d, stock=kind>0;
   const tone=stock?(kind===1?[.316,.244,.235]:[.268,.222,.201]):nightcoat;
   m=9.43;base=[x,0,z];yaw=a;
   const contact=cycle(run),sprinting=!!d.sprint,gr=sprinting?1:0;
   const width=stock?1.24:1, H=stock?.018:0, walk=step;
   let fz=sprinting?contact[0]:.168,fy=sprinting?contact[1]:.37+H+bob-.135*lean,
       hz=sprinting?contact[6]:-.198,hy=sprinting?contact[7]:.381+H+.003*sin(T*3.8)+.023*lean;
   let c=stock?.106:.085;
   let hump=sprinting?.05*(1.1+cos(tau*(run-.55))):0;
   let top=H+.013*sin(T*2.62);
   let skull=[0,fy+.183+top-.035*lean-.098*gr,.157+fz+.067*lean+.072*gr];
   pipe([[0,hy,hz-.084,.014],[0,hy,hz-.03,c*.81,c],[0,hy,hz+.048,c,.11],
    [0,hy+.007+hump,hz*.48,c*.83,.078],
    [0,(fy+hy)*.5+hump,.018,c,.107],
    [0,fy,fz*.62,c*1.14,c*1.39],[0,fy,fz,c*1.17,c*1.48],
    [0,fy+.035,fz+.062,c,.106],[0,fy+.093-.035*gr,fz+.111,stock?.088:.083,stock?.062:.085],
    [0,skull[1]-.013,skull[2]-.034,c*.87,c],[0,skull[1],skull[2]+.012,.042]],tone,m,13);
   if(!stock){
     if(!sprinting)pipe([[0,skull[1]-.052,skull[2]+.064,.015],[0,skull[1]-.098,skull[2]+.052,.012],[0,skull[1]-.134,skull[2]+.039,.023],[0,skull[1]-.149,skull[2]+.029,.002]],ivory,m);
     blob(0,fy-.04,fz+.093,.012,.006,.006,ivory)
   }else{
     // Wrap the bib to the front of the neck and between the forelegs.
     const white=kind===1,center=white?331:677;
     const mantle=[[.149,.073,.225,301],[.111,.086,.237,329],[.069,.098,.224,369],[.024,.115,.211,403],[-.007,.116,.191,432],[-.043,.112,.161,462],[-.080,.095,.124,486],[-.108,.063,.111,501],[-.125,.032,.073,508]].map(([h,w,d,v])=>Array.from({length:15},(_,i)=>{
       const u=(i-7)/7;
       return [w*u,fy+h,fz+d+lean*.065-w*(1-sqrt(1-u*u))*.786,center+u*w*890+(white?0:h*50),v+(white?0:5),.948-.115*u*u]}));
     join(mantle,null,8.78);
   }
   for(let s of [-1,1]){
     const g=cycle(run+s*.064),w=s*.079*width;
     const drive=s*walk;
     let ankleZ=sprinting?g[2]:.174+.131*drive+.17*lean,ankleY=sprinting?g[3]:.004+.066*max(0,s*d.lift||0),
       carpalZ=sprinting?g[4]:.158+.117*drive+.158*lean,carpalY=sprinting?g[5]:ankleY+.064;
     let elbowZ=sprinting?lerp(g[0],carpalZ,.41)-.076:fz-.052+.028*drive+.04*lean,elbowY=sprinting?lerp(g[1],carpalY,.53)+.018:fy-.127;
     pipe([[w*.69,fy+.082,fz-.013,.014],[w*.82,fy+.022,fz,.062*width],[w,fy*.42+elbowY*.58,lerp(fz,elbowZ,.58),.047*width],[w,elbowY,elbowZ,.035*width],[w*.99,carpalY,carpalZ,.019*width],[w,ankleY+.024,ankleZ,.021*width]],tone,m,8)
     toes(w,ankleY,ankleZ,.029*width,stock&&kind==1?ivory:tone);
     let az=sprinting?g[8]:hz-.084-.134*drive,ay=sprinting?g[9]:.003+max(0,-s*d.lift||0)*.049;
     let kZ=sprinting?lerp(g[6],g[10],.42)+.106:hz+.081-.038*drive,kY=sprinting?lerp(g[7],g[11],.46)-.038:hy-.166;
     let hockZ=sprinting?g[10]:az-.058,hockY=sprinting?g[11]:ay+.112;
     pipe([[w*.61,hy+.077,hz-.015,.023],[w*.67,hy,hz,.069*width,.092*width],[w,lerp(hy,kY,.57),lerp(hz,kZ,.59),.062*width,.074*width],
       [w,kY,kZ,.042*width],[w,lerp(kY,hockY,.62),lerp(kZ,hockZ,.56),.034*width],
       [w,hockY,hockZ,.022],[w,ay+.017,az,.017*width]],tone,m,9);
     toes(w,ay,az,.027*width,tone)
   }
   const tail=[];for(let i=0;i<=11;i++){
    let f=i/11,whip=sin(T*6.3-1.8*f);
    tail.push([.111*whip*f,hy+.043+f*(sprinting?-.06+.048*sin(tau*run-f*3):-.297+.105*sin(T*4.1-f)+.37*lean)+.042*f**3,hz-.049-.289*f+.067*f**2*(1-gr),.021-.016*f])
   }pipe(tail,tone,m,7);
   face(false,skull,head,tilt,nose-(sprinting?.148:.0),sprinting?.96*sin(tau*run):.28*cos(T*5),kind);
   if(sprinting){
     let tailLen=ghost?.87:1.0;
     const streak=[.053,1.03,1.2];
     for(let j=0;j<4;j++){
       let x=.155+j*.019,y=.25+j*.065+.034*sin(j*1.74+run*4.2);
       let line=[];for(let i=0;i<7;i++){
          let f=i/6;line.push([x,y+.046*sin(j*1.17+f*2+T*5),-.3-j*.032-f*(.3+.32*cos(j*2+T*4)+tailLen*.48),.0015+.007*(1-f)])
       }
       pipe(line,scale(streak,.55+.14*cos(T*8+j)),9.2,4);
       lightAt(x,y,-.45-j*.078,.068,[.03,.53,.61])
     }
     for(let j=0;j<12;j++){
       let f=(T*2.49+R())%1;
       let x=R()*.4-.2,y=.014+(.11+.106*R())*sin(pi*f);
       lightAt(x,y,-.21-1.3*f,.01+R()*.021,[.07,.296,.4],1);
     }
   }
   yaw=0;base=[0,0,0];
 }
 if(k.dogs){for(let d of k.dogs){ghost=d.echo?.9:0;dog(d);ghost=0}}
 else if(T>=2.4&&T<3.8){
   let f=smooth(3.06,3.63);
   dog({x:-1.82,z:.533,a:.54,head:-.46+.46*f,tilt:-.136+.161*f,lean:f,nose:-.041+.047*f})
 }else if(T>=3.8&&T<5.6||T>=7.766&&T<10.9){
   const eco=T>7,t=eco?(T-9.227)*.5:T-4.67;
   if(eco)ghost=.95;
   dog({x:-.52+t*7,z:1.273-.114*t,a:pi/2+.041,head:-.109,run:t*3.59,sprint:true})
 }else if(T>=10.9){
   let q=smooth(11.12,11.59),b=smooth(11.74,12.21);
   dog({x:-.07,z:.713,a:-.246,head:-.57+.84*q,tilt:.27*b,nose:.19-.178*q,lean:.44*(1-q)+.21*b})
 }
 if(used>verts.length)throw Error("Companion vertex pool"); return verts.subarray(0,used)
}
