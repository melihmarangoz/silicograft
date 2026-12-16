// Shared face vertices, neighbouring face normals and a small curvature offset.
// The exact mode retains all half-site boundaries including interior holes.
export function surface(raw,dims,origin,pitch,frame,cut,dental,exact=false,filter=null,share=null,plate=null){
 const [nx,ny,nz]=dims,N=nx*ny*nz,f=frame*N
 const dx=nx+1,dy=dx*(ny+1),size=dy*(nz+1)
 const corners=new Int32Array(size),stamps=new Uint8Array(size)
 const [a,b,c,d]=cut,trim=!!(a||b||c)
 const src=raw.subarray(f,f+N),data=trim?src.slice():src
 const byCode=new Map()
 for(let z=0,i=0;z<nz;z++)for(let y=0;y<ny;y++)for(let x=0;x<nx;x++,i++){
  const type=src[i]
  if(type===255||(!type&&!filter)||filter&&!filter.includes(type))continue
  if(trim && a*(origin[0]+x*pitch)+b*(origin[1]+y*pitch)+c*(origin[2]+z*pitch)+d>1e-5){data[i]=255;continue}
  if(!byCode.has(type))byCode.set(type,[])
  byCode.get(type).push(i)
 }
 const meshes=[]
 for(const [type,list] of byCode){
  const count=list.length,indices=[],pos=[],norm=[]
  const ratios=share&&(type===2||type===3)?[]:null
  const id=type+1
  const vertex=(idx,dir,sign)=>{
   if(stamps[idx]!==id){
    stamps[idx]=id;corners[idx]=pos.length/3
    pos.push(origin[0]+(idx%dx-.5)*pitch,origin[1]+(Math.floor(idx/dx)%(ny+1)-.5)*pitch,origin[2]+(Math.floor(idx/dy)-.5)*pitch)
    norm.push(0,0,0)
   }
   const j=corners[idx]
   norm[3*j+dir]+=sign
   return j
  }
  function face(idx,u,v,dir,sign){
   const h=vertex(idx,dir,sign),i=vertex(idx+u,dir,sign),j=vertex(idx+u+v,dir,sign),k=vertex(idx+v,dir,sign)
   if(sign===1)indices.push(h,i,j,h,j,k)
   else indices.push(h,j,i,h,k,j)
  }
  for(const i of list){
   const x=i%nx,y=Math.floor(i/nx)%ny,z=Math.floor(i/(nx*ny)),l=x+y*dx+z*dy
   const first=indices.length
   if(!x||data[i-1]!==type)face(l,dx,dy,0,-1)
   if(x===nx-1||data[i+1]!==type)face(l+1,dx,dy,0,1)
   if(!y||data[i-nx]!==type)face(l,dy,1,1,-1)
   if(y===ny-1||data[i+nx]!==type)face(l+dx,dy,1,1,1)
   if(!z||data[i-nx*ny]!==type)face(l,1,dx,2,-1)
   if(z===nz-1||data[i+nx*ny]!==type)face(l+dy,1,dx,2,1)
   if(ratios)for(let j=first;j<indices.length;j+=6)ratios.push(share[f+i]/100)
  }
  const xyz=new Float32Array(pos.length*2)
  for(let j=0;j<pos.length;j+=3){
   const x=pos[j],y=pos[j+1],z=pos[j+2],u=norm[j],v=norm[j+1],w=norm[j+2]
   if(dental)xyz.set([x,y,z,u,v,w],2*j)
   else xyz.set([-y,z,-x,-v,w,-u],2*j)
  }
  // Smooth all incident edges symmetrically. Extra passes soften the small
  // socket granules without changing the site counts or the exact mode.
  for(let pass=0;!exact&&type!==9&&pass<(dental?4:2);pass++){
   const sum=new Float32Array(pos.length),ct=new Uint8Array(pos.length/3)
   for(let i=0;i<indices.length;i++){
    const v=indices[i],n=indices[i%3===2?i-2:i+1]
    ct[v]++;ct[n]++
    for(let k=0;k<3;k++){sum[3*v+k]+=xyz[6*n+k];sum[3*n+k]+=xyz[6*v+k]}
   }
   for(let i=0;i<ct.length;i++)for(let k=0;k<3;k++)xyz[6*i+k]=.36*xyz[6*i+k]+.64*sum[3*i+k]/ct[i]
  }
  if(ratios){
   // Smooth the connected geometry first. Split the attributes at face boundaries
   // so a sparse voxel cannot inherit a denser neighbour's mineral fraction.
   const n=ratios.length,vertices=new Float32Array(n*24),values=new Float32Array(n*4)
   const faces=new Uint32Array(n*6)
   for(let i=0;i<n;i++){
    const v=i*4,j=i*6
    values.fill(ratios[i],v,v+4)
    // Forward windings repeat the third corner, reverse ones the second.
    const forward=indices[j+2]===indices[j+4]
    for(let c=0;c<4;c++){
     const a=6*indices[j+(c===3?(forward?5:4):c)]
     for(let k=0;k<6;k++)vertices[(v+c)*6+k]=xyz[a+k]
    }
    faces[j]=faces[j+3]=v;faces[j+1]=v+1;faces[j+2]=v+2
    faces[j+4]=v+(forward?2:3);faces[j+5]=v+(forward?3:1)
   }
   meshes.push({type,count,xyz:vertices,index:faces,share:values,plate})
  }else meshes.push({type,count,xyz,index:Uint32Array.from(indices),plate})
 }
 return meshes
}
export function mesh(bytes,compact){
 const buf=bytes.buffer,view=new DataView(buf)
 let pos,norm,idx
 if(compact){
  const n=view.getUint32(0,true)
  pos=Float32Array.from(new Int16Array(buf,8,3*n),x=>x/256)
  norm=Float32Array.from(new Int8Array(buf,8+6*n,3*n),x=>x/127)
  idx=new Uint16Array(buf.slice(8+9*n))
 }else{
  const h=view.getUint32(12,true),g=JSON.parse(new TextDecoder().decode(bytes.subarray(20,20+h)))
  const read=id=>{
   const a=g.accessors[id],v=g.bufferViews[a.bufferView]
   const C={5123:Uint16Array,5125:Uint32Array,5126:Float32Array}[a.componentType]
   return new C(buf,28+h+(v.byteOffset||0)+(a.byteOffset||0),a.count*(a.type==='VEC3'?3:1))
  }
  const p=g.meshes[0].primitives[0]
  pos=read(p.attributes.POSITION);norm=read(p.attributes.NORMAL);idx=read(p.indices)
 }
 const xyz=new Float32Array(pos.length*2)
 for(let i=0;i<pos.length;i++)xyz[6*Math.floor(i/3)+i%3]=pos[i],xyz[6*Math.floor(i/3)+i%3+3]=norm[i]
 return {xyz,index:Uint32Array.from(idx)}
}

// Reconstruct fixed anatomy only for the display buffer. The original slab,
// voxel records, site picker and all measurements remain untouched.
export function anatomy(raw,g,f,origin){
 const [nx,ny,nz]=g.dims,M=nx*ny,N=M*nz,pitch=g.voxel_mm
 const data=Uint8Array.from(raw.subarray(f*N,(f+1)*N))
 const counts=new Uint16Array(M)
 for(let i=0;i<N;i++)if(raw[i]===9)counts[i%M]++
 let x0=nx,x1=-1,y0=ny,y1=-1
 for(let i=0;i<M;i++)if(counts[i]>nz*.5){
  const x=i%nx,y=Math.floor(i/nx)
  x0=Math.min(x0,x);x1=Math.max(x1,x);y0=Math.min(y0,y);y1=Math.max(y1,y)
 }
 const plate=x1<0?null:[-origin[1]-(y1+.5)*pitch,-origin[1]-(y0-.5)*pitch,-origin[0]-(x1+.5)*pitch,-origin[0]-(x0-.5)*pitch]
 for(let z=0;z<nz;z++){
  const start=z*M
  if(plate)for(let y=y0;y<=y1;y++)data.fill(9,start+y*nx+x0,start+y*nx+x1+1)
  // Fill only the canal bounded by opposite walls in native shaft slices.
  const mid=Math.floor(nx/2)
  for(let y=0;y<ny;y++){
   const p=start+y*nx
   let a=mid,b=mid
   while(a>=0&&raw[p+a]!==8)a--
   while(b<nx&&raw[p+b]!==8)b++
   if(a<0||b>=nx)continue
   for(let x=a+1;x<b;x++)if(data[p+x]===0||data[p+x]===255)data[p+x]=17
  }
 }
 return {data,plate}
}
