import {names,strainCases,boxes,regionEntries} from './names.js'
import {nearest,point,preset,centre,plane,treatment,opposite,clamp,tileList,middle,box,cells} from './fields.js'
import {renderer,palette,camera,project,rgb} from './light.js'
import {surface} from './surface.js'
const $=id=>document.getElementById(id)
const route=document.body.dataset.route,dental=route==='dental',micro=route==='cells',lang=document.documentElement.lang
const t=(en,tr)=>lang==='tr'?tr:en
const root=new URL('../',document.currentScript.src),base=new URL('data/'+(dental?'sockets':'tibia')+'/',root)
const html=v=>String(v??'').replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('"','&quot;')
const fmt=(v,d=6)=>v==null?'—':v.toLocaleString(lang,{maximumFractionDigits:d})
const dayText=d=>t('Day '+fmt(d,0),fmt(d,0)+'. gün')
const link=file=>`<a download href="${html(new URL(file,base))}">${html(file)}</a>`
const entry=(label,value)=>`<div class="line"><span>${label}</span><b>${value}</b></div>`
const btn=(id,label,active=false)=>`<button id="${id}" class="border" aria-pressed="${active}">${label}</button>`
const options=(id,label,items,value)=>`<label>${label}<select id="${id}">${items.map(([k,v])=>`<option value="${html(k)}" ${String(k)===String(value)?'selected':''}>${html(v)}</option>`).join('')}</select></label>`
const slider=(id,label,min,max,value,step=1)=>`<label>${label} <output id="${id}Out">${value}</output><input id="${id}" type="range" min="${min}" max="${max}" step="${step}" value="${value}"></label>`
const on=(id,fun,event='click')=>{if($(id))$(id)['on'+event]=e=>fun(e.target.value,e)}

const canvas=$('gl'),gl=canvas.getContext('webgl2',{alpha:true,antialias:true,preserveDrawingBuffer:true})
let engine,foam
try{if(gl)engine=renderer(canvas,gl)}catch(e){console.error(e)}
const worker=new Worker(new URL('js/scope-worker.js',root))
let serial=0
const waiting=new Map()
function job(q){return new Promise((resolve,reject)=>{waiting.set(++serial,{resolve,reject});worker.postMessage({id:serial,q})})}
worker.onmessage=({data:{id,data,error}})=>{
 const p=waiting.get(id);waiting.delete(id);if(error)p.reject(Error(error));else p.resolve(data)
}
worker.onerror=e=>{for(const p of waiting.values())p.reject(Error(e.message));waiting.clear()}
function status(msg=''){$('status').hidden=!msg;$('status').textContent=msg}
function fail(e){api.ready=false;api.error=e.message;status(t('Unavailable · ','Yüklenemedi · ')+e.message);console.error(e)}
const codes=t(['Clot','Stem cells','Woven bone','Lamellar bone','Cartilage','Fibrous tissue','Marrow','β-TCP','Cortex','Metal'],['Pıhtı','Kök hücre','Örgü kemik','Lamelli kemik','Kıkırdak','Fibröz doku','İlik','β-TCP','Korteks','Metal'])
const types=t(['Empty','Stem cell','Bone cell','Lamellar bone','Chondrocyte','Fibroblast','Marrow','β-TCP','Cortex','Metal'],['Boş','Kök hücre','Kemik hücresi','Lamelli kemik','Kondrosit','Fibroblast','İlik','β-TCP','Korteks','Metal'])
let replaced=false,m,series,slots,runs,selected,compare='',socket='',slab,spot,end,day,record,views=[],frame=0,draws=0,shown=-1
let models={},heat,caseId='',opacity=.32,pan=[0,0],zoom=1,yaw=0,pitch=0,center,span
let playing=false,last=0,active='',drawId=0,revision=0,requested=false,working=false,ready=false
let planeId=dental?'':'half',offset=0,flip=false,exact=false,outline=false,lines=false,matrix=false,metric='type',range='day',high=1,selectedSite
const hidden=new Set([0]),hideModel=new Set(),loaded=new Map()
const keyNames=t(['Cortex tip','Marrow canal','Under the plate','Migration front'],['Korteks ucu','İlik kanalı','Plak altı','Göç cephesi'])
const cams=micro?['angled','face','close','plate','top']:dental?['jaw','sockets','32','33','top']:['section','whole','plate','top']
const camNames=t({angled:'Angled',face:'Face',close:'Close',plate:'Plate side',top:'From above',section:'Section',whole:'Whole',jaw:'Jaw',sockets:'Sockets'},{angled:'Eğik',face:'Önden',close:'Yakın',plate:'Plak yanı',top:'Üstten',section:'Kesit',whole:'Tamamı',jaw:'Çene',sockets:'Yuvalar'})
const tabs={runs:t('Runs','Simülasyonlar'),view:t('View','Görünüm'),numbers:t('Values','Veriler'),source:t('Source','Kaynak')}
const getGrid=(r,k)=>m.grids.find(g=>g.id===(r.grids?.[k]||m.runs.find(v=>v.id===r.same_cells_as)?.grids?.[k]))
const getSlab=r=>m.slabs?.find(s=>s.id===r.slab||s.run===r.id)
const copy=names(lang==='tr'),runName=copy.name
const rates=micro?[2,5,12]:dental?[7,14,28]:[10,30,60]
let speed=rates[1]
const fileOf=r=>gridList(r).map(g=>g.file)
const records=r=>series.runs[r.id]||series.runs[r.same_cells_as]
const gridList=r=>(dental?['32','33']:['main']).map(k=>getGrid(r,k)).filter(Boolean)
const frames=()=>micro?slab.days:m.days
function currentRuns(){
 if(socket){const other=opposite(m,selected,socket);if(other)return [selected,other].sort((a,b)=>Number(treatment(a)===socket)-Number(treatment(b)===socket))}
 return compare==='*'? [selected,...runs.filter(r=>r!==selected)]:[selected,runs.find(r=>r.id===compare)].filter(Boolean)
}
function apiView(name){
 if(!m||!selected)return
 if(name==='slice'&&micro)return slice()
 if(name==='frame')return capture()
 if(name==='rules'&&micro)return rules()
 if(name==='compare'){if(dental&&opposite(m,selected,'33'))socket='33';else compare=runs.find(r=>r!==selected)?.id||'';reset(dental?'sockets':cams[0]);reload();return}
 if(name==='strain'){const id=strainCases(m)[0]?.id;if(id)loadHeat(id);return}
 if(name.startsWith('run:')){choose(name.slice(4));return}
 if(name.startsWith('spot:')){changeSpot(preset(slab,+name.slice(5)-1));return}
 if(name==='map')return locationPicker()
 if(tabs[name])return tab(name)
 if(cams.includes(name)){reset(name);if(!micro&&!dental&&['section','whole'].includes(name))reload();else draw();if(active==='view')panel()}
}
const api=window.__sg={ready:false,views:[],setView:apiView,setDay(d){pause();setDay(+d)},stats:()=>({day,renderedDay:shown,gridDay:record,frames:draws,view:currentView,run:selected?.id,compare,socket,renderer:engine?'webgl2':'readings',ready:api.ready,error:api.error,sites:views.map(v=>v.sites?.length),visible:[...visibleCodes()],playing,spot,caseId})}
let currentView=cams[0]
function reset(name){
 currentView=name;pan=[0,0];zoom=1
 const a=gridList(selected),target=a.find(g=>String(g.socket)===(socket||name))
 const mid=target?centre(target):a.length?centre(a[0]).map((x,i)=>(x+centre(a.at(-1))[i])/2):[0,0,0]
 center=micro?[0,0,0]:dental?(name==='jaw'||name==='top'?[10,8,3]:mid):[0,0,0]
 span=micro?3.65:dental?(name==='jaw'||name==='top'?108:target?19:28):49
 yaw=({plate:-1.57,angled:.27,jaw:.52,sockets:.44,section:.12,whole:.45})[name]??0
 pitch=({angled:.16,top:1.56,jaw:.75,sockets:.32,section:.14,whole:.23})[name]??0
 if(name==='close')zoom=2.2
 if(!dental&&!micro&&['section','whole'].includes(name))planeId=name==='whole'?'':'half'
}
async function init(){
 const get=async k=>{const r=await fetch(new URL(k+'.json',base));if(!r.ok)throw Error(k);return r.json()}
 ;[m,series,slots]=await Promise.all([get('manifest'),get('series'),get('numbers').catch(()=>({numbers:[]}))])
 if(m.version!==3||m.format!=='sg-site')throw Error('sg-site v3')
 for(const k of [3,6,15,16]){
  const label=m.codes?.[k]
  if(label&&/clast/i.test(label))codes[k]=types[k]=t(label,'Osteoklast bölgesi')
  else if(k>=15)codes[k]=types[k]=label||codes[k===15?3:6]
 }
 runs=m.runs.filter(r=>micro?getSlab(r):gridList(r).length)
 const initial=runs.find(r=>r.role==='main')||runs.find(r=>gridList(r).some(g=>m.first_view.includes(g.file)))||runs[0]
 if(!initial){$('summary').textContent=t('No cell slab in this release.','Bu sürümde hücre kesiti yok.');$('panel').innerHTML=link('series.json');status($('summary').textContent);return}
 const q=new URLSearchParams(location.search)
 selected=runs.find(r=>r.id===q.get('run'))||initial
 replaced=!!q.get('run')&&selected.id!==q.get('run')
 slab=getSlab(selected)
 if(micro)spot=preset(slab,2)
 end=frames().at(-1)
 day=q.has('day')?clamp(+q.get('day')||0,0,end):frames()[Math.floor((frames().length-1)*(micro?.89:dental?.66:.86))]
 $('time').max=end
 document.querySelector('nav').innerHTML=Object.entries(tabs).map(([id,label])=>`<button id="tab${id}">${label}</button>`).join('')
 for(const k in tabs)on('tab'+k,()=>tab(k,true))
 on('dismiss',closeSheet)
 api.views=[...cams,...Object.keys(tabs).filter(k=>k!=='place'),...(runs.length>1?['compare']:[]),...runs.map(r=>'run:'+r.id),'frame',...(micro?['map','slice','rules',...keyNames.map((_,i)=>'spot:'+(i+1))]:[]),...(strainCases(m).length?['strain']:[])]
 reset(cams[0]);if(!engine)tab('numbers')
 await job({base:base.href,pack:new URL('assets/scope/',root).href})
 if(engine){foam=await job({foam:true});engine?.mineral(foam)}
 ready=true;reload()
}
function choose(id){
 replaced=false
 selected=runs.find(r=>r.id===id)||selected
 if(micro){slab=getSlab(selected);spot=middle(slab,spot)}
 compare=socket=caseId='';heat=null;end=frames().at(-1);day=Math.min(day,end);$('time').max=end
 reset(cams[0]);reload()
}
function changeSpot(p){spot=middle(slab,p);reset('angled');reload()}
function reload(){
 pause();revision++;api.ready=false;api.error=null;shown=-1;selectedSite=null
 $('tip').hidden=true;status(t('Loading…','Yükleniyor…'))
 request()
}
function request(){
 requested=true
 if(!working&&ready)update()
}
function showMesh(key){
 if(!loaded.has(key)){
  const path=m.static.meshes[key]
  const hash=m.files.find(f=>f.path===path)?.sha256
  loaded.set(key,job({mesh:path,short:['mandible','teeth'].includes(key)?hash?.slice(0,16):null}))
 }
 return loaded.get(key)
}
function prosthesis(r){
 const role=[r.prosthesis,r.label,r.id,r.loading].join(' ').replace(/no bridge/g,'')
 return /crown/i.test(role)?'crowns':/ovate/i.test(role)&&m.static.meshes?.bridge_ovate?'bridge_ovate':/bridge/i.test(role)?'bridge':null
}
async function loadHeat(id){
 caseId=id;heat=null
 if(id){
  api.ready=false
  const s=m.static.surface_strain
  try{const data=await job({strain:s,row:s.cases.findIndex(c=>c.id===id)})
   if(id!==caseId)return
   if(models.mandible&&data.length!==models.mandible.xyz.length/6)throw Error('vertex count')
   heat=data
  }catch(e){caseId='';status(e.message)}
 }
 api.ready=true;draw();summary();if(active)panel()
}
function section(r){
 if(dental)return plane(gridList(r),planeId,offset,flip)
 return planeId?[flip?1:-1,0,0,-offset*(flip?1:-1)]:[0,0,0,0]
}
async function prepare(r,f,rev){
 const v={r,objects:[],f,rev}
 if(micro){
  const s=getSlab(r)
  const old=views.find(v=>v.r===r&&v.loc===spot.join())
  v.loc=spot.join()
  v.region=old?.region||await job({slab:s,p:spot})
  const i=v.f=nearest(s.days,frames()[f])
  Object.assign(v,cells(v.region,i,metric,lines))
  const {records,N,dims,pitch}=v.region
  v.objects=surface(records,dims,dims.map(n=>-(n-1)*pitch/2),pitch,i,[0,0,0,0],false,exact,matrix?[0,2,3,4,5,6,8,9]:[0,8,9])
  if(lines&&v.links.length)v.objects.push(lineMesh(v.links))
  if(metric==='distance'&&range==='run')v.dist=old?.dist??await job({region:v.region,metric})
 }else if(engine){
  const cut=section(r)
  const grids=gridList(r).filter(g=>!socket||String(g.socket)===socket)
  const parts=await Promise.all(grids.map(async grid=>{
   const data=await job({grid,f,cut,dental,exact})
   for(const part of data)part.socket=String(grid.socket)
   return data
  }))
  v.objects=parts.flat()
 }
 return v
}
async function update(){
 working=true;requested=false
 const rev=revision,f=nearest(frames(),day),rr=currentRuns()
 try{
  if(engine&&dental){
   const keys=new Set(['mandible','teeth'])
   for(const r of rr){if(r.implants)keys.add('implants');keys.add(prosthesis(r))}
   await Promise.all([...keys].filter(k=>k&&m.static.meshes?.[k]).map(async k=>models[k]??=await showMesh(k)))
  }
  const changed=views[0]?.rev!==rev||views[0]?.f!==f
  if(changed){
   const next=await Promise.all(rr.map(r=>prepare(r,f,rev)))
   if(rev!==revision)return
   views=next;record=frames()[f];colour()
  }
  if(rev!==revision||(!playing&&requested&&nearest(frames(),day)!==f))return
  const first=shown<0
  shown=day
  clock();summary()
  if(first)panel()
  else if(active==='numbers'&&$('values')&&(!playing||Math.round(shown)%3===0))measurements()
  status(engine?'':t('WebGL unavailable. Day and measurements remain available.','WebGL yok. Gün ve ölçümler kullanılabilir.'))
  if(engine){if(changed||first)paint();$('preview').hidden=true}
  api.ready=true
 }catch(e){fail(e)}finally{working=false;if(requested)update()}
}
function clock(){
 $('time').value=day;$('clock').textContent=dayText(Math.round(day))
}
function setDay(d){
 if(!ready)return
 day=clamp(d,frames()[0],end)
 if(!playing)api.ready=false
 $('tip').hidden=true;selectedSite=null
 clock();request()
}
function tick(now){
 if(!playing)return
 const next=day+Math.min(.12,(now-last)*.001)*speed;last=now
 setDay(next)
 if(next>=end){pause();setDay(end)}else requestAnimationFrame(tick)
}
function pause(){
 if(playing&&active==='numbers'&&$('values'))measurements()
 playing=false;$('play').textContent='▶';$('play').ariaLabel=t('Play','Oynat')
}
function lineMesh(points){
 const xyz=new Float32Array(points.length*2)
 for(let i=0;i<points.length;i+=3)xyz.set([points[i],points[i+1],points[i+2],0,0,1],i*2)
 return {type:14,opacity:.51,xyz}
}
function colour(){
 if(!micro)return
 if(range!=='locked'){
  high=1
  for(const v of views){
   if(range==='day')for(const c of v.sites)high=Math.max(high,c[metric]||0)
   else high=Math.max(high,metric==='age'?end:metric==='distance'?v.dist:26)
  }
 }
 for(const v of views){
  const a=[],stem=[]
  for(const s of v.sites){
   if(hidden.has(s.code))continue
   let col=rgb(palette[s.code]||'#e796ab')
   if(metric==='prev')col=rgb(palette[s.prev]||'#766074')
   else if(metric!=='type'){
    const z=s[metric]/high
    col=s[metric]==null?[.4,.4,.4]:[.28+.72*z,.69-.34*z,.94-.73*z]
   }
   const {seed,size,length,angle}=s.style
   const inner=s.code===2&&s.neighbours>21
   const pass=s.code===1?stem:a
   pass.push(...s.display,...col,inner?13:s.code,seed,v.region.pitch,angle,size,length)
  }
  v.sprites=new Float32Array(a.concat(stem))
 }
}
const cage=[]
for(let j=-3;j<=3;j++)for(let i=0;i<48;i++){
 const p=(a,b)=>[17.8*Math.cos(b)*Math.cos(a),21*Math.sin(b),17.8*Math.cos(b)*Math.sin(a)]
 for(const k of [i,i+1])cage.push(...p(k*Math.PI/24,j*.34))
 for(const k of [i,i+1])cage.push(...p(j*Math.PI/7,k*Math.PI/48-1.57))
}
const shell=lineMesh(cage);shell.opacity=.15
function objects(v){
 const arr=[]
 for(const obj of v.objects){
  const k=obj.type
  if(k===17&&hidden.has(8))continue
  if((!micro||k===0||k>=8)&&hidden.has(k)||hidden.has(obj.socket)||dental&&k===9&&models.implants)continue
  if(micro&&k<8&&k>0&&hideModel.has(k))continue
  const a=k===1?.138:k===0?.078:micro&&k<8?.18:k===4?.61:k===5?.65:k===6?.46:null
  arr.push({...obj,opacity:a??obj.opacity})
 }
 if(outline&&!micro&&!dental)arr.push(shell)
 if(dental){
  for(const [key,type] of [['mandible',8],['teeth',10],['implants',11],[prosthesis(v.r),12]]){
   if(!models[key]||hideModel.has(key)||key==='implants'&&!v.r.implants)continue
   if(key==='crowns'&&day<(v.r.crowns_from??end/2))continue
   arr.push({...models[key],type,jaw:key==='mandible',cut:section(v.r),opacity:type===8?(heat?1:opacity):1,strain:type===8?heat:null})
  }
 }
 return arr.sort((a,b)=>(b.opacity??1)-(a.opacity??1))
}
function draw(){if(!drawId)drawId=requestAnimationFrame(paint)}
function screen(v,p){
 const [x,y,z]=project(v.cam,p),[l,b,w,h]=v.cam.rect
 return [(l+w*(.5+(x+pan[0])*v.cam.scale[0]/2))/ratio,(b+h*(.5-(y+pan[1])*v.cam.scale[1]/2))/ratio,z]
}
let ratio=1
function paint(){
 drawId=0
 if(!views.length||!engine||document.hidden)return
 const W=canvas.clientWidth,H=canvas.clientHeight
 if(!W||!H)return
 ratio=Math.min(2,devicePixelRatio,Math.sqrt(4500000/(W*H)))
 const w=Math.round(W*ratio),h=Math.round(H*ratio)
 if(canvas.width!==w||canvas.height!==h){canvas.width=w;canvas.height=h}
 const width=w/views.length
 engine.begin()
 const labels=[]
 views.forEach((v,i)=>{
  const scale=zoom*Math.min(h,width*(dental||micro?1:1.6))/span
  v.cam={rect:[Math.round(i*width),0,Math.round(width),h],center,pan,m:camera(yaw,pitch),scale:[2*scale/width,2*scale/h]}
  engine.draw(v.cam,objects(v),v.sprites)
  const title=socket?(treatment(v.r)===socket?t('With β-TCP','β-TCP ile'):t('Empty socket','Boş yuva')):runName(v.r)
  labels.push(`<div class="pane">${views.length>1?'<span>'+html(title)+'</span>':''}</div>`)
  if(i===0){
   const mm=scale/ratio,len=[.02,.05,.1,.2,.5,1,2,5,10,20,50].filter(x=>x*mm<Math.min(W*.19,H*.21)).at(-1)||.01
   $('scale').innerHTML='<i style="width:'+len*mm+'px"></i>'+(len<1?fmt(len*1000)+' µm':fmt(len)+' mm')
  }
 })
 engine.end()
 if(dental&&!socket&&views.length===1)for(const g of gridList(selected)){
  if(hidden.has(String(g.socket))||['32','33'].includes(currentView))continue
  const [x,y]=screen(views[0],centre(g))
  labels.push(`<div class="pin" style="left:${x+(g.socket==32?-32:32)}px;top:${y+28}px">${g.socket}</div>`)
 }
 if(selectedSite){
  const [x,y]=screen(selectedSite.v,selectedSite.s.display)
  labels.push(`<div style="position:absolute;left:${x}px;top:${y}px;width:26px;height:26px;border-radius:50%;transform:translate(-50%,-50%);border:2px solid #fff"></div>`)
 }
 const text=labels.join('')
 if($('panes').dataset.last!==text){$('panes').dataset.last=text;$('panes').innerHTML=text}
 draws++
}
function visibleCodes(){
 const list=new Set()
 for(const v of views){
  if(micro) v.region.totals[v.f].forEach((n,k)=>{if(n&&k&&k!==255)list.add(k)})
  else for(const o of v.objects)if(o.type<8)list.add(o.type)
 }
 return [...list].sort((a,b)=>a-b)
}
function summary(){
 const keys=visibleCodes()
 const visible=keys.map(k=>`<button data-code="${k}" style="--c:${palette[k]}" aria-pressed="${!hidden.has(k)}">${html((micro?types:codes)[k])}${micro?' '+views[0].region.totals[views[0].f][k]:''}</button>`).join('')

 const title=socket?t('Empty and grafted socket '+socket,socket+' numaralı yuva, boş ve β-TCP’li'):compare?t('Simulations side by side','Simülasyonlar yan yana'):
  micro?keyNames.find((_,i)=>String(preset(slab,i))===String(spot))||t('Selected region','Seçilen bölge'):copy.title(selected)
 const where=micro?point(slab,spot).map(x=>fmt(x)).join(' · ')+' mm':dental?t('Week ','Hafta ')+fmt(day/7,1):t('Month ','Ay ')+fmt(day/30,1)
 const text=`<h2>${html(title)}</h2>${compare?'':'<div class="setting">'+html(copy.setting(selected))+'</div>'}
 ${replaced?'<div class="setting">'+t('That run is no longer available. Showing the main run.','Bu simülasyon artık yok. Ana simülasyon gösteriliyor.')+'</div>':''}
 <div class="displayDay">${dayText(day)}</div><small>${where} · ${t('Record','Kayıt')} ${fmt(record,0)}</small><div class="key">${visible}</div>`
 const choices=$('choices'),key=[selected.id,socket,compare].join(':')
 if(choices.dataset.key!==key){
  choices.dataset.key=key
  const back=socket||compare
  const tooth=treatment(selected)
  const swap=dental&&tooth&&opposite(m,selected,'33')&&!back
  choices.innerHTML=(swap?'<div class="graft">β-TCP '+['32','33'].map(k=>btn('fast'+k,k,k===tooth)).join('')+'</div>':'')+
   (micro?btn('fastSpot',t('Choose a spot','Bölge seç')+' ↗'):runs.length>1?btn('fastCompare',back?t('Single view','Tek görünüm'):t('Compare','Karşılaştır')+' ⇄'):'')
  on('fastSpot',locationPicker)
  on('fastCompare',()=>{
   if(back){compare=socket='';reset(cams[0]);reload()}
   else{if(dental&&opposite(m,selected,'33')){socket=tooth;reset('sockets');reload()}else apiView('compare')}
  })
  for(const k of ['32','33'])on('fast'+k,()=>{if(k!==tooth)choose(opposite(m,selected,k).id)})
 }
 if($('summary').dataset.key!==text){
  const focus=document.activeElement?.dataset.code
  $('summary').innerHTML=text;$('summary').dataset.key=text
  if(focus)document.querySelector('[data-code="'+focus+'"]')?.focus({preventScroll:true})
 }
}
$('summary').onclick=e=>{
 if(!e.target.dataset.code)return
 const k=Number(e.target.dataset.code)
 if(hidden.has(k))hidden.delete(k);else hidden.add(k)
 colour();summary();draw()
}
function tab(id,toggle=false){
 if(playing)pause()
 if(toggle&&active===id){closeSheet();return}
 $('desk').classList.add('open')
 active=id
 for(const b of document.querySelectorAll('nav button'))b.setAttribute('aria-pressed',b.id==='tab'+id)
 $('panel').scrollTop=0
 panel()
}
function closeSheet(){
 $('desk').classList.remove('open')
 if(active)$('tab'+active)?.setAttribute('aria-pressed',false)
 active=''
}
$('desk').addEventListener('click',e=>{if(e.target===$('desk'))closeSheet()})
function goTo(other){return `../${other}/?run=${encodeURIComponent(selected.id)}&day=${Math.round(day)}`}
function panel(){
 if(!selected)return
 const off=t('Off','Kapalı'),side=$('panel')
 if(active==='runs'){
  const names=runs.map(r=>[r.id,runName(r)])
  side.innerHTML=options('run',dental?t('Loading and treatment','Yük ve uygulama'):t('Run','Simülasyon'),names,selected.id)+
   (dental&&treatment(selected)?`<div class="flex">${['32','33'].map(k=>btn('arm'+k,'β-TCP '+k,treatment(selected)===k)).join('')}</div>`:'')+
   (dental&&opposite(m,selected,'33')?options('paired',t('Compare the same socket','Aynı yuvayı karşılaştır'),[['',off],['32','32'],['33','33']],socket):'')+
   options('compare',t('Compare runs','Simülasyonları karşılaştır'),[['',off],...names.filter(([k])=>k!==selected.id),...(!dental&&runs.length>2?[['*',t('All runs','Tüm simülasyonlar')]]:[])],compare)+
   '<fieldset class="flex">'+(micro?btn('pick',t('Choose a spot','Bölge seç')):`${btn('quick',dental?t('See sockets','Yuvalara git'):planeId?t('Show whole','Tümünü göster'):t('Cut in half','Yarım kesit'))}`)+
   (!dental?`<a href="${goTo(micro?'viewer':'cells')}">${micro?t('Whole callus','Kalus'):t('Inspect cells','Hücreleri incele')} ↗</a>`:'')+'</fieldset>'+
   (micro?options('preset',t('Locations','Bölgeler'),[['',t('Select…','Seç…')],...keyNames.map((v,i)=>[i,v])],''):'')+
   (dental?`<p>${t('Load on the teeth or on the bridge above the sockets does not change healing. Pressing the bridge into the sockets does.','Dişlere ya da yuvalara değmeyen köprüye binen yük iyileşmeyi değiştirmez. Köprünün yuvalara bastırılması ise değiştirir.')}</p>`:'')+
   '<small>'+t('One camera and day across views. Measurements use the original records.','Görünümler aynı kamerayı ve günü paylaşır. Ölçümler özgün kayıtlardan gelir.')+'</small>'
  on('run',choose,'change')
  on('compare',v=>{compare=v;socket='';reset(cams[0]);reload()},'change')
  on('paired',v=>{socket=v;compare='';reset(socket?'sockets':'jaw');reload()},'change')
  for(const k of ['32','33'])on('arm'+k,()=>{const r=opposite(m,selected,k);if(treatment(selected)!==k&&r)choose(r.id)})
  on('quick',()=>{closeSheet();apiView(dental?'sockets':planeId?'whole':'section')})
  on('pick',locationPicker)
  on('preset',v=>{if(v!==''){changeSpot(preset(slab,+v));closeSheet()}},'change')
 }
 if(active==='view'){
  const toggles=[]
  function toggle(id,label,value,action){toggles.push([id,action]);return btn(id,label,value)}
  let controls=options('speed',t('Playback speed','Oynatma hızı'),rates.map(s=>[s,s+t(' days/s',' gün/sn')]),speed)+options('camera',t('Camera','Kamera'),cams.map(k=>[k,camNames[k]||k]),currentView)+
   '<div class="flex">'+btn('minus','−')+btn('reset',t('Reset','Sıfırla'))+btn('plus','+')+'</div>'
  if(!micro)controls+=options('cut',t('Section','Kesit'),[['',off],...(dental?[['md',t('Mesiodistal','Meziodistal')],['bl',t('Buccolingual','Bukkolingual')]]:[['half',t('Frontal','Frontal')]])],planeId)+
   (planeId?slider('position',t('Position · mm','Konum · mm'),-16,16,offset,.1)+toggle('reverse',t('Reverse cut','Ters kesit'),flip,()=>{flip=!flip;reload()}):'')
  if(micro){
   controls+=options('metric',t('Colour by','Renklendirme'),Object.entries(t({type:'Type',age:'Days at this site',neighbours:'Same-type neighbours',distance:'Distance to bone · mm',prev:'Previous type'},{type:'Tür',age:'Bölgede geçen gün',neighbours:'Aynı tür komşular',distance:'Kemiğe uzaklık · mm',prev:'Önceki tür'})),metric)
   if(metric==='prev')controls+='<small>'+t('Grey means no previous record.','Gri, önceki kayıt yok demektir.')+'</small>'
   if(!['type','prev'].includes(metric))controls+=options('range',t('Range','Aralık'),[['day',t('Day','Gün')],['run',t('Run','Simülasyon')],['locked',t('Locked','Sabit')]],range)+'<div class="ramp" style="background:linear-gradient(90deg,#47b0ef,#ff5936)"></div><small>0 — '+fmt(high,3)+'</small>'
   controls+='<div class="flex">'+toggle('links',t('Neighbour lines','Komşu çizgileri'),lines,()=>{lines=!lines;reload()})+toggle('matrix',t('Tissue','Doku'),matrix,()=>{matrix=!matrix;reload()})+toggle('clot',codes[0],!hidden.has(0),()=>toggleCode(0))+btn('section',t('Slice & table','Kesit ve tablo'))+'</div>'
   if(matrix)controls+='<div class="flex">'+visibleCodes().filter(k=>k>1&&k<8).map(k=>toggle('layer'+k,codes[k],!hideModel.has(k),()=>toggleCode(k,hideModel))).join('')+'</div>'
  }else if(!dental)controls+='<div class="flex">'+toggle('boundary',t('Outline','Dış sınır'),outline,()=>outline=!outline)+toggle('anatomy',t('Cortex and plate','Korteks ve plak'),!hidden.has(8),()=>{for(const i of [8,9])toggleCode(i)})+'</div>'
  else{
   controls+=slider('opacity',t('Bone opacity','Kemik opaklığı'),0,1,opacity,.01)
   if(strainCases(m).length)controls+=options('strain',t('Surface strain','Yüzey gerinimi'),[['',off],...strainCases(m).map((c,i)=>[c.id,copy.strain(c,i)])],caseId)+(heat?'<div class="ramp"></div><small>1 — 8192 µε · log₂</small>':'')
   controls+='<div class="flex">'+['32','33'].map(k=>toggle('tooth'+k,k,!hidden.has(k),()=>toggleCode(k))).join('')
   const dl={teeth:t('Teeth','Dişler'),bridge:t('Bridge','Köprü'),bridge_ovate:t('Ovate bridge','Ovat köprü'),crowns:t('Crowns','Kronlar'),implants:t('Implants','İmplantlar')}
   for(const k of Object.keys(dl))if(models[k]&&(k==='teeth'||currentRuns().some(r=>k===prosthesis(r)||k==='implants'&&r.implants)))controls+=toggle('mesh'+k,dl[k],!hideModel.has(k),()=>toggleCode(k,hideModel))
   controls+='</div>'
  }
  controls+=toggle('exact',t('Exact surface','Kesin yüzey'),exact,()=>{exact=!exact;reload()})
  side.innerHTML=controls+'<fieldset>'+btn('capture',t('Frame & film strip','Kare ve film şeridi'))+'</fieldset><small>'+t('W A S D rotate · Shift pans · ± zoom · F full screen · Space play · ← → days · Shift for ten','W A S D döndür · Shift kaydır · ± yakınlık · F tam ekran · Boşluk oynat · ← → gün · Shift ile on gün')+'</small>'
  function toggleCode(k,set=hidden){if(set.has(k))set.delete(k);else set.add(k)}
  for(const [id,action] of toggles)on(id,()=>{action();draw();panel();summary()})
  on('speed',v=>speed=+v,'change')
  on('camera',v=>{apiView(v);closeSheet()},'change')
  on('plus',()=>magnify(1.25));on('minus',()=>magnify(.8));on('reset',()=>apiView(currentView))
  on('cut',v=>{planeId=v;offset=0;flip=false;if(dental)reset('sockets');reload()},'change')
  on('position',v=>{offset=+v;$('positionOut').value=v;revision++;request()},'input')
  on('opacity',v=>{opacity=+v;$('opacityOut').value=v;draw()},'input')
  on('strain',loadHeat,'change')
  on('metric',v=>{metric=v;reload()},'change');on('range',v=>{range=v;reload()},'change')
  on('section',slice);on('capture',capture)
 }
 if(active==='numbers'){
  side.innerHTML=(micro?btn('section',t('Slice & table','Kesit ve tablo')):'')+'<div id="values"></div>'
  on('section',slice);measurements()
 }
 if(active==='source')sources()
}
function sources(){
 const r=selected
 const shares=currentRuns().flatMap(r=>gridList(r).map(g=>g.bone_share?.file||g.bone_share))
 const files=[...new Set([...shares,'manifest.json','series.json',...(slots.numbers?.length?['numbers.json']:[]),...currentRuns().flatMap(a=>micro?tileList(getSlab(a),spot).map(v=>v.file):fileOf(a)),...Object.entries(m.static?.meshes||{}).filter(([k])=>k!=='crowns'||runs.some(r=>prosthesis(r)===k)).map(([,path])=>path),m.static?.surface_strain?.file].filter(Boolean))]
 $('panel').innerHTML=`<h2>${t('Methods','Yöntem')}</h2>
 ${currentRuns().map(v=>{
  const seeds=records(v)?.seeds||v.seeds||[],seed=v.frame_seed
  const note=v.same_cells_as?t('The cells are identical to those in the unloaded run. The curves come from that run.','Hücreler yüksüz simülasyonla aynıdır. Eğriler o simülasyondan gelir.'):seed==null?'':t('The image uses seed '+seed+'. The series includes '+seeds.length+(seeds.length===1?' run.':' runs.'),'Görüntü '+seed+' numaralı rastgelelik tohumuyla üretildi. Seri '+seeds.length+' simülasyonu kapsıyor.')
  const selectedLabel=copy.local(v,'label')
  return '<p>'+html(selectedLabel||runName(v))+'</p><p>'+note+'</p>'
 }).join('')}
 <p>${dental?t('The values come from published animal and human studies (rule set v0009). These curves are model runs, not calibrated predictions.','Değerler yayımlanmış hayvan ve insan çalışmalarından gelir (kural seti v0009). Bu eğriler model simülasyonudur, kalibre edilmiş tahmin değildir.'):r.arm==='T0'?t('Woven bone does not mature under the previous rules. The model was not fitted to this sheep experiment.','Önceki kurallarda örgü kemik olgunlaşmaz. Model bu koyun deneyine göre ayarlanmadı.'):t('Bone turnover uses values learned in dog tooth sockets. The cell rates are those of Perier-Metz et al. (2022). The model was not fitted to this sheep experiment.','Kemik döngüsünün değerleri köpek diş yuvalarından öğrenildi. Hücre hızları Perier-Metz ve ark. (2022) ile aynı. Model bu koyun deneyine göre ayarlanmadı.')}</p>
 <details><summary>${t('Original text','Özgün metin')}</summary>
 ${currentRuns().map(v=>'<p>'+[v.id,v.label,v.arm,v.loading,v.same_cells_as].filter(Boolean).map(html).join(' · ')+'</p>').join('')}
 <p>${[m.model.rules,m.model.rule_set,m.model.code_commit,m.voxel_rule?.text].filter(Boolean).map(html).join(' · ')}</p>
 <p>${html(m.static?.surface_strain?.cases?.find(v=>v.id===caseId)?.load)}</p>
 </details>
 <p>${t('Day selects the nearest saved record. Volumes and percentages are read on the separate series clock.','Güne en yakın kayıt gösterilir. Hacim ve yüzdeler serinin ayrı zaman ekseninden okunur.')}</p>
 ${micro?`<p>${t('Site occupancy, not tracked identities. Each cell is drawn once. Neighbours and distance to bone or cortex are local to this box. Surface bone cells with at least five exposed neighbours are labelled as inferred osteoblasts.','Hücre kimliği izlenmez. Her hücre bir kez çizilir. Komşular ve kemiğe uzaklık bu kutu içinde hesaplanır. En az beş komşusu kemik olmayan yüzey hücreleri olası osteoblast olarak gösterilir.')}</p>${btn('rules',t('Cell transitions','Hücre geçişleri'))}`:
 '<p>'+fmt(gridList(r)[0]?.voxel_mm)+' mm · '+(dental?t('Each voxel shows the most common tissue once enough sites are occupied.','Yeterli sayıda nokta dolduğunda her voksel en sık görülen dokuyu gösterir.'):t('Each voxel shows the qualifying tissue with the largest weighted count.','Her voksel, eşiği geçen dokular arasında ağırlıklı sayısı en yüksek olanı gösterir.'))+'</p>'}
 ${dental?'<p>'+t('Anonymised geometry. The section shows the model domain. The loads on the teeth and on the bridge above the sockets do not change healing. Jaw strain is a separate surface load case. Osteoclasts can also remove old bone from the socket walls. The picture does not show this. The percentages count only the space of the original socket.','Anonimleştirilmiş geometri. Kesit model alanını gösterir. Dişlere ve yuvalara değmeyen köprüye binen yükler iyileşmeyi değiştirmez. Çene gerinimi ayrı bir yük durumuna aittir. Osteoklastlar yuva duvarındaki eski kemiği de yıkabilir. Görüntü bunu göstermez. Yüzdeler yalnız ilk yuvanın hacmi içinde sayılır.')+'</p>':''}
 <h3>${t('Download source data','Kaynak veriyi indir')}</h3>${files.map(f=>'<div>'+link(f)+'</div>').join('')}
 <a href="../#references">${t('References','Kaynaklar')}</a>`
 on('rules',rules)
}
function rules(){
 const a=selectedSite?.s
 modal(t('Cell transitions','Hücre geçişleri'),(a?'<p>'+html(types[a.prev]||'—')+' → '+html(types[a.code])+'</p>':'')+
 '<p>'+t('A change at one site cannot distinguish cell replacement from differentiation. The local mechanical signal is not in the tile.','Tek noktadaki değişim, hücre değişimi ile farklılaşmayı ayıramaz. Yerel mekanik sinyal bu dosyada yoktur.')+'</p>'+
 [[0,1,t('Migration or division','Göç veya bölünme')],[1,0,t('Migration or loss','Göç veya kayıp')],[1,2,t('Low strain and pressure favour bone formation.','Düşük gerinim ve basınç kemik oluşumunu destekler.')],[1,4,t('Higher signals can favour cartilage.','Daha yüksek sinyaller kıkırdak oluşumunu destekleyebilir.')],[1,5,t('Higher signals can favour fibrous tissue.','Daha yüksek sinyaller fibröz doku oluşumunu destekleyebilir.')],[2,3,t('Turnover','Yeniden şekillenme')],[2,6,t('Turnover','Yeniden şekillenme')]].filter(([,b])=>![3,6].includes(b)||visibleCodes().includes(b)).map(([i,j,desc])=>`<details ${a?.prev===i&&a?.code===j?'open':''}><summary>${types[i]} → ${types[j]}</summary>${desc}</details>`).join('')+[5,4,2].map(k=>'<details><summary>'+types[k]+' → '+types[k]+' / '+types[0]+'</summary>'+t('Division can place a daughter in an empty adjacent site. Loss leaves a site empty.','Bölünmeyle oluşan hücre boş komşu noktaya yerleşebilir. Hücre kaybında nokta boşalır.')+'</details>').join('')+
  (selected.role==='sample'?'<p>'+t('Legacy source locations for this sample only','Yalnızca bu örneğin eski kaynak konumları')+' · Cell_differentiation.cpp 33–342 · Cell_proliferation.cpp 82–204 · Jump_migration.cpp 20–181 · Read_stimulus.cpp 102–116</p>':'')+link('manifest.json'))
}
const quantity=t({bone:'New bone',woven:'Woven bone',lamellar:'Lamellar bone',fibrous:'Fibrous',stem:'Stem cells',cartilage:'Cartilage',marrow:'Marrow',new_bone:'New bone',residual_graft:'Residual graft',stem_cells:'Stem cells',soft_tissue:'Soft tissue',clot_or_marrow:'Clot or marrow',bone_implant_contact:'Bone–implant contact',bridge:'Bridge',granule:'Graft',empty:'Empty'},{bone:'Yeni kemik',woven:'Örgü kemik',lamellar:'Lamelli kemik',fibrous:'Fibröz doku',stem:'Kök hücre',cartilage:'Kıkırdak',marrow:'İlik',new_bone:'Yeni kemik',residual_graft:'Kalan greft',stem_cells:'Kök hücre',soft_tissue:'Yumuşak doku',clot_or_marrow:'Pıhtı veya ilik',bone_implant_contact:'Kemik–implant teması',bridge:'Köprüleşme',granule:'Greft',empty:'Boş'})
function referenceValue(v){
 if(v.unit==='count')return fmt(v.value)+(v.of?' / '+fmt(v.of):'')
 if(v.unit==='mm3'||v.unit==='percent')return copy.reading({mean:[v.value],sd:[v.sd]},0,v.unit==='percent')
 return fmt(v.value,1)+' '+(v.unit==='points'?t('points','puan'):html(v.unit))
}
function measurements(){
 const target=$('values')
 if(!target)return
 let text='',charts=new Map(),hasBand=false
 function add(label,times,values,region='',key='',r,band){
  // Keep different biopsy arms separate even in a shared-camera comparison.
  if(r&&region.endsWith('.core')&&new Set(currentRuns().map(v=>v.arms?.[region.split('.')[0]])).size>1)
   label+=' · '+html(copy.title(r))
  if(band?.quantity!==key)band=null
  if(band)hasBand=true
  if(!charts.has(label))charts.set(label,{region,key,rows:[]})
  charts.get(label).rows.push({times,values,band,r})
 }
 if(micro)for(const v of views){
  text+='<h3>'+html(runName(v.r))+' · '+dayText(v.region.days[v.f])+'</h3>'
  for(const k of visibleCodes()){
   const n=v.region.totals[v.f][k]
   text+=entry(html(types[k]),fmt(n)+' · '+fmt(n*v.region.pitch**3,1)+' mm³')
   add(types[k],v.region.days,v.region.totals.map(row=>row[k]))
  }
  text+=tileList(getSlab(v.r),spot).map(v=>link(v.file)).join(' ')
 }
 for(const r of currentRuns()){
  const a=records(r)
  if(!a)continue
  text+='<h3>'+html(runName(r))+'</h3>'
  for(const [id,region] of regionEntries(a.regions)){
   const times=region.days||a.days
   const count=[...new Set(Object.values(region.q).map(q=>q.n).filter(Boolean))]
   const heading=html(copy.region(id))
   text+=(dental?'<h4>'+heading+'</h4><small>':'<small>'+heading+' · ')+dayText(times[nearest(times,day)])+(count.length?' · n = '+count.join(' / '):'')+'</small>'
   for(const [k,q] of Object.entries(region.q)){
    const ts=q.days||times,i=nearest(ts,day),mean=q.mean?.[i]
    if(mean==null)continue
    const label=quantity[k]||t('Tissue','Doku')
    text+=entry(label,copy.reading(q,i,region.unit!=='mm3'))
    add(copy.region(id)+' · '+label,ts,q.mean,id,k,r,a.bands?.[id])
   }
  }
 }
 let plots=''
 for(const [label,{rows,region,key}] of charts){
  const refs=key==='bone'&&region==='callus'?slots.numbers.filter(n=>n.id.startsWith('E1.ref.')&&n.value!=null).map(n=>({day:90,low:n.value,high:n.value})):region?boxes(series,region,key,rows[0].r):[]
  const max=Math.max(1,...rows.flatMap(row=>row.values.concat(row.band?.hi||[])),...refs.map(v=>v.high))
  const duration=Math.max(end,...rows.map(row=>row.times.at(-1)))
  const X=x=>x*300/duration,Y=y=>82-y*78/max
  plots+=`<p>${label} · 0 – ${fmt(max,1)}</p><svg class="plot" data-duration="${duration}" viewBox="0 0 300 88" role="img" aria-label="${label}"><path d="M0 82H300" stroke="#92677a"/>
  ${rows.map(({times,band},i)=>{
   if(!band)return ''
   const points=side=>side.map((v,j)=>X(times[j]).toFixed(2)+','+Y(v).toFixed(2))
   return `<polygon points="${points(band.hi).concat(points(band.lo).reverse()).join(' ')}" fill="${['#ffc17c','#98eced','#ff91ba'][i%3]}" opacity=".18"/>`
  }).join('')}
  ${refs.map(v=>`<rect x="${X(v.day)-5}" y="${Y(v.high)}" width="10" height="${Math.max(2,Y(v.low)-Y(v.high))}" fill="#ccf9e6" opacity=".58"/>`).join('')}
  ${rows.map(({times,values},i)=>`<path d="${values.map((v,j)=>v==null?'':(j&&values[j-1]!=null?'L':'M')+X(times[j]).toFixed(2)+' '+Y(v).toFixed(2)).join('')}" fill="none" stroke="${['#ffc17c','#98eced','#ff91ba'][i%3]}" stroke-width="1.8" stroke-dasharray="${i?'4 3':'none'}"/>`).join('')}
  <path d="M${X(day)} 0V86" stroke="#fff"/></svg>`
 }
 const refs=slots.numbers.filter(n=>n.label&&n.value!=null&&(!n.runs?.length||n.runs.some(id=>currentRuns().some(r=>r.id===id))))
 target.innerHTML=`<p>${t('Mean ± SD where available. Select a curve to seek. Dashed lines show comparison runs.','Varsa ortalama ± SS. Güne gitmek için eğriyi seçin. Kesikli çizgiler karşılaştırma simülasyonlarıdır.')}</p>
 ${dental?'<p>'+t('Model runs, not predictions for a patient. Granules take up part of the room in the socket.','Bunlar model simülasyonu, bir hasta için tahmin değil. Granüller yuvanın bir kısmını kaplıyor.')+'</p>':''}
 ${link('series.json')}${text}<h3>${t('Through time','Zaman içinde')}</h3>
 ${hasBand?'<p>'+t('Shading shows the 5th to 95th percentiles as model parameters vary. The true uncertainty is larger.','Gölge, model parametreleri değiştiğinde 5. ve 95. yüzdelikler arasını gösterir. Gerçek belirsizlik daha büyüktür.')+'</p>':''}${plots}
 ${refs.length?link('numbers.json')+refs.map(v=>entry(html(copy.local(v,'label')||v.label),referenceValue(v))).join(''):''}`
 target.onclick=e=>{const svg=e.target.closest('svg');if(svg){const rect=svg.getBoundingClientRect();api.setDay(Math.round(+svg.dataset.duration*(e.clientX-rect.left)/rect.width))}}
}
const dialog=document.querySelector('dialog')
let modalKey,stop=false
function modal(title,body){
 pause();closeSheet()
 document.querySelector('.bar strong').textContent=title
 $('inside').innerHTML=body;modalKey=null
 if(!dialog.open)dialog.showModal()
}
on('close',()=>dialog.close())
dialog.onclose=()=>{stop=true;modalKey=null;$('inside').innerHTML=''}
async function locationPicker(){
 if(!slab)return
 const grid=getGrid(selected,'main'),p=spot.slice()
 const saved='sg-spots-'+slab.id
 let bookmarks=[]
 try{bookmarks=JSON.parse(localStorage.getItem(saved)||'[]')}catch{}
 let d=day,n=0,drag=false
 modal(t('Choose a spot','Bölge seç'),`<small>${t('Proximal ↑ · plate ← · click or use arrow keys','Proksimal ↑ · plak ← · tıkla veya ok tuşlarını kullan')}</small>
 <canvas id="map" tabindex="0" aria-label="${t('Section','Kesit')}"></canvas><output id="xyz"></output>
 ${slider('mapday',t('Day','Gün'),0,end,Math.round(day))}${slider('depth',t('Depth index','Derinlik indeksi'),0,slab.dims[0]-1,p[0])}
 <div class="flex">${btn('openSpot',t('Open here','Burayı aç'))}${btn('save',t('Bookmark','Kaydet'))}<a href="${goTo('viewer')}">3D ↗</a></div><div id="spots"></div>`)
 const map=$('map'),ctx=map.getContext('2d')
 let data
 function show(){
  const [x,y,z]=point(slab,p)
  $('xyz').textContent=[x,y,z].map(v=>fmt(v)).join(' · ')+' mm'
  if(!data||!grid)return
  const [,w,h]=grid.dims
  map.width=w*6;map.height=h*6
  for(let j=0;j<h;j++)for(let i=0;i<w;i++){
   const code=data[j*w+i]
   ctx.fillStyle=code===0?'#3c2434':palette[code]||'#1b0d18'
   ctx.fillRect((w-i-1)*6,(h-j-1)*6,6,6)
  }
  const {dims,start}=box(slab,p),q=point(slab,start),unit=6/grid.voxel_mm
  ctx.strokeStyle='#fff';ctx.lineWidth=3
  ctx.strokeRect(w*6-(q[1]-grid.origin_mm[1])*unit,h*6-(q[2]-grid.origin_mm[2])*unit,-unit*dims[1]*slab.site_mm,-unit*dims[2]*slab.site_mm)
 }
 async function refresh(){
  if(!grid){map.hidden=true;show();return}
  const id=++n
  const x=clamp(Math.floor((point(slab,p)[0]-grid.origin_mm[0])/grid.voxel_mm),0,grid.dims[0]-1)
  const layer=await job({grid,f:nearest(m.days,d),map:true,x})
  if(id===n&&map===$('map')){data=layer;show()}
 }
 function set(q){p.splice(0,3,...middle(slab,q));$('depth').value=p[0];$('depthOut').value=p[0];refresh()}
 function move(e){
  const r=map.getBoundingClientRect(),s=grid.voxel_mm
  for(const i of [1,2]){
   const a=i===1?(e.clientX-r.left)/r.width:(e.clientY-r.top)/r.height
   p[i]=clamp(Math.round(((1-a)*grid.dims[i]*s+grid.origin_mm[i]-slab.origin_mm[i])/slab.site_mm),0,slab.dims[i]-1)
  }
  show()
 }
 map.onpointerdown=e=>{drag=true;map.setPointerCapture(e.pointerId);move(e)}
 map.onpointermove=e=>{if(drag)move(e)}
 map.onpointerup=map.onpointercancel=()=>drag=false
 const open=()=>{dialog.close();day=d;changeSpot(p)}
 on('openSpot',open);map.ondblclick=open
 modalKey=e=>{
  if(e.target!==map)return
  const arrow={ArrowUp:[2,1],ArrowDown:[2,-1],ArrowLeft:[1,1],ArrowRight:[1,-1]}[e.key]
  if(e.key==='Enter')open()
  if(arrow){e.preventDefault();const [i,v]=arrow;p[i]=clamp(p[i]+v,0,slab.dims[i]-1);show()}
 }
 on('depth',v=>set([+v,p[1],p[2]]),'input')
 on('mapday',v=>{d=+v;$('mapdayOut').value=v;refresh()},'input')
 function list(){
  $('spots').innerHTML=keyNames.map((k,i)=>btn('key'+i,k)).join('')+bookmarks.map((b,i)=>`<div class="flex">${btn('mark'+i,point(slab,b).join(' · '))}${btn('delete'+i,t('Remove','Sil'))}</div>`).join('')
  keyNames.forEach((_,i)=>on('key'+i,()=>set(preset(slab,i))))
  bookmarks.forEach((b,i)=>{on('mark'+i,()=>set(b));on('delete'+i,()=>{bookmarks.splice(i,1);list()})})
  try{localStorage.setItem(saved,JSON.stringify(bookmarks))}catch{}
 }
 on('save',()=>{bookmarks.push(p.slice());list()})
 list();await refresh()
}
function inspect(v,s,focus=false){
 if(!s){$('tip').hidden=true;return}
 const inferred=s.code===2?(s.neighbours<=21?t('Possible osteoblast','Olası osteoblast'):t('Possible osteocyte','Olası osteosit')):types[s.code]
 $('tip').textContent=[runName(v.r),inferred,'#'+s.code,s.pos.map(x=>fmt(x,2)).join(', ')+' mm',t('Since ','Başlangıç ')+fmt(s.since),t('Before ','Önce ')+(types[s.prev]||'—'),s.neighbours+'/26',metric==='distance'?fmt(s.distance,3)+' mm':''].filter(Boolean).join(' · ')
 $('tip').hidden=false
 if(focus){selectedSite={v,s};draw()}
}
function slice(){
 const v=views[0];if(!v?.region)return
 const {region:r}=v,[nx,ny,nz]=r.dims
 let axis=0,at=Math.floor(nx/2),sort='s',asc=1
 modal(t('Slice & table','Kesit ve tablo'),`<small>${v.region.pitch} mm · ${dayText(record)}</small>
 ${options('axis',t('Plane','Düzlem'),[[0,'Frontal'],[1,t('Sagittal','Sagital')],[2,t('Transverse','Enine')]],axis)}
 ${slider('level',t('Position','Konum'),0,nx-1,at)}
 <canvas id="slice" tabindex="0" aria-label="${t('Lattice slice','Kafes kesiti')}"></canvas>
 <output id="under"></output><div id="table" class="scroll"></div>`)
 const img=$('slice'),ctx=img.getContext('2d')
 function index(x,y){
  const a=axis===0?[at,ny-1-x,nz-1-y]:axis===1?[x,at,nz-1-y]:[x,ny-1-y,at]
  return a[0]+nx*(a[1]+ny*a[2])
 }
 function paintSlice(){
  const w=axis?nx:ny,h=axis===2?ny:nz
  img.width=w*14;img.height=h*14;img.style.width='min(100%,'+w/h*44+'svh)'
  for(let y=0;y<h;y++)for(let x=0;x<w;x++){
   const k=r.records[v.f*r.N+index(x,y)]
   ctx.fillStyle=palette[k]||'#000';ctx.fillRect(14*x,14*y,13,13)
  }
  img.onclick=e=>{
   const i=index(Math.floor(e.offsetX*w/img.clientWidth),Math.floor(e.offsetY*h/img.clientHeight))
   const s=v.sites.find(s=>s.s===i)
   $('under').textContent=types[r.records[v.f*r.N+i]]||'—'
   if(s){dialog.close();inspect(v,s,true)}
  }
 }
 function level(q){at=+q;$('level').value=at;$('levelOut').value=q;paintSlice()}
 on('axis',q=>{axis=+q;$('level').max=r.dims[axis]-1;level(Math.floor(r.dims[axis]/2))},'change')
 on('level',level,'input')
 modalKey=e=>{if(e.target===img&&['ArrowUp','ArrowDown'].includes(e.key)){e.preventDefault();level(clamp(at+(e.key==='ArrowUp'?1:-1),0,r.dims[axis]-1))}}
 const columns={code:t('Type','Tür'),0:'x',1:'y',2:'z',since:t('Since','Başlangıç'),prev:t('Before','Önce')}
 function table(){
  const val=s=>s[sort]??s.pos[sort]
  const records=v.sites.slice().sort((a,b)=>asc*(val(a)-val(b)))
  let start=0
  $('table').innerHTML='<table><thead><tr>'+Object.entries(columns).map(([id,k])=>'<th><button data-sort="'+id+'">'+k+'</button></th>').join('')+'</tr></thead><tbody></tbody></table><div class="flex">'+btn('earlier','‹')+'<output id="page"></output>'+btn('later','›')+'</div>'
  function rows(){
   $('page').value=(start+1)+' – '+Math.min(start+32,records.length)+' / '+records.length
   $('table').querySelector('tbody').innerHTML=records.slice(start,start+32).map((s,i)=>`<tr tabindex="0" data-row="${start+i}">${[...s.pos.map(x=>fmt(x,2)),html(types[s.code]),fmt(s.since),html(types[s.prev]||'—')].map(k=>'<td>'+k+'</td>').join('')}</tr>`).join('')
   $('table').scrollTop=0
  }
  on('earlier',()=>{start=Math.max(0,start-32);rows()})
  on('later',()=>{if(start+32<records.length)start+=32;rows()})
  $('table').onclick=e=>{
   const row=e.target.closest('tr[data-row]')
   if(row){dialog.close();inspect(v,records[row.dataset.row],true)}
   if(e.target.dataset.sort){const id=e.target.dataset.sort;asc=id===sort?-asc:1;sort=id;table()}
  }
  $('table').onkeydown=e=>{if(e.key==='Enter'&&e.target.tagName==='TR')e.target.click()}
  rows()
 }
 table();paintSlice()
}
function capture(){
 if(!engine)return
 modal(t('Frame','Kare'),'<div class="flex">'+btn('again',t('Capture','Kaydet'))+btn('copy',t('Copy','Kopyala'))+'</div><div id="still"></div>'+options('interval',t('Days between frames','Kareler arası gün'),[10,30,60].map(x=>[x,x]),30)+'<div class="flex">'+btn('film',t('Film strip','Film şeridi'))+btn('stop',t('Stop','Durdur'))+'</div><div id="strip"></div>')
 const image=(w=1280)=>{
  const c=document.createElement('canvas');c.width=w;c.height=w*canvas.height/canvas.width+54
  const ctx=c.getContext('2d');ctx.fillStyle='#261222';ctx.fillRect(0,0,w,c.height);ctx.drawImage(canvas,0,0,w,c.height-54)
  ctx.fillStyle='#ffeedd';ctx.font='18px Geologica';ctx.fillText(dayText(record)+' · '+currentRuns().map(runName).join(' / '),14,c.height-23,w-28)
  return c
 }
 function save(dest,w){
  const a=document.createElement('a');a.href=image(w).toDataURL();a.download=route+'-'+record+'.png'
  a.innerHTML='<img alt="'+dayText(record)+'" src="'+a.href+'">';$(dest).append(a)
 }
 on('again',()=>{$('still').replaceChildren();save('still')});$('again').click()
 if(!navigator.clipboard?.write||!window.ClipboardItem)$('copy').hidden=true
 else on('copy',()=>image().toBlob(blob=>navigator.clipboard.write([new ClipboardItem({'image/png':blob})]).catch(()=>{$('copy').hidden=true})))
 on('stop',()=>stop=true)
 on('film',async()=>{
  const delta=+$('interval').value,old=day
  stop=false;$('film').disabled=true;$('strip').replaceChildren()
  for(let i=0;i<end+delta&&!stop;i+=delta){
   api.setDay(Math.min(end,i))
   while(!api.ready&&!stop&&!api.error)await new Promise(resolve=>setTimeout(resolve,35))
   if(stop||api.error)break
   save('strip',480)
  }
  api.setDay(old);if($('film'))$('film').disabled=false
 })
}
function magnify(z){zoom=clamp(zoom*z,.32,18);draw()}
function move(x,y){const units=2/(views[0]?.cam?.scale[1]||1)/canvas.clientHeight;pan[0]+=x*units;pan[1]-=y*units;draw()}
function pick(e,focus=false){
 if(!micro||!engine)return
 const {left,top}=canvas.getBoundingClientRect(),x=e.clientX-left,y=e.clientY-top
 const v=views[Math.floor(x*views.length/canvas.clientWidth)]
 if(!v?.cam)return
 let best=null,z=-Infinity
 const radius=Math.max(5,v.region.pitch*v.cam.scale[1]*canvas.clientHeight*.25)
 for(const site of v.sites){
  if(hidden.has(site.code))continue
  const p=screen(v,site.display)
  if(p[2]>z&&Math.hypot(x-p[0],y-p[1])<radius){best=site;z=p[2]}
 }
 if(!selectedSite||focus)inspect(v,best,focus)
 if(focus&&!best){selectedSite=null;draw()}
}
const pointers=new Map()
let distance=0,moved=0
canvas.onpointerdown=e=>{canvas.setPointerCapture(e.pointerId);pointers.set(e.pointerId,e);moved=0;distance=0}
canvas.onpointermove=e=>{
 const last=pointers.get(e.pointerId)
 if(!last){if(!e.buttons)pick(e);return}
 const dx=e.clientX-last.clientX,dy=e.clientY-last.clientY
 pointers.set(e.pointerId,e);moved+=Math.abs(dx)+Math.abs(dy)
 if(pointers.size===2){
  const [a,b]=pointers.values(),r=Math.hypot(a.clientX-b.clientX,a.clientY-b.clientY)
  if(distance&&r)magnify(r/distance)
  distance=r;move(dx/2,dy/2)
 }else if(e.buttons===2||e.shiftKey)move(dx,dy)
 else{yaw-=dx*.009;pitch+=dy*.009;draw()}
}
canvas.onpointerup=e=>{pointers.delete(e.pointerId);if(moved<6)pick(e,true)}
canvas.onpointercancel=e=>pointers.delete(e.pointerId)
canvas.onpointerleave=()=>{if(!selectedSite)$('tip').hidden=true}
canvas.ondblclick=()=>{if(selectedSite){center=selectedSite.s.display;pan=[0,0];magnify(1.7)}}
canvas.oncontextmenu=e=>e.preventDefault()
canvas.onwheel=e=>{e.preventDefault();magnify(Math.exp(-.0015*e.deltaY))}
on('time',v=>api.setDay(Math.round(+v)),'input')
on('back',()=>api.setDay(Math.round(day)-1));on('next',()=>api.setDay(Math.round(day)+1))
on('play',()=>{
 if(!ready)return
 if(playing){pause();return}
 if(day>=end)setDay(0)
 playing=true;$('play').textContent='Ⅱ';$('play').ariaLabel=t('Pause','Duraklat');last=performance.now();requestAnimationFrame(tick)
})
on('full',()=>{if(!document.fullscreenEnabled)return;if(document.fullscreenElement)document.exitFullscreen();else document.documentElement.requestFullscreen().catch(()=>{})})
$('full').hidden=!document.fullscreenEnabled
on('locale',()=>{try{localStorage.setItem('sg-language',$('locale').lang)}catch{}})
addEventListener('keydown',e=>{
 if(dialog.open){modalKey?.(e);return}
 if(e.key==='Escape'){closeSheet();$('tip').hidden=true;selectedSite=null;draw();return}
 if(!ready||e.ctrlKey||e.metaKey||e.altKey||e.target.closest('select,button,input,textarea'))return
 const k=e.key.toLowerCase()
 if(k===' ')$('play').click()
 else if(k==='f')$('full').click()
 else if(['arrowleft','arrowright'].includes(k))api.setDay(Math.round(day)+(k==='arrowleft'?-1:1)*(e.shiftKey?10:1))
 else if(['w','a','s','d'].includes(k)){
  const x=(k==='d')-(k==='a'),y=(k==='s')-(k==='w')
  if(e.shiftKey)move(24*x,24*y)
  else{yaw-=.15*x;pitch+=.15*y;draw()}
 }else if(['+','=','-'].includes(k))magnify(k==='-'?.8:1.25)
 else if(micro&&/^[1-4]$/.test(k))changeSpot(preset(slab,+k-1))
 else if(micro&&k==='enter'&&selectedSite)canvas.ondblclick()
 else return
 e.preventDefault()
})
document.addEventListener('visibilitychange',()=>{if(document.hidden)pause();else draw()})
addEventListener('resize',draw)
canvas.onwebglcontextlost=e=>{e.preventDefault();pause();engine=null;$('preview').hidden=false;tab('numbers');request()}
canvas.onwebglcontextrestored=()=>{engine=renderer(canvas,gl);if(foam)engine.mineral(foam);reload()}
init().catch(fail)
