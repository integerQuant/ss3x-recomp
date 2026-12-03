#include "native_alpha_test.glsl"
layout(constant_id=0) const bool ssx3_alpha_discard=false;
void native_finish_fragment(vec4 color) {
 if (ssx3_alpha_discard || !native_alpha_pass(color.a)) discard;
 precise float depth=clamp(gl_FragCoord.z,0.0,1.0);
 precise float scaled_depth=depth*16777215.0;
 gl_FragDepth=roundEven(scaled_depth)/16777215.0;
}
