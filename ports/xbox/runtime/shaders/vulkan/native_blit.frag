#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_alpha_test.glsl"
layout(location=1) smooth in vec2 uv;
layout(set=0,binding=1) uniform sampler2D tex;
layout(location=0) out vec4 rgba;
layout(constant_id=0) const bool ssx3_alpha_discard=false;
/* Source 30E750 routes sampled RGB through R0 and selects inverted zero for
 * final alpha. Admission remains disabled until NV combiner and coordinate
 * conventions are independently qualified. */
void main() {
    if(ssx3_alpha_discard)discard;
    rgba=vec4(texture(tex,uv).rgb,1.0);
    if(!native_alpha_pass(rgba.a))discard;
    precise float depth=clamp(gl_FragCoord.z,0.0,1.0);
    precise float scaled_depth=depth*16777215.0;
    gl_FragDepth=roundEven(scaled_depth)/16777215.0;
}
