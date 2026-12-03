#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
layout(location=0) in vec4 primary;
layout(location=0) out vec4 rgba;
void main() {
 rgba=clamp(primary,0.0,1.0);
 native_finish_fragment(rgba);
}
