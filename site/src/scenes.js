import {model} from './model.js'
import {timeline as sceneClock,watch,linear} from './autoplay.js'

const clamp=t=>Math.max(0,Math.min(1,t))
function ease(a,b,v){
  const x=clamp((v-a)/(b-a))
  return x*x*(3-2*x)
}
const $=q=>document.querySelector(q)
const all=q=>[...document.querySelectorAll(q)]

const names=['cells','tissue','stiffness','mechanics','signals','decision','turnover','lamellar']
const socketFrames={jaw:0,sockets:.25,socketMid:.625,socketEnd:1}

export function scenes({hook,t,root,local,reduced,format,schedule}){
  const modelBox=$('#model'),jawBox=$('#sockets'),jaw=$('.jaw')
  const timeline=$('.dental-readout input'),pair=$('.pair')
  const scenes=[modelBox,jawBox]
  const views=all('.socket canvas').map(el=>el.getContext('2d'))
  const key=all('.socket-key li')
  const labels=all('.pair strong')
  const cache=views.map(()=>[document.createElement('canvas'),document.createElement('canvas')])
  const state={model:'idle',sockets:'idle',socket:'33',day:null}
  let dental,worker,loadedFrames=[],shown=-1,shownIndex=-1,staticModel=0,staticSocket=0
  let positions={}
  document.documentElement.classList.add('script')
  const diagram=model(modelBox,t,p=>go(0,p,.9))
  // Each step stays long enough to read its sentence, then the field moves on.
  const sentences=[...modelBox.querySelectorAll('li p'),modelBox.querySelector('.renew')]
  const read=i=>Math.max(3,Math.min(5.5,1.6+.035*(sentences[Math.min(i,6)]?.textContent.trim().length||0)))
  const clocks=[
    sceneClock([{to:0,hold:.6},...diagram.positions.map((to,i,all)=>({to,move:Math.max(.8,1.1*7.5*(to-(all[i-1]??0))),hold:read(i)}))],
      ()=>state.model==='ready'),
    sceneClock([{to:0,hold:2.4},{to:.25,move:3,hold:.6,ease:linear},{to:1,move:13,ease:linear}],
      ()=>state.sockets==='ready')
  ]
  clocks.forEach((clock,i)=>watch(scenes[i],clock,schedule))
  // The visitor's controls stop the scene's own clock.
  function go(i,f,time=0){
    if(reduced.matches){
      if(i===0)staticModel=f
      else staticSocket=f
    }else clocks[i].set(f,time)
    schedule()
  }
  function loadSocket(socket){
    worker?.terminate()
    state.sockets='loading'
    state.day=null
    jawBox.classList.remove('missing')
    state.socket=socket
    loadedFrames=[];shown=shownIndex=-1;dental=null
    jawBox.classList.remove('projected')
    timeline.disabled=true
    all('[data-tooth]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.tooth===socket))
    for(const el of labels)el.textContent=''
    const url=local?URL.createObjectURL(new Blob([local.dental],{type:'text/javascript'})):new URL('js/dental-data.js',root)
    worker=new Worker(url)
    if(local)URL.revokeObjectURL(url)
    const fail=()=>{
      state.sockets='error'
      worker.terminate()
      jawBox.classList.add('missing')
    }
    worker.onerror=fail
    worker.onmessage=({data})=>{
      if(data.error){fail();return}
      if(data.series){
        dental=data
        timeline.max=Math.round(data.days.at(-1))
        jaw.style.setProperty('--x',data.target[0]*100+'%')
        jaw.style.setProperty('--y',data.target[1]*100+'%')
        for(const canvas of [...views.map(v=>v.canvas),...cache.flat()]){
          canvas.width=data.width;canvas.height=data.height
        }
      }else{
        loadedFrames[data.i]=data
        if(data.i===dental.days.length-1){
          if(!document.hidden)update()
          state.sockets='ready'
          timeline.disabled=false
          worker.terminate()
        }
      }
      schedule()
    }
    worker.postMessage({socket,base:new URL('data/sockets/',root).href,local:local?.oral})
  }
  function sockets(f){
    const zoom=ease(.01,.24,f), reveal=ease(.143,.24,f)
    jaw.style.transform='scale('+Math.exp(zoom*2.01)+')'
    jaw.style.opacity=1-reveal
    pair.style.opacity=reveal
    pair.style.transform='scale('+(1.18-.18*reveal)+')'
    jawBox.classList.toggle('locator',f<.22)
    jawBox.classList.toggle('waiting',!dental || !loadedFrames.length)
    if(!dental||reveal<=0)return
    const {days,width,height,series}=dental
    const d=clamp((f-.25)/.75)*days.at(-1)
    let i=0
    while(i<days.length-2&&days[i+1]<d)i++
    jawBox.classList.toggle('waiting',!loadedFrames[i+1])
    if(!loadedFrames[i+1]||d===shown)return
    const frac=(d-days[i])/(days[i+1]-days[i])
    for(const el of key){
      const code=+el.dataset.code
      el.hidden=!(frac<1&&loadedFrames[i].visible.includes(code)||frac>0&&loadedFrames[i+1].visible.includes(code))
    }
    const day=Math.round(d)
    timeline.value=day
    $('.dental-readout .day').textContent=t('Day '+day,day+'. gün')
    for(let n=0;n<2;n++){
      const {days:times,bone}=series[n]
      let k=0
      // Use the displayed day for the numerical readout. Subpixel scrolling
      // between two positions for that day may only change the optical blend.
      while(k<times.length-2&&times[k+1]<day)k++
      const v=bone?.[k],u=bone?.[k+1]
      const val=day===times[k]?v:day===times[k+1]?u:v==null||u==null?null:v+(u-v)*clamp((day-times[k])/(times[k+1]-times[k]))
      labels[n].textContent=val==null?'':t(format.format(val)+'%','%'+format.format(val))
      const ctx=views[n]
      if(shownIndex!==i)for(let j=0;j<2;j++){
        const img=new ImageData(loadedFrames[i+j].pair[n],width,height)
        cache[n][j].getContext('2d').putImageData(img,0,0)
      }
      ctx.globalAlpha=1-frac
      ctx.globalCompositeOperation='copy'
      ctx.drawImage(cache[n][0],0,0)
      ctx.globalCompositeOperation='lighter'
      ctx.globalAlpha=frac
      ctx.drawImage(cache[n][1],0,0)
    }
    shown=d;shownIndex=i;state.day=day
    jawBox.classList.add('projected')
  }
  for(const b of all('[data-tooth]'))b.onclick=()=>{
    if(state.socket!==b.dataset.tooth)loadSocket(b.dataset.tooth)
    if(reduced.matches)schedule()
  }
  $('.enter-socket').onclick=()=>{
    // The visitor asked to watch the healing: play it now, from the jaw on.
    if(reduced.matches)go(1,.25)
    else{clocks[1].play(clocks[1].value);schedule()}
    requestAnimationFrame(()=>timeline.focus({preventScroll:true}))
  }
  timeline.oninput=()=>go(1,.25+.75*timeline.value/timeline.max)
  const near=new IntersectionObserver(entries=>{
    for(const e of entries)if(e.isIntersecting){
      near.unobserve(e.target)
      if(e.target===modelBox){
        state.model='loading'
        diagram.load().then(()=>{state.model='ready';schedule()}).catch(()=>{state.model='error'})
      }else if(state.sockets==='idle')loadSocket('33')
    }
  },{rootMargin:'100% 0px'})
  scenes.forEach(s=>near.observe(s))
  // Section values up to 1 are frames of the opening story. Larger values
  // are 1 + the scroll position in screen heights (see hook.setScroll).
  function layout(story){
    diagram.resize()
    const at=y=>1+Math.min(y,document.documentElement.scrollHeight-innerHeight)/innerHeight
    positions={...story,model:at(modelBox.offsetTop)}
    for(const name of names)positions[name]=positions.model
    for(const key in socketFrames)positions[key]=at(jawBox.offsetTop)
    for(const id of ['sheep','run','request','about','references']){
      const el=$('#'+id)
      positions[id]=at(el.offsetTop-Math.max(0,(innerHeight-el.offsetHeight)*.5))
    }
    hook.sections=positions
  }
  const sheep=$('#sheep')
  // Advances both clocks and draws the scenes that are on screen. Returns
  // how long the page may sleep before the next frame, in seconds.
  function update(now){
    if(document.hidden)return Infinity
    let wait=Infinity
    for(const [i,el] of scenes.entries()){
      if(!reduced.matches)wait=Math.min(wait,clocks[i].tick(now))
      const rect=el.getBoundingClientRect()
      if(rect.bottom<=0||rect.top>=innerHeight)continue
      const f=reduced.matches?i?staticSocket:staticModel:clocks[i].value
      if(i===0)diagram.draw(f)
      else sockets(f)
    }
    const rect=sheep.getBoundingClientRect()
    if(rect.bottom>0&&rect.top<innerHeight)
      sheep.style.setProperty('--reveal',reduced.matches?1:1-ease(.57,1,rect.top/innerHeight))
    return wait
  }
  // Model steps and socket frames also set that scene to the named frame.
  hook.go=name=>{
    if(!(name in positions))return
    const i=names.indexOf(name)
    if(i>=0)go(0,diagram.positions[i])
    if(name in socketFrames)go(1,socketFrames[name])
    hook.setScroll(positions[name])
  }
  const frames=()=>({model:clocks[0].value,sockets:clocks[1].value,playing:clocks.map(c=>!reduced.matches&&c.playing)})
  return {layout,update,state,frames,setDay:diagram.setDay}
}
