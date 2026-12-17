const ease=(x,a,b)=>{
  const t=Math.max(0,Math.min(1,(x-a)/(b-a)))
  return t*t*(3-2*t)
}
const boneY=x=>665+35*Math.sin(.008*x+1)+18*Math.cos(.018*x)

// The same illustrated field stays in view. All positions, including mesh
// coordinates and the return path into the next day, depend on the scene's
// progress alone.
export function model(section,t,seek){
  const canvas=section.querySelector('canvas'),ctx=canvas.getContext('2d')
  const controls=[...section.querySelectorAll('[data-step]')]
  const text=section.querySelector('.sentences')
  const steps=[...section.querySelectorAll('li p')].map(p=>p.textContent)
  const tags=[
    t('Stem cells','Kök hücreler'),t('Osteoblasts lay down bone','Osteoblastlar kemik üretiyor'),
    t('Stiffer near bone','Kemiğe yakın bölgeler daha sert'),t('Load','Yük'),
    t('Cool to warm · Low to high','Soğuktan sıcağa · Düşükten yükseğe'),t('Low signal → Osteoblast','Düşük sinyal → Osteoblast'),
    'RANKL  /  OPG',t('Lamellar bone and marrow','Lamelli kemik ve ilik')]
  let last=-1,loaded=false,lastStep=-1,day
  const images=[...section.querySelectorAll('img')]
  const [woven,stem,builder,field,pit,layers,clast]=images
  const positions=[.22,1,2,3,4,5.37,6.29,7.32].map(n=>n/7.5)
  // A second activation reaches the replacement phase without any scrolling.
  controls.forEach((el,i)=>el.onclick=()=>{
    const finish=i===6 && last>=5.5/7.5 && last<6.9/7.5
    seek(positions[finish?7:i])
  })
  function image(img,x,y,w,h,a=1,angle=0){
    if(a<=0)return
    ctx.save()
    ctx.translate(x,y);ctx.rotate(angle)
    ctx.globalAlpha=a
    ctx.drawImage(img,-w/2,-h/2,w,h)
    ctx.restore()
  }
  function line(points,color,width=2){
    ctx.strokeStyle=color;ctx.lineWidth=width
    ctx.beginPath()
    for(const [x,y] of points)ctx.lineTo(x,y)
    ctx.stroke()
  }
  function arrow(x,y,tx,ty,color){
    const theta=Math.atan2(ty-y,tx-x)
    const tip=sign=>[tx-23*Math.cos(theta+sign*.55),ty-23*Math.sin(theta+sign*.55)]
    line([[x,y],[tx,ty]],color,5)
    line([tip(-1),[tx,ty],tip(1)],color,5)
  }
  function mesh(p,load){
    const alpha=ease(p,1.28,1.94)*(1-ease(p,4.28,4.84))
    if(alpha<=0)return
    const map=ease(p,3.25,3.87)
    const nodes=Array.from({length:11},(_,j)=>Array.from({length:10},(_,i)=>{
      const x=95+i*104+Math.sin(17*i+j*8)*21
      const y=45+j*98+Math.cos(i+j*97)*19
      return [x,y]
    }))
    ctx.save()
    for(let j=0;j<10;j++)for(let i=0;i<9;i++){
      const a=nodes[j][i],b=nodes[j][i+1],c=nodes[j+1][i+1],d=nodes[j+1][i]
      for(const tri of [[a,b,d,a],[b,c,d,b]]){
        const x=(tri[0][0]+tri[1][0]+tri[2][0])/3,y=(tri[0][1]+tri[1][1]+tri[2][1])/3
        const stiff=ease(y,480,740)
        const signal=x<500?(x/500)*(1-.85*stiff):(.6+.4*Math.cos(y*.011))*(1-.68*stiff)
        ctx.globalAlpha=alpha*.69
        line(tri,'#fff1d4',1.85)
        ctx.globalAlpha=alpha*(.21+.25*stiff+.47*map)
        const rgb=[51+231*signal,133-75*signal+77*signal**3,179-109*signal]
        ctx.fillStyle=`rgb(${rgb.map((c,i)=>map*c+(1-map)*(stiff>.55?[255,202,143]:[142,62,75])[i]).join(' ')})`
        ctx.fill()
      }
    }
    ctx.globalAlpha=alpha*map
    line([[500,0],[500,1000]],'#fff4de',4)
    ctx.font='39px Geologica,sans-serif'
    ctx.textAlign='center'
    for(const [x,label] of [[337,t('Strain','Gerinim')],[676,t('Pressure','Basınç')]]){
      ctx.shadowColor='#1c0819';ctx.shadowBlur=6;ctx.lineWidth=4;ctx.strokeStyle='#321328ba'
      ctx.strokeText(label,x,410)
      ctx.fillStyle='#fff5e7'
      ctx.fillText(label,x,410)
    }
    ctx.globalAlpha=alpha*load*(1-map)
    for(let x=240;x<=800;x+=185)arrow(x,40,x,195,'#fff4de')
    ctx.restore()
  }
  function draw(f){
    const p=f*7.5
    const n=Math.min(6,Math.floor(p+.5))
    const next=ease(p,4.85,5.42)
    const turn=ease(p,5.57,6.02), mature=ease(p,6.57,7.22)
    if(n!==lastStep){
      controls.forEach((el,i)=>el.setAttribute('aria-pressed',i===n))
      text.textContent=steps[n]||''
      section.classList.toggle('renewing',n===6)
      section.classList.toggle('returns',n===5)
      lastStep=n
    }
    const counter=section.querySelector('.cycle-day')
    const count=n===6?t('Turnover','Yeniden şekillenme'):day==null?'':t('Day '+(day+(next>.78?1:0)),(day+(next>.78?1:0))+'. gün')
    if(counter.textContent!==count)counter.textContent=count
    const tag=section.querySelector('.annotation'),name=tags[mature>.55?7:n]
    if(tag.textContent!==name)tag.textContent=name
    if(!loaded||last===f||document.hidden)return
    last=f
    const size=Math.min(1536,Math.ceil(canvas.clientWidth*Math.min(devicePixelRatio,2)))
    if(!size)return
    if(canvas.width!==size)canvas.width=canvas.height=size
    ctx.setTransform(size/1000,0,0,size/1000,0,0)
    ctx.clearRect(0,0,1000,1000)
    const load=ease(p,2.34,3.08)*(1-ease(p,4.22,4.87))
    const tissue=ease(p,.38,1.18)
    ctx.save()
    // The plate remains fixed. Displace the matrix and the mesh together.
    image(field,500,500,1000,1000)
    ctx.beginPath();ctx.rect(159,0,841,1000);ctx.clip()
    ctx.transform(1,.064*load,0,1-.118*load,0,69*load)
    image(field,500,500,1000,1000)
    image(woven,500,500,1000,1000,tissue)
    image(pit,500,500,1000,1000,turn)
    image(layers,500,500,1000,1000,mature)
    ctx.save()
    ctx.globalAlpha=(1-ease(p,.3,.89))*.55
    ctx.fillStyle='#ffdfc0'
    for(let y=140;y<900;y+=64)for(let x=180;x<940;x+=64)ctx.fillRect(x-2,y-2,4,4)
    ctx.restore()
    const move=ease(p,0,.61)
    for(const [i,[x,y,angle]] of [[308,268,-.46],[692,204,.42],[244,460,.81],[755,450,-.54],[437,521,.21],[531,137,-.19],[820,305,.89]].entries()){
      image(stem,x+32*Math.sin(i*3)*move,y+move*42,184+i*11,75,.78*(1-turn*.69),angle+.2*move)
    }
    // Cuboidal cells lie directly against the advancing tissue front.
    for(let i=0;i<10;i++){
      const x=223+i*65
      if(i===5)continue
      const clear=(i>=4&&i<=7)?turn:0
      const y=boneY(x)+62*(1-tissue)-29
      image(builder,x,y,78,82+7*Math.cos(i),(.46+.54*ease(p,.36,.88))*(1-clear),.17*Math.sin(.009*x))
    }
    const respond=ease(p,4.19,4.96)
    const x=500+48*respond,y=396+move*32+respond*(boneY(548)-458)
    image(stem,x,y,296-180*next,110,1-next,.18-.8*respond)
    image(builder,x,y,83,85,next*(1-turn))
    mesh(p,load)
    ctx.save()
    ctx.globalAlpha=ease(p,4.35,4.68)*(1-ease(p,5.24,5.6))
    arrow(x-104,y-150,x-27,y-39,'#ffedb3')
    arrow(x+104,y-150,x+27,y-39,'#aee4ff')
    ctx.restore()
    image(clast,595,601,326,236,turn*(1-mature))
    if(turn>0){
      ctx.save()
      ctx.globalAlpha=turn*(1-mature)
      arrow(578,309,578,491,'#ffd495')
      line([[366,549],[366,409],[543,409]],'#b9f1ff',5)
      line([[543,384],[543,434]],'#b9f1ff',7)
      ctx.font='38px Geologica,sans-serif'
      ctx.fillStyle='#fff7ed'
      ctx.fillText('RANKL',527,285);ctx.fillText('OPG',326,392)
      ctx.restore()
    }
    ctx.restore()
  }
  return {positions,draw,resize(){last=-1},setDay(d){day=d},async load(){
    for(const img of images){img.loading='eager';if(img.dataset.slide)img.src=img.dataset.slide}
    await Promise.all(images.map(i=>i.decode()))
    loaded=true
    section.classList.add('illustrated')
  }}
}
