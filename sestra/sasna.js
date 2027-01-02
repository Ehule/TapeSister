'use strict';
// The 8040-vertex clothing section of the original Low Market mesh contains
// separate trouser/boot, coat tail, recorder, medallion and neck pieces.
// Keep the rigged accessories. Give Sasna his own jacket, sleeves and gloves.
function sasnaClothes(src,lamps){
 const stride=17, out=[], packShift=.055;
 const coat=[.13,.134,.174], fold=[.089,.088,.122], trim=[.24,.19,.173],
       brass=[.74,.465,.233], hide=[.081,.073,.098], glove=[.099,.09,.109];
 function copy(a,b,fit){
   for(let i=a;i<b;i++){
     const v=src.slice(i*stride,(i+1)*stride);
     fit(v);out.push(...v);
   }
 }
 for(let side of [-1,1]){
   const a=side<0?0:1854;
   copy(a,a+1287,v=>{
     const thigh=clamp((v[1]-.37)/.38,0,1);
     v[0]=side*(.186-.017*thigh)+(v[0]-side*.144)*(1.095+.14*thigh);
     v[2]*=1.118+.112*thigh;
   });
 }
 copy(4284,4494,v=>{
   const waist=clamp((v[1]-.42)/.62,0,1);
   v[0]*=1.18+.369*waist;v[2]*=1.115+.255*waist;
 });
 copy(4626,5862,v=>{v[2]+=packShift});
 for(let l of lamps)l[2]+=packShift;
 copy(5862,5898,v=>{v[0]*=1.26;v[2]+=packShift});
 copy(5898,7950,v=>{v[2]-=.085});
 copy(7950,8040,v=>{v[0]*=1.52;v[2]*=1.42});

 // Weighted arcs about the shoulder. Elbow, cuff and knuckles swing together.
 function vertex(p,n,col,arm){
   const [x,y,z]=p,f=arm*clamp((1.467-y)/.72,0,1),r=.32*f;
   const rise=.072*f*f;
   out.push(x,y,z,...n,...col,3,0,0,rise,-r,0,rise,r);
 }
 function panel(a,b,c,d,col,arm=0){
   let n=unit(cross(sub(b,a),sub(d,a)));
   for(const p of [a,b,c,a,c,d])vertex(p,n,col,arm);
 }
 // Closed garment sections, each row is height, width, depth and centre.
 function tailor(profile,col,side=0,count=18,arm=0){
   let prev;
   for(let [y,w,r,x=0,z=0,shade=1] of profile){
     const row=[];
     for(let j=0;j<count;j++){
       const a=tau*j/count;
       row.push([x*side+w*sin(a),y,z-r*cos(a)]);
     }
     if(prev)for(let j=0;j<count;j++){
       let q=(j+1)%count;
       panel(prev[j],prev[q],row[q],row[j],scale(col,shade),arm);
     }
     prev=row;
   }
 }
 // Thick through the belt, a high back and sloped traps under the collar.
 tailor([[.799,.003,.003],[.804,.32,.275],[.899,.344,.293],[1.01,.341,.298,0,-.007],
   [1.114,.337,.292,0,-.011],[1.226,.352,.303,0,-.009],[1.355,.38,.307],
   [1.439,.382,.282],[1.496,.333,.252],[1.567,.213,.188],[1.61,.142,.141]],coat,0,28);
 tailor([[1.025,.338,.304],[1.04,.352,.32],[1.134,.347,.315],[1.147,.337,.30]],hide,0,28);
 tailor([[1.457,.25,.227],[1.547,.292,.254],[1.596,.247,.225],[1.61,.154,.156]],fold);
 for(let s of [-1,1]){
   function sleeve(a,col=coat,n=16){tailor(a,col,s,n,s)}
   sleeve([[1.023,.077,.082,.426,.022],[1.08,.119,.124,.424,.025],
    [1.148,.124,.141,.426,.037],[1.261,.148,.163,.418,.021,1.17],
    [1.338,.16,.178,.399,.009],[1.441,.164,.186,.368,.001,1.09],
    [1.519,.123,.147,.352,0,1.14],[1.559,.059,.081,.323],[1.569,.001,.001,.295]]);
   sleeve([[1.118,.119,.133,.431,.029],[1.126,.139,.154,.43,.027],
    [1.164,.146,.157,.43,.029],[1.176,.139,.151,.43,.025],
    [1.184,.148,.163,.427,.026,1.49],[1.232,.151,.163,.424,.025],
    [1.25,.141,.157,.42,.022,1.38]],fold);
   sleeve([[.853,.072,.094,.45,-.075],[.935,.096,.121,.454,-.047],
    [1.026,.114,.131,.451,-.012,1.18],[1.113,.108,.115,.434,.019],
    [1.159,.098,.105,.428,.022]],trim);
   sleeve([[.873,.086,.109,.451,-.061],[.889,.099,.121,.453,-.057],
    [.947,.105,.131,.454,-.047],[.96,.096,.12,.454,-.037]],hide);
   sleeve([[.918,.104,.127,.454,-.052],[.929,.106,.13,.454,-.05]],brass);
   sleeve([[.712,.002,.001,.43,-.107],[.729,.069,.076,.436,-.104],
    [.77,.092,.111,.441,-.097],[.846,.093,.114,.452,-.088,1.32],
    [.88,.081,.103,.45,-.073],[.91,.08,.096,.45,-.066]],glove,12);
   sleeve([[.771,.004,.006,.382,-.168],[.785,.036,.045,.388,-.172],
    [.831,.04,.044,.402,-.156],[.864,.009,.012,.422,-.137]],trim,9);
   // Seamed front panels with brass piping; the harness clears the chest.
   function seam(points,col){
     for(let j=1;j<points.length;j++){
       const [x,y,z,w]=points[j-1],[X,Y,Z,W]=points[j];
       panel([s*x,y,z],[s*(x+w),y,z+w*.57],[s*(X+W),Y,Z+W*.57],[s*X,Y,Z],col);
     }
   }
   const lapel=[[.122,.885,-.301,.098],[.128,1.035,-.311,.117],[.138,1.145,-.306,.119],
     [.15,1.33,-.308,.123],[.196,1.461,-.265,.101],[.23,1.516,-.205,.066]];
   seam(lapel,fold);
   seam(lapel.map(([x,y,z])=>[x,y,z-.003,.009]),brass);
   seam([[.17,1.148,-.294,.1],[.171,1.193,-.298,.099],[.18,1.214,-.294,.089]],trim);
   for(let y of [1.17,1.303,1.407]){
     const x=y>1.4?.216:.184,z=y>1.4?-.271:-.299;
     panel([s*x,y+.012,z],[s*(x+.013),y,z],[s*x,y-.012,z],[s*(x-.013),y,z],brass);
   }
   tailor([[.998,.04,.023,.162,.254],[1.311,.048,.039,.165,.26],
           [1.457,.047,.044,.175,.231],[1.534,.054,.047,.207,.151]],trim,s,10);
 }
 return new Float32Array(out);
}
