import {comparison} from './chart.js'
export function chapters({steps,t,tr,finalPercent,ranges,legend,socketKey,root,arrow,turnover,numbers,id,viewers}){
  const labels=[
    ['Cells','Hücreler'],['Tissue','Doku'],['Stiffness','Sertlik'],['Mechanics','Mekanik'],['Signals','Sinyaller'],['Cell fate','Hücre kaderi']
  ]
  function percent(v){
    if(v==null)return ''
    const n=new Intl.NumberFormat(t('en','tr'),{maximumFractionDigits:0}).format(v)
    return t(n+'%','%'+n)
  }
  const details=t('Details','Ayrıntılar')
  const note=t('Illustration · Deformation exaggerated','Temsili çizim · Şekil değişimi abartılı')
  const img=(name,alt='')=>`<img loading="lazy" src="${root}assets/${name}.webp" alt="${alt}">`
  return `
<section id="model" class="sequence">
 <div class="scene">
  <h2>${t('How cells shape the next day','Hücreler yarını nasıl şekillendirir?')}</h2>
  <div class="path">
   <ol>${steps.map(([a,b],i)=>`<li><button type="button" data-step="${i}"><span>${i+1}</span>${t(...labels[i])}</button><p>${t(a,b)}</p></li>`).join('')}</ol>
   <button type="button" data-step="6" class="turn">↻ &nbsp;${t('Bone turnover','Kemik döngüsü')}</button>
  </div>
  <div class="slide">
   <div class="optics">
    <div class="slide-still">${img('woven')}${img('stem')}${img('builder')}</div>
    <canvas role="img" aria-label="${t('Magnified tissue beside the plate. A stem cell becomes a bone-forming osteoblast.','Plak yanındaki doku büyütülmüş olarak görülüyor. Bir kök hücre kemik yapan osteoblasta dönüşüyor.')}"></canvas>
   </div>
   <span class="cycle-day"></span><span class="annotation"></span>
  </div>
  <div class="explain">
   <div class="sentences" aria-live="polite"></div>
   <p class="renew"><span id="turnover"${turnover?'':' hidden'}>${t('Woven bone slowly turns into lamellar bone and marrow.','Örgü kemik zamanla lamelli kemiğe ve iliğe dönüşür.')}</span><span id="coming" ${turnover?'hidden':''}>${t('Coming next, lamellar bone and marrow replace woven bone.','Yakında örgü kemiğin yerini lamelli kemik ve ilik alacak.')}</span>
    <span class="signal">${t('In the tooth sockets, osteoclasts also remove bone: RANKL triggers them, OPG holds them back.','Diş yuvalarında osteoklastlar kemiği de yıkar. RANKL onları tetikler, OPG frenler.')}</span></p>
  </div>
  <div class="notes"><small>${note}</small><button type="button" popovertarget="technical">${details}</button></div>
  <aside popover id="technical" class="reader">
   <button type="button" popovertarget="technical" popovertargetaction="hide">${t('Close','Kapat')}</button>
   <p>${t('One loop is one day in the tibia and about two days in the tooth sockets. Mesenchymal stem cells move on a 0.1 mm lattice. Osteoblasts make bone, chondrocytes make cartilage and fibroblasts make fibrous tissue. The rest is granulation tissue.','Bir döngü kaval kemiğinde bir gün, diş yuvalarında yaklaşık iki gündür. Mezenkimal kök hücreler 0,1 mm aralıklı bir kafeste hareket eder. Osteoblastlar kemik, kondrositler kıkırdak, fibroblastlar fibröz doku üretir. Geri kalan kısım granülasyon dokusudur.')}</p>
   <p>${t('Each finite element uses a mixture of the local tissues averaged over ten days. Stiffness in MPa ranges from granulation tissue (0.2) through fibrous tissue (2) and cartilage (10) to bone (17,000).','Her sonlu elemanın sertliği, son on günün ortalama doku karışımına göre hesaplanır. Granülasyon dokusunun sertliği 0,2 MPa, fibröz dokunun 2 MPa, kıkırdağın 10 MPa ve kemiğin 17.000 MPa’dır.')}</p>
   <p>${t('Every three days CalculiX solves a linear elastic model with quadratic tetrahedra. The tibia carries 823 N axially and about 9.8 N·m in bending. The maps illustrate minimum principal strain and hydrostatic pressure.','CalculiX üç günde bir ikinci dereceden dört yüzlü elemanlarla doğrusal elastik modeli çözer. Kaval kemiğine eksenel olarak 823 N kuvvet ve yaklaşık 9,8 N·m eğilme momenti uygulanır. Haritalar en küçük asal gerinimi ve hidrostatik basıncı temsil eder.')}</p>
   <p>${t('Under the Claes–Heigele type rule, low signals favour osteoblasts. Higher signals favour chondrocytes or fibroblasts. In the tibia, woven bone starts to mature after three weeks. Four fifths of it become lamellar bone and one fifth becomes marrow. The values were learned in dog tooth sockets, not in sheep. In the tooth sockets RANKL also promotes osteoclasts on bone surfaces, and OPG from osteoblasts blocks RANKL. The tibia run has no osteoclasts.','Claes–Heigele tipi kurala göre düşük sinyaller osteoblast, daha yüksek sinyaller kondrosit veya fibroblast oluşumunu destekler. Kaval kemiğinde örgü kemik üç hafta sonra olgunlaşmaya başlar. Beşte dördü lamelli kemiğe, beşte biri iliğe dönüşür. Bu değerler koyundan değil, köpek diş yuvalarından öğrenildi. Diş yuvalarında RANKL ayrıca kemik yüzeyinde osteoklast oluşumunu destekler. Osteoblastların ürettiği OPG ise RANKL’yi engeller. Kaval kemiği simülasyonunda osteoklast yok.')}</p>
  </aside>
  ${['field','pit','layers','clast'].map(name=>`<img hidden data-slide="${root}assets/${name}.webp" alt="">`).join('')}
 </div>
</section>
<section id="sockets" class="sequence">
 <div class="scene">
  <h2>${t('The same socket, with and without a graft','Aynı diş yuvası, greftli ve greftsiz')}</h2>
  <div class="dental-copy">
   <p>${t('In one anonymised lower jaw, we follow sockets 32 and 33 for about six months. Compare each empty socket with the same one filled with β-TCP granules.','Kimlik bilgileri çıkarılmış bir alt çenede 32 ve 33 numaralı dişlerin yuvalarını yaklaşık altı ay izliyoruz. Her yuvayı boşken ve β-TCP granülleriyle doluyken karşılaştırın.')}</p>
   <div class="choose">${t('Socket','Diş yuvası')} <button data-tooth="32">32</button><button data-tooth="33" aria-pressed="true">33</button></div>
   <ul class="socket-key">${[2,3,6,7].map(code=>`<li data-code="${code}"${socketKey.has(code)?'':' hidden'}>${code===7?'β-TCP':t(...legend[code-1])}</li>`).join('')}</ul>
  </div>
  <div class="dental-picture">
   <div class="jaw">${img('mandible',t('Lower jaw and remaining teeth','Alt çene ve kalan dişler'))}<i></i></div>
   <div class="pair">${[t('Empty','Boş'),'β-TCP'].map((label,i)=>`<div><span>${label}</span><div class="socket">${img(i?'graft':'empty')}<canvas aria-label="${label}" role="img"></canvas></div><strong><noscript>${percent(finalPercent[i])}</noscript></strong><small>${t('New bone','Yeni kemik')}</small></div>`).join('')}</div>
  </div>
  <div class="dental-readout">
   <button type="button" class="enter-socket">${arrow}${t('Follow healing','İyileşmeyi izle')}</button>
   <span class="pair-loading">${t('Loading sections…','Kesitler yükleniyor…')}</span>
   <div class="readout"><div class="day"></div><button popovertarget="uncertainty">${details}</button></div>
   <input type="range" min="0" value="0" step="1" aria-label="${t('Socket healing day','Diş yuvasında iyileşme günü')}">
   <small>${t('Model runs, not predictions for a patient. Granules take up part of the room in the socket.','Bunlar model simülasyonu, bir hasta için tahmin değil. Granüller yuvanın bir kısmını kaplıyor.')}</small>
  </div>
  <aside popover class="reader" id="uncertainty">
   <button popovertarget="uncertainty" popovertargetaction="hide">${t('Close','Kapat')}</button>
   <p>${t('Ivory is woven bone, pale blue is lamellar bone, red is marrow and amber is β-TCP.','Fildişi örgü kemiği, açık mavi lamelli kemiği, kırmızı iliği, kehribar β-TCP’yi gösterir.')}</p>
   <p>${t('The model uses values from published animal and human studies. These curves are not calibrated predictions.','Model, yayımlanmış hayvan ve insan çalışmalarından alınan değerleri kullanır. Bu eğriler kalibre edilmiş tahminler değildir.')}</p>
   ${ranges.length?`<p>${t('New bone at six months, 5th to 95th percentile as model parameters vary.','Altıncı ayda yeni kemik. Model parametreleri değiştiğinde 5. ve 95. yüzdelikler arasındaki aralık.')}</p>
   ${ranges.map(r=>`<div>${r.socket} · ${r.arm==='empty'?t('Empty','Boş'):'β-TCP'} &nbsp; ${percent(r.lo)} – ${percent(r.hi)}</div>`).join('')}
   <p>${t('The true uncertainty is larger.','Gerçek belirsizlik daha büyüktür.')}</p>`:''}
   <p>${t('This is not a ranking of treatments.','Bu, tedavilerin sıralaması değildir.')}</p>
  </aside>
  <div class="caution"><p>${t('We also model a bridge and implants. Bite load on the teeth or on a bridge above the sockets does not change healing in the model. A bridge pressed into the sockets does: less bone forms and fibrous tissue takes its place.','Köprü ve implantları da modelliyoruz. Modelde dişlere ya da yuvalara değmeyen köprüye binen ısırma yükü iyileşmeyi değiştirmiyor. Yuvalara bastıran bir köprü ise değiştiriyor. Daha az kemik oluşuyor, yerini fibröz doku alıyor.')}</p>
  <small>${t('This is research, not medical advice.','Bu bir araştırmadır. Tıbbi tavsiye içermez.')}</small></div>
  <noscript>${t('Socket 33 · Model runs, not predictions for a patient. Granules take up part of the room in the socket.','33 numaralı yuva · Bunlar model simülasyonu, bir hasta için tahmin değil. Granüller yuvanın bir kısmını kaplıyor.')} <button popovertarget="uncertainty">${details}</button></noscript>
 </div>
</section>
<div class="chapters">
 <section id="sheep">
  <div><h2>${t('How much new bone?','Ne kadar yeni kemik oluştu?')}</h2>
  <p>${t('Bone in the callus at three months.','Üçüncü ayda kalustaki kemik hacmi.')}</p>
  <a href="#perier-metz2022">Perier-Metz et al. (2022), Fig. 4a</a></div>
  <div class="chart">${comparison(numbers,id,tr)}</div>
 </section>
 <section id="run"><h2>${t('Open a run yourself','Simülasyonu kendin incele')}</h2>
 <div class="instruments">${viewers.map(([path,a,b],i)=>`<a class="row" href="${root}${path}/">
   <div>${img(['section','sites','mandible'][i])}</div>
   <span>${t(a,b)}${arrow}</span>
   <small>${[t('Compare runs across the full gap.','Boşluğun tamamında simülasyonları karşılaştır.'),t('Pick a spot and follow its cells.','Bir bölge seç, hücreleri izle.'),t('Explore both sockets in the jaw.','Çenedeki iki diş yuvasını incele.')][i]}</small>
  </a>`).join('')}</div>
 </section>`
}
