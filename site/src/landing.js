import {comparison} from './chart.js'
import {scenes} from './scenes.js'
import {symbol} from './symbol.js'
import {renderer} from './gpu.js'
import {timeline,watch,linear} from './autoplay.js'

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
let canvas=$('.specimen canvas'),worker,gpu,ctx,meta,end,current=0,lastDraw=-1,requested=-1
let resolution=0,busy=false,raf=0,timer=0,frames=0,lastTime=0,slow=0,error=null
const pairs=[]
let pinned=null,previousEntry=-1
// The opening story is one screen. Its own clock runs from 0 to 1: the title
// holds, the view dives through a pore of the scaffold into the tibia gap
// (0 to ENTRY), then the days run from 0 to the last day (ENTRY to 1).
const ENTRY=.2222
const motion=()=>!reduced.matches && !error
const story_frames={opening:0,scaffold:.054,pore:.101,passage:.142,tibia:ENTRY,lastDay:1}
const dayAt=s=>Math.max(0,(s-ENTRY)/(1-ENTRY))*(end||0)
function loaded(day){
  if(!meta) return false
  if(!gpu) return true
  let i=0
  while(i<meta.days.length-2 && day>meta.days[i+1]) i++
  return !!(pairs[i]&&pairs[i+1])
}
const clock=timeline([
  {to:0,hold:5},
  {to:ENTRY,move:5.5,hold:.8,ease:linear},
  {to:1,move:18,ease:linear}
],(s,to)=>to===ENTRY?light.settled()&&loaded(0):loaded(dayAt(s)))
const hook=window.__sg={
  ready:false,
  sections:{},
  // Values up to 1 show that frame of the opening story; larger values
  // scroll to 1 + the given number of screen heights.
  setScroll(p){
    p=Math.max(0,p)
    if(p<=1){
      pinned=null
      if(motion()) clock.set(p)
      scrollTo(0,story.offsetTop+(motion()?0:p>=ENTRY?run.offsetTop:0))
    }else scrollTo(0,(p-1)*innerHeight)
    refresh()
  },
  setDay(d){
    if(!meta) return
    show(d)
    scrollTo(0,story.offsetTop+(motion()?0:run.offsetTop))
    refresh()
  },
  stats:()=>({ready:hook.ready,progress:motion()?clock.value:1,day:current,renderedDay:lastDraw,frames,
    run:meta?.run,renderer:gpu?'webgl2':ctx?'canvas2d':'still',resolution,
    width:canvas.width,height:canvas.height,entry:ENTRY,scrollRange:story.offsetHeight,
    playing:{story:motion()&&clock.playing,...chapters.frames().playing},
    frame:{story:clock.value,...chapters.frames()},scenes:chapters.state,error})
}
// The visitor (or the slider) picks a day: the story's clock stops there.
function show(d){
  d=Math.max(0,Math.min(end,d))
  pinned={s:ENTRY+(1-ENTRY)*d/end,day:d}
  if(motion()) clock.set(pinned.s)
  current=d
}
function refresh(){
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
function animate(s){
  const p=clamp(s/ENTRY), travel=clamp((s-ENTRY)/(1-ENTRY))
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
  if(pinned && pinned.s===s) current=pinned.day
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
    // Only consider adjacent frames, never the pause between gestures.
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
// One frame loop for the whole page. It runs while a clock moves or the
// title's light plays, and sleeps through the pauses between steps.
function update(){
  raf=0
  clearTimeout(timer)
  if(document.hidden) return
  const now=performance.now()
  let wait=chapters.update(now)
  if(motion()) wait=Math.min(wait,clock.tick(now))
  const rect=story.getBoundingClientRect()
  if(rect.bottom>0 && rect.top<innerHeight){
    if(motion()) animate(clock.value)
    if(lastDraw!==current && visible()) draw()
  }
  if(wait===0) schedule()
  else if(wait<Infinity) timer=setTimeout(schedule,wait*1000)
}
function visible(){
  if(motion() && clock.value<=ENTRY*.18)return false
  const rect=run.getBoundingClientRect()
  return !document.hidden && rect.bottom>0 && rect.top<innerHeight
}
function schedule(){
  if(!raf) raf=requestAnimationFrame(update)
}
function layout(){
  previousEntry=-1
  document.documentElement.classList.toggle('active',motion())
  if(motion())light.layout()
  else {
    light.reset()
    for(const el of [intro,opening,run,mark,caption,...copy,specimen,measure]) {
      el.removeAttribute('style')
      el.inert=false
    }
    current=pinned?.day??(end||0)
  }
  chapters.layout(story_frames)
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
      chapters.layout(story_frames)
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
slider.addEventListener('input',()=>{show(+slider.value);schedule()})
// Touching the slider hands the days to the visitor at once.
slider.addEventListener('pointerdown',()=>{if(motion()&&clock.playing){show(current);schedule()}})
$('.cue').addEventListener('click',e=>{
  e.preventDefault()
  if(motion()){
    // Start the dive now instead of waiting on the title.
    pinned=null
    clock.play(clock.value)
    refresh()
  }else{
    scrollTo(0,story.offsetTop+run.offsetTop)
    if(meta) slider.focus({preventScroll:true})
  }
})
// The name in the header goes back to the title and plays the story again.
$('header .word').addEventListener('click',()=>{
  if(!motion()) return
  pinned=null
  clock.play()
  schedule()
})
watch(story,clock,schedule)
const menu=$('header details')
menu.addEventListener('click',e=>{if(e.target.closest('a')) menu.open=false})
document.addEventListener('keydown',e=>{
  if(e.key==='Escape'&&menu.open){menu.open=false;$('summary').focus()}
})
// The reference list is closed until asked for. Links to a reference, or to
// the list from the viewers, open it first so the target is in view.
const sources=$('#references details')
function reveal(hash){
  const el=hash.length>1&&document.getElementById(decodeURIComponent(hash.slice(1)))
  if(el&&(el===sources.parentNode||sources.contains(el))) sources.open=true
}
document.addEventListener('click',e=>{
  const a=e.target.closest('a[href^="#"]')
  if(a) reveal(a.hash)
})
addEventListener('hashchange',()=>reveal(location.hash))
reveal(location.hash)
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
document.fonts.ready.then(()=>chapters.layout(story_frames))
document.addEventListener('visibilitychange',schedule)
reduced.addEventListener('change',()=>{layout();if(!reduced.matches){light.init();clock.play()}})
requestAnimationFrame(()=>requestAnimationFrame(()=>{
  if(!reduced.matches)light.init()
  try{start()}catch(e){fallback(e.message)}
}))
