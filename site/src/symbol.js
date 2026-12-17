import {pipeline} from './gpu.js'

// All levels share the optical axis of symbol.frag. One SDF unit covers h/3.56 pixels.
// The pore stays open in both mineral states. Texture coordinates are top down.
export const lightFragment=`#version 300 es
precision highp float;
in vec2 uv;
out vec4 colour;
uniform highp sampler2D poster, relief, pores, mineral, throat;
uniform vec4 rect;
uniform vec2 look;
uniform float time, strength, growth, zoom;
vec4 sampleLevel(sampler2D img,vec2 p){
  vec4 a=texture(img,p);
  return vec4(a.rgb*a.a,a.a);
}
// Sintered grains stay in scaffold coordinates. Reconstruct the pore lip from
// coverage, and resolve individual pits only once they span a screen pixel.
uniform highp sampler2D micro;
vec3 ceramic(vec2 p,vec3 base){
  // Sample the same relief at two physical scales, with independent grain axes.
  float grains=texture(micro,p*34.).r-.55;
  float pits=texture(micro,mat2(9.,-11.,11.,9.)*p).r-.55;
  float light=grains*.29+pits*.18;
  return base*(1.+light)+.42*smoothstep(.17,.5,light);
}
void main(){
  vec2 st=rect.xy+uv*rect.zw;
  float depth=textureLod(relief,st,2.75).b-.45;
  st-=depth*look;
  vec2 p=(st-.5)*vec2(2.225,3.56);
  vec4 c=sampleLevel(poster,st);
  float extent=max(abs(p.x),abs(p.y));
  if(extent<.55){
    vec2 q=.5+p/1.12;
    vec4 amber=sampleLevel(pores,q);
    vec4 ivory=sampleLevel(mineral,q);
    float vein=abs(dot(vec2(.79,.61),p))+.016*sin(75.*p.y+sin(91.*p.x)*3.);
    float tissue=smoothstep(.56,.63,vein+growth*.67);
    vec4 graft=mix(amber,ivory,tissue);
    float lodWeight=max(tissue,smoothstep(1.,2.3,zoom));
    c=mix(c,graft,lodWeight*(1.-smoothstep(.43,.55,extent)));
    if(extent<.127){
      float detail=(1.-smoothstep(.103,.127,extent))*smoothstep(3.,6.,zoom);
      c=mix(c,sampleLevel(throat,.5+p/.255),detail);
    }
  }
  if(zoom>1. && c.a>.001 && extent<.55){
    float mask=smoothstep(1.,2.6,zoom)*(1.-smoothstep(.41,.55,extent));
    float edge=1.-smoothstep(.0,.96,c.a);
    vec3 mineralLight=ceramic(p,c.rgb/c.a)+vec3(.31,.23,.17)*edge;
    c.rgb=mix(c.rgb,min(vec3(1.),mineralLight)*c.a,mask);
  }
  vec2 n=texture(relief,st).rg*2.-1.;
  float z=sqrt(max(.0,1.-dot(n,n)));
  vec3 normal=normalize(vec3(n,z));
  vec3 light=normalize(vec3(.84*sin(.77*time)-.34,.66*cos(.61*time),1.));
  float shine=pow(max(dot(normal,light),0.),20.);
  float soft=dot(normal.xy,light.xy);
  vec3 bounce=vec3(1.,.59,.25)*(.5+.5*sin(time*1.5))*(1.-smoothstep(.08,.69,length(p)));
  c.rgb+=(c.rgb*(soft*.32-.054)+c.a*(shine*vec3(.36,.31,.28)+bounce*.16))*strength;
  colour=vec4(clamp(c.rgb,vec3(0.),vec3(c.a)),c.a);
}`
function glLight(canvas,images){
  const pipe=pipeline(canvas,lightFragment,['poster','relief','pores','mineral','throat','micro'])
  if(!pipe)return
  const {g,loc,upload,paint}=pipe
  images.forEach((img,i)=>upload(i,img))
  const controls=['rect','look','time','strength','growth','zoom'].map(loc)
  return (w,h,r,x,y,time,strength,growth,z)=>{
    g.uniform4fv(controls[0],r)
    g.uniform2f(controls[1],x,y)
    for(const [i,value] of [time,strength,growth,z].entries())g.uniform1f(controls[i+2],value)
    paint(w,h)
  }
}
function flatLight(canvas,[poster,,pores,mineral,throat,micro]){
  const ctx=canvas.getContext('2d')
  if(!ctx)return
  // Match the nested fields of view with feathered edges in the 2D fallback.
  function inset(img){
    const tile=document.createElement('canvas')
    tile.width=tile.height=img.width
    const c=tile.getContext('2d')
    c.drawImage(img,0,0)
    c.globalCompositeOperation='destination-in'
    for(const [dx,dy] of [[img.width,0],[0,img.height]]){
      const ramp=c.createLinearGradient(0,0,dx,dy)
      for(const stop of [0,.15,.85,1])ramp.addColorStop(stop,stop===0||stop===1?'transparent':'black')
      c.fillStyle=ramp
      c.fillRect(0,0,img.width,img.height)
    }
    return tile
  }
  const powder=ctx.createPattern(micro,'repeat')
  const lattice=inset(pores),centre=inset(throat),healed=inset(mineral)
  return (w,h,[u,v,s,t],x,y,time,strength,growth,z)=>{
    if(canvas.width!==w||canvas.height!==h){canvas.width=w;canvas.height=h}
    ctx.clearRect(0,0,w,h)
    ctx.save()
    ctx.translate((.5-u+.16*x)*w/s,(.5-v+.16*y)*h/t)
    const unit=h/t/3.56
    ctx.scale(unit,unit)
    const draw=(img,size)=>ctx.drawImage(img,-size/2,-size/2,size,size)
    ctx.drawImage(poster,-1.1125,-1.78,2.225,3.56)
    if(z>1||growth>.1){
      ctx.globalAlpha=Math.min(1,z-1)
      draw(lattice,1.12)
      ctx.globalAlpha=1
      if(growth>.1){
        ctx.save()
        ctx.beginPath()
        const limit=Math.max(0,.59-.67*growth)
        ctx.rect(-.63,-.63,1.26,1.26)
        ctx.rotate(.66)
        ctx.rect(-limit,-1,2*limit,2)
        ctx.clip('evenodd')
        ctx.rotate(-.66)
        draw(healed,1.12)
        ctx.restore()
      }
      if(z>3){ctx.globalAlpha=Math.min(1,(z-3)/3);draw(centre,.255)}
    }
    ctx.globalCompositeOperation='source-atop'
    if(z>1.4){
      ctx.save()
      ctx.globalAlpha=.16*Math.min(1,(z-1.4)/2)
      ctx.fillStyle=powder
      const rate=1/(320*24),box=.48/rate
      ctx.scale(rate,rate)
      ctx.fillRect(-box,-box,box*2,box*2)
      ctx.restore()
    }
    const cx=Math.sin(time*.77)*.48,cy=Math.cos(time*.61)*1.18
    const glint=ctx.createRadialGradient(cx,cy,0,cx,cy,1.32)
    glint.addColorStop(0,'#fff9e6');glint.addColorStop(1,'#ffd3a400')
    ctx.fillStyle=glint
    ctx.globalAlpha=.31*strength
    ctx.fillRect(-1.2,-1.9,2.4,3.8)
    ctx.restore()
  }
}

export function symbol(intro,schedule){
  const poster=intro.querySelector('.mark img'), env=intro.querySelector('.environment')
  let canvas=intro.querySelector('.light'),paint,rect,W,H,epoch,px=0,py=0,tx=0,ty=0
  let last=0,slow=0,ratio=1,started=false,awake=false,settled=false
  const images=[poster,...intro.querySelectorAll('img[data-src]')]
  const clamp=t=>Math.max(0,Math.min(1,t))
  const ease=t=>clamp(t)**2*(3-2*clamp(t))
  function reset(){
    poster.style.cssText=env.style.cssText=''
    canvas.hidden=true
    awake=false
  }
  async function init(){
    if(started)return
    started=true
    for(const img of images.slice(1))img.src=img.dataset.src
    try{await Promise.all(images.map(i=>i.decode()))}catch{settled=true;return}
    try{paint=glLight(canvas,images);if(paint)paint.gl=true}catch{}
    function fallback(){
      const next=canvas.cloneNode(false)
      canvas.replaceWith(next)
      canvas=next
      paint=flatLight(canvas,images)
      schedule()
    }
    if(!paint)fallback()
    else canvas.addEventListener('webglcontextlost',fallback,{once:true})
    settled=true
    schedule()
  }
  addEventListener('pointermove',e=>{
    if(!awake)return
    tx=2*e.clientX/W-1;ty=2*e.clientY/H-1
  },{passive:true})
  function layout(){
    reset()
    W=intro.clientWidth;H=intro.clientHeight
    const box=poster.parentNode.getBoundingClientRect(), stage=intro.getBoundingClientRect()
    rect={x:box.x-stage.x+box.width/2,y:box.y-stage.y+box.height/2,h:box.height}
    ratio=Math.min(2,devicePixelRatio)
  }
  function draw(p){
    awake=p<.31
    const now=performance.now()
    const focus=ease(p/.62)
    const cx=rect.x+(W/2-rect.x)*focus,cy=rect.y+(H/2-rect.y)*focus
    const z=Math.pow(Math.hypot(W,H)*38/rect.h,ease(p/.90))
    const h=rect.h*z,w=h*.625
    const left=Math.max(0,cx-w/2),top=Math.max(0,cy-h/2)
    const width=Math.min(W,cx+w/2)-left,height=Math.min(H,cy+h/2)-top
    const coverage=h/3.56*(.059+.11*ease((p-.46)/.34))
    const radius=Math.round(coverage*100)/100
    const mask=p===0?'none':`radial-gradient(circle at ${cx}px ${cy}px,transparent ${radius*.65}px,black ${radius*1.18}px)`
    if(env.style.maskImage!==mask)env.style.maskImage=mask
    if(!paint){
      poster.style.transform=`translate(${cx-rect.x}px,${cy-rect.y}px) scale(${z})`
      return false
    }
    epoch??=now
    const time=(now-epoch)/1000
    if(now-last>21 && now-last<65)slow++
    else slow=Math.max(0,slow-1)
    if(slow>7 && ratio>.75){ratio*=.86;slow=0}
    last=now
    const gain=ease(time/1.2)*(1-ease(p/.31))
    px+=(tx-px)*.075;py+=(ty-py)*.075
    const x=(px*.046+.012*Math.sin(time*.68))*gain
    const y=(py*.025+.006*Math.sin(time*.36))*gain
    const growth=(.5-.5*Math.cos(time*.49))*gain
    const r=[.5+(left-cx)/w,.5+(top-cy)/h,width/w,height/h]
    const scale=Math.min(ratio,Math.sqrt((z>3 && paint.gl?8400000:2250000)/(width*height)))
    const style=`left:${left}px;top:${top}px;width:${width}px;height:${height}px`
    if(canvas.dataset.rect!==style){canvas.style.cssText=style;canvas.dataset.rect=style}
    // Bucket the drawing buffer to avoid allocating a new WebGL surface every scroll pixel.
    const extent=size=>Math.ceil(size*scale/64)*64
    paint(extent(width),extent(height),r,x,y,time,gain,growth,z)
    if(canvas.hidden){poster.style.visibility='hidden';canvas.hidden=false}
    return awake
  }
  // settled: the textures for the dive are ready, or failed and the poster stands in.
  return {init,layout,reset,draw,settled:()=>settled}
}
