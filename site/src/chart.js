// The text fallback and the interactive graphic use the same zero and the same scale.
export function comparison(numbers,id,tr){
  const t=(en,tu)=>tr?tu:en
  const format=new Intl.NumberFormat(t('en','tr'),{maximumFractionDigits:0})
  const rows=[
    [t('Sheep','Koyun'),numbers.find(n=>n.id==='E1.ref.sheep')],
    [t('Published model','Yayımlanan model'),numbers.find(n=>n.id==='E1.ref.paper_model')],
    ['SilicoGraft',numbers.find(n=>n.id.endsWith('.bone_day90') && n.runs.includes(id))]
  ]
  const sheep=rows[0][1]?.value,model=rows[2][1]?.value
  const visible=rows.filter(([,n])=>n?.value!=null)
  if(!visible.length)return ''
  const max=Math.max(1,...visible.map(([,n])=>n.value+(n.sd??0)))
  const conclusion=model==null||sheep==null?'':model<sheep?
    t('SilicoGraft makes less bone than the sheep did.','SilicoGraft, koyundakinden daha az kemik oluşturuyor.'):
    model>sheep?t('SilicoGraft makes more bone than the sheep did.','SilicoGraft, koyundakinden daha fazla kemik oluşturuyor.'):
    t('SilicoGraft makes the same amount of bone as the sheep did.','SilicoGraft, koyundakiyle aynı miktarda kemik oluşturuyor.')
  const bars=visible.map(([label,n])=>{
    const ref=n.id.startsWith('E1.ref.')
    const spread=n.sd==null?'':' ± '+format.format(n.sd)
    return `<div class="bar${ref?'':' ours'}"><dt>${label}</dt><dd>${ref?'≈ ':''}${format.format(n.value)}${spread} mm³${n.n?' <small>(n = '+n.n+')</small>':''}</dd>
      <div class="meter" aria-hidden="true"><i style="width:${100*n.value/max}%"></i>${n.sd>0?`<b style="left:${100*(n.value-n.sd)/max}%;width:${200*n.sd/max}%"></b>`:''}</div></div>`
  }).join('')
  return `<p class="conclusion">${conclusion}</p>${conclusion?t('Bone turnover did not bring the model closer to the sheep.','Kemik döngüsü modeli koyuna yaklaştırmadı.'):''}<dl>${bars}</dl>
    <small>${t('≈ estimated from the figure.','≈ şekilden yaklaşık olarak okundu.')}${visible.some(([,n])=>n.sd!=null)?t(' ± one standard deviation.',' ± bir standart sapma.'):''}</small>`
}
