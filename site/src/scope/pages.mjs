import {readFileSync as read,writeFileSync as write,mkdirSync} from 'node:fs'
import {names,regionEntries} from './names.js'
for(const route of ['viewer','cells','dental'])for(const tr of [false,true]){
 const lang=tr?'tr':'en',t=(a,b)=>tr?b:a,d=route==='dental',c=route==='cells',root=tr?'../../':'../'
 const title=c?t('Cells','Hücreler'):d?t('Tooth sockets','Diş yuvaları'):t('Whole callus','Kalus')
 const dest='site/'+(tr?'tr/':'')+route+'/'
 mkdirSync(dest,{recursive:true})
 const dir='data/'+(d?'sockets':'tibia')+'/'
 const data=k=>JSON.parse(read('site/'+dir+k+'.json'))
 const m=data('manifest'),s=data('series')
 const r=m.runs.find(r=>r.role==='main')||m.runs.find(r=>m.grids.some(g=>g.run===r.id&&m.first_view.includes(g.file)))||m.runs[0]
 const copy=names(tr),initial=s.runs[r.id]
 const fallback=regionEntries(initial?.regions||{}).map(([id,v])=>{
  const quantity=v.q[d?'new_bone':'bone'],n=quantity?.mean?.at(-1)
  return n==null?'':`<p>${copy.region(id)} · ${t('New bone','Yeni kemik')} ${copy.reading(quantity,quantity.mean.length-1,d,d?1:0)}</p>`
 }).join('')
 const button=(id,label,icon='')=>`<button id="${id}" title="${label}" aria-label="${label}">${icon||label}</button>`
 write(dest+'index.html',`<!doctype html>
<html lang="${lang}"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>${title} · SilicoGraft</title><link rel="icon" href="${root}assets/icon.webp">
<link rel="alternate" hreflang="en" href="${root}${route}/"><link rel="alternate" hreflang="tr" href="${root}tr/${route}/">
<link rel="stylesheet" href="${root}scope.css"><script defer src="${root}js/scope.js"></script></head>
<body data-route="${route}">
<header><a class="home" href="../">← SilicoGraft</a><h1>${title}</h1>
<nav aria-label="${t('Controls','Ayarlar')}"></nav>
<a id="locale" href="${root}${tr?'':'tr/'}${route}/" lang="${tr?'en':'tr'}">${tr?'EN':'TR'}</a>
${button('full',t('Full screen','Tam ekran'),'⛶')}</header>
<main>
 <section id="stage" aria-label="${title}">
 <img id="preview" src="${root}assets/${d?'mandible':c?'sites':'section'}.webp" alt="">
 <canvas tabindex="0" id="gl" aria-label="${t('3D view. Rotate with A D W S. Zoom with plus and minus.','3B görünüm. A D W S ile döndürün. Artı ve eksi ile yakınlaştırıp uzaklaştırın.')}"></canvas>
 <div id="panes"></div><output id="tip" hidden></output><div id="scale"></div>
 <div id="status" role="status">${t('Preparing the section…','Kesit hazırlanıyor…')}</div>
 <div id="hint">${t('Drag to rotate','Döndürmek için sürükle')} · ${c?t('Select a cell','Hücre seç'):t('Scroll or pinch to zoom','Yakınlaştırmak için kaydır')}</div>
 </section>
 <section id="desk"><div id="summary"></div><div id="choices"></div>
 ${button('dismiss',t('Close','Kapat'),'×')}<div id="panel"></div></section>
 <section id="transport">${button('back',t('Previous day','Önceki gün'),'‹')}${button('play',t('Play','Oynat'),'▶')}${button('next',t('Next day','Sonraki gün'),'›')}
 <label for="time" id="clock"></label><input id="time" type="range" aria-label="${t('Day','Gün')}" min="0" step="any">
 </section>
</main>
<footer>${d?t('Anonymised jaw · Research, not medical advice.','Anonimleştirilmiş çene · Araştırma amaçlıdır. Tıbbi tavsiye değildir.'):c?t('Cell shapes and positions within each site are illustrated.','Hücre şekilleri ve her nokta içindeki konumları temsili çizimdir.'):t('Stem cells are transparent. Shaft marrow and fine texture are illustrated.','Kök hücreler saydam gösteriliyor. Kemik uçlarındaki ilik ve ince ayrıntılar temsili çizimdir.')}</footer>
<noscript><article>${copy.name(r)} · ${Math.round(initial.days.at(-1))} ${t('days','gün')}${fallback}${d?t('Model runs, not predictions for a patient. Granules take up part of the room in the socket.','Bunlar model simülasyonu, bir hasta için tahmin değil. Granüller yuvanın bir kısmını kaplıyor.'):''}<a href="${root+dir}series.json">series.json</a></article></noscript>
<dialog><div class="bar"><strong></strong>${button('close',t('Close','Kapat'),'×')}</div><div id="inside"></div></dialog>
</body></html>\n`)
}
