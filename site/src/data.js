import {createSection,detail,software,network} from './section.js'

import {sectionKey,unpackSection} from './cut.js'
let view,draw
async function load({base,scale,gpu,local,cut}) {
  async function bytes(path) {
    if(local) return Uint8Array.from(atob(local[path]),c=>c.charCodeAt(0))
    const r=await fetch(base+path)
    if(!r.ok) throw Error(path)
    return new Uint8Array(await r.arrayBuffer())
  }
  const json=async path=>JSON.parse(new TextDecoder().decode(await bytes(path)))
  const m=await json('manifest.json')
  if(m.format!=='sg-site'||m.version!==3||m.dataset!=='tibia') throw Error('Unsupported data format')
  const run=m.runs.find(r=>r.role==='main') || m.runs.find(r=>m.grids.some(g=>r.grids.main===g.id && m.first_view.includes(g.file)))
  const grid=m.grids.find(g=>g.id===run.grids.main)
  const key=sectionKey(m,grid)
  const compact=cut&&cut===key
  const [{runs},{numbers},packed]=await Promise.all([json('series.json'),json('numbers.json'),bytes(compact?'../../assets/cut.gz?v='+key:grid.file)])
  const unpack=async packed=>packed[0]===31 && packed[1]===139 ?
    new Uint8Array(await new Response(new Blob([packed]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer()):packed
  const data=await unpack(packed)
  const path=typeof grid.bone_share==='string'?grid.bone_share:grid.bone_share?.file
  const {raw,share,used}=compact?unpackSection(data,grid):{raw:data,share:path?await unpack(await bytes(path)):null,used:new Uint8Array(256)}
  if(share && (share.length!==grid.raw_bytes || share.some(v=>v>100)))throw Error('Invalid bone share')
  if(raw.length!==grid.raw_bytes || grid.frames!==m.days.length) throw Error('Incomplete grid')
  if(!compact)for(const c of raw) used[c]=1
  if(used.slice(10,255).some(Boolean)) throw Error('Unknown material')
  const series=runs[run.id]
  const meta={share:!!share,days:m.days,run:run.id,sample:run.role==='sample',used,numbers,seriesDays:series?.days,bone:series?.regions.callus?.q.bone?.mean}
  view=createSection(raw,grid,scale,share)
  const {w,h,base:pixels,integrate}=view,grain=detail(),foam=network()
  if(gpu){
    postMessage({meta,w,h,base:pixels.buffer,grain,foam},[pixels.buffer,grain.buffer,foam.buffer])
    for(let i=0;i<m.days.length;i++){
      const field=integrate(i)
      postMessage({i,field},[field.buffer])
    }
  }else{
    const shade=software(view,grain,foam)
    let prev=-1,a,b
    draw=(i,t)=>{
      if(i!==prev){a=i===prev+1 && b?b:integrate(i);b=integrate(i+1);prev=i}
      return shade(a,b,t)
    }
    postMessage({meta,w,h})
  }
  view=null
  postMessage({ready:true})
}

onmessage=({data})=>{
  if(data.base) load(data).catch(e=>postMessage({error:e.message}))
  else {
    const pixels=draw(data.i,data.t)
    postMessage({pixels:pixels.buffer,day:data.day},[pixels.buffer])
  }
}
