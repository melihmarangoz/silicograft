// A close view of the same scaffold. Light the actual walls along the ray.
vec2 uv=(gl_FragCoord.xy-.5*res)/res.y;
vec3 ro=vec3(0,0,11.)*rot,rd=normalize(vec3(uv*SPAN,-11.))*rot;
float t=march(ro,rd);
if(t<0.) {outColor=vec4(0.);return;}
vec3 p=ro+t*rd, n=nrm(p,.002),l=normalize(vec3(-.57,.8,.51))*rot;
float ao=0.,occ=1.;
for(int i=1;i<6;i++){
 float r=.013*float(i);
 ao+=max(0.,1.-map(p+n*r)/r);
 occ=min(occ,clamp(2.1*map(p+n*.006+l*r)/r,0.,1.));
}
float facing=clamp(dot(n,-rd),0.,1.);
float depth=smoothstep(-.196,.193,(rot*p).z);
float light=(.26+.27*facing+.62*max(0.,dot(n,l))*(.18+.82*occ))*exp(-.245*ao)*(.35+.75*depth);
float transmit=smoothstep(.0,.041,map(p-n*.039));
vec3 c=vec3(.18,.057,.04)+vec3(.95,.86,.74)*light;
c+=vec3(1.,.46,.22)*(.13*transmit+.22*pow(1.-facing,3.));
c+=vec3(.24,.33,.40)*max(0.,dot(n,vec3(.94,.21,.06)*rot))*depth;
c+=.13*pow(max(0.,dot(n,normalize(l-rd))),19.)*occ;
outColor=vec4(c,1.);}
