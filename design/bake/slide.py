"""Original procedural illustrations for the model. Local coordinates span 1000 units."""
from PIL import Image
from pathlib import Path
import numpy as np
rng=np.random.default_rng(849)
root=Path('site/assets')
def plane(w,h):
 global X,Y,H,W
 H,W=h,w
 Y,X=np.mgrid[:h,:w].astype('f')
 X=X/w; Y=Y/h
def noise(n,m=0):
 return np.asarray(Image.fromarray(rng.standard_normal((m or n,n)).astype('f')).resize((W,H),Image.Resampling.BICUBIC))
def rgb(*c):return np.stack(np.broadcast_arrays(*c),axis=-1)
def mix(a,b,m):
 m=np.clip(m,0.,1.)[...,None]
 return a*(1-m)+b*m
def tint(l,c):return l[...,None]*np.array(c,dtype='f')
def save(name,img,a,q=78):
 im=Image.fromarray(np.clip(np.dstack([img,a*255]),0,255).astype('uint8'))
 im.save(root/(name+'.webp'),quality=q,method=5)
 im.thumbnail((530,530))
 im.save('design/shots/2/'+name+'.png')
def exp(x):return np.exp(-x*x)
def boneY(x):return .665+.035*np.sin(8*x+1)+.018*np.cos(18*x)
plane(1200,1200)
h=noise(7);n=noise(39);v=noise(240);s=noise(550)
f=Y-boneY(X)+n*.004+v*.001
# Fine fibres in an optical slice, and out-of-focus matrix.
gel=rgb(70+13*h,29+4*h,53+9*h)
for i in range(4):
 a=(i-1)*.44
 r=X*np.sin(a)+Y*np.cos(a)+h*.018+n*.002
 fibers=np.sin(r*(483+i*105))
 gel+=tint(np.maximum(fibers,0)**8*np.maximum(0,noise(10)),[24,14,16])
gel+=tint(1.2-1.5*((X-.54)**2+(Y-.5)**2)+.25*n+.13*v+.12*s,[38,13,22])
gel+=tint(exp((X-.17)/.048),[100,54,29])
steel=rgb(99+28*h,106+28*h,130+28*h)+tint(noise(528,8),[8,8,8])
steel+=tint(exp((X-.147)*270),[144,121,105])-tint(exp((X-.156)*200),[59,47,55])
gel=mix(gel,steel,(.16-X)*1000)
# A front of woven matrix and an excavated resorption bay.
for state in ['field','woven','pit','layers']:
 d=f.copy()
 if state=='field':d-=.062
 if state=='pit':d-=.071*exp((X-.593)/.12)
 trab=noise(27)+.6*noise(54)+.28*noise(108)
 if state=='layers':
  trab=(.815-Y)*18+.27*noise(8)
  trab+=.46*(np.sin(85*X+35*Y)**18)*exp((d-.142)*79)
 dist=np.minimum(d*82,trab+.28)
 m=exp((dist-.04)*2.7)
 light=.85+.22*n+.07*v+.054*s+.25*m-.2*h
 if state=='layers':light=.95+.12*np.cos(840*(f-.004*n))+.11*v+.06*s
 mat=tint(light,[245,210,163])+tint(m,[23,47,62])
 mat+=tint(exp(d*74),[66,62,49])
 under=mix(gel,tint(.94+.25*n+.14*v+.04*s,[161,53,57]),(d-.02)*15*np.clip((X-.16)*200,0,1))
 out=mix(under,mat,np.minimum(dist*5+.52,(X-.157)*320))
 save(state,out,np.ones_like(X),69)
# Each membrane is a perturbed implicit surface with a cytoskeleton, peripheral
# scatter, inclusions and individually drawn nuclei with condensed chromatin.
for kind in ['stem','builder','clast']:
 stem=kind=='stem';large=kind=='clast'
 plane(660 if large or stem else 256,460 if large else 256)
 u=X*2-1; v=Y*2-1
 n=noise(11,6);s=noise(95);fine=noise(240)
 if stem:
  width=.075+.45*exp(u*2.45)+.095*exp((u-.21)*6)
  v=v+.18*np.sin(4.3*u)+.023*n
  d=1-(u/.97)**6-(v/width)**2
  strands=(np.sin(v*92+u*13+n*2.)*.14+np.sin(v*216+u*15+2*n)*.11)
 else:
  d=1-(np.abs(u)/.858)**(2.25 if large else 3.2)-(np.abs(v)/.84)**3
  strands=np.sin(104*u+8*n+9*v)*.07
 d+=.085*n+.024*s+.013*fine
 if large:d+=np.minimum(1,np.maximum(0,(v-.45)*5))*.21*np.sin(u*117+n*4)
 edge=exp(d*8)
 intensity=.73-.16*v-.14*u+.15*n+.12*s+.08*fine+.43*edge+strands
 img=tint(intensity,[255,138,91] if large else [255,188,116] if not stem else [246,145,186])
 img+=tint(exp((s-1.7)*3)*.55+edge*.44,[168,196,178])
 nuclei=[(-.09,-.012,.165,.30)] if stem else [(0,-.12,.49,.46)]
 if large:nuclei=[(-.52,.13,.17,.205),(-.42,-.36,.143,.19),(-.17,-.49,.14,.19),(-.15,.005,.172,.21),(.18,-.32,.185,.238),(.29,.18,.146,.194),(.56,-.115,.16,.225)]
 chrom=noise(52)
 for x,y,r,t in nuclei:
  rad=np.hypot((u-x)/r,(v-y)/t)+.08*n+.045*s
  light=.87+.31*chrom+.17*s+.13*fine+.58*exp((rad-.95)*11)
  core=tint(light,[108,57,135] if not stem else [121,57,119])+tint(exp((chrom+.4)*6),[21,19,30])
  img=mix(img,core,(1-rad)*18)
  img+=tint(exp((rad-1.04)*24),[56,62,56])
 save(kind,img,np.clip(d*10,0,1)*np.clip(.87+.14*d+.08*n,0,1),82)
