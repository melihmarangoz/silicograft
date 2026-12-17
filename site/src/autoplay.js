// A scene's own clock. Each scene is one screen tall and plays a fixed list of
// moves and holds while most of it is on screen. The clock only runs then, so
// a scene that scrolls away keeps its place and draws nothing. Once the
// visitor uses one of the scene's controls, the clock stops for good and the
// controls decide what is shown. The last frame stays: no loop, no restart.
const smooth=x=>x*x*(3-2*x)
export const linear=x=>x

// moves: [{to, move: seconds to get there, hold: seconds to stay, ease}]
// ready(value): false while the data for the next frames is still loading.
export function timeline(moves,ready=()=>true){
  let value=moves[0].to,index=0,from=value,elapsed=0,phase='hold',last=null
  let playing=true,on=false,glide=null,share=1
  // A move that starts part of the way along takes that part of its time.
  function go(k){
    index=k;from=value;elapsed=0
    phase=k<moves.length?'move':'done'
    const span=k>0&&k<moves.length?Math.abs(moves[k].to-moves[k-1].to):0
    share=span?Math.min(1,Math.abs(moves[k].to-value)/span):1
  }
  // Returns how long the caller may wait before the next tick, in seconds:
  // 0 for the next animation frame, Infinity when nothing will change.
  function tick(now){
    const gap=last==null?0:(now-last)/1000
    last=now
    // A move never jumps by more than a tenth of a second, so a busy or
    // hidden page resumes where it was. A hold sleeps on a timer instead.
    const dt=phase==='hold'&&!glide?gap:Math.min(.1,gap)
    if(glide){
      glide.t+=dt
      const f=Math.min(1,glide.t/glide.time)
      value=glide.from+(glide.to-glide.from)*smooth(f)
      if(f>=1)glide=null
      return glide?0:Infinity
    }
    if(!playing||!on||phase==='done'){last=null;return Infinity}
    const step=moves[index]
    if(phase==='move'){
      if(!ready(value,step.to))return .15
      elapsed+=dt
      const f=step.move*share?Math.min(1,elapsed/(step.move*share)):1
      value=from+(step.to-from)*(step.ease||smooth)(f)
      if(f<1)return 0
      value=step.to;phase='hold';elapsed=0
    }else elapsed+=dt
    const left=(step.hold||0)-elapsed
    if(left>0)return left
    go(index+1)
    return phase==='done'?Infinity:0
  }
  return {
    tick,
    get value(){return value},
    get playing(){return playing&&phase!=='done'},
    get moving(){return !!glide||playing&&on&&phase==='move'},
    // The observer reports whether the scene is mostly on screen.
    show(visible){on=visible;if(!visible)last=null},
    // The visitor took over: stay at v, or glide there over `time` seconds.
    set(v,time=0){
      playing=false
      glide=time>0&&Math.abs(v-value)>1e-4?{from:value,to:v,t:0,time}:null
      if(!glide)value=v
      last=null
    },
    // Play on from the first move that ends beyond `at`, or from the start.
    play(at){
      playing=true;glide=null;last=null
      if(at==null){value=moves[0].to;go(0);phase='hold'}
      else{
        value=at
        const k=moves.findIndex(m=>m.to>at)
        go(k<0?moves.length:k)
      }
    }
  }
}

// A scene counts as on screen once 60 % of it is visible.
export function watch(el,clock,schedule){
  const seen=new IntersectionObserver(entries=>{
    clock.show(entries.at(-1).intersectionRatio>=.59)
    schedule()
  },{threshold:[0,.3,.6,.9,1]})
  seen.observe(el)
}
