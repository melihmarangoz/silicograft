// Review only. Production loads the two datasets independently.
import {cases} from '../site/src/socket.js'
import {readFileSync as read,writeFileSync as write} from 'node:fs'
const path='site/data/tibia/'
const m=JSON.parse(read(path+'manifest.json'))
const grid=m.grids.find(g=>g.id===m.runs.find(r=>r.role==='main')?.grids.main) || m.grids.find(g=>m.first_view.includes(g.file))
const share=typeof grid.bone_share==='string'?grid.bone_share:grid.bone_share?.file
const files=Object.fromEntries(['manifest.json','series.json','numbers.json',grid.file,share].filter(Boolean).map(f=>[f,read(path+f).toString('base64')]))
const sockets='site/data/sockets/'
const sm=JSON.parse(read(sockets+'manifest.json'))
const grids=['32','33'].flatMap(id=>cases(sm,id).map(c=>c.grid.file))
const oral=Object.fromEntries(['manifest.json','series.json',...grids].map(f=>[f,read(sockets+f).toString('base64')]))
const bundle=JSON.stringify({files,oral,dental:read('site/js/dental-data.js','utf8'),worker:read('site/js/data.js','utf8')})
const uri=path=>'data:'+(path.endsWith('webp')?'image/webp':'font/woff2')+';base64,'+read('site/'+path).toString('base64')
const css=read('site/styles.css','utf8').replace(/assets\/fonts\/[\w-]+\.woff2/g,uri)
const script=read('site/js/landing.js','utf8')
for(const tr of [false,true]){
  const prefix=tr?'../':''
  const page=read('site/'+(tr?'tr/':'')+'index.html','utf8')
    .replace(/<link rel="preload".*\n/g,'')
    .replace(/<link rel="stylesheet".*/,()=>'<style>'+css+'</style>')
    .replace(/<script defer.*<\/script>/,'')
    .replace(/(?:\.\.\/)?(assets\/[\w-]+\.webp)/g,(_,path)=>uri(path))
    .replaceAll('href="'+prefix+'tr/index.html"','href="TR.html"')
    .replaceAll('href="'+prefix+'index.html"','href="EN.html"')
    .replace(/href="(?:\.\.\/)?(cells|viewer|dental)\/"/g,'href="../../site/'+(tr?'tr/':'')+'$1/"')
    .replace('</body>',()=>'<script>window.__localPreview='+bundle+'</script><script>'+script+'</script></body>')
  write('design/work/'+(tr?'TR':'EN')+'.html',page)
}
