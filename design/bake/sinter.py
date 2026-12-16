"""Periodic micro-relief, independent of the gyroid's macro projection."""
from PIL import Image
import numpy as np
rng=np.random.default_rng(350)
n=320
y,x=np.meshgrid(np.fft.fftfreq(n),np.fft.fftfreq(n))
def field(scale):
 a=np.fft.ifft2(np.fft.fft2(rng.normal(size=(n,n)))*np.exp(-scale**2*(x*x+y*y))).real
 return a/a.std()
def sat(x):return np.clip(x,0,1)
# Each aggregate is built from smaller grains. The deepest pits lose the key light.
s=field(23)
v=field(9)+s*.56+.27*field(3)
pores=sat((-v-1.24)*1.16)
h=np.tanh(v*1.54)+field(4.8)*.54+field(2)*.23-1.6*pores
gx=np.roll(h,1,axis=0)-np.roll(h,-1,axis=0)
gy=np.roll(h,1,axis=1)-np.roll(h,-1,axis=1)
relief=.56-.077*(gx+.67*gy)-.43*pores+.038*h
spec=sat((-gx-gy*.5-1.94)*.68)**2
im=Image.fromarray((sat(relief+.46*spec)*255).astype('uint8'))
im.save('site/assets/sinter.webp',quality=75,method=6)
