/* Fixed native numeric algorithms shared by the authored vertex effects.
 * F32 arithmetic uses explicit RTZ significands and flushes denormals. */
invariant gl_Position;
uint native_gpu_input(float x) {
 uint b=floatBitsToUint(x);
 return (b&0x7f800000u)==0u ? b&0x80000000u : b;
}
float native_gpu_mul(float x,float y) {
 uint a=native_gpu_input(x),b=native_gpu_input(y);
 uint aa=a&0x7fffffffu,bb=b&0x7fffffffu;
 if(aa==0u||bb==0u)return 0.0;
 if(aa>0x7f800000u||bb>0x7f800000u)return uintBitsToFloat(0x7fc00000u);
 uint sign=(a^b)&0x80000000u;
 if(aa==0x7f800000u||bb==0x7f800000u)return uintBitsToFloat(sign|0x7f800000u);
 uint hi,lo;umulExtended((a&0x7fffffu)|0x800000u,(b&0x7fffffu)|0x800000u,hi,lo);
 int exponent=int(aa>>23)+int(bb>>23)-127;
 uint mantissa;
 if((hi&0x8000u)!=0u){mantissa=(hi<<8)|(lo>>24);exponent++;}
 else mantissa=(hi<<9)|(lo>>23);
 if(exponent>=255)return uintBitsToFloat(sign|0x7f7fffffu);
 if(exponent<=0)return uintBitsToFloat(sign);
 return uintBitsToFloat(sign|(uint(exponent)<<23)|(mantissa&0x7fffffu));
}
uint native_gpu_shift_jam(uint x,uint distance) {
 if(distance==0u)return x;
 if(distance>=32u)return x==0u?0u:1u;
 return (x>>distance)|uint((x<<(32u-distance))!=0u);
}
float native_gpu_add(float x,float y) {
 uint a=native_gpu_input(x),b=native_gpu_input(y);
 uint aa=a&0x7fffffffu,bb=b&0x7fffffffu;
 if(aa>0x7f800000u||bb>0x7f800000u)return uintBitsToFloat(0x7fc00000u);
 if(aa==0x7f800000u||bb==0x7f800000u){
  if(aa==bb&&((a^b)&0x80000000u)!=0u)return uintBitsToFloat(0x7fc00000u);
  return uintBitsToFloat(aa==0x7f800000u?a:b);
 }
 if(aa==0u)return uintBitsToFloat(bb==0u?0u:b);
 if(bb==0u)return uintBitsToFloat(a);
 if(aa<bb){uint t=a;a=b;b=t;t=aa;aa=bb;bb=t;}
 int exponent=int(aa>>23);
 uint ma=((a&0x7fffffu)|0x800000u)<<3;
 uint mb=((b&0x7fffffu)|0x800000u)<<3;
 mb=native_gpu_shift_jam(mb,uint(exponent-int(bb>>23)));
 uint sum;
 if(((a^b)&0x80000000u)==0u){
  sum=ma+mb;
  if((sum&0x8000000u)!=0u){sum=native_gpu_shift_jam(sum,1u);exponent++;}
 }else{
  sum=ma-mb;
  if(sum==0u)return 0.0;
  int shift=26-findMSB(sum);
  sum<<=uint(shift);exponent-=shift;
 }
 uint sign=a&0x80000000u;
 if(exponent>=255)return uintBitsToFloat(sign|0x7f7fffffu);
 if(exponent<=0)return uintBitsToFloat(sign);
 return uintBitsToFloat(sign|(uint(exponent)<<23)|((sum>>3)&0x7fffffu));
}
/* NV_vertex_program specifies signed-class comparisons for SGE/SLT.
 * MIN/MAX preserve their source operand selection for equal signed zeros;
 * arithmetic NaNs are canonical positive NaNs. NV2A exceptional-value
 * qualification remains separate from this published ISA reconstruction. */
uint native_gpu_order_key(uint value) {
 return (value&0x80000000u)!=0u?~value:value^0x80000000u;
}
bool native_gpu_less(float a,float b) {
 return native_gpu_order_key(native_gpu_input(a))<native_gpu_order_key(native_gpu_input(b));
}
float native_gpu_min(float a,float b) {
 uint x=native_gpu_input(a),y=native_gpu_input(b);
 if((x&0x7fffffffu)>0x7f800000u||(y&0x7fffffffu)>0x7f800000u)return uintBitsToFloat(0x7fc00000u);
 return uintBitsToFloat(uintBitsToFloat(x)<uintBitsToFloat(y)?x:y);
}
float native_gpu_max(float a,float b) {
 uint x=native_gpu_input(a),y=native_gpu_input(b);
 if((x&0x7fffffffu)>0x7f800000u||(y&0x7fffffffu)>0x7f800000u)return uintBitsToFloat(0x7fc00000u);
 return uintBitsToFloat(uintBitsToFloat(x)>=uintBitsToFloat(y)?x:y);
}
float native_gpu_dot(vec4 a,vec4 b) {
 float x=native_gpu_mul(a.x,b.x),y=native_gpu_mul(a.y,b.y);
 float z=native_gpu_mul(a.z,b.z),w=native_gpu_mul(a.w,b.w);
 return native_gpu_add(native_gpu_add(native_gpu_add(x,y),z),w);
}
float native_gpu_unclamped_reciprocal(float x) {
 uint a=native_gpu_input(x),m=(a&0x7fffffu)|0x800000u;
 uint sign=a&0x80000000u,absolute=a&0x7fffffffu;
 if(absolute>0x7f800000u)return uintBitsToFloat(0x7fc00000u);
 if(absolute==0u)return uintBitsToFloat(sign|0x7f800000u);
 if(absolute==0x7f800000u)return uintBitsToFloat(sign);
 int exponent=254-int(absolute>>23);
 uint quotient=0x800000u;
 if(m!=0x800000u){
  exponent--;uint remainder=0x800000u;quotient=0u;
  for(int bit=23;bit>=0;bit--){
   remainder<<=1;
   if(remainder>=m){remainder-=m;quotient|=1u<<uint(bit);}
  }
 }
 if(exponent<=0)return uintBitsToFloat(sign);
 if(exponent>=255)return uintBitsToFloat(sign|0x7f800000u);
 return uintBitsToFloat(sign|(uint(exponent)<<23)|(quotient&0x7fffffu));
}
float native_gpu_reciprocal(float x) {
 uint bits=floatBitsToUint(native_gpu_unclamped_reciprocal(x));
 uint magnitude=bits&0x7fffffffu,sign=bits&0x80000000u;
 if(magnitude>0x7f800000u)return uintBitsToFloat(0x7fc00000u);
 if(magnitude<0x1f800000u)return uintBitsToFloat(sign|0x1f800000u);
 if(magnitude>0x5f800000u)return uintBitsToFloat(sign|0x5f800000u);
 return uintBitsToFloat(bits);
}

float native_gpu_dot3(vec3 a,vec3 b) {
 return native_gpu_add(native_gpu_add(native_gpu_mul(a.x,b.x),native_gpu_mul(a.y,b.y)),native_gpu_mul(a.z,b.z));
}
/* Exact positive reciprocal root, truncated to 24 significant bits. The
 * original reciprocal-root operation permits an error below 2^-22; integer
 * comparison of the 72-bit product avoids device-dependent sqrt/division. */
float native_gpu_reciprocal_root(float value) {
 uint a=native_gpu_input(value)&0x7fffffffu;
 if(a==0u)return uintBitsToFloat(0x7f800000u);
 if(a>0x7f800000u)return uintBitsToFloat(0x7fc00000u);
 if(a==0x7f800000u)return 0.0;
 int e=int(a>>23)-127;
 uint m=(a&0x7fffffu)|0x800000u;
 int half_e=e>=0?e/2:-((-e+1)/2);
 bool odd=(e-2*half_e)!=0;
 if(!odd&&m==0x800000u)return uintBitsToFloat(uint(127-half_e)<<23);
 int exponent=126-half_e;
 uint upper_limit=odd?64u:128u; // 2^70 or 2^71 in a 72-bit comparison
 uint result=0u;
 for(int bit=23;bit>=0;bit--){
  uint candidate=result|(1u<<uint(bit));
  uint square_hi,square_lo;umulExtended(candidate,candidate,square_hi,square_lo);
  uint middle_a,low,upper,middle_b;
  umulExtended(square_lo,m,middle_a,low);
  umulExtended(square_hi,m,upper,middle_b);
  uint middle=middle_a+middle_b;upper+=uint(middle<middle_a);
  if(upper<upper_limit||(upper==upper_limit&&middle==0u&&low==0u))result=candidate;
 }
 return uintBitsToFloat((uint(exponent)<<23)|(result&0x7fffffu));
}
vec4 native_gpu_window_clip(vec3 window,float clip_w,vec4 extent) {
 precise float sx=trunc(window.x*16.0)/16.0,sy=trunc(window.y*16.0)/16.0;
 precise float nx=(2.0*sx)/extent.x;
 precise float ny=(2.0*sy)/extent.y;
 precise float nz=(2.0*window.z)/16777215.0;
 precise float cx=(nx-1.0)*clip_w;
 if(extent.w!=1.0)cx=cx*extent.w;
 precise float cy=(ny-1.0)*clip_w;
 precise float cz=(nz-1.0)*clip_w;
 precise float depth=(cz+clip_w)*0.5;
 return vec4(cx,cy,depth,clip_w);
}
vec4 native_gpu_geometry_clip(vec3 window,vec3 scaled,float w,vec4 extent) {
 if((floatBitsToUint(w)&0x7fffffffu)>=0x1f800000u)
  return native_gpu_window_clip(window,w,extent);
 precise vec2 xy=(2.0*scaled.xy)/extent.xy;
 xy.x=xy.x*extent.w;
 precise float z=scaled.z/16777215.0;
 return vec4(xy,z,0.0);
}
vec4 native_gpu_particle_clip(vec3 window,float w,float denominator,float diameter,
                              vec4 extent,out float point_size) {
 point_size=1.0;
 if(!(w>0.0 && denominator>0.0 && diameter>0.0 && window.z>=0.0 && window.z<=16777215.0)
    || isinf(denominator) || isinf(diameter))
  return vec4(0.0,0.0,-1.0,1.0);
 vec4 center=native_gpu_window_clip(window,w,extent);
 if(any(isnan(center)) || any(isinf(center)))return vec4(0.0,0.0,-1.0,1.0);
 point_size=diameter;
 return center;
}
