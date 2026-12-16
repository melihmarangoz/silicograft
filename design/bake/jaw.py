from ctypes import *
import sys,time
from pathlib import Path
import numpy as np
E=CDLL('libEGL.so.1')
G=CDLL('libGLESv2.so.2')
for fn in ['eglGetDisplay','eglCreateContext','eglCreatePbufferSurface']:getattr(E,fn).restype=c_void_p
d=c_void_p(E.eglGetDisplay(0))
assert E.eglInitialize(d,None,None)
cfg=c_void_p()
arr=lambda *x:(c_int*(len(x)+1))(*x,0x3038)
n=c_int()
assert E.eglChooseConfig(d,arr(0x3033,1,0x3040,64,0x3024,8),byref(cfg),1,byref(n)) and n.value
ctx=c_void_p(E.eglCreateContext(d,cfg,None,arr(0x3098,3)))
assert ctx and E.eglMakeCurrent(d,None,None,ctx)
G.glGetString.restype=c_char_p
print(G.glGetString(0x1f01),flush=True)
import json
from PIL import Image
W,H=1760,1500
def new(fn):
 i=c_uint();fn(1,byref(i));return i
G.glBindFramebuffer(36160,new(G.glGenFramebuffers))
for fmt,where in [(0x881A,36064),(0x81A6,36096)]:
 G.glBindRenderbuffer(36161,new(G.glGenRenderbuffers))
 G.glRenderbufferStorage(36161,fmt,W,H)
 # Attach the currently bound buffer.
 name=c_int();G.glGetIntegerv(0x8CA7,byref(name))
 G.glFramebufferRenderbuffer(36160,where,36161,name)
assert G.glCheckFramebufferStatus(36160)==36053
G.glViewport(0,0,W,H);G.glEnable(2929)
prog=G.glCreateProgram()
for ty,src in [(35633,b"""#version 300 es
layout(location=0) in vec3 v;
layout(location=1) in vec3 n;
out vec3 N;
out float z;
vec3 view(vec3 v){
 float x=.866*v.x-.5*v.z, w=.5*v.x+.866*v.z;
 return vec3(x,.67*v.y-.742*w,.742*v.y+.67*w);
}
void main(){
 vec3 u=view(v);
 gl_Position=vec4((u.x-10.)/55.,(u.y-9.)/46.875,-u.z/64.,1.);
 z=u.z;N=view(n);
}"""),(35632,b"""#version 300 es
precision highp float;
in vec3 N;
in float z;
uniform int tooth;
out vec4 colour;
void main(){
 vec3 n=normalize(N);
 float key=max(0.,dot(n,vec3(-.46,.55,.69)));
 float edge=max(0.,dot(n,vec3(.93,.23,.27)));
 float spec=pow(max(0.,dot(n,vec3(-.21,.34,.916))),24.);
 colour=vec4(.28+key*.6+spec*.26,.68*edge,(z+64.)/128.,tooth==1?1.:.5);
}""")]:
 shader=G.glCreateShader(ty);G.glShaderSource(shader,1,byref(c_char_p(src)),None);G.glCompileShader(shader)
 msg=create_string_buffer(2048);G.glGetShaderInfoLog(shader,2048,None,msg);assert not msg.value,msg.value
 G.glAttachShader(prog,shader)
G.glLinkProgram(prog);G.glUseProgram(prog)
G.glClear(0x4100)
for i,mesh in enumerate(['mandible','teeth']):
 b=Path('site/data/sockets/static/'+mesh+'.glb').read_bytes()
 end=20+int.from_bytes(b[12:16],'little')
 model=json.loads(b[20:end])
 for idx,acc in enumerate(model['accessors']):
  view=model['bufferViews'][acc['bufferView']]
  pos=end+8+view.get('byteOffset',0)
  buf=b[pos:pos+view['byteLength']]
  target=34962 if idx<2 else 34963
  G.glBindBuffer(target,new(G.glGenBuffers));G.glBufferData(target,len(buf),buf,35044)
  if idx<2:
   G.glEnableVertexAttribArray(idx);G.glVertexAttribPointer(idx,3,5126,0,0,None)
 G.glUniform1i(G.glGetUniformLocation(prog,b'tooth'),i)
 G.glDrawElements(4,acc['count'],acc['componentType'],None)
data=np.empty((H,W,4),np.float32);G.glReadPixels(0,0,W,H,6408,5126,c_void_p(data.ctypes.data))
assert G.glGetError()==0
key,rim,depth,alpha=np.moveaxis(data[::-1],2,0)
ao=0
rng=np.random.default_rng(18)
for i in range(36):
 angle=i*2.39996
 r=3+(i/36)**2*92
 dz=np.roll(depth,(int(r*np.sin(angle)),int(r*np.cos(angle))),(0,1))-depth
 ao+=np.clip(dz*1300/r,0,1)*np.clip(1-dz*360/r,0,1)/36
tooth=alpha>.8
light=(key+.07+tooth*.12)*(1-ao*.88)+rng.normal(0,.023,alpha.shape)
colour=light[...,None]*np.where(tooth[...,None],[255,244,216],[237,180,146])+rim[...,None]*[48,93,129]+[13,4,14]
im=Image.fromarray(np.clip(np.dstack((colour,255*(alpha>0))),0,255).astype('uint8'))
im.save('site/assets/mandible.webp',quality=78,method=6)
im.thumbnail((650,560));im.save('design/shots/2/jaw.png')
