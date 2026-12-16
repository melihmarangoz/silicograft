import {cases,socketSection,width,height} from './socket.js'
self.onmessage=async({data:{base,local,socket}})=>{
  try{
    async function bytes(path){
      if(local)return Uint8Array.from(atob(local[path]),c=>c.charCodeAt(0))
      const r=await fetch(base+path)
      if(!r.ok)throw Error(path)
      return new Uint8Array(await r.arrayBuffer())
    }
    const json=async f=>JSON.parse(new TextDecoder().decode(await bytes(f)))
    const [m,s]=await Promise.all([json('manifest.json'),json('series.json')])
    if(m.format!=='sg-site'||m.dataset!=='sockets'||m.version!==3)throw Error('Unsupported sockets')
    const runs=cases(m,socket),series=[]
    const draw=await Promise.all(runs.map(async({grid,run},i)=>{
      const r=s.runs[run.id]
      series[i]={id:run.id,days:r.days,bone:r.regions[socket+'.whole']?.q.new_bone?.mean}
      const a=await bytes(grid.file)
      const raw=a[0]===31&&a[1]===139?new Uint8Array(await new Response(new Blob([a]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer()):a
      return socketSection(grid,raw)
    }))
    const {days}=m
    const {dims,origin_mm,voxel_mm}=runs[0].grid
    const [x,y,z]=origin_mm.map((v,i)=>v+voxel_mm*dims[i]*[.5,.97,.65][i])
    // Same orthographic projection as design/bake/jaw.py.
    const target=[.5+(.866*x-.5*z-10)/110,.5-(.67*y-.742*(.5*x+.866*z)-9)/93.75]
    postMessage({days,series,target,width,height})
    for(let i=0;i<days.length;i++){
      const visible=new Set(),pair=draw.map(fn=>fn(i,visible))
      postMessage({i,pair,visible:[...visible]},pair.map(p=>p.buffer))
    }
  }catch(e){postMessage({error:e.message})}
}
