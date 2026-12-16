// The landing camera only integrates x >= mid. Keep the full code inventory
// for its legend. The rotating instruments always read the original grids.
export function sectionKey(m,g){
 return [g.file,g.bone_share?.file||g.bone_share].filter(Boolean)
  .map(path=>m.files?.find(f=>f.path===path)?.sha256?.slice(0,16)).join('-')
}
export function packSection(raw,grid,share){
 const [nx]=grid.dims,mid=nx>>1
 const bytes=new Uint8Array(256+raw.length/nx*(nx-mid))
 let k=256
 for(let i=0;i<raw.length;i++){
  const c=raw[i]
  bytes[c]=1
  if(i%nx<mid)continue
  bytes[k++]=share&&(c===2||c===3)?(c===2?10:111)+share[i]:c
 }
 return bytes
}
export function unpackSection(bytes,grid){
 const [nx]=grid.dims,mid=nx>>1,raw=new Uint8Array(grid.raw_bytes)
 const share=grid.bone_share?new Uint8Array(raw.length):null
 if(bytes.length!==256+raw.length/nx*(nx-mid))throw Error('Incomplete section')
 let k=256
 for(let i=mid;i<raw.length;i+=nx)for(let j=i;j<i+nx-mid;j++){
  const c=bytes[k++]
  if(share&&c>=10&&c<=211){
   raw[j]=c>=111?3:2
   share[j]=c-(c>=111?111:10)
  }else raw[j]=c
 }
 return {raw,share,used:bytes.slice(0,256)}
}
