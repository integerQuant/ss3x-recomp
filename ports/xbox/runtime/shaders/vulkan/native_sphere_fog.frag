#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
layout(location=0) in vec4 primary;
layout(location=1) in vec2 uv;
layout(location=2) in float fog_factor;
layout(set=0,binding=1) uniform sampler2D base_texture;
layout(location=0) out vec4 rgba;
void main() {
 vec4 base=texture(base_texture,uv);
 precise float f=clamp(fog_factor,0.0,1.0);
 precise float alpha=clamp(base.a*primary.a,0.0,1.0);
 rgba=vec4(clamp(f*primary.rgb+(1.0-f)*raster.fog_color.rgb,0.0,1.0),alpha);
 native_finish_fragment(rgba);
}
