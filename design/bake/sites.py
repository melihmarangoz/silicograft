"""A magnified 0.1 mm slab of real sites adjacent to the plate."""
import gzip,json
import numpy as np
from PIL import Image
from pathlib import Path
d=Path('site/data/tibia')
m=json.loads((d/'manifest.json').read_bytes())
if not m.get('slabs'):
 print('No frontal slab, retaining the existing site illustration')
 raise SystemExit
s=next((s for s in m['slabs'] if s['id']==next((r['slab'] for r in m['runs'] if r['role']=='main'),None)),m['slabs'][0])
t=min(s['tiles'],key=lambda t:abs(t['j0']-200)+abs(t['k0']-200))
grid=np.frombuffer(gzip.decompress((d/t['file']).read_bytes()),np.uint8).reshape(s['dims'][0],t['nj'],t['nk'],s['frames'])
im=np.zeros((610,920,4),np.uint8)
rng=np.random.default_rng(71)
lut={1:[206,100,157],2:[255,236,187],3:[180,223,246],4:[92,193,215],5:[237,109,114],6:[179,68,63]}
for i,plane in reversed(list(enumerate(grid[:,:,:, -1]))):
 for j,k in np.argwhere((plane>0)&(plane<=6)):
  x=int(1060-j*14+i*6+k*2.3)
  y=int(1190-k*14-j*2+i*5)
  r=7
  if x<r or x>920-r or y<r or y>610-r:continue
  mat=np.array(lut[plane[j,k]])
  dy,dx=np.ogrid[-r:r,-r:r]
  norm=1-(dx*dx+dy*dy)/r**2
  l=(.42+np.sqrt(np.maximum(0,norm))*.55-.026*(dx+dy))*(1-i*.069)
  dest=im[y-r:y+r,x-r:x+r]
  dest[norm>0,:3]=np.clip(l[norm>0,None]*mat,0,255)
  dest[norm>0,3]=255
Image.fromarray(im).save('site/assets/sites.webp',quality=72)
