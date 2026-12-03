#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
layout(location=1) in vec2 uv;
layout(location=2) in float fog_factor;
layout(set=0,binding=1) uniform sampler2D base_texture;
layout(location=0) out vec4 rgba;
void main() {
 vec4 base=texture(base_texture,uv);
 precise float f=clamp(fog_factor,0.0,1.0);
 rgba=vec4(clamp(f*base.rgb,0.0,1.0),clamp(base.a,0.0,1.0));
 native_finish_fragment(rgba);
}
