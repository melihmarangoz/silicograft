// All visible descriptions are distinct from the stable keys used for data access.
export function names(tr){
 const t=(en,tu)=>tr?tu:en
 const local=(r,key)=>tr?r[key+'_tr']?.replaceAll("'",'’'):r[key]
 const number=(n,d=1)=>n.toLocaleString(tr?'tr':'en',{maximumFractionDigits:d})
 const policy=r=>({
  T0:t('Previous rules','Önceki kurallar'),
  T1:t('Bone turnover','Kemik döngüsü'),
  T2:t('Turnover and osteoclasts','Kemik döngüsü ve osteoklastlar')
 })[r.arm?.match(/\bT[012]\b/i)?.[0]?.toUpperCase()]
 function title(r){
  if(!r.arms)return t('A gap in the tibia','Kaval kemiğinde bir boşluk')
  const graft=Object.keys(r.arms).find(k=>r.arms[k]==='beta-TCP')
  if(r.implants)return t('Implants with β-TCP','β-TCP ile implantlar')
  if(graft)return t('Two sockets, β-TCP in '+graft,'İki yuva, '+graft+(graft==='32'?'’de β-TCP':'’te β-TCP'))
  if(Object.values(r.arms).every(a=>a==='empty'))return t('Two empty sockets','İki boş yuva')
  return (local(r,'label'))||t('Two sockets','İki yuva')
 }
 function setting(r){
  const fallback=local(r,'label')
  if(!r.arms){
   if(r.plate==='bonded')return t('callus fixed to the plate','kalus plağa yapışık')
   if(/claes/i.test(r.sign))return t('opposite pressure sign','basıncın işareti ters')
   if(r.arm==='T0')return t('previous rules, no turnover','önceki kurallar, kemik döngüsü yok')
   if(r.arm==='T1')return t('with bone turnover','kemik döngüsüyle')
   return policy(r)||fallback||t('Tibia simulation','Kaval kemiği simülasyonu')
  }
  const text=[r.prosthesis,r.loading,r.label].join(' ')
  const depth=text.match(/(?:pressed|sustained) ([0-9.]+) mm/i)?.[1]
  if(depth)return t('bridge pressed in '+number(+depth)+' mm','köprü '+number(+depth)+' mm bastırılmış')
  if(/^none\b|without mechanical load/i.test(r.loading))return r.implants?t('two implants, no load','iki implant, yüksüz'):t('no load','yüksüz')
  if(/bridge/i.test(text))return t('under a bridge','köprü altında')
  if(/natural|neighbouring teeth/i.test(text))return t('biting on natural teeth','doğal dişlerle ısırma')
  return (local(r,'loading'))||fallback||''
 }
 function name(r){
  return r.arms?[title(r),setting(r)].filter(Boolean).join(' · '):setting(r)
 }
 function region(id){
  if(id==='callus')return t('Whole callus','Kalusun tamamı')
  if(id==='plate_side')return t('Plate side','Plak tarafı')
  const [k,part]=id.split('.')
  if(part==='whole')return t('Whole socket '+k,k+' numaralı yuvanın tamamı')
  if(part==='core')return t('Virtual biopsy from socket '+k,k+' numaralı yuvadan sanal biyopsi')
  return t('Region','Bölge')
 }
 function strain(c,i){
  const role=/crowns/.test(c.id)?t('Crowns','Kronlar'):/nobridge/.test(c.id)?t('Natural teeth','Doğal dişler'):/implants/.test(c.id)?t('Implant bridge','İmplantlı köprü'):t('Bridge','Köprü')
  const n=c.id.match(/\d+$/)?.[0]||''
  const motion=/canine/.test(c.id)?t('Canine guidance','Kanin rehberliği'):/chew/.test(c.id)?t('Chewing','Çiğneme'):/incisal/.test(c.id)?t('Front bite','Ön ısırma'):t('Load case','Yük durumu')
  return (i+1)+'. '+role+' · '+motion+' '+n
 }
 function reading(q,i,percent,digits=1){
  const format=v=>v.toLocaleString(tr?'tr':'en',{minimumFractionDigits:digits,maximumFractionDigits:digits})
  const mean=format(q.mean[i]),sd=q.sd?.[i]
  const value=percent&&tr?'%'+mean:mean
  const spread=sd==null?'':' ± '+format(sd)
  return value+spread+(percent?(tr?'':'%'):' mm³')
 }
 return {name,title,setting,policy,region,strain,reading,local}
}
export function strainCases(m){
 return (m.static?.surface_strain?.cases||[]).filter(c=>!/^implants?_(bridge|crowns)/i.test(c.id))
}
export function boxes(series,id,key,run){
 const arm=run.arms?.[id.split('.')[0]]
 return (series.expected?.[id]||[]).filter(v=>v.quantity===key&&(!v.arm||v.arm===arm))
}

export function regionEntries(regions){
 const rank=id=>id.endsWith('.core')?1:0
 return Object.entries(regions).sort(([a],[b])=>rank(a)-rank(b))
}
