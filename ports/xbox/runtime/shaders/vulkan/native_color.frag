#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_alpha_test.glsl"
layout(location=0) smooth in vec4 primary;
layout(location=1) smooth in vec4 secondary;
layout(location=2) smooth in float fog_factor;
layout(push_constant) uniform Combiner { uint operands[27]; uint padding; vec4 fog_color; } combiner;
layout(location=0) out vec4 rgba;
vec4 src(uint which,uint alpha,vec4 r0){
 vec4 v=which==1u?primary:which==2u?secondary:
        which==3u?vec4(combiner.fog_color.rgb,clamp(fog_factor,0.0,1.0)):
        which==4u?r0:vec4(0.0);
 return alpha!=0u?v.aaaa:v;
}
vec4 mapped(uint m,vec4 v){
 v=clamp(v,-1.0,1.0);
 if(m==0u)return max(v,0.0);
 if(m==1u)return 1.0-clamp(v,0.0,1.0);
 if(m==2u)return 2.0*max(v,0.0)-1.0;
 if(m==3u)return 1.0-2.0*max(v,0.0);
 if(m==4u)return max(v,0.0)-0.5;
 if(m==5u)return 0.5-max(v,0.0);
 return m==6u?v:-v;
}
vec4 getv(uint i,vec4 r){uint j=i*3u;return mapped(combiner.operands[j+2u],src(combiner.operands[j],combiner.operands[j+1u],r));}
layout(constant_id=0) const bool ssx3_alpha_discard=false;
void main(){
 if (ssx3_alpha_discard) discard;
 vec4 zero=vec4(0.0);
 precise vec4 a=getv(0u,zero)*getv(1u,zero);
 precise vec4 b=getv(2u,zero)*getv(3u,zero);
 precise vec4 r=clamp(vec4(a.rgb,b.a),-1.0,1.0);
 vec4 A=getv(4u,r),B=getv(5u,r);
 vec4 C=getv(6u,r),D=getv(7u,r);
 precise vec3 final_rgb=A.rgb*B.rgb+(1.0-A.rgb)*C.rgb+D.rgb;
 rgba=clamp(vec4(final_rgb,getv(8u,r).a),0.0,1.0);
 if(!native_alpha_pass(rgba.a))discard;
 precise float depth=clamp(gl_FragCoord.z,0.0,1.0);
 gl_FragDepth=roundEven(depth*16777215.0)/16777215.0;
}
