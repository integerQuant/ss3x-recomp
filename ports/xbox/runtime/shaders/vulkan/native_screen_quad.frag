#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
layout(location=0) in vec4 primary;
layout(location=1) in vec2 uv;
layout(set=0,binding=1) uniform sampler2D base_texture;
layout(location=0) out vec4 rgba;
void main() {
 /* The source material's single stage multiplies texture and primary color;
  * its final selector forwards that stage without a fog mix. */
 rgba=clamp(texture(base_texture,uv)*primary,0.0,1.0);
 native_finish_fragment(rgba);
}
