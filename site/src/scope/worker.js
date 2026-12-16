import {extract,tileList,half,cells} from './fields.js'
import {network} from '../section.js'
import {surface,mesh,anatomy} from './surface.js'

const grids=new Map(),tiles=new Map()
let base,pack,strain
async function load(file){
 const res=await fetch(new URL(file,base))
 if(!res.ok)throw Error(file)
 const bytes=new Uint8Array(await res.arrayBuffer())
 return bytes[0]===31&&bytes[1]===139?new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer()):bytes
}
async function cached(map,file,max){
 if(!map.has(file)){
  if(map.size>=max)map.delete(map.keys().next().value)
  map.set(file,load(file).catch(e=>{map.delete(file);throw e}))
 }
 return map.get(file)
}
async function process(q){
 if(q.foam)return network()
 if(q.base){base=q.base;pack=q.pack;return true}
 if(q.mesh){
  if(q.short)try{return mesh(await load(new URL(q.short+'.gz',pack)),true)}catch{}
  return mesh(await load(q.mesh),false)
 }
 if(q.strain){
  const s=q.strain
  strain??=new Uint16Array((await load(s.file)).buffer)
  const n=s.shape[1]
  if(strain.length!==s.shape[0]*n)throw Error(s.file)
  return Float32Array.from(strain.subarray(n*q.row,n*(q.row+1)),half)
 }
 if(q.region){
  const r=q.region
  let hi=0
  for(let i=0;i<r.days.length;i++){
   for(const c of cells(r,i,q.metric).sites)hi=Math.max(hi,c[q.metric]||0)
  }
  return hi
 }
 if(q.slab){
  const s=q.slab
  return extract(s,q.p,await Promise.all(tileList(s,q.p).map(async t=>[t,await cached(tiles,t.file,4)])))
 }
 const g=q.grid,b=await cached(grids,g.file,4)
 if(b.length!==g.raw_bytes)throw Error(g.file)
 if(q.map){
  const [w,h,d]=g.dims,offset=q.f*w*h*d
  const a=new Uint8Array(h*d)
  for(let z=0,i=0;z<d;z++)for(let y=0;y<h;y++)a[i++]=b[offset+q.x+w*(y+z*h)]
  return a
 }
 const origin=g.origin_mm.map((x,k)=>x+(q.dental?g.voxel_mm/2:(g.voxel_mm-.1)/2-(k===2?g.dims[2]*g.voxel_mm/2:0)))
 const path=typeof g.bone_share==='string'?g.bone_share:g.bone_share?.file
 const share=path?await cached(grids,path,8):null
 if(share&&share.length!==b.length)throw Error(path)
 if(q.dental)return surface(b,g.dims,origin,g.voxel_mm,q.f,q.cut,true,q.exact,null,share)
 const {data,plate}=anatomy(b,g,q.f,origin)
 return surface(data,g.dims,origin,g.voxel_mm,0,q.cut,false,q.exact,null,share?.subarray(q.f*data.length),plate)
}
self.onmessage=async({data:{id,q}})=>{
 try{
  const data=await process(q)
  const buffers=[]
  for(const s of Array.isArray(data)?data:[data])if(s.xyz){buffers.push(s.xyz.buffer,s.index.buffer);if(s.share)buffers.push(s.share.buffer)}
  if(data.records)buffers.push(data.records.buffer)
  postMessage({id,data},buffers)
 }catch(e){postMessage({id,error:e.message})}
}
