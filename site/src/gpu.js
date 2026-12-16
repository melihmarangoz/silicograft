export const quad=`#version 300 es
out vec2 uv;
void main(){
  vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1)*2.;
  gl_Position=vec4(p*2.-1.,0.,1.);
  uv=vec2(p.x,1.-p.y);
}`

export const sectionFragment=`#version 300 es
precision highp float;
in vec2 uv;
out vec4 result;
vec4 colour;
uniform highp sampler2D baseMap, first, second, micro;
uniform float fraction;
uniform highp sampler3D lattice;
float foam(vec3 p){return texture(lattice,p).r;}
vec4 field(vec2 p){return mix(texture(first,p),texture(second,p),fraction);}
void over(vec3 pigment,float a){
  a=clamp(a,0.,1.);
  colour=vec4(pigment*a,a)+colour*(1.-a);
}
void main(){
  colour=texture(baseMap,uv);
  result=colour;
  vec2 xy=uv*vec2(100.,190.)-vec2(0.,35.);
  if(xy.y<1.||xy.y>=119.)return;
  vec2 p=xy/vec2(100.,240.);
  vec4 v=field(p), aux=field(p+vec2(0.,.5));
  if(v.x+v.y+dot(aux,vec4(1.))<.001)return;
  // Sample two spatial scales in tissue coordinates to prevent sliding as the camera advances.
  vec4 n=texture(micro,xy*.036)-.5;
  vec4 q=texture(micro,mat2(.147,.18,-.18,.147)*xy)-.5;
  float trab=n.r+.43*q.r;
  float spindle=n.g+.21*q.g;
  vec2 dx=vec2(.005,0.),dy=vec2(0.,1./480.);
  vec4 l=field(p-dx),r=field(p+dx),u=field(p-dy),d=field(p+dy);
  vec2 grad=vec2(l.x-r.x,u.x-d.x);
  float rim=length(grad);
  float caustic=rim*(.67+spindle)+.14*n.a;
  // Translucent cell-rich layer, seen against the transmitted light.
  over(vec3(.82,.33,.52)+vec3(.22,.47,.46)*spindle+vec3(.20,.48,.38)*caustic,
       v.x*(.46+.63*spindle+.26*n.a)+.86*rim);
  over(vec3(.97,.41,.28)+.24*spindle,aux.z*.68);
  over(vec3(.47,.79,.93)+.16*n.a+.22*rim,aux.x*.90);
  over(vec3(.91,.39,.61)+vec3(.12,.27,.25)*n.b,aux.y*(.89+.20*n.b));
  over(vec3(.86,.56,.16)+.41*trab,aux.w);
  if(v.y>.012 && v.z>0.){
    // A shallow optical section. Look through the openings, then shade the first
    // strut each ray reaches with its own normal, occlusion and cast shadow.
    vec3 q0=vec3(xy*5.,dot(xy,vec2(.39,.53)))/64.;
    float cut=v.z, transmission=1.;
    vec3 light=vec3(-.44,-.62,-.65);
    vec3 lit=vec3(0.);
    float aa=.055+.13*min(1.,700./float(textureSize(baseMap,0).x));
    for(int i=0;i<5;i++){
      vec3 q=q0+vec3(.13,.17,1.)*(float(i)*.39/64.);
      float solid=cut>=1.?1.:1.-smoothstep(cut-aa,cut+aa,foam(q));
      if(solid<.008)continue;
      vec3 e=vec3(.011,0.,0.);
      vec3 norm=normalize(vec3(foam(q+e)-foam(q-e),foam(q+e.yxy)-foam(q-e.yxy),foam(q+e.yyx)-foam(q-e.yyx)) + vec3(0.,0.,-.15));
      float shade=smoothstep(cut-.25,cut+.12,foam(q+light*.029));
      float key=max(dot(norm,light),0.);
      float wet=pow(max(dot(norm,normalize(light-vec3(0,0,1))),0.),12.);
      float bands=mix(.15*trab,.12*n.b,v.w);
      vec3 ivory=mix(vec3(1.,.89,.68),vec3(.69,.87,.99),v.w);
      float intensity=(.67+.52*key+.18*shade+bands)*(1.-.108*float(i));
      lit+=transmission*solid*(ivory*intensity+vec3(.095,.036,.023)+.29*wet*shade);
      transmission*=1.-solid;
      if(transmission<.02)break;
    }
    float alpha=smoothstep(.018,.38,v.y);
    colour=vec4(lit,1.-transmission)*alpha+colour*(1.-alpha*(1.-transmission));
  }
  result=colour;
}`

export function pipeline(canvas,fragment,names){
  const g=canvas.getContext('webgl2',{antialias:false,depth:false,powerPreference:'low-power'})
  if(!g)return null
  const program=g.createProgram()
  for(const [kind,src] of [[g.VERTEX_SHADER,quad],[g.FRAGMENT_SHADER,fragment]]){
    const shader=g.createShader(kind)
    g.shaderSource(shader,src)
    g.compileShader(shader)
    g.attachShader(program,shader)
    g.deleteShader(shader)
  }
  g.linkProgram(program)
  if(!g.getProgramParameter(program,g.LINK_STATUS))throw Error(g.getProgramInfoLog(program))
  g.useProgram(program)
  const loc=name=>g.getUniformLocation(program,name)
  const textures=names.map((name,i)=>{
    const tex=g.createTexture()
    g.activeTexture(g.TEXTURE0+i)
    g.bindTexture(g.TEXTURE_2D,tex)
    for(const k of [g.TEXTURE_MAG_FILTER,g.TEXTURE_MIN_FILTER])g.texParameteri(g.TEXTURE_2D,k,g.LINEAR)
    for(const k of [g.TEXTURE_WRAP_S,g.TEXTURE_WRAP_T])g.texParameteri(g.TEXTURE_2D,k,name==='micro'?g.REPEAT:g.CLAMP_TO_EDGE)
    g.uniform1i(loc(name),i)
    return tex
  })
  function upload(i,image,w,h){
    g.activeTexture(g.TEXTURE0+i)
    g.bindTexture(g.TEXTURE_2D,textures[i])
    if(w)g.texImage2D(g.TEXTURE_2D,0,g.RGBA,w,h,0,g.RGBA,g.UNSIGNED_BYTE,image)
    else {
      g.texImage2D(g.TEXTURE_2D,0,g.RGBA,g.RGBA,g.UNSIGNED_BYTE,image)
      g.generateMipmap(g.TEXTURE_2D)
      g.texParameteri(g.TEXTURE_2D,g.TEXTURE_MIN_FILTER,g.LINEAR_MIPMAP_LINEAR)
    }
  }
  function paint(w,h){
    if(canvas.width!==w||canvas.height!==h){
      canvas.width=w;canvas.height=h
      g.viewport(0,0,w,h)
    }
    g.drawArrays(g.TRIANGLES,0,3)
  }
  return {g,loc,upload,paint}
}

export function renderer(canvas){
  const pipe=pipeline(canvas,sectionFragment,['baseMap','first','second','micro'])
  if(!pipe)return null
  const {g,loc,upload,paint}=pipe
  const fraction=loc('fraction')
  let previous
  return {
    setBase({w,h,base,grain,foam}){
      g.activeTexture(g.TEXTURE4)
      g.bindTexture(g.TEXTURE_3D,g.createTexture())
      g.texImage3D(g.TEXTURE_3D,0,g.R8,64,64,64,0,g.RED,g.UNSIGNED_BYTE,foam)
      g.texParameteri(g.TEXTURE_3D,g.TEXTURE_MIN_FILTER,g.LINEAR)
      g.uniform1i(loc('lattice'),4)
      upload(0,new Uint8Array(base),w,h)
      upload(3,grain,256,256)
    },
    draw(first,second,t,scale){
      if(first!==previous){
        upload(1,first,200,480)
        upload(2,second,200,480)
        previous=first
      }
      g.uniform1f(fraction,t)
      paint(scale*100,scale*190)
    }
  }
}
