// Orthographic microscope. Positions and pan are in millimetres.
export const palette=['#ac616a','#e480a7','#ffe7b7','#b9e2fa','#86d4da','#d35773','#e36b47','#f59b41','#e2bda9','#95a6c1','#fff0d3','#a8b5cc','#ffdbaf','#835988','#b89576','#faf6dd','#cf6849','#ae4236']
export const rgb=hex=>[1,3,5].map(i=>parseInt(hex.slice(i,i+2),16)/255)
export function camera(yaw,pitch){
 const x=Math.cos(yaw),s=Math.sin(yaw),y=Math.cos(pitch),t=Math.sin(pitch)
 return [x,-t*s,y*s,0,y,t,-s,-t*x,y*x]
}
export function project(cam,p){
 const m=cam.m
 return [0,1,2].map(i=>m[i]*(p[0]-cam.center[0])+m[i+3]*(p[1]-cam.center[1])+m[i+6]*(p[2]-cam.center[2]))
}
const common=`#version 300 es
precision highp float;
uniform mat3 view;
uniform vec3 center;
uniform vec2 scale,pan;
vec4 clip(vec3 p){return vec4((p.xy+pan)*scale,-p.z*.005,1.);}
`
export const vs=common+`
layout(location=0) in vec3 p;
layout(location=1) in vec3 normal;
layout(location=2) in float strain;
out vec3 n,w;
out float value;
void main(){n=view*normal; w=p;value=strain;gl_Position=clip(view*(p-center));}
`
const noise=`
float h(vec3 p){p=fract(p*.1031);p+=dot(p,p.yzx+33.33);return fract((p.x+p.y)*p.z);}
float grain(vec3 p){
 vec3 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
 vec3 e=vec3(0.,1.,0.);
 return mix(mix(mix(h(i),h(i+e.yxx),f.x),mix(h(i+e.xyx),h(i+e.yyx),f.x),f.y),
 mix(mix(h(i+e.xxy),h(i+e.yxy),f.x),mix(h(i+e.xyy),h(i+1.),f.x),f.y),f.z);
}
`
export const fs=`#version 300 es
precision highp float;
in vec3 n,w;
in float value;
uniform vec3 dye;
uniform vec4 cut;
uniform float alpha;
uniform int code;
uniform bool heat, jaw, fractional;
uniform highp sampler3D foam;
uniform mat3 view;
uniform vec4 plate;
float field(vec3 p){return textureLod(foam,p,0.).r;}
out vec4 outColor;
`+noise+`
void main(){
 if(code!=9&&w.x>=plate.x-.002&&w.x<=plate.y+.002&&w.z>=plate.z-.002&&w.z<=plate.w+.002)discard;
 if(dot(cut,vec4(w,1.))>.0001)discard;
 vec3 N=normalize(n+vec3(.0001));if(N.z<0.)N=-N;
 vec3 L=normalize(vec3(-.52,.72,.63));
 float key=max(0.,dot(N,L)), edge=pow(1.-N.z,2.);
 float reflection=pow(max(dot(N,normalize(L+vec3(0.,0.,1.))),0.),26.);
 float r=grain(w*17.), g=grain(w*4.+r*.34), micro=h(floor(w*126.));
 vec3 base=dye;
 float a=alpha;
 float tex=(r-.5)*.11+(micro-.5)*.073;
 if(code==9||code==11){
  float band=.5+.5*cos(N.x*5.+w.y*.16+1.);
  base=mix(vec3(.19,.14,.19),vec3(.83,.91,.98),.26+.74*band);
  tex+=.1*(grain(w*vec3(74.,.4,9.))-.5);
 }else if(code==1||code==0){
  float spindle=grain(vec3(w.x*18.,w.y*3.+w.x*5.,w.z*15.));
  tex+=.38*(spindle-.5);
  a*=.73+.48*g+.45*edge;
 }else if(code==2||code==3||code==15||code==7){
  // Same ranked Voronoi volume and spatial frequency as the landing cut.
  // Trace a narrow optical section just inside the reconstructed envelope.
  if(!gl_FrontFacing)discard;
  bool graft=code==7;
  float fraction=graft?.72:(fractional?value:.45);
  float unit=graft?25.:12.5;
  vec3 dir=vec3(0.,0.,-1.)*view;
  vec3 q=w*(unit/64.);
  float wet=0.,strength=0.;
  vec3 d=vec3(.012,0.,0.);
  for(int i=0;i<4;i++){
   float h=field(q);
   if(h<fraction){
    vec3 grad=vec3(field(q+d)-field(q-d),field(q+d.yxy)-field(q-d.yxy),field(q+d.yyx)-field(q-d.yyx));
    vec3 normal=normalize(view*grad+N*.48);
    float occlusion=smoothstep(fraction-.18,fraction+.19,field(q+.027*(L*view)));
    strength=(.58+.4*max(dot(normal,L),0.)+.22*occlusion+.1*key)*(1.-.128*float(i));
    wet=pow(max(0.,dot(normal,normalize(L+vec3(0.,0.,1.)))),14.)*.25;
    break;
   }
   q+=dir*.005;
  }
  if(strength==0.)discard;
  vec3 bone=code==2?vec3(1.,.895,.686):vec3(.69,.87,.99)*(.96+.04*sin(84.*w.y+g*8.));
  vec3 pigment=graft?mix(vec3(.97,.41,.065),vec3(1.,.76,.29),g):bone;
  outColor=vec4(pigment*(strength+tex)+vec3(.088,.025,.014)+wet,a);
  return;
 }else if(code==5)tex+=.22*grain(w*vec3(41.,2.,27.));
 else if(code==17){
  float lobes=grain(w*1.6+g);
  float fat=grain(w*5.8+lobes);
  float light=(.38+.68*lobes+.28*fat+.3*r)*(.64+.44*key);
  outColor=vec4(vec3(.79*light,.052+.22*light*light,.09+.14*light*light)+.12*smoothstep(.65,.83,fat)+tex,1.);
  return;
 }else if(code==8&&!jaw){
  base=vec3(.94,.83,.69);
  float band=grain(w*vec3(4.,.72,4.)+.36*g);
  tex+=.16*(band-.48)-.24*smoothstep(.72,.89,band)+.04*sin(95.*band);
 }else if(jaw||code==10)tex*=.16;
 vec3 lit=base*(.36+.47*key+.12*N.z+tex)+vec3(.19,.051,.06)*(1.-key)+.23*reflection;
 lit+=edge*mix(vec3(.97,.45,.26),vec3(.28,.62,.92),smoothstep(-.3,.45,N.x))*.58;
 if(heat){
  float v=clamp(log2(max(1.,value))/13.,0.,1.);
  lit=mix(mix(vec3(.16,.12,.41),vec3(.1,.74,.77),smoothstep(.1,.65,v)),mix(vec3(1.,.71,.18),vec3(.87,.14,.28),smoothstep(.79,1.,v)),smoothstep(.65,.8,v))*(.8+.2*key);
 }
 outColor=vec4(lit,a);
}`
export const cv=common+`
layout(location=0) in vec3 p;
layout(location=1) in vec3 c;
layout(location=2) in vec3 info;
layout(location=3) in vec3 shape;
out vec3 col;
out vec2 st;
flat out float kind,seed;
void main(){
 vec2 q=vec2((gl_VertexID&1)*2-1,((gl_VertexID>>1)&1)*2-1);
 kind=info.x; seed=info.y;col=c;
 bool spindle=kind==1.||kind==5.;
 vec3 axis=view*vec3(cos(shape.x),sin(shape.x),seed-.5);
 float angle=atan(axis.y,axis.x);
 float size=info.z*(.77+.43*shape.y);
 vec2 r=spindle?vec2(.41+.32*shape.z,.206+.082*seed):kind==13.?vec2(.53):kind==2.?vec2(.47,.44):vec2(.395);
 vec2 offset=mat2(cos(angle),sin(angle),-sin(angle),cos(angle))*(r*q*size);
 st=q;
 gl_Position=clip(view*(p-center)+vec3(offset,0.));
}`
export const cf=`#version 300 es
precision highp float;
in vec3 col;
in vec2 st;
flat in float kind,seed;
out vec4 outColor;
`+noise+`
void main(){
 vec2 p=st;
 bool spindle=kind==1.||kind==5.;
 bool inner=kind==13.;
 float g=grain(vec3(st*9.,seed*51.));
 if(spindle){
  p.y+=.24*sin(p.x*(2.+seed*3.)+seed*49.)+.08*p.x;
  p.y/=max(.06,.74-.58*abs(p.x)+.12*cos(seed*71.+p.x*6.));
 }else if(inner){
  float a=atan(p.y,p.x);
  p/= .55+.36*pow(.5+.5*cos(6.*a+seed*16.+g),5.);
 }
 float d=kind==2.?pow(pow(abs(p.x),3.3)+pow(abs(p.y),3.3),.606):dot(p,p);
 if(d>.84+.18*g)discard;
 float light=.58+.22*sqrt(1.-min(1.,d))+.12*(p.y-p.x)+.33*g;
 vec2 k=p*vec2(spindle?4.3:2.22,2.64)+vec2(.36-seed*.72,seed*.45-.24);
 float nucleus=1.-smoothstep(.65,1.13,length(k)+.28*g);
 vec3 c=col*(light+.09*h(vec3(floor(st*96.),seed)));
 c=mix(c,vec3(.27,.07,.23)+vec3(.45,.22,.39)*g*g,nucleus*.92);
 float rim=smoothstep(.54,.97,d);
 c+=vec3(.33,.21,.17)*rim;
 if(kind==2.||inner){
  c=mix(c,vec3(.62,.29,.26)+.14*g,.22);
  c=mix(c,vec3(.28,.07,.23)+vec3(.29,.13,.27)*g,nucleus*.83);
 }
 // Keep translucent cytoplasm in the legend hue under transmitted light.
 if(kind==1.)c=mix(col*(.97+.18*g)+.17*rim,col*.49,nucleus*.78);
 float alpha=kind==1.?.47+.16*nucleus+.19*rim:inner?.89:.94;
 outColor=vec4(c,alpha);
}`
export function renderer(canvas,gl){
 const g=gl
 function program(v,f){
  const p=g.createProgram()
  for(const [type,src] of [[g.VERTEX_SHADER,v],[g.FRAGMENT_SHADER,f]]){
   const s=g.createShader(type);g.shaderSource(s,src);g.compileShader(s)
   if(!g.getShaderParameter(s,g.COMPILE_STATUS))throw Error(g.getShaderInfoLog(s))
   g.attachShader(p,s);g.deleteShader(s)
  }
  g.linkProgram(p)
  if(!g.getProgramParameter(p,g.LINK_STATUS))throw Error(g.getProgramInfoLog(p))
  return p
 }
 const body=program(vs,fs),sites=program(cv,cf)
 const buffers=new Map()
 function buffer(a,target=g.ARRAY_BUFFER){
  if(!buffers.has(a)){
   const b=g.createBuffer();buffers.set(a,b);g.bindBuffer(target,b);g.bufferData(target,a,g.STATIC_DRAW)
  }else g.bindBuffer(target,buffers.get(a))
 }
 function attr(i,n,stride,o,div=0){
  g.enableVertexAttribArray(i);g.vertexAttribPointer(i,n,g.FLOAT,false,stride*4,o*4);g.vertexAttribDivisor(i,div)
 }
 function use(p,cam){
  g.useProgram(p)
  const u=k=>g.getUniformLocation(p,k)
  g.uniformMatrix3fv(u('view'),false,cam.m)
  g.uniform3fv(u('center'),cam.center)
  g.uniform2fv(u('scale'),cam.scale)
  g.uniform2fv(u('pan'),cam.pan)
  return u
 }
 let keep
 function mineral(bytes){
  const tex=g.createTexture()
  g.bindTexture(g.TEXTURE_3D,tex)
  g.texParameteri(g.TEXTURE_3D,g.TEXTURE_MIN_FILTER,g.LINEAR)
  g.texParameteri(g.TEXTURE_3D,g.TEXTURE_MAG_FILTER,g.LINEAR)
  g.texImage3D(g.TEXTURE_3D,0,g.R8,64,64,64,0,g.RED,g.UNSIGNED_BYTE,bytes)
 }
 function begin(){
  keep=new Set()
  g.depthMask(true);g.clearColor(0,0,0,0);g.clear(g.COLOR_BUFFER_BIT|g.DEPTH_BUFFER_BIT)
  g.enable(g.DEPTH_TEST);g.enable(g.BLEND);g.blendFuncSeparate(g.SRC_ALPHA,g.ONE_MINUS_SRC_ALPHA,g.ONE,g.ONE_MINUS_SRC_ALPHA)
 }
 function draw(cam,meshes,sprites){
  const [x,y,w,h]=cam.rect
  g.viewport(x,canvas.height-y-h,w,h)
  const u=use(body,cam)
  for(const m of meshes){
   if(!m.xyz?.length||m.opacity===0)continue
   keep.add(m.xyz);buffer(m.xyz);attr(0,3,6,0);attr(1,3,6,3)
   const field=m.strain||m.share
   if(field){keep.add(field);buffer(field);attr(2,1,1,0)}
   else g.disableVertexAttribArray(2)
   g.uniform3fv(u('dye'),rgb(m.color||palette[m.type]||'#ca698c'))
   g.uniform1i(u('jaw'),m.jaw?1:0);g.uniform1i(u('fractional'),m.share?1:0)
   g.uniform4fv(u('plate'),m.plate||[1,-1,1,-1])
   g.uniform4fv(u('cut'),m.cut||[0,0,0,0])
   g.uniform1f(u('alpha'),m.opacity??1)
   g.uniform1i(u('heat'),m.strain?1:0);g.uniform1i(u('code'),m.type)
   g.depthMask(m.opacity==null||m.opacity>.63)
   if(m.index){keep.add(m.index);buffer(m.index,g.ELEMENT_ARRAY_BUFFER);g.drawElements(g.TRIANGLES,m.index.length,g.UNSIGNED_INT,0)}
   else g.drawArrays(g.LINES,0,m.xyz.length/6)
  }
  if(sprites?.length){
   use(sites,cam);keep.add(sprites);buffer(sprites);g.depthMask(true)
   for(let i=0;i<4;i++)attr(i,3,12,i*3,1)
   g.drawArraysInstanced(g.TRIANGLE_STRIP,0,4,sprites.length/12)
   for(let i=0;i<4;i++)g.vertexAttribDivisor(i,0)
   g.disableVertexAttribArray(3)
  }
 }
 return {mineral,begin,draw,end(){for(const [a,b] of buffers)if(!keep.has(a)){g.deleteBuffer(b);buffers.delete(a)}}}
}
