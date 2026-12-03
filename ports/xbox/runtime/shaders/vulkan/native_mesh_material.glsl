#include "native_fog_fragment.glsl"
layout(location=0) in vec4 primary;
layout(location=1) in vec2 uv;
layout(location=2) in float fog_factor;
layout(set=0,binding=1) uniform sampler2D base_texture;
#ifdef SSX3_MESH_REFLECTED
layout(location=4) in vec2 detail_uv;
layout(location=5) in vec2 reflected_uv;
layout(set=0,binding=2) uniform sampler2D detail_texture;
layout(set=0,binding=3) uniform sampler2D reflection_texture;
#endif
layout(location=0) out vec4 rgba;
void main() {
 vec4 base=texture(base_texture,uv);
 /* The first source stage writes its AB+CD sum to R0; primary alpha is
  * the CD term. The final alpha selects the original base texture alpha. */
 precise vec3 combined=clamp(base.rgb*primary.rgb+vec3(primary.a),-1.0,1.0);
#ifdef SSX3_MESH_REFLECTED
 vec3 detail=texture(detail_texture,detail_uv).rgb;
 vec3 reflection=texture(reflection_texture,reflected_uv).rgb;
 combined=clamp(detail*reflection+combined,-1.0,1.0);
#endif
 precise float f=clamp(fog_factor,0.0,1.0);
 rgba=vec4(clamp(f*max(combined,vec3(0.0))+(1.0-f)*raster.fog_color.rgb,0.0,1.0),clamp(base.a,0.0,1.0));
 native_finish_fragment(rgba);
}
