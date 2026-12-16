from pathlib import Path
from PIL import Image,ImageFilter
import numpy as np
out=Path('site/assets')
for tag,name,h,quality in [
 ('base','symbol',1600,62),('base','icon',80,82),('patchHD','pores',1320,68),
 ('patchhealed','mineral',520,74),('cavern','trabeculae',648,61),
 ('depth','relief',656,70),('throat','throat',968,77)
]:
 src=Path('design/work/s'+tag+'.npy')
 a=np.load(src)
 if tag=='depth':
  y=a[...,:3]
  y[a[...,3]<.5]=(.5,.5,.45)
  im=Image.fromarray((np.clip(y,0,1)*255+.5).astype('uint8'))
 else:
  exposure=.65 if tag=='cavern' else 1.04
  alpha=a[...,3:]
  x=a[...,:3]*exposure/np.maximum(.01,alpha)
  y=np.clip(x*(2.51*x*.62+.03)/(x*.62*(2.43*x*.62+.59)+.14)*.62,0,1)**(1/2.2)
  y=y+.28*(y*y*(3-2*y)-y)
  # Edge-aware resolve of the shader samples
  l=y.mean(axis=2)
  c=y.copy()*1.8
  w=np.full(l.shape,1.8,np.float32)
  for j in range(-2,3):
   for i in range(-2,3):
    if i==j==0:continue
    k=np.roll(l,(i,j),axis=(0,1))
    q=np.exp(-((k-l)**2*14+(i*i+j*j)*.25))*np.roll(alpha[...,0],(i,j),axis=(0,1))
    c+=q[...,None]*np.roll(y,(i,j),axis=(0,1))
    w+=q
  y=.26*y+.74*c/w[...,None]
  if tag in ('patchHD','throat'):
   # Matte fired calcium phosphate. Use path radiance as transmitted light and
   # soften the old broad specular lobes before the live subpixel surface pass.
   G=y[...,1:2]
   B=y[...,2:3]
   mask=np.clip((y[...,0:1]-B)*4-.18,0,1)
   tone=np.clip((.45*G+.25*B+.30*y[...,0:1]),0,1)
   diffuse=tone*[.96,.98,.91]+[.17,.058,.044]
   warm=np.clip((.8-G)*2,0,1)*[.10,.012,-.08]
   y=np.clip(y*(1-mask)+(diffuse+warm)*mask,0,1)
   # Resolve stochastic samples in coverage-weighted space.
   for _ in range(3):
    c=y*alpha*3
    w=alpha*3
    for axis in [0,1]:
     for shift in [-1,1]:
      n=np.roll(y,shift,axis)
      wt=np.exp(-((y-n)**2).sum(axis=2,keepdims=True)*11)*np.roll(alpha,shift,axis)
      c+=n*wt
      w+=wt
    y=c/np.maximum(.0001,w)
  im=Image.fromarray((np.concatenate((y,alpha),axis=2)*255+.5).astype('uint8'))
  if tag=='cavern':im=im.convert('RGB').filter(ImageFilter.GaussianBlur(1.45))
 im=im.resize((round(h*im.width/im.height),h),Image.Resampling.LANCZOS)
 im.save(out/(name+'.webp'),quality=quality,method=6)
 print(name,(out/(name+'.webp')).stat().st_size)
