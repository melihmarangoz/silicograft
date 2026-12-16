import {model} from './model.js'

const clamp=t=>Math.max(0,Math.min(1,t))
function ease(a,b,v){
  const x=clamp((v-a)/(b-a))
  return x*x*(3-2*x)
}
const $=q=>document.querySelector(q)
const all=q=>[...document.querySelectorAll(q)]

export function scenes({hook,t,root,local,reduced,format,schedule}){
  const modelBox=$('#model'),jawBox=$('#sockets'),jaw=$('.jaw')
  const timeline=$('.dental-readout input'),pair=$('.pair')
  const scenes=[modelBox,jawBox]
  const views=all('.socket canvas').map(el=>el.getContext('2d'))
  const key=all('.socket-key li')
  const labels=all('.pair strong')
  const cache=views.map(()=>[document.createElement('canvas'),document.createElement('canvas')])
  const state={model:'idle',sockets:'idle',socket:'33',day:null}
  let dental,worker,loadedFrames=[],shown=-1,shownIndex=-1,span,staticModel=0,staticSocket=0
  let positions={},ranges=[]
  document.documentElement.classList.add('script')
  const diagram=model(modelBox,t,p=>go(0,p))
  function go(i,f){
    if(reduced.matches){
      if(i===0)staticModel=f
      else staticSocket=f
      schedule()
    }else scrollTo(0,ranges[i].top+ranges[i].duration*f)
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
    go(1,.25)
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
  function layout(track,entry){
    span=track
    ranges=scenes.map(el=>({top:el.offsetTop,duration:reduced.matches?0:Math.max(0,el.clientHeight-el.firstElementChild.offsetHeight)}))
    diagram.resize()
    const at=(i,p)=>(ranges[i].top+p*ranges[i].duration)/span
    positions={opening:0,scaffold:.054,pore:.101,passage:.142,tibia:entry/span,lastDay:1,model:at(0,0)}
    ;['cells','tissue','stiffness','mechanics','signals','decision','turnover','lamellar'].forEach((name,i)=>positions[name]=at(0,diagram.positions[i]))
    for(const [key,value] of Object.entries({jaw:0,sockets:.25,socketMid:.625,socketEnd:1}))positions[key]=at(1,value)
    for(const id of ['sheep','run','request','about','references']){
      const el=$('#'+id)
      const centered=el.offsetTop-Math.max(0,(innerHeight-el.offsetHeight)*.5)
      positions[id]=Math.min(centered,document.documentElement.scrollHeight-innerHeight)/span
    }
    hook.sections=positions
  }
  const sheep=$('#sheep')
  function update(){
    const y=scrollY
    if(document.hidden)return
    for(const [i,r] of ranges.entries()){
      if(y+innerHeight<=r.top||y>=r.top+scenes[i].offsetHeight)continue
      const f=r.duration?clamp((y-r.top)/r.duration):i?staticSocket:staticModel
      if(i===0)diagram.draw(f)
      else sockets(f)
    }
    const rect=sheep.getBoundingClientRect()
    if(rect.bottom>0&&rect.top<innerHeight)
      sheep.style.setProperty('--reveal',reduced.matches?1:1-ease(.57,1,rect.top/innerHeight))
  }
  hook.go=name=>{
    if(!(name in positions))return
    const i=['cells','tissue','stiffness','mechanics','signals','decision','turnover','lamellar'].indexOf(name)
    if(reduced.matches){
      if(i>=0)staticModel=diagram.positions[i]
      if(name==='jaw')staticSocket=0
      if(['sockets','socketMid','socketEnd'].includes(name))staticSocket={sockets:.25,socketMid:.625,socketEnd:1}[name]
    }
    hook.setScroll(positions[name])
  }
  return {layout,update,state,setDay:diagram.setDay}
}
