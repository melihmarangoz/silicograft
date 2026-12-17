import fs from 'node:fs'
import vm from 'node:vm'
import {comparison} from '../site/src/chart.js'
import {sectionKey,unpackSection} from '../site/src/cut.js'
import {network} from '../site/src/section.js'
import {cases,socketSection} from '../site/src/socket.js'
import {gunzipSync,gzipSync} from 'node:zlib'
import assert from 'node:assert/strict'
const read=p=>fs.readFileSync('site/data/tibia/'+p)
const manifest=JSON.parse(read('manifest.json'))
const grid=manifest.grids.find(g=>manifest.first_view.includes(g.file))
const raw=gunzipSync(read(grid.file))
const [nx,ny,nz]=grid.dims
const mid=Math.floor(nz/2)*ny*nx+Math.floor(ny/2)*nx+Math.floor(nx/2)
const synthetic='grid/fraction.u8.gz'
const foam=network()
const fraction=foam.reduce((count,d)=>count+(d/255<.45),0)/foam.length
assert(Math.abs(fraction-.45)<.005)
console.log('3D tile solid fraction',fraction)
const count=[]
const sharePath=grid.bone_share?.file||grid.bone_share
const realShare=sharePath&&gunzipSync(read(sharePath))
const packedFile=fs.readFileSync('site/assets/cut.gz')
const decoded=unpackSection(gunzipSync(packedFile),grid)
for(let i=0;i<raw.length;i++)if(i%nx>=nx>>1){
 assert.equal(decoded.raw[i],raw[i])
 if(realShare&&(raw[i]===2||raw[i]===3))assert.equal(decoded.share[i],realShare[i])
}
if(realShare){
 assert.equal(realShare.length,raw.length)
 for(let i=0;i<grid.frames;i++){
  const size=nx*ny*nz
  let sum=0,count=0
  for(const value of realShare.subarray(i*size,(i+1)*size)){assert(value<=100);sum+=value;if(value)count++}
  if(grid.bone_sites)assert(Math.abs(sum-grid.bone_sites[i]*100/64)<=count*.5)
 }
}
const code=fs.readFileSync('site/js/data.js','utf8')
for(const mode of ['gzip','decoded','compact','estimate','future']){
 let ready=false,pairs=0
 const fetch=async name=>{name=name.slice(2)
   if(name==='../../assets/cut.gz?v='+sectionKey(manifest,grid))return new Response(packedFile)
   if(name===sharePath&&mode==='decoded')return new Response(realShare)
   if(name==='manifest.json'&&['future','estimate'].includes(mode)){
     const m=structuredClone(manifest)
     m.runs.find(r=>r.id===grid.run).role='main'
     m.grids.find(g=>g.id===grid.id).bone_share=mode==='future'?synthetic:null
     return new Response(JSON.stringify(m))
   }
   if(name===synthetic)return new Response(gzipSync(new Uint8Array(grid.raw_bytes).fill(28)))
   if(name===grid.file&&mode!=='gzip'){
     const test=Uint8Array.from(raw)
     if(mode==='future') {test[mid]=3;test[mid-15*nx]=6}
     return new Response(test)
   }
   return new Response(read(name))
 }
 const postMessage=data=>{
  assert(!data.error,data.error)
  if(data.meta){
    assert.equal(data.meta.run,grid.run)
    assert.equal(data.meta.share,mode==='future'||(mode!=='estimate'&&!!sharePath))
    if(mode==='future')assert(data.meta.used[3]&&data.meta.used[6])
    assert.equal(data.meta.bone.at(-1),JSON.parse(read('series.json')).runs[grid.run].regions.callus.q.bone.mean.at(-1))
  }
  if(data.field){
    assert.equal(data.i,pairs++)
    assert.equal(data.field.byteLength,384000)
    if(mode==='gzip')count[data.i]=data.field
    if(mode==='decoded'||mode==='compact')assert.deepEqual(data.field,count[data.i])
    if(data.i===grid.frames-1){
      let found=0,ratios=new Set()
      for(let k=0;k<192000;k+=4)if(data.field[k+1]>0){
        ratios.add(data.field[k+2])
        if(mode==='future'||mode==='estimate'||!sharePath)assert(Math.abs(data.field[k+2]/255-(mode==='future' ? .28 : .45))<.005)
        found++
      }
      assert(found)
      if(realShare&&!['future','estimate'].includes(mode))assert(ratios.size>1)
    }
    if(!data.i&&mode==='future'){
      assert(data.field.subarray(0,192000).some((v,i)=>i%4===3&&v>0))
      assert(data.field.subarray(192000).some((v,i)=>i%4===2&&v>0))
    }
  }
  if(data.ready) ready=true
 }
 const ctx={onmessage:null,Blob,Response,TextDecoder,DecompressionStream,fetch,postMessage,Math,Uint8Array,Uint32Array,Float32Array}
 vm.runInNewContext(code,ctx)
 ctx.onmessage({data:{base:'T/',cut:mode==='compact'?sectionKey(manifest,grid):null,gpu:true,scale:4}})
 for(let j=0;!ready&&j<400;j++)await new Promise(r=>setTimeout(r,20))
 assert(ready);assert.equal(pairs,grid.frames)
 console.log(mode,'pairs',pairs,'all checks passed')
}

const socketFile=name=>fs.readFileSync('site/data/sockets/'+name)
const m=JSON.parse(socketFile('manifest.json'))
for(const socket of ['32','33']){
 const pair=cases(m,socket)
 assert.deepEqual(pair.map(({run})=>run.arms[socket]),['empty','beta-TCP'])
 for(const {grid} of pair){
   assert.equal(String(grid.socket),socket)
   const render=socketSection(grid,gunzipSync(socketFile(grid.file)))
   assert.notDeepEqual(render(0),render(grid.frames-1))
 }
}
const nums=[{id:'E1.ref.sheep',value:2},{id:'E1.test.bone_day90',runs:['test']}]
for(const [value,en,tr] of [[1,'less','daha az'],[2,'same','aynı'],[3,'more','daha fazla']]){
 nums[1].value=value
 assert(comparison(nums,'test',false).includes(en))
 assert(comparison(nums,'test',true).includes(tr))
}
nums[1].value=null
assert(!comparison(nums,'test',false).includes('SilicoGraft'))
console.log('Matched socket arms, chart directions and null slot passed')

// The viewers share the same axes but use three independent clocks.
import {box,extract,tileList,nearest,half,opposite,plane,centre,cells,preset} from '../site/src/scope/fields.js'
import {surface,mesh} from '../site/src/scope/surface.js'
import {camera,project} from '../site/src/scope/light.js'
assert.equal(nearest([0,2.08,7.3,15],3),1)
assert.equal(nearest([0,2.08,7.3,15],100),3)
assert.equal(half(0x3c00),1)
assert.equal(half(0xc100),-2.5)
const unit=project({m:camera(0,0),center:[1,2,3]},[5,4,3])
assert.deepEqual(unit,[4,2,0])
for(const lang of ['','tr/'])for(const route of ['viewer','cells','dental']){
 const page=fs.readFileSync('site/'+lang+route+'/index.html','utf8')
 assert(page.includes('lang="'+(lang?'tr':'en')+'"'))
 assert(page.includes('data-route="'+route+'"')&&page.includes('scope.js')&&!page.includes('three-0.147'))
}
const slab=manifest.slabs.find(s=>s.run===grid.run)
if(slab){
 const p=preset(slab,2)
 const parts=tileList(slab,p).map(t=>[t,gunzipSync(read(t.file))])
 const region=extract(slab,p,parts)
 const {start,dims}=box(slab,p)
 const [nx,ny,nz]=dims
 for(const f of [0,Math.floor(slab.days.length/2),slab.days.length-1]){
  let n=0
  for(let i=0;i<nx;i++)for(let j=0;j<ny;j++)for(let k=0;k<nz;k++){
   const y=start[1]+j,z=start[2]+k
   const [tile,b]=parts.find(([t])=>y>=t.j0&&z>=t.k0&&y<t.j0+t.nj&&z<t.k0+t.nk)
   const c=b[(((start[0]+i)*tile.nj+y-tile.j0)*tile.nk+z-tile.k0)*slab.frames+f]
   assert.equal(region.records[region.N*f+i+nx*(j+ny*k)],c)
   if(![0,8,9,255].includes(c))n++
  }
  assert.equal(cells(region,f).sites.length,n)
  assert.equal(region.totals[f].reduce((a,b)=>a+b),region.N)
 }
}
const specials=Uint8Array.of(3,6,15,16,8,9,255,0)
const parts=surface(specials,[2,2,2],[0,0,0],1,0,[0,0,0,0],false,true)
assert.deepEqual(parts.map(p=>p.type),[3,6,15,16,8,9])
for(const p of parts)assert(p.index.every(i=>i<p.xyz.length/6)&&p.xyz.every(Number.isFinite))
const cut=surface(specials,[2,2,2],[0,0,0],1,0,[1,0,0,0],false,true)
assert.deepEqual(cut.map(p=>p.type),[3,15,8])
for(const run of m.runs){
 const alt=opposite(m,run,'33')
 if(alt){assert.equal(run.loading,alt.loading);assert.notEqual(run.arms['33'],alt.arms['33'])}
}
const planes=m.grids.slice(0,2)
const axes=['md','bl'].map(k=>plane(planes,k,0,false))
assert(Math.abs(axes[0][0]*axes[1][0]+axes[0][2]*axes[1][2])<1e-6)
for(const g of planes)assert(centre(g).every(Number.isFinite))
for(const [key,file] of Object.entries(m.static.meshes)){
 const original=mesh(Uint8Array.from(socketFile(file)),false)
 assert(original.index.every(j=>j*6<original.xyz.length))
 if(!['mandible','teeth'].includes(key))continue
 const sha=m.files.find(f=>f.path===file).sha256.slice(0,16)
 const packed=mesh(Uint8Array.from(gunzipSync(fs.readFileSync('site/assets/scope/'+sha+'.gz'))),true)
 assert.deepEqual(packed.index,original.index)
 assert(packed.xyz.every((x,i)=>Math.abs(x-original.xyz[i])<.0041))
 if(key==='mandible'&&m.static.surface_strain)assert.equal(packed.xyz.length/6,m.static.surface_strain.shape[1])
}
console.log('Viewer routes, slab offsets, counts, cut, turnover codes, cameras, arms, mesh and strain order passed')

import {names} from '../site/src/scope/names.js'
import {morphology} from '../site/src/scope/fields.js'
import {anatomy} from '../site/src/scope/surface.js'
assert.equal(names(true).reading({mean:[57.5],sd:[.8]},0,true),'%57,5 ± 0,8')
for(const lang of [true,false]){
 const labels=names(lang)
 for(const r of [...manifest.runs,...m.runs]) assert.notEqual(labels.name(r),r.id)
 assert.equal(new Set(['T0','T1','T2'].map(arm=>labels.name({arm}))).size,3)
}
const spotStyle=morphology([0,7.8,29.3],.1)
assert.deepEqual(spotStyle,morphology([0,7.8,29.3],.1))
assert.notEqual(spotStyle.angle,morphology([0,7.9,29.3],.1).angle)
assert(spotStyle.jitter.every(offset=>Math.abs(offset)<.5))
const frameSize=nx*ny*nz, lastFrame=raw.length/frameSize-1
const original=Buffer.from(raw.subarray(lastFrame*frameSize))
const illustrated=anatomy(raw,grid,lastFrame,grid.origin_mm)
assert(illustrated.plate&&illustrated.data.includes(17))
assert.deepEqual(original,raw.subarray(lastFrame*frameSize))
const scaffold=surface(Uint8Array.of(2),[1,1,1],[0,0,0],.4,0,[0,0,0,0],false,false,null,Uint8Array.of(28))
assert(scaffold[0].share.every(v=>Math.abs(v-.28)<1e-5))
console.log('Localisation, site variation, display-only anatomy and mineral share passed')

import {boxes,strainCases} from '../site/src/scope/names.js'
const sockets=JSON.parse(socketFile('series.json'))
assert(strainCases(m).every(c=>!c.id.includes('implants_')))
for(const lang of ['en','tr']){
 const text=fs.readFileSync('site/'+(lang==='tr'?'tr/':'')+'index.html','utf8')
 assert(text.includes('id="turnover">'))
 const ref=JSON.parse(read('numbers.json')).numbers.find(v=>v.runs.includes(grid.run)&&v.id.endsWith('.bone_day90'))
 assert(text.includes(Math.round(ref.value)+' ± '+Math.round(ref.sd)+' mm³'))
 const labels=names(lang==='tr')
 for(const pack of [manifest,m])assert.equal(new Set(pack.runs.map(labels.name)).size,pack.runs.length)
 for(const socket of ['32','33'])for(const {run} of cases(m,socket)){
  const a=sockets.runs[run.id]
  const ranges=boxes(sockets,socket+'.core','new_bone',run)
  assert(ranges.length&&ranges.every(v=>v.arm===run.arms[socket]))
  const band=a.bands[socket+'.whole']
  assert.equal(band.hi.length,a.days.length)
  if(socket==='33'){
   const mean=a.regions['33.whole'].q.new_bone.mean
   const value=mean[nearest(a.days,m.days.at(-1))]
   assert(text.includes('<noscript>'+(lang==='tr'?'%'+Math.round(value):Math.round(value)+'%')+'</noscript>'))
  }
  const percent=v=>lang==='tr'?'%'+Math.round(v):Math.round(v)+'%'
  assert(text.includes(percent(band.lo.at(-1))+' – '+percent(band.hi.at(-1))))
 }
}
console.log('Real bands, literature arms, settings, fallback and turnover passed')
const mixed=surface(Uint8Array.of(3,3),[2,1,1],[0,0,0],.4,0,[0,0,0,0],false,false,null,Uint8Array.of(12,93))[0]
assert.equal(mixed.index.length,60)
for(let i=0;i<mixed.index.length;i++){
 const j=mixed.index[i]
 assert.equal(Math.round(mixed.share[j]*100),i<30?12:93)
 assert(mixed.xyz.subarray(j*6,j*6+6).every(Number.isFinite))
}

// Scene clocks: holds, moves, the data gate, the visitor taking over.
import {timeline,linear} from '../site/src/autoplay.js'
{
 let loaded=false,now=0
 const clock=timeline([{to:0,hold:1},{to:.5,move:1,hold:1,ease:linear},{to:1,move:2,ease:linear}],(v,to)=>to<1||loaded)
 const run=seconds=>{for(const end=now+seconds*1000;now<end;now+=50)clock.tick(now)}
 run(5)
 assert.equal(clock.value,0)
 clock.show(true)
 run(1.5)
 assert(Math.abs(clock.value-.25)<.03)
 clock.show(false)
 run(5)
 assert(Math.abs(clock.value-.25)<.03)
 clock.show(true)
 run(2)
 assert.equal(clock.value,.5)
 run(3)
 assert.equal(clock.value,.5)
 loaded=true
 run(1)
 assert(Math.abs(clock.value-.75)<.03)
 assert(clock.playing)
 clock.set(.3)
 run(3)
 assert.equal(clock.value,.3)
 assert(!clock.playing)
 clock.set(.8,1)
 run(.5)
 assert(clock.value>.3&&clock.value<.8)
 run(1)
 assert.equal(clock.value,.8)
 clock.play(clock.value)
 run(2)
 assert.equal(clock.value,1)
 assert(!clock.playing)
 assert.equal(clock.tick(now),Infinity)
 clock.play()
 assert.equal(clock.value,0)
 assert(clock.playing)
 // A long hold ends on time even when the page only wakes for it.
 now+=1000;clock.tick(now)
 now+=1000;clock.tick(now)
 now+=50;clock.tick(now)
 assert(clock.value>0)
}
console.log('Scene clocks passed')
