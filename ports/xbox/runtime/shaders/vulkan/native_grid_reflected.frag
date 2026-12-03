#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
layout(location=1) in vec2 uv;
layout(location=2) in float fog_factor;
layout(location=3) in vec2 lightmap_uv;
layout(location=4) in vec2 reflection_uv;
layout(set=0,binding=1) uniform sampler2D base_texture;
layout(set=0,binding=2) uniform sampler2D lightmap_texture;
layout(set=0,binding=3) uniform sampler2D reflection_texture;
layout(location=0) out vec4 rgba;
void main() {
 vec4 base=texture(base_texture,uv), light=texture(lightmap_texture,lightmap_uv);
 vec4 reflection=texture(reflection_texture,reflection_uv);
 precise vec3 product=base.rgb*light.rgb;
 precise vec3 combined=clamp(product+product,-1.0,1.0);
 combined=clamp(combined+reflection.rgb*base.a,-1.0,1.0);
 precise float f=clamp(fog_factor,0.0,1.0);
 rgba=vec4(clamp(f*combined+(1.0-f)*raster.fog_color.rgb,0.0,1.0),1.0);
 native_finish_fragment(rgba);
}
