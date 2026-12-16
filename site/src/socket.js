// The two first_view grids may be opposite treatments in *different* sockets.
// Pair each with the same socket under the other material at the same loading.
export function cases(m,socket){
  const initial=m.grids.find(g=>m.first_view.includes(g.file)&&String(g.socket)===socket)
  const base=m.runs.find(r=>r.id===initial?.run)
  if(!base) throw Error('Missing socket '+socket)
  return ['empty','beta-TCP'].map(arm=>{
    const match=r=>r.arms?.[socket]===arm && r.grids[socket] && !r.same_cells_as
    const run=match(base)?base:m.runs.find(r=>match(r)&&JSON.stringify(r.loading)===JSON.stringify(base.loading))
    const grid=m.grids.find(g=>g.id===run?.grids[socket])
    if(!grid)throw Error('No matched '+arm+' socket')
    return {run,grid}
  })
}
export const width=256,height=448
const clamp=x=>Math.min(1,Math.max(0,x))
const mix=(a,b,p)=>a+(b-a)*p
function hash(x,y){
  let n=Math.imul(x,1597334677)^Math.imul(y,3812015801)
  n=Math.imul(n^(n>>>16),2246822519)
  return ((n^(n>>>13))>>>0)/4294967296
}
// A sagittal cut through the centre. The back half is seen by transmitted
// light. Project the real voxel centres, without synthesising missing tissue.
export function socketSection(grid,raw){
  const [nx,ny,nz]=grid.dims,size=nx*ny*nz,W=width,H=height,N=W*H
  if(raw.length!==grid.raw_bytes || raw.length!==grid.frames*size)throw Error('Incomplete socket')
  let minY=ny,minZ=nz,maxY=0,maxZ=0
  const sites=[]
  for(let z=0,i=0;z<nz;z++)for(let y=0;y<ny;y++)for(let x=0;x<nx;x++,i++){
    if(raw[i]===255 || x<Math.floor(nx/2))continue
    minY=Math.min(minY,y);minZ=Math.min(minZ,z);maxY=Math.max(maxY,y);maxZ=Math.max(maxZ,z)
    sites.push({z,y,i,dist:x-Math.floor(nx/2)})
  }
  // Turn the long axis upright, using the least-squares centre line.
  let sy=0,sz=0,yy=0,yz=0
  for(const {y,z} of sites){sy+=y;sz+=z;yy+=y*y;yz+=y*z}
  const theta=Math.atan((yz-sy*sz/sites.length)/(yy-sy*sy/sites.length))
  let left=Infinity,right=-Infinity,top=Infinity,bottom=-Infinity
  for(const s of sites){
    s.u=s.z*Math.cos(theta)-s.y*Math.sin(theta)
    s.v=-s.y*Math.cos(theta)-s.z*Math.sin(theta)
    left=Math.min(left,s.u);right=Math.max(right,s.u)
    top=Math.min(top,s.v);bottom=Math.max(bottom,s.v)
  }
  const scale=Math.min((W-10)/(right-left+4),(H-10)/(bottom-top+4))
  const kernel=[]
  for(let v=0;v<4;v++)for(let u=0;u<4;u++){
    const k=[]
    for(let j=-Math.ceil(scale*2.12);j<=Math.ceil(scale*2.12);j++)for(let i=-Math.ceil(scale*2.12);i<=Math.ceil(scale*2.12);i++){
      const d=((i-u/4)**2+(j-v/4)**2)/scale**2
      if(d<4.4)k.push(i+j*W,.265*Math.exp(-d*1.19))
    }
    kernel.push(k)
  }
  for(const s of sites){
    const x=W*.5+(s.u-(left+right)/2)*scale
    const y=H*.5+(s.v-(top+bottom)/2)*scale
    s.index=Math.floor(x)+Math.floor(y)*W
    s.k=kernel[(Math.floor(x*4)&3)+4*(Math.floor(y*4)&3)]
    s.weight=Math.exp(-s.dist*.44)
  }
  const mask=new Float32Array(N),bone=new Float32Array(N),lam=new Float32Array(N),marrow=new Float32Array(N),stem=new Float32Array(N),tcp=new Float32Array(N)
  const pores=new Float32Array(N),grain=new Float32Array(N),relief=new Float32Array(N)
  for(let y=0,i=0;y<H;y++)for(let x=0;x<W;x++,i++){
    grain[i]=hash(x,y)-.5
    const a=x/5,b=y/5
    let min=1
    for(let j=Math.floor(b)-1;j<=b+1;j++)for(let k=Math.floor(a)-1;k<=a+1;k++)
      min=Math.min(min,(a-k-hash(j,k))**2+(b-j-hash(k,j+34))**2)
    pores[i]=Math.exp(-min*13)
    // Irregular, sintered surface detail smaller than one coarse voxel.
    const u=x*.26,v=y*.26,k=Math.floor(u),j=Math.floor(v)
    relief[i]=mix(mix(hash(k,j),hash(k+1,j),u-k),mix(hash(k,j+1),hash(k+1,j+1),u-k),v-j)-.5
  }
  for(const s of sites)for(let j=0;j<s.k.length;j+=2)mask[s.index+s.k[j]]+=s.k[j+1]
  return (f,visible)=>{
    bone.fill(0);lam.fill(0);marrow.fill(0);stem.fill(0);tcp.fill(0)
    const rgba=new Uint8ClampedArray(N*4)
    for(const s of sites){
      const c=raw[f*size+s.i]
      const target=c===7?tcp:c===2?bone:c===3?lam:c===6?marrow:c===1?stem:null
      if(!target)continue
      for(let j=0;j<s.k.length;j+=2)target[s.index+s.k[j]]+=s.k[j+1]*s.weight
    }
    for(let i=W;i<N-W;i++){
      if(!mask[i])continue
      const wall=1-clamp(mask[i]*.22),n=grain[i],p=pores[i]
      const pink=clamp(stem[i]*.76)
      let r=65+96*pink+wall*99+n*32,g=26+42*pink+wall*89+n*17,b=49+65*pink+wall*63+n*21
      const red=clamp(marrow[i]*1.6)
      r=mix(r,196+65*n,red);g=mix(g,64+44*n,red);b=mix(b,52+27*n,red)
      let woven=0,lamellar=0,graft=0
      for(const data of [bone,lam,tcp]){
        if(!data[i])continue
        const mineral=data===tcp
        const dx=data[i-2]-data[i+2],dy=data[i-2*W]-data[i+2*W]
        const ridge=relief[i]-.22*p
        const cool=data===lam
        const light=.89-(dx+dy)*.46+.14*n-(cool?.19:.56)*p+ridge*(cool?.18:.43)
        const l=light*(.57+.43*clamp(data[i]*1.55))
        const a=clamp(data[i]*(cool?2.55+ridge:2.05+ridge*2.55)-p*(cool?.15:.44))
        if(mineral)graft=a
        else if(cool)lamellar=a
        else woven=a
        r=mix(r,l*(cool?171:260)+21,a);g=mix(g,l*(mineral?151:cool?219:239)+8,a);b=mix(b,l*(mineral?73:cool?247:188)+17,a)
      }
      const opacity=clamp(mask[i]*2.1)
      // Only key materials that contribute visible colour after overlying layers.
      if(visible){
        const below=opacity*(1-graft),inner=below*(1-lamellar)
        if(opacity*graft>.05)visible.add(7)
        if(below*lamellar>.05)visible.add(3)
        if(inner*woven>.05)visible.add(2)
        if(inner*(1-woven)*red>.05)visible.add(6)
      }
      rgba.set([r,g,b,255*opacity],4*i)
    }
    return rgba
  }
}
