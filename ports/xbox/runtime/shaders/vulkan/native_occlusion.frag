#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
layout(location=0) in vec4 primary;
layout(location=0) out vec4 rgba;
void main() {
 /* The original single-stage material forwards primary RGB; final G is
  * inverted zero, so alpha is one. It has no texture or fog dependency. */
 rgba=vec4(clamp(primary.rgb,0.0,1.0),1.0);
 native_finish_fragment(rgba);
}
