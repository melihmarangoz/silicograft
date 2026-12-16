// Orthographic cut. One unit is one grid voxel, +y to the left and +x into the specimen.
// The projection is fixed. Integrate each material separately before interpolation in time.
const tilt=-.23, rise=.29
const sat=v=>Math.max(0,Math.min(1,v))
const mix=(a,b,t)=>a+(b-a)*t
const rgb=(r,g,b,a=255)=>((a<<24)|(255*sat(b/255)<<16)|(255*sat(g/255)<<8)|255*sat(r/255))>>>0
const bell=x=>Math.exp(-x*x)
function hash(x,y) {
  let h=Math.imul(x,374761393)+Math.imul(y,668265263)
  h=Math.imul(h^h>>>13,1274126177)
  return ((h^h>>>16)>>>0)/4294967296
}
function noise(x,y) {
  const i=Math.floor(x), j=Math.floor(y), u=x-i, v=y-j
  return mix(mix(hash(i,j),hash(i+1,j),u),mix(hash(i,j+1),hash(i+1,j+1),u),v)
}

function anatomy(raw,[nx,ny,nz]) {
  let plate=[], wall=[], end=[]
  for(let j=ny>>1;j<ny;j++){
    const offset=j*nx+(nx>>1)
    if(raw[(nz>>1)*ny*nx+offset]===9) plate.push(j-(ny>>1))
    if(raw[3*nx*ny+offset]===8) wall.push(j-(ny>>1))
  }
  for(let k=0;k<nz;k++){
    if(raw[(k*ny+(ny>>1)+wall[Math.floor(wall.length/2)])*nx+(nx>>1)]===8) end.push(k)
  }
  if(!plate.length||!wall.length||!end.length) throw Error('Missing anatomy')
  let depth=0
  for(let i=nx>>1;i<nx;i++)if(raw[((nz>>1)*ny+(ny>>1)+plate[2])*nx+i]===9)depth++
  return {depth,left:-plate.at(-1)-.5,right:-plate[0]+.5,inner:wall[0]-.5,
    outer:wall.at(-1)+.5, gap:(nz>>1)-end.filter(k=>k<nz/2).at(-1)-.5}
}

// Relative distance to a canal or fat lobule and its boundary.
function cells(x,y){
  let a=10,b=10
  const i=Math.floor(x),j=Math.floor(y)
  for(let k=j-1;k<=j+1;k++) for(let l=i-1;l<=i+1;l++){
    const u=x-l-.1-.8*hash(l,k),v=y-k-.1-.8*hash(k+93,l)
    const d=u*u+v*v
    if(d<a){b=a;a=d}else if(d<b)b=d
  }
  return [Math.sqrt(a),Math.sqrt(b)-Math.sqrt(a)]
}

function metal(u,v,m,grain) {
  const w=m.right-m.left,t=(u-m.left)/w
  const side=t>1, edge=Math.min(u-m.left,Math.abs(m.right-u))
  const brush=(noise(u*19,v*.33)-.5)*12+(grain-.5)*10
  // Reflections cross the plane as a band. Only the narrow chamfers bend the light.
  const strip=v*.054+t*.43
  const warm=bell((Math.abs(v)-42)/11)
  const wide=94+77*sat(1.9-Math.abs(strip+1.25)*1.45)+35*Math.cos(strip*1.8)
  let l=side?43+23*warm:wide+51*sat((strip-1.12)*50)*sat((2.1-strip)*3)
  l+=brush+101*bell((edge-.29)*5)-57*bell((edge-.78)*6)+65*bell((u-m.right+m.depth*tilt+.21)*5)
  const copper=warm*(side?.92:.24)
  return rgb(l*.94+68*copper,l+13*copper,l*1.06+8-14*copper)
}
function cut(u,v,m,grain) {
  if(u>=m.left && (u<=m.right || (u<=m.right-m.depth*tilt && Math.abs(v)<m.gap))) return metal(u,v,m,grain)
  if(Math.abs(u)>m.outer+3 || Math.abs(v)<m.gap-6) return 0
  const r=Math.abs(u), s=Math.sign(v)
  // Cut plane, rounded return of the outside cylinder, transverse face.
  let x=0,face=0
  if(r>m.outer || Math.abs(v)<m.gap){
    x=(m.gap*s-v)/rise
    if(x>=0 && x<=m.outer && x*x+(u+x*tilt)**2<=m.outer*m.outer)face=1
    else {
      const d=m.outer*m.outer*(1+tilt*tilt)-u*u
      if(d<0 || u<m.outer)return 0
      x=(-u*tilt-Math.sqrt(d))/(1+tilt*tilt)
      if(Math.abs(v+x*rise)<m.gap)return 0
      face=2
    }
  }
  const a=u+tilt*x,b=v+rise*x, rad=Math.hypot(a,x)
  const through=face===1?x:0
  const cloud=noise(a*.38+through*.35,b*.18), f=noise(a*2.2,b*1.3+through*2)
  const radInner=rad-m.inner+.73*(cloud-.5)+.35*(f-.5)
  const dEnd=Math.abs(b)-m.gap, end=sat(dEnd/6)
  const key=.7+.27*Math.cos((u-9)*.093+v*.024)
  const ao=(.42+.58*sat((u-m.right)/6))*(.87+.13*end)*(.48+.52*bell((Math.abs(v)-45)/19))
  if(radInner<0){
    const curl=noise(a*.8,b*.32+through*.8),lobes=noise(a*.26+curl,b*.21+through*.26)
    const [d,e]=cells(1.23*a+cloud,1.23*(b+through)+curl)
    const net=bell(e*21), fat=bell(d*2.6), vein=bell((curl+.35*cloud-.57)*20)
    const back=(.28+.80*lobes+.23*f+.21*fat-.10*net-.18*vein)*(.36+.64*sat(-radInner/2.5))*(.64+.34*key)*ao
    const shine=61*bell((d-.3)*13)*bell((f-.7)*7)+17*(grain-.5)
    return rgb(205*back+shine,9+76*back*back+shine,22+42*back*back+shine)
  }
  const warp=noise(a*.63,b*.29)
  const [d,e]=cells(1.31*(face===1?x:a)+.34*warp, (face===1?a*1.25:b*.19)+.17*f)
  const lamella=Math.sin(51*d+2*cloud)*.045
  const grainLine=noise((a+.19*warp)*6,b*.55)
  const p=bell(d*9.5)*(.28+f)
  const edge=bell(radInner*.92),rim=bell((m.outer-rad)*2)
  const tint=.12*cloud+.09*f+.12*grainLine+.06*grain
  const light=face===1?1.05-.024*x:face===2?.45+.36*Math.cos(.5*x):key+.085*warp+.19*bell((v+42)/4)*cloud
  const l=Math.max(.06,ao*(light*(.78+tint+lamella-.30*p-.045*bell(e*19))+.23*rim-.26*edge))
  return rgb(251*l+10,222*l+6-13*edge,177*l+15+29*grainLine+15*rim)
}

// A fixed, tileable microstructure. Independent of time and of the measured tissue volume.
export function detail(){
  const n=256, tex=new Uint8Array(n*n*4)
  for(let y=0,i=0;y<n;y++)for(let x=0;x<n;x++){
    const a=x*.09,b=y*.09
    const u=a+noise(a*.6,b*.6)*1.4,v=b+noise(b*.7,a*.5)*1.5
    const [d,e]=cells(u,v)
    const pits=bell(6*d), strut=bell(e*6)
    const fibre=Math.sin(13*u+6*v+5*noise(a,b))
    const angle=noise(a*.33,b*.33)*5, cs=Math.cos(angle),sn=Math.sin(angle)
    let nucleus=0
    for(let j=Math.floor(b)-1;j<=b+1;j++)for(let i=Math.floor(a)-1;i<=a+1;i++){
      const dx=a-i-hash(i,j),dy=b-j-hash(j+3,i)
      const length=dx*cs+dy*sn,width=dy*cs-dx*sn
      nucleus+=bell(length*2.7)*bell(width*15)*.4-bell(length*7)*bell(width*22)*.74
    }
    tex[i++]=255*sat(.44+.31*strut-.41*pits+.25*(noise(2*a,2*b)-.5)+.13*(hash(x,y)-.5))
    tex[i++]=255*sat(.5+nucleus+.45*(noise(a*.72,b*.71)-.5)+.22*(hash(x,y)-.5))
    tex[i++]=255*sat(.50+.42*fibre)
    tex[i++]=255*sat(.82*noise(a*.35,b*.35)+.18*hash(x,y))
  }
  // Match slopes at both texture boundaries.
  for(const step of [4,n*4])for(let i=0;i<n;i++)for(let c=0;c<4;c++){
    const p=i*(step===4?n*4:4)+c
    for(let j=0;j<22;j++){
      const a=p+j*step,b=p+(n-1-j)*step,mid=(tex[a]+tex[b])/2
      tex[a]=mix(mid,tex[a],j/22);tex[b]=mix(mid,tex[b],j/22)
    }
  }
  return tex
}

export const fw=200, fh=240
export function createSection(raw,grid,scale,share){
  const [nx,ny,nz]=grid.dims, stride=nx*ny*nz, m=anatomy(raw,grid.dims)
  const w=100*scale,h=190*scale,base=new Uint32Array(w*h)
  for(let j=0,i=0;j<h;j++) for(let k=0;k<w;k++,i++)
    base[i]=cut((k+.5-w/2)/scale,(j+.5-h/2)/scale,m,hash(k,j))
  const N=fw*fh, field=new Float32Array(N*8),blur=new Float32Array(N*8)
  // Separable cubic B-spline footprint. Fractions sum to one on each axis.
  function weights(f){
    return [(1-f)**3/6,(4-6*f*f+3*f**3)/6,(1+3*f+3*f*f-3*f**3)/6,f**3/6]
  }
  const offsets=[]
  for(let x=0;x<=nx>>1;x++){
    const X=100-2*tilt*x-.5,Y=120-2*rise*x-.5
    const k=Math.floor(X),j=Math.floor(Y),wx=weights(X-k),wy=weights(Y-j)
    const kernel=[]
    for(let b=0;b<4;b++)for(let a=0;a<4;a++) kernel.push(4*wx[a]*wy[b])
    offsets.push({base:k-1+(j-1)*fw,kernel})
  }
  function integrate(f){
    field.fill(0)
    for(let z=0;z<nz;z++)for(let y=0;y<ny;y++){
      const begin=f*stride+(z*ny+y)*nx+(nx>>1)
      for(let i=begin;i<begin+nx-(nx>>1);i++){
        const c=raw[i]
        if(c===0 || c>7)continue
        const x=i-begin,{base,kernel}=offsets[x]
        const u=(ny>>1)-y,v=(nz>>1)-z
        if(x>0 && (u-tilt*x<m.right || (Math.abs(u-tilt*x)<m.outer && Math.abs(v-rise*x)>m.gap)))continue
        const p=base+2*(u+v*fw)
        if(p<0 || p%fw>fw-4 || p>=(fh-3)*fw)continue
        const ch=c===1?0:c<=3?1:c
        for(let row=0,k=0;row<4;row++)for(let a=0;a<4;a++){
          const t=kernel[k++],idx=(p+row*fw+a)*8
          field[idx+ch]+=t
          if(ch===1){
            field[idx+2]+=(share?share[i]/100:.45)*t
            if(c===3)field[idx+3]+=t
          }
        }
      }
    }
    // Low pass at half-voxel pitch to suppress the even/odd raster phase.
    for(const step of [8,8*fw]){
      for(let k=step;k<field.length-step;k++)blur[k]=.25*(field[k-step]+2*field[k]+field[k+step])
      field.set(blur)
    }
    // Store line integrals and mineral share in two planes, with enough precision for thin margins.
    const out=new Uint8Array(N*8)
    for(let i=0;i<N;i++){
      const j=i*8,k=i*4,bone=field[j+1]
      out[k]=255*(1-Math.exp(-(field[j]+bone-field[j+2])*.142))
      out[k+1]=255*(1-Math.exp(-bone*.50))
      out[k+2]=bone?Math.round(255*sat(field[j+2]/bone)):0
      out[k+3]=bone?255*sat(field[j+3]/bone):0
      for(let a=0;a<4;a++)out[4*N+k+a]=255*(1-Math.exp(-field[j+4+a]*.55))
    }
    return out
  }
  return {w,h,base,integrate}
}

// Canvas and no-script stills use the same extinction fields, without GPU surface gradients.
export function software({w,h,base},grain,foam=network()){
  const tmp=new Uint8Array(fw*fh*8),scale=w/100
  return (a,b,t)=>{
    const out=base.slice()
    for(let i=0;i<tmp.length;i++)tmp[i]=mix(a[i],b[i],t)
    for(let y=36*scale;y<h-36*scale;y++){
      const v=(y+.5)*2/scale-70.5,Y=Math.floor(v),fy=v-Y
      for(let x=0;x<w;x++){
        const u=(x+.5)*2/scale-.5,X=Math.floor(u),fx=u-X
        if(X<1||X>=fw-1)continue
        const i=(Y*fw+X)*4,j=y*w+x
        const f=ch=>mix(mix(tmp[i+ch],tmp[i+ch+4],fx),mix(tmp[i+ch+fw*4],tmp[i+ch+fw*4+4],fx),fy)/255
        const m=fw*fh*4
        if(!tmp[i]&&!tmp[i+1]&&!tmp[i+m]&&!tmp[i+m+1]&&!tmp[i+m+2]&&!tmp[i+m+3]) continue
        const k=4*((Math.floor(u*6)&255)+256*(Math.floor(v*6)&255))
        const p=grain[k]/255-.5,gel=grain[k+1]/255-.5,thread=grain[k+2]/255-.5
        const haze=f(0),bone=f(1),fraction=f(2),lam=f(3)
        let rr=base[j]&255,gg=(base[j]>>8)&255,bb=(base[j]>>16)&255,al=base[j]?1:0
        function over(r,g,b,a){
          a=sat(a)
          if(!a)return
          al+=a*(1-al)
          rr=mix(rr,r,a/al);gg=mix(gg,g,a/al);bb=mix(bb,b,a/al)
        }
        const edge=Math.abs(tmp[i-4]-tmp[i+4])+Math.abs(tmp[i-fw*4]-tmp[i+fw*4])
        const glint=sat(edge/280)*(.8+gel)
        over(216+46*gel+40*glint,77+102*gel+112*glint,111+104*gel+85*glint,haze*(.48+gel*.38)+glint*.85)
        over(241,105+90*p,72+67*p,f(m+2)*.68)
        over(129,215,244,f(m)*.91)
        over(238,97+78*thread,167,f(m+1)*(.9+thread*.25))
        over(232,153,52,f(m+3))
        if(bone>.015 && fraction>0){
          const X=u*2.5,Y=v*2.5
          const at=(x,y,z)=>foam[(x&63)+64*(y&63)+4096*z]/255
          const alpha=sat(bone*3)
          for(let z=2;z>=0;z--){
            const density=at(X,Y,z)
            const light=.95+.2*(at(X+1,Y,z)-at(X-1,Y,z))+.28*(at(X,Y+1,z)-at(X,Y-1,z))-.19*z+.18*p+lam*thread*.2
            over((255-78*lam)*light+19,(238-14*lam)*light+9,(188+64*lam)*light,alpha*sat((fraction-density)*2.6+.5))
          }
        }
        out[j]=rgb(rr,gg,bb,255*al)
      }
    }
    return out
  }
}

// Periodic three-dimensional Voronoi edges. Rank the distance field by volume,
// so thresholding at a voxel's fraction gives that solid fraction in the tile.
export function network(){
  const n=64,N=n**3, dist=new Uint16Array(N), bins=new Uint32Array(4096)
  const seeds=[]
  for(let i=0;i<512;i++)seeds.push([.1+.8*hash(i,1),.1+.8*hash(i,2),.1+.8*hash(i,3)])
  let p=0
  for(let z=0;z<n;z++)for(let y=0;y<n;y++)for(let x=0;x<n;x++){
    const u=x/8,v=y/8,w=z/8
    let a=9,b=9,c=9
    for(let k=(z>>3)-1;k<=(z>>3)+1;k++)for(let j=(y>>3)-1;j<=(y>>3)+1;j++)for(let i=(x>>3)-1;i<=(x>>3)+1;i++){
      const r=seeds[(i&7)+8*(j&7)+64*(k&7)]
      const d=(u-i-r[0])**2+(v-j-r[1])**2+(w-k-r[2])**2
      if(d<a){c=b;b=a;a=d}else if(d<b){c=b;b=d}else if(d<c)c=d
    }
    const index=Math.min(4095,Math.floor(3800*(Math.sqrt(c)-Math.sqrt(a))))
    bins[index]++;dist[p++]=index
  }
  for(let i=1;i<bins.length;i++)bins[i]+=bins[i-1]
  return Uint8Array.from(dist,d=>Math.floor(255*bins[d]/N))
}
