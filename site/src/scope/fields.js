// Model coordinates are in mm. The frontal camera sees +y on the left and +z up.
export const clamp=(x,a,b)=>Math.max(a,Math.min(b,x))
export function nearest(days,d){
 let i=0
 while(i+1<days.length && d>=(days[i]+days[i+1])/2)i++
 return i
}
export const centre=g=>g.origin_mm.map((x,i)=>x+g.voxel_mm*g.dims[i]/2)
export const point=(slab,v)=>slab.origin_mm.map((x,i)=>+(x+slab.site_mm*v[i]).toFixed(5))
export const middle=(s,p)=>p.map((v,i)=>clamp(Math.round(v),0,s.dims[i]-1))
export const preset=(s,i)=>middle(s,[[0,-9,36],[0,0,35],[0,7.8,29.3],[0,0,30]][i].map((v,j)=>(v-s.origin_mm[j])/s.site_mm))
export const shape=s=>[5,28,28].map((n,i)=>Math.min(n,s.dims[i]))
export function box(s,p){
 const dims=shape(s)
 const start=p.map((v,i)=>clamp(Math.round(v)-Math.floor(dims[i]/2),0,s.dims[i]-dims[i]))
 return {dims,start}
}
export function tileList(s,p){
 const {dims,start}=box(s,p)
 return s.tiles.filter(t=>t.j0<start[1]+dims[1]&&t.j0+t.nj>start[1]&&t.k0<start[2]+dims[2]&&t.k0+t.nk>start[2])
}
export function extract(s,p,tiles){
 const {dims,start}=box(s,p),[x,y,z]=start,[nx,ny,nz]=dims,N=nx*ny*nz
 const records=new Uint8Array(N*s.frames).fill(255)
 for(const [t,b] of tiles){
  if(b.length!==s.dims[0]*t.nj*t.nk*s.frames)throw Error(t.file)
  for(let k=Math.max(z,t.k0);k<Math.min(z+nz,t.k0+t.nk);k++)
   for(let j=Math.max(y,t.j0);j<Math.min(y+ny,t.j0+t.nj);j++)
    for(let i=0;i<nx;i++){
     const a=(((x+i)*t.nj+j-t.j0)*t.nk+k-t.k0)*s.frames
     let o=((k-z)*ny+j-y)*nx+i
     for(let f=0;f<s.frames;f++,o+=N)records[o]=b[a+f]
    }
 }
 const totals=s.days.map((d,f)=>{
  const n=new Uint32Array(256)
  for(let i=f*N;i<(f+1)*N;i++)n[records[i]]++
  return n
 })
 return {start,dims,records,totals,N,days:s.days,pitch:s.site_mm,origin:point(s,start)}
}
export function cells(region,f,metric='type',lines=false){
 const {records:a,days,dims:[nx,ny,nz],N,pitch,origin}=region,frame=f*N
 const sites=[],links=[],bones=[]
 const codeAt=(i,j,k)=>i<0||i>=nx||j<0||j>=ny||k<0||k>=nz?255:a[frame+i+nx*(j+ny*k)]
 for(let z=0,s=0;z<nz;z++)for(let y=0;y<ny;y++)for(let x=0;x<nx;x++,s++){
  const code=a[frame+s]
  if([2,3,8,15].includes(code))bones.push([x,y,z])
  if([0,8,9,255].includes(code))continue
  const xyz=[x,y,z],pos=xyz.map((v,i)=>origin[i]+v*pitch)
  const coord=[-(y-(ny-1)/2)*pitch,(z-(nz-1)/2)*pitch,-(x-(nx-1)/2)*pitch]
  let since=f,neighbours=0,axisX=0,axisY=0
  while(since&&a[(since-1)*N+s]===code)since--
  const prev=since?a[(since-1)*N+s]:255
  for(let k=-1;k<=1;k++)for(let j=-1;j<=1;j++)for(let i=-1;i<=1;i++){
   if(!(i||j||k)||codeAt(x+i,y+j,z+k)!==code)continue
   neighbours++
   axisX+=j*j-k*k;axisY-=2*j*k
   if(lines && i+nx*(j+ny*k)>0)links.push(s,s+i+nx*(j+ny*k))
  }
  const style=morphology(pos,pitch)
  if(code===1||code===5){
   const da=Math.atan2(axisY,axisX)-style.angle*2
   style.angle+=.32*Math.sin(da)*Math.min(1,Math.hypot(axisX,axisY)/4)
  }
  const display=coord.map((x,i)=>x+style.jitter[i]*pitch)
  sites.push({s,code,xyz,pos,coord,style,display,since:days[since],age:days[f]-days[since],prev,neighbours})
 }
 if(metric==='distance')for(const s of sites){
  let best=Infinity
  const [x,y,z]=s.xyz
  for(const b of bones){best=Math.min(best,(b[0]-x)**2+(b[1]-y)**2+(b[2]-z)**2);if(!best)break}
  s.distance=Number.isFinite(best)?Math.sqrt(best)*pitch:null
 }
 if(lines){
  const bySite=new Map(sites.map(v=>[v.s,v.display]))
  return {sites,links:links.flatMap(idx=>bySite.get(idx))}
 }
 return {sites,links}
}
export function treatment(r){return Object.keys(r.arms||{}).find(k=>r.arms[k]==='beta-TCP')}
export function opposite(m,r,socket){
 return m.runs.find(b=>b.id!==r.id&&b.loading===r.loading&&treatment(b)&&treatment(r)&&b.arms[socket]!==r.arms[socket])
}
export function plane(grids,axis,offset,flip){
 if(!axis)return [0,0,0,0]
 const [a,b=a]=grids.map(centre)
 const theta=Math.atan2(b[2]-a[2],b[0]-a[0])
 const u=Math.cos(theta),v=Math.sin(theta)
 const n=axis==='md'?[-v,0,u]:[u,0,v]
 return [...n,-offset-n[0]*(a[0]+b[0])/2-n[2]*(a[2]+b[2])/2].map(x=>flip?-x:x)
}
export function half(h){
 const e=h>>10&31
 return (h&32768?-1:1)*(e===31?NaN:e?2**(e-15)*(1+(h&1023)/1024):(h&1023)*2**-24)
}

// An unchanging seed in the lattice frame keeps a cell's variation when a
// neighbouring box opens. Blend a shared local direction with individual noise.
export function morphology(pos,pitch){
 const [i,j,k]=pos.map(x=>Math.round(x/pitch))
 function sample(x,y,z){
  let n=Math.imul(x,73856093)^Math.imul(y,19349663)^Math.imul(z,83492791)
  n=Math.imul(n^n>>>16,0x7feb352d)
  n=Math.imul(n^n>>>15,0x846ca68b)
  return ((n^n>>>16)>>>0)/4294967296
 }
 const seed=sample(i,j,k),length=sample(k+37,i,j),size=sample(i,j+83,k)
 // Average directions of the adjoining sites, using double angles for axes.
 let x=0,y=0
 for(let b=-1;b<=1;b++)for(let c=-1;c<=1;c++){
  const a=sample(i+4,j+b,k+c)*Math.PI*2
  x+=Math.cos(a);y+=Math.sin(a)
 }
 const angle=.5*Math.atan2(y,x)+2.12*(sample(i+13,j,k)-.5)
 const jitter=[sample(i+171,j,k),sample(i,j+103,k),sample(i,j,k+247)].map(v=>(v-.5)*.47)
 return {seed,length,size,angle,jitter}
}
