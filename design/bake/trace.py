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
p=G.glCreateProgram()
frag=Path('design/reference/symbol.frag').read_text()
# Preserve one line of sight through the gyroid in all bone states.
frag=frag.replace('return min(bone,amb);','''float radial=length((rot*p).xy);
 float hole=.058-radial+.003*sin(p.z*64.);
 amb=smax(amb,hole,.009);bone=smax(bone,hole,.009);
 return min(bone,amb);''').replace('mat3 rot;','').replace('float matId;', 'mat3 rot;float matId;')
frag=frag.replace('q*37.', 'q*34.').replace('vec3(.34,.62,1.)*26.', 'vec3(.47,.74,1.)*30.').replace('1.,.52,.20)*5.', '1.,.28,.18)*11.').replace('vec3(.045,.046,.050)','vec3(.055,.032,.040)').replace('1.,.90,.76)*30.', '1.,.865,.70)*35.')
W,H,spp=map(int,sys.argv[1:4])
mode=sys.argv[4]
if 'patch' in mode:frag=frag.replace('uv*3.56','uv*1.12')
if 'throat' in mode:frag=frag.replace('uv*3.56','uv*.255')
if mode=='depth':
 frag=frag[:frag.index(' vec4 sum=')]+'''vec2 uv=(gl_FragCoord.xy-.5*res)/res.y;
 vec3 ro=vec3(0,0,11.)*rot,rd=normalize(vec3(uv*3.56,-11.))*rot;
 float t=march(ro,rd);
 if(t<0.)outColor=vec4(0.);
 else{vec3 p=ro+t*rd;vec3 n=rot*nrm(p,.002);map(p);
 outColor=vec4(n.xy*.5+.5,(rot*p).z+.45,1.);}
 }'''
if 'ceramic' in mode:
 frag=frag.replace('amb=max((.96-gyr(g))/57.,o+.010);','amb=smax((.96-gyr(g))/57.,o+.010,.026);')
 frag=frag[:frag.index(' vec4 sum=')]+Path('design/bake/mineral.frag').read_text().replace('SPAN','.255' if 'throat' in mode else '1.12')
if mode=='cavern':
 frag=Path('design/reference/inside.frag').read_text().replace('1.,.34,.05','1.,.14,.035').replace('1.,.36,.06','1.,.24,.09').replace('.18,.50,1.', '.45,.44,1.').replace('1.,.88,.74','1.,.49,.42')
for ty,s in [(35633,"#version 300 es\nvoid main(){vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1)*4.-1.;gl_Position=vec4(p,0,1);}"),(35632,frag)]:
 h=G.glCreateShader(ty);G.glShaderSource(h,1,byref(c_char_p(s.encode())),None);G.glCompileShader(h)
 msg=create_string_buffer(4000);G.glGetShaderInfoLog(h,4000,None,msg);print(msg.value)
 G.glAttachShader(p,h)
G.glLinkProgram(p);G.glUseProgram(p)
W,H,spp=map(int,sys.argv[1:4])
def new(fn):
 i=c_uint();fn(1,byref(i));return i
T=0x806f
G.glBindTexture(T,new(G.glGenTextures));G.glTexImage3D(T,0,0x8058,96,96,96,0,6408,5121,Path('design/work/noise.raw').read_bytes())
for i in (10240,10241):G.glTexParameteri(T,i,9729)
t=new(G.glGenTextures);G.glBindTexture(3553,t);G.glTexStorage2D(3553,1,0x8814,W,H)
G.glBindFramebuffer(36160,new(G.glGenFramebuffers));G.glFramebufferTexture2D(36160,36064,3553,t,0)
assert G.glCheckFramebufferStatus(36160)==36053
G.glViewport(0,0,W,H)
loc=lambda k:G.glGetUniformLocation(p,k.encode())
G.glUniform2f(loc('res'),c_float(W),c_float(H))
for k,v in zip(('heal','yaw','pitch','glow'),((0.,0.,0.,1.15) if mode=="cavern" else (.97 if "healed" in mode else .19,-.16,.075,1.05))):G.glUniform1f(loc(k),c_float(v))
G.glUniform1i(loc('spp'),2)
G.glEnable(3042);G.glBlendFunc(1,1)
G.glClear(16384)
start=time.time()
for i in range(1,spp//2+1):
 G.glUniform1i(loc('seed'),i);G.glDrawArrays(4,0,3);G.glFinish()
 print(i,round(time.time()-start,2),G.glGetError(),flush=True)
 if i&(i-1) and i!=spp//2: continue
 a=np.zeros((H,W,4),np.float32)
 G.glReadPixels(0,0,W,H,6408,5126,c_void_p(a.ctypes.data))
 a=a[::-1]/(i if "depth" in mode else 2*i); np.save('design/work/s'+mode,a)
