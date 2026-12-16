import {comparison} from './chart.js'
import {scenes} from './scenes.js'
import {symbol} from './symbol.js'
import {renderer} from './gpu.js'

const $=s=>document.querySelector(s)
const root=new URL('../',document.currentScript.src || location.href)
const tr=document.documentElement.lang==='tr'
const local=window.__localPreview
const t=(en,tu)=>tr?tu:en
const format=new Intl.NumberFormat(t('en','tr'),{maximumFractionDigits:0})
const reduced=matchMedia('(prefers-reduced-motion: reduce)')
const story=$('#story'),stage=$('.stage'),mark=$('.mark'),intro=$('.intro'),run=$('.run')
const opening=$('.opening'),info=$('.info'),specimen=$('.specimen'),measure=$('.measure')
const slider=$('.live input'),label=$('.day b'),volume=$('.volume'),amount=$('.volume strong')
const clamp=x=>Math.max(0,Math.min(1,x))
function smooth(a,b,v){
  const f=clamp((v-a)/(b-a))
  return f*f*(3-2*f)
}
const copy=[...info.children]
const light=symbol(intro,schedule),caption=$('figcaption')
const mobile=matchMedia('(max-aspect-ratio:1/1)')
let canvas=$('.specimen canvas'),worker,gpu,ctx,meta,end,track=0,entry=0,current=0,lastDraw=-1,requested=-1
let resolution=0,busy=false,raf=0,frames=0,lastTime=0,slow=0,progress=0,error=null
const pairs=[]
let exactY=-1,exactDay=0, previousEntry=-1
const hook=window.__sg={
  ready:false,
  sections:{},
  setScroll(p){seek(Math.max(0,p)*track)},
  setDay(d){
    if(!meta) return
    current=Math.max(0,Math.min(end,d))
    seek(entry+(track-entry)*current/end,current)
  },
  stats:()=>({ready:hook.ready,progress,day:current,renderedDay:lastDraw,frames,
    run:meta?.run,renderer:gpu?'webgl2':ctx?'canvas2d':'still',resolution,
    width:canvas.width,height:canvas.height,entry:entry/track,scrollRange:track,scenes:chapters.state,error})
}
function seek(y,day){
  scrollTo(0,story.offsetTop+y)
  exactY=day==null?-1:-story.getBoundingClientRect().top
  exactDay=day
  if(raf)cancelAnimationFrame(raf)
  update()
}
const chapters=scenes({hook,t,root,local,reduced,format,schedule})
function readings(day){
  const d=Math.round(day)
  if(label.textContent===String(d) && slider.value===String(d)) return
  slider.value=d
  label.textContent=d
  const v=meta.bone?.[meta.seriesDays.indexOf(d)]
  volume.hidden=v==null
  if(v!=null) amount.textContent=format.format(v)+' mm³'
}
function animate(y){
  const p=clamp(y/entry), travel=clamp((y-entry)/(track-entry))
  const moved=p!==previousEntry
  if(moved){
    previousEntry=p
    const gone=p>=.90
    intro.style.visibility=gone?'hidden':''
    opening.style.opacity=1-smooth(0,.24,p)
    opening.style.visibility=p>=.24?'hidden':''
    opening.style.translate='0 '+(-p*24)+'svh'
    caption.style.opacity=1-smooth(0,.13,p)
    for(const el of copy){
      el.style.opacity=smooth(.87,1,p)
      el.style.translate='0 '+(1-p)*28+'svh'
    }
    intro.inert=p>.23
    run.inert=p<.90
  }
  if(p<.90 && light.draw(p))schedule()
  if(p<.31 && current===0 && !moved)return
  const approach=1-smooth(.53,1,p)
  const shift=mobile.matches?0:-18*approach
  const turn=4-11*approach-4*travel
  specimen.style.transform=`translate(calc(-50% + ${shift}vw),-50%) rotate(${turn}deg) scale(${1-(mobile.matches ? .12 : .27)*approach+.027*travel})`
  measure.style.opacity=smooth(.85,1,p)*(1-smooth(0,.2,travel))
  current=travel*end || 0
  if(Math.abs(y-exactY)<.01) current=exactDay
}
function draw(){
  if(!meta || current===lastDraw || busy || document.hidden) return
  const days=meta.days
  let i=0
  while(i<days.length-2 && current>days[i+1]) i++
  const fraction=(current-days[i])/(days[i+1]-days[i])
  if(gpu) {
    if(!pairs[i]||!pairs[i+1]) return
    const now=performance.now()
    // Only consider adjacent scroll frames, never the pause between gestures.
    if(now-lastTime>21 && now-lastTime<65) slow++
    else slow=Math.max(0,slow-1)
    if(slow>7 && resolution>5){resolution--;slow=0}
    lastTime=now
    gpu.draw(pairs[i],pairs[i+1],fraction,resolution)
    present(current)
  }else{
    busy=true
    requested=current
    worker.postMessage({i,t:fraction,day:requested})
  }
}
function present(day){
  frames++
  lastDraw=day
  specimen.classList.add('drawn')
  run.classList.remove('loading')
  readings(day)
}
function update(){
  raf=0
  if(document.hidden) return
  chapters.update()
  const y=-story.getBoundingClientRect().top
  progress=Math.max(0,y/track)
  if(y>track+innerHeight || y < -innerHeight) return
  if(!reduced.matches && !error) animate(y)
  if(lastDraw!==current && visible()) draw()
}
function visible(){
  if(!reduced.matches && progress*track<=entry*.18)return false
  const rect=run.getBoundingClientRect()
  return !document.hidden && rect.bottom>0 && rect.top<innerHeight
}
function schedule(){
  if(!raf) raf=requestAnimationFrame(update)
}
function layout(){
  previousEntry=-1
  const motion=!reduced.matches && !error
  document.documentElement.classList.toggle('active',motion)
  entry=motion?stage.offsetHeight:run.offsetTop
  track=motion?story.offsetHeight-entry:entry
  if(motion)light.layout()
  else {
    light.reset()
    for(const el of [intro,opening,run,mark,caption,...copy,specimen,measure]) {
      el.removeAttribute('style')
      el.inert=false
    }
    current=end||0
  }
  chapters.layout(track,entry)
  if(gpu) resolution=chooseScale()
  lastDraw=-1
  schedule()
}
function chooseScale(){
  const px=specimen.clientWidth*Math.min(devicePixelRatio,1.8)
  return Math.min(13,Math.max(4,Math.ceil(px/100)))
}
function fallback(message){
  error=message
  run.classList.remove('loading')
  entry=innerHeight
  worker?.terminate()
  document.documentElement.classList.remove('active')
  for(const el of [intro,opening,run,mark,...copy,specimen,measure]) {
    el.removeAttribute('style')
    el.inert=false
  }
  $('.still').hidden=false
  $('.live').hidden=true
  specimen.classList.remove('drawn')
  meta=null
  hook.ready=false
  layout()
  console.warn('SilicoGraft',message)
}
function start(software=false){
  if(!software) {
    try {gpu=renderer(canvas)}catch(e){console.warn(e)}
  }
  if(!gpu){
    const other=canvas.cloneNode(false)
    canvas.replaceWith(other)
    canvas=other
    ctx=canvas.getContext('2d')
  }
  resolution=gpu?chooseScale():Math.min(6,chooseScale())
  worker=new Worker(local?URL.createObjectURL(new Blob([local.worker],{type:'text/javascript'})):new URL('js/data.js',root))
  worker.onerror=e=>fallback(e.message || 'Worker unavailable')
  worker.onmessage=({data})=>{
    if(data.error) return fallback(data.error)
    if(data.meta) {
      run.classList.remove('loading')
      meta=data.meta
      end=meta.days.at(-1)
      if(reduced.matches) current=end
      slider.max=end
      if(gpu) gpu.setBase(data)
      else {canvas.width=data.w;canvas.height=data.h}
      $('.chart').innerHTML=comparison(meta.numbers,meta.run,tr)
      chapters.setDay(meta.seriesDays?.[3])
      chapters.layout(track,entry)
      for(const li of document.querySelectorAll('.live [data-code]')) li.hidden=!meta.used[li.dataset.code]
      $('#sample').hidden=!meta.sample
      const turnover=!!(meta.used[3])
      $('#turnover').hidden=!turnover
      $('#coming').hidden=turnover
      $('.live').hidden=false
      $('.still').hidden=true
      readings(current)
    }
    if(data.field) pairs[data.i]=data.field
    if(data.pixels){
      busy=false
      if(visible()){
        ctx.putImageData(new ImageData(new Uint8ClampedArray(data.pixels),canvas.width,canvas.height),0,0)
        present(data.day)
      }
    }
    if(data.ready) hook.ready=true
    if(lastDraw!==current || data.pixels) schedule()
  }
  worker.postMessage({base:new URL('data/tibia/',root).href,cut:local?null:document.body.dataset.cut,scale:resolution,gpu:!!gpu,local:local?.files})
  canvas.addEventListener('webglcontextlost',e=>{
    e.preventDefault()
    worker.terminate()
    pairs.length=0
    gpu=null
    hook.ready=false
    meta=null
    lastDraw=-1
    start(true)
  },{once:true})
}
slider.addEventListener('input',()=>hook.setDay(+slider.value))
$('.cue').addEventListener('click',e=>{
  e.preventDefault()
  seek(entry)
  if(meta) slider.focus({preventScroll:true})
})
const menu=$('header details')
menu.addEventListener('click',e=>{if(e.target.closest('a')) menu.open=false})
document.addEventListener('keydown',e=>{
  if(e.key==='Escape'&&menu.open){menu.open=false;$('summary').focus()}
})
for(const a of document.querySelectorAll('.language a')) a.addEventListener('click',()=>{
  try{localStorage.setItem('sg-language',a.lang)}catch{}
})
try{
  if(location.pathname.endsWith('/')&&!tr&&localStorage.getItem('sg-language')==='tr') location.replace('tr/')
}catch{}

$('form').addEventListener('submit',async e=>{
  e.preventDefault()
  const form=e.target,button=form.querySelector('button'),out=form.querySelector('output')
  button.disabled=true
  out.textContent=t('Sending…','Gönderiliyor…')
  try{
    const reply=await fetch(form.dataset.endpoint,{method:'POST',headers:{Accept:'application/json'},body:new FormData(form)})
    const response=await reply.json()
    if(!reply.ok||String(response.success)!=='true') throw Error()
    out.textContent=t('Request received. I’ll reply by email.','İsteğiniz ulaştı. E-postayla yanıt vereceğim.')
    form.reset()
  }catch{
    out.textContent=t('Please try again or write to ','Yeniden deneyin ya da şu adrese yazın — ')+'melih6775@gmail.com'
  }finally{button.disabled=false}
})
run.classList.add('loading')
layout()
addEventListener('scroll',schedule,{passive:true})
addEventListener('resize',layout)
document.fonts.ready.then(()=>chapters.layout(track,entry))
document.addEventListener('visibilitychange',schedule)
reduced.addEventListener('change',()=>{layout();if(!reduced.matches)light.init()})
requestAnimationFrame(()=>requestAnimationFrame(()=>{
  if(!reduced.matches)light.init()
  try{start()}catch(e){fallback(e.message)}
}))
