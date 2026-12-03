#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_alpha_test.glsl"

layout(location = 0) smooth in vec4 primary;
layout(location = 1) smooth in vec2 uv;
layout(set = 0, binding = 1) uniform sampler2D tex;
layout(location = 0) out vec4 rgba;

layout(constant_id=0) const bool ssx3_alpha_discard=false;
void main() {
    if (ssx3_alpha_discard) discard;
    // Literal 30BCD8: one combiner writes R0 = texture0 * primary. The final
    // combiner mixes secondary.rgb and R0.rgb using secondary.a. Qualified
    // unwritten secondary=(0,0,0,1) therefore selects R0, including its alpha.
    // Actual per-draw sampler state is linear/repeat or linear/clamp-to-edge.
    precise vec4 r0 = texture(tex, uv) * primary;
    rgba = r0;
    if(!native_alpha_pass(rgba.a))discard;

    // Explicit native logical-D24 policy on the actual D32_SFLOAT_S8_UINT
    // attachment; this does not claim original NV2A depth-rounding fidelity.
    precise float depth = clamp(gl_FragCoord.z, 0.0, 1.0);
    precise float scaled_depth = depth * 16777215.0;
    precise float logical_depth = roundEven(scaled_depth) / 16777215.0;
    gl_FragDepth = logical_depth;
    // RGB-only attachment writes and SRC_ALPHA blending are pipeline state;
    // preserve the real fragment alpha as the blend factor.
}
