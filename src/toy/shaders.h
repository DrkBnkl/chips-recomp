/* GLSL sources. Solid parts are rounded boxes, sized per instance and coloured from the
   tile pictures, or baked pixel meshes with a colour per corner. */
#define GLSL "#version 330 core\n"
static const char *VS_SOLID=GLSL
"layout(location=0) in vec4 a; layout(location=1) in vec3 n;\n"
"layout(location=2) in vec4 m0; layout(location=3) in vec4 m1; layout(location=4) in vec4 m2;\n"
"layout(location=5) in vec4 size; layout(location=6) in vec4 color; layout(location=7) in vec4 mat; layout(location=8) in vec3 own;\n"
"uniform mat4 view; out vec3 P,N,L,C; flat out vec4 M; flat out vec3 X,Y,Z;\n"
"void main(){\n"
" int s=int(mat.w+.5); vec3 p=s>7?a.xyz:a.xyz*(size.xyz-size.w)+n*size.w;\n"
" P=vec3(dot(m0,vec4(p,1)),dot(m1,vec4(p,1)),dot(m2,vec4(p,1)));\n"
" N=vec3(dot(m0.xyz,n),dot(m1.xyz,n),dot(m2.xyz,n)); L=p; C=s>7?own:color.rgb; M=mat;\n"
" X=normalize(vec3(m0.x,m1.x,m2.x)); Y=normalize(vec3(m0.y,m1.y,m2.y)); Z=normalize(vec3(m0.z,m1.z,m2.z)); gl_Position=view*vec4(P,1); }\n";
static const char *FS_DEPTH=GLSL "void main(){}\n";
static const char *FS_SOLID=GLSL
"in vec3 P,N,L,C; flat in vec4 M; flat in vec3 X,Y,Z; out vec4 o;\n"
"uniform vec3 eye,sun,lampc[8]; uniform vec4 lamp[8]; uniform int lamps; uniform float span; uniform mat4 light,top; uniform sampler2DShadow shadow; uniform sampler2D height,tiles;\n"
"float h(vec2 p){ return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453); }\n"
"vec3 env(vec3 d,float r){\n"                      /* a photo studio: bright ceiling, two softboxes, warm table */
" vec3 c=mix(vec3(.30,.24,.20),vec3(.62,.70,.82),smoothstep(-.25,.85,d.y)); float w=mix(.03,.6,r);\n"
" vec3 z=normalize(vec3(-.45,.80,.42)),x=normalize(cross(vec3(0,1,0),z)),y=cross(z,x); float f=dot(d,z); vec2 q=vec2(dot(d,x),dot(d,y))/max(f,.001);\n"
" c+=step(0.,f)*smoothstep(.42+w,.42-w,abs(q.x))*smoothstep(.26+w,.26-w,abs(q.y))*vec3(5.2,4.9,4.5)*(1.-.75*r);\n"
" z=normalize(vec3(.75,.55,-.35)); x=normalize(cross(vec3(0,1,0),z)); y=cross(z,x); f=dot(d,z); q=vec2(dot(d,x),dot(d,y))/max(f,.001);\n"
" c+=step(0.,f)*smoothstep(.16+w,.16-w,abs(q.x))*smoothstep(.5+w,.5-w,abs(q.y))*vec3(1.6,2.0,2.6)*(1.-.75*r); return c; }\n"
"float shade(vec3 n){ vec4 q=light*vec4(P+n*.03,1); vec3 s=q.xyz*.5+.5; float a=h(gl_FragCoord.xy)*6.283, v=0.; mat2 R=mat2(cos(a),sin(a),-sin(a),cos(a));\n"
" for(int i=0;i<12;i++){ float r=sqrt((float(i)+.5)/12.),t=float(i)*2.39996; v+=texture(shadow,vec3(s.xy+R*vec2(cos(t),sin(t))*r*.0026,s.z-.0012)); } return v/12.; }\n"
"float occ(vec3 n){ vec4 q=top*vec4(P,1); vec2 s=q.xy*.5+.5; float v=0.,a=h(gl_FragCoord.yx+7.)*6.283;\n"
" for(int i=0;i<12;i++){ float r=.05+.40*(float(i)+.5)/12.,t=float(i)*2.39996+a; vec2 d=vec2(cos(t),sin(t))*r; float y=4.-8.*textureLod(height,s+vec2(d.x,-d.y)/span,0.).r;\n"
"  float e=y-P.y-n.y*.02; v+=clamp(e/(r+.12),0.,1.)*max(0.,.35+.65*dot(n,normalize(vec3(d.x,max(e,.0),d.y)+n*.001)))*smoothstep(1.6,.8,e); } return 1.-.85*v/12.*1.5; }\n"
"void main(){\n"
" vec3 n=normalize(N),v=normalize(eye-P),alb=C; float rough=M.x,glow=M.z,edge=1.; int s=int(M.w+.5);\n"
" vec2 g=(s==9?vec2(L.x+.5,L.y-.05):L.xz+.5)*12.; float fine=1.-smoothstep(.25,.7,max(fwidth(g.x),fwidth(g.y)));\n"   /* no pixel edges where they are too small to see */
" vec3 V=s==9?Y:Z; vec2 on=1.-abs(vec2(dot(n,X),dot(n,V)));\n"
" if(s==7){ vec2 q=clamp(floor(g-vec2(dot(n,X),dot(n,Z))*.1),0.,11.); alb=pow(texelFetch(tiles,ivec2(q.x,q.y+12.*floor(C.r+.5)),0).rgb,vec3(2.2)); edge=C.g; }\n"
" if(s>=7){ vec2 f=fract(g)-.5,b=smoothstep(.28,.5,abs(f))*on*edge*fine; n=normalize(n+(X*sign(f.x)*b.x+V*sign(f.y)*b.y)*.85); vec2 d=smoothstep(.40,.5,abs(f))*on; alb*=1.-.30*edge*fine*max(d.x,d.y); }\n"
" float sh=shade(n),ao=occ(n),nl=max(dot(n,sun),0.),nv=max(dot(n,v),.001); vec3 H=normalize(sun+v); float nh=max(dot(n,H),0.),a2=pow(max(rough,.08),4.);\n"
" vec3 amb=mix(vec3(.26,.26,.30),vec3(.42,.42,.46),n.y*.5+.5)*ao; vec3 key=vec3(1.60,1.58,1.55);\n"
" float wrap=max((dot(n,sun)+.25)/1.25,0.); vec3 dif=alb*(key*(mix(nl,wrap,.35))*sh+amb);\n"
" for(int i=0;i<lamps;i++){ vec3 d=lamp[i].xyz-P; float r=length(d),k=max(1.-r/lamp[i].w,0.); dif+=alb*lampc[i]*k*k*(max(dot(n,d/max(r,.01)),0.)*.8+.2); }\n"
" vec3 F0=vec3(.045),F=F0+(1.-F0)*pow(1.-nv,5.)*(1.-rough*.7); vec3 r=reflect(-v,n);\n"
" float D=a2/(3.1416*pow(nh*nh*(a2-1.)+1.,2.)); vec3 spec=F*(env(r,rough)*mix(ao,1.,.15)*mix(.55,1.,sh))+F0*min(D,40.)*nl*sh*key*.4;\n"
" vec3 c=dif+spec+alb*glow;\n"
" o=vec4(c,1); }\n";
static const char *VS_QUAD=GLSL "out vec2 uv; void main(){ uv=vec2(gl_VertexID&1,gl_VertexID>>1)*2.; gl_Position=vec4(uv*2.-1.,0,1); }\n";
/* bloom, film curve */
static const char *FS_POST=GLSL
"in vec2 uv; out vec4 o; uniform sampler2D img;\n"
"float h(vec2 p){ return fract(sin(dot(p,vec2(12.9898,78.233)))*43758.5453); }\n"
"void main(){ vec3 c=min(textureLod(img,uv,0.).rgb,vec3(12)); vec3 b=textureLod(img,uv,3.5).rgb*.4+textureLod(img,uv,5.).rgb*.35+textureLod(img,uv,6.).rgb*.25; c+=max(b-.75,0.)*.22;\n"
" vec2 q=uv-.5; c*=1.-dot(q,q)*.15; c*=.60; c=mix(c,vec3(1)-exp(-c*1.6),.35); c=pow(clamp(c,0.,1.),vec3(1./2.2));\n"
" float g=dot(c,vec3(.3,.59,.11)); c=mix(vec3(g),c,1.12); o=vec4(c+(h(gl_FragCoord.xy)-.5)/255.,1); }\n";
/* overlay: soft shadows, rounded panels, distance-field text, plain pictures */
static const char *VS_FLAT=GLSL "layout(location=0) in vec4 p; layout(location=1) in vec4 c; layout(location=2) in vec4 e; out vec2 uv; out vec4 col; flat out vec4 ex; uniform vec2 screen;\n"
"void main(){ uv=p.zw; col=c; ex=e; gl_Position=vec4(p.x/screen.x*2.-1.,1.-p.y/screen.y*2.,0,1); }\n";
static const char *FS_FLAT=GLSL "in vec2 uv; in vec4 col; flat in vec4 ex; out vec4 o; uniform sampler2D tex;\n"
"void main(){\n"
" if(ex.w<0.){ vec2 q=abs(uv)-ex.xy+ex.z; float d=length(max(q,0.))+min(max(q.x,q.y),0.)-ex.z; float a=1.-smoothstep(ex.w,-ex.w,d); o=vec4(col.rgb,col.a*a*a); }\n"
" else if(ex.w<.5){ vec2 q=abs(uv)-ex.xy+ex.z; float d=length(max(q,0.))+min(max(q.x,q.y),0.)-ex.z; float a=clamp(.5-d,0.,1.); float l=smoothstep(3.,0.,abs(d+2.))*.25*clamp(-uv.y/ex.y,0.,1.); o=vec4(col.rgb+l,col.a*a); }\n"
" else if(ex.w<1.5){ float d=(texture(tex,uv).r*255.-128.)/127.*7.*ex.x; o=vec4(col.rgb,col.a*clamp(d+ex.y+.5,0.,1.)); }\n"
" else o=vec4(texture(tex,uv).rgb,1.)*col; }\n";
