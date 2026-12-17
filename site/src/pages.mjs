import {chapters} from './chapters.mjs'
import {cases,socketSection} from './socket.js'
import {readFileSync, writeFileSync} from 'node:fs'
import {packSection,sectionKey} from './cut.js'
import {gzipSync,gunzipSync} from 'node:zlib'
import {createSection,detail,software} from './section.js'

const file = name => readFileSync('site/data/tibia/'+name)
const m=JSON.parse(file('manifest.json'))
const g=m.grids.find(g=>g.id===m.runs.find(r=>r.role==='main')?.grids.main) || m.grids.find(g=>m.first_view.includes(g.file))
const raw=gunzipSync(file(g.file))
const turnover=raw.includes(3)
const share=typeof g.bone_share==='string'?g.bone_share:g.bone_share?.file
const sockets=name=>readFileSync('site/data/sockets/'+name)
const sm=JSON.parse(sockets('manifest.json'))
const socketSeries=JSON.parse(sockets('series.json'))
const frameDay=sm.days.at(-1)
const finalPercent=[],socketKey=new Set()
const ranges=['32','33'].flatMap(socket=>cases(sm,socket).flatMap(({run})=>{
 const series=socketSeries.runs[run.id],band=series.bands?.[socket+'.whole']
 if(band?.quantity!=='new_bone')return []
 const i=series.days.length-1
 return band.lo[i]==null||band.hi[i]==null?[]:[{socket,arm:run.arms[socket],lo:band.lo[i],hi:band.hi[i]}]
}))
for(const [i,{grid,run}] of cases(sm,'33').entries()){
  const row=socketSeries.runs[run.id]
  const index=row.days.reduce((a,d,i)=>Math.abs(d-frameDay)<Math.abs(row.days[a]-frameDay)?i:a,0)
  finalPercent.push(row.regions['33.whole']?.q.new_bone?.mean?.[index])
  const draw=socketSection(grid,gunzipSync(sockets(grid.file)))
  writeFileSync('design/work/'+(i?'graft':'empty')+'.raw',draw(grid.frames-1,socketKey))
}
const shares=share?gunzipSync(file(share)):null
writeFileSync('site/assets/cut.gz',gzipSync(packSection(raw,g,shares),{level:9}))
const r=createSection(raw,g,5,shares), shade=software(r,detail())
for(const [name,i] of [['start',0],['end',m.days.length-1]]){
  const a=r.integrate(i)
  writeFileSync('design/work/'+name+'.raw',shade(a,a,0))
}

const arrow='<svg viewBox="0 0 24 24" width="24" height="24" fill="none" stroke="currentColor" stroke-width="1.6" aria-hidden="true"><path d="M12 2v19m-8-8 8 8 8-8"/></svg>'
const refs=readFileSync('site/src/references.html','utf8')
for(const tr of [false,true]){
const t=(a,b)=>tr?b:a,lang=t('en','tr'),root=t('','../')
const title=t('How does bone heal?', 'Kemik nasıl iyileşir?')
const steps=[
 ['Cells move, divide, change type and die.','Hücreler göç eder, bölünür, farklılaşır ve ölür.'],
 ['They make bone, cartilage or fibrous tissue.','Kemik, kıkırdak ya da fibröz doku üretirler.'],
 ['The mix of tissues sets the local stiffness.','Her bölgenin sertliği doku karışımına bağlıdır.'],
 ['Every three days, CalculiX computes how the load deforms the tissue.','CalculiX üç günde bir yük altında dokunun ne kadar şekil değiştirdiğini hesaplar.'],
 ['Each region has its own strain and pressure.','Her bölgede gerinim ve basınç farklıdır.'],
 ['These signals guide what stem cells become. The next day starts with those cells.','Bu iki sinyal kök hücrelerin neye dönüşeceğini belirler. Ertesi gün döngü bu hücrelerle başlar.']
]
const legend=[['Stem cells','Kök hücre'],['Woven bone','Örgü kemik'],['Lamellar bone','Lamelli kemik'],['Cartilage','Kıkırdak'],['Fibrous tissue','Fibröz doku'],['Marrow','İlik'],['Graft','Greft']]
const viewers=[['viewer','Whole callus','Kalusun tamamı'],['cells','Individual cells','Tek tek hücreler'],['dental','Tooth sockets','Diş yuvaları']]
const links=`<a href="#model">${t('The model','Model')}</a><a href="#run">${t('Viewers','Görüntüleyiciler')}</a><a href="#about">${t('About','Hakkında')}</a>`
const request=t('Request a run','Simülasyon iste')
const nav=t('Menu','Menü')
const html=`<!doctype html>
<html lang="${lang}">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>SilicoGraft — ${title}</title>
<meta name="description" content="${t('Explore an open simulation of bone healing in a sheep tibia and two human tooth sockets.','Koyun kaval kemiği ve insanda iki diş yuvası üzerinden kemik iyileşmesini inceleyin.')}">
<link rel="alternate" hreflang="en" href="${root}index.html">
<link rel="alternate" hreflang="tr" href="${root}tr/index.html">
<link rel="icon" href="${root}assets/icon.webp">
<link rel="preload" href="${root}assets/fonts/BricolageGrotesque.woff2" as="font" crossorigin>
<link rel="preload" href="${root}assets/fonts/Geologica.woff2" as="font" crossorigin>
<link rel="stylesheet" href="${root}styles.css">
<script defer src="${root}js/landing.js"></script>
</head>
<body id="top" data-cut="${sectionKey(m,g)}">
<a class="skip" href="#model">${t('Skip the animation','Animasyonu geç')}</a>
<header>
 <a class="word" href="#top">SilicoGraft</a>
 <nav>${links}</nav>
 <div class="actions">
  <div class="language"><a lang="en" href="${root}index.html" ${tr?'':'aria-current="page"'}>EN</a><span>/</span><a lang="tr" href="${root}tr/index.html" ${tr?'aria-current="page"':''}>TR</a></div>
  <a class="request" href="#request">${request}${arrow}</a>
  <details><summary aria-label="${nav}"><svg viewBox="0 0 26 16" width="26" height="16" stroke="currentColor" stroke-width="1.6"><path d="M0 3h26M0 13h26"/></svg></summary>
   <div>${links}<a href="#request">${request}</a></div>
  </details>
 </div>
</header>
<main>
<div id="story">
 <div class="stage">
  <section class="intro">
   <div class="environment"></div>
   <div class="opening">
    <h1>${t('How does<br>bone heal?','Kemik nasıl<br>iyileşir?')}</h1>
    <p>${t('SilicoGraft simulates bone healing, one cell and one day at a time.','SilicoGraft ile kemiğin nasıl iyileştiğini hücre hücre, gün gün izleyin.')}</p>
    <a class="cue" href="#tibia"><span>${arrow}</span>${t('Scroll through a year','Bir yılı görmek için kaydır')}</a>
   </div>
   <figure class="mark">
    <img alt="${t('An S-shaped bone with an amber scaffold across its gap.','S biçimindeki kemiğin iki ucunu birleştiren kehribar renkli iskele.')}" width="1000" height="1600" fetchpriority="high" src="${root}assets/symbol.webp">
    <figcaption>${t('Porous scaffold · Illustration','Gözenekli iskele · Temsili çizim')}</figcaption>
   </figure>
   <canvas class="light" aria-hidden="true"></canvas>
   ${['relief','pores','mineral','throat','sinter'].map(name=>'<img hidden alt="" data-src="'+root+'assets/'+name+'.webp">').join('')}
  </section>
  <section class="run" id="tibia">
   <div class="window"><div class="specimen">
    <img loading="lazy" src="${root}assets/section.webp" width="500" height="950" alt="${t('Final simulated section of the tibia with the plate on the left.','Simülasyonun son gününde kaval kemiğinin kesiti. Plak solda.')}">
    <img class="initial" loading="lazy" src="${root}assets/start.webp" width="500" height="950" alt="">
    <canvas aria-label="${t('Simulated tissue in a half-section of the tibia. Plate on the left.','Kaval kemiğinin yarım kesitinde doku simülasyonu. Plak solda.')}" role="img"></canvas>
    <div class="measure" aria-hidden="true"><span>30 mm</span></div>
   </div></div>
   <div class="info">
    <h2>${t('A gap in the tibia','Kaval kemiğinde bir boşluk')}</h2>
    <p>${t('A steel plate holds the ends of a sheep’s shinbone 30 mm apart. There’s no graft.','Çelik plak, koyunun kaval kemiğinde 30 mm’lik bir boşluğu açık tutuyor. Greft yok.')}</p>
    <div class="live" hidden>
     <div class="readout"><div class="day">${t('Day ','')}<b></b>${t('','. gün')}</div>
<div class="volume" id="amount">${t('New bone','Yeni kemik')} <strong></strong></div></div>
     <input type="range" aria-label="${t('Simulation day','Simülasyon günü')}" aria-describedby="amount" min="0" value="0">
     <ul>${legend.map(([a,b],i)=>`<li hidden data-code="${i+1}">${t(a,b)}</li>`).join('')}</ul>
     <small>${t('Stem cells are shown transparent.','Kök hücreler saydam gösteriliyor.')}</small>
     <button type="button" popovertarget="reading">${t('How to read this','Nasıl okunur')}</button>
     <aside popover id="reading">
      <button type="button" popovertarget="reading" popovertargetaction="hide">${t('Close','Kapat')}</button>
      <p><span id="sample" hidden>${t('Sample run.','Örnek simülasyon.')}</span> ${t('The section shows one run. We blend the saved sections between dates. The volume is the mean of three runs for the whole callus on that day.','Kesit tek bir simülasyondan. Ara günlerde iki kayıt arasında geçiş görüyorsunuz. Hacim, o gün tüm kalus için üç simülasyonun ortalamasıdır.')}</p>
      <p class="porosity">${share?t('Bone voxels are drawn porous to match their counts of bone sites.','Kemik vokselleri, içlerindeki kemik noktalarının oranına göre gözenekli çizildi.'):t('Bone voxels are drawn porous to approximate the bone-site count. We use the same estimated fraction throughout this sample.','Kemik vokselleri, kemik noktalarının oranını yaklaşık olarak yansıtmak için gözenekli çizildi. Bu örnekte her yerde aynı tahmini oranı kullandık.')}</p>
      <p>${t('The plate is on the left. The shaft extensions, marrow inside the shafts and detail finer than 0.4 mm are illustrations.','Plak solda. Kemiğin uzatılan uçları, içlerindeki ilik ve 0,4 mm’den küçük ayrıntılar temsili çizimdir.')}</p>
     </aside>
    </div>
    <p class="pending">${t('Loading the first day…','İlk gün yükleniyor…')}</p>
    <p class="still">${t('Final section. Stem cells are shown transparent. The shaft extensions, marrow and fine texture are illustrated.','Son günün kesiti. Kök hücreler saydam gösteriliyor. Kemiğin uzatılan uçları, içlerindeki ilik ve ince ayrıntılar temsili çizimdir.')}</p>
   </div>
  </section>
 </div>
</div>
${chapters({steps,t,tr,finalPercent,ranges,legend,socketKey,root,arrow,turnover,viewers,id:g.run,numbers:JSON.parse(file('numbers.json')).numbers})}
 <section id="request">
 <h2>${request}</h2><p>${t('It’s free.','Ücretsizdir.')}</p>
 <form data-endpoint="https://formsubmit.co/ajax/melih6775@gmail.com" action="https://formsubmit.co/melih6775@gmail.com" method="post">
  <input type="hidden" name="_subject" value="SilicoGraft run request">
  <input type="hidden" name="_template" value="table">
  <input type="hidden" name="_next" value="https://melihmarangoz.github.io/silicograft/${t('','tr/')}#request">
  <input type="text" name="_honey" hidden tabindex="-1" autocomplete="off" aria-hidden="true">
  <label>${t('Name','Ad soyad')}<input name="name" autocomplete="name" required></label>
  <label>${t('Email','E-posta')}<input type="email" name="email" autocomplete="email" required></label>
  <label>${t('Institution','Kurum')}<input name="institution" autocomplete="organization"></label>
  <label>Model<select name="model"><option value="long-bone">${t('Long bone, sheep tibia','Uzun kemik, koyun kaval kemiği')}</option><option value="dental">${t('Dental implant with β-TCP','β-TCP ile diş implantı')}</option><option value="custom">${t('Custom model','Özel model')}</option></select></label>
  <label>${t('What should change?','Neyi değiştirelim?')}<textarea name="change" placeholder="${t('Load, defect size, graft or run length','Yük, boşluğun boyutu, greft ya da süre')}" required></textarea></label>
  <button type="submit">${t('Send request','İsteği gönder')}</button><output aria-live="polite"></output>
 </form>
 </section>
 <section id="about">
 <h2>Melih Marangoz</h2>
 <p>${t('I am a biomedical engineering student at İzmir Katip Çelebi University in İzmir, Türkiye. I build computer models of bone healing and work on dental graft materials.','İzmir Kâtip Çelebi Üniversitesinde biyomedikal mühendisliği öğrencisiyim. Kemik iyileşmesini bilgisayarda modelliyor, diş hekimliğinde kullanılan greft malzemeleri üzerine çalışıyorum.')}</p>
 <p>${t('SilicoGraft began as my one-person course project, a port of an Abaqus model to open tools.','SilicoGraft, bir Abaqus modelini açık kaynaklı araçlara taşıdığım bireysel bir ders projesi olarak başladı.')}</p>
 <a href="https://github.com/melihmarangoz">GitHub</a> &nbsp; <a href="mailto:melih6775@gmail.com">melih6775@gmail.com</a>
 </section>
 <footer id="references"><details><summary><h2>${t('References','Kaynaklar')}</h2></summary>
 <ol>${refs}</ol></details>
 <p>${t('SilicoGraft runs on CalculiX and builds on Camille Perier-Metz’s','SilicoGraft, CalculiX ile çalışır ve Camille Perier-Metz’in')} <a href="https://github.com/camille-PM/mechanobio_bone_2">mechanobio_bone_2</a>${t('.',' kodunu temel alır.')}</p>
 <p>${t("SilicoGraft's own code is released under the GNU AGPL-3.0; the files from mechanobio_bone_2 keep their Apache-2.0 licence.",'SilicoGraft’ın kendi kodu GNU AGPL-3.0 lisansıyla yayımlanır. mechanobio_bone_2 kaynaklı dosyalar Apache-2.0 lisansını korur.')}</p>
 © 2026 Melih Marangoz</footer>
</div>
</main>
</body>
</html>`
writeFileSync('site/'+t('','tr/')+'index.html',html)
}
