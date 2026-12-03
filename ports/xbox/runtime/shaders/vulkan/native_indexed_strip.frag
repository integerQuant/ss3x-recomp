#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
layout(location=0) in vec4 primary;
layout(location=1) in vec2 uv;
layout(location=2) in float fog_factor;
layout(set=0,binding=1) uniform sampler2D base_texture;
layout(location=0) out vec4 rgba;
void main() {
 /* The two source stages first sum two texture/primary products, then add
  * that result to its product with the fixed stage color 0xff0d0d0d. */
 precise vec3 base=texture(base_texture,uv).rgb;
 precise vec3 product=base*primary.rgb;
 precise vec3 first=clamp(product+product,-1.0,1.0);
 precise vec3 second=clamp(first*(13.0/255.0)+first,-1.0,1.0);
 precise float fog=clamp(fog_factor,0.0,1.0);
 rgba=vec4(clamp(fog*max(second,vec3(0.0))+(1.0-fog)*raster.fog_color.rgb,0.0,1.0),clamp(primary.a,0.0,1.0));
 native_finish_fragment(rgba);
}
