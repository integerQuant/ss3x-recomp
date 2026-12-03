#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
layout(location=0) in vec4 primary;
layout(location=1) in vec2 uv;
layout(location=2) in float fog_factor;
layout(set=0,binding=1) uniform sampler2D base_texture;
layout(location=0) out vec4 rgba;
void main() {
 /* Both source combiner outputs apply a factor of two before saturation. */
 precise vec4 color=clamp((texture(base_texture,uv)*primary)*2.0,-1.0,1.0);
 precise float fog=clamp(fog_factor,0.0,1.0);
 rgba=vec4(clamp(fog*color.rgb+(1.0-fog)*raster.fog_color.rgb,0.0,1.0),clamp(color.a,0.0,1.0));
 native_finish_fragment(rgba);
}
