#include "alpha_test.glsl"
#ifndef SSX3_NATIVE_NO_ALPHA_TEST
layout(constant_id=0) const bool ssx3_alpha_discard=false;
#endif
void native_finish_fragment(vec4 color) {
#ifndef SSX3_NATIVE_NO_ALPHA_TEST
 if (ssx3_alpha_discard || !native_alpha_pass(color.a)) discard;
#endif
#ifndef SSX3_NATIVE_NO_FRAG_DEPTH
 precise float depth=clamp(gl_FragCoord.z,0.0,1.0);
 precise float scaled_depth=depth*16777215.0;
 gl_FragDepth=roundEven(scaled_depth)/16777215.0;
#endif
}
