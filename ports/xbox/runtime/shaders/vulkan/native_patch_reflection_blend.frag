#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
#ifndef SSX3_NATIVE_PATCH_DISABLED
#define SSX3_NATIVE_PATCH_DISABLED 0
#endif
layout(location=0) in vec4 primary;
layout(location=1) in vec2 uv;
layout(location=2) in float fog_factor;
layout(location=3) in vec2 reflection_uv;
#if !(SSX3_NATIVE_PATCH_DISABLED & 1)
layout(set=0,binding=1) uniform sampler2D base_texture;
#endif
#if !(SSX3_NATIVE_PATCH_DISABLED & 2)
layout(set=0,binding=2) uniform sampler2D detail_texture;
#endif
layout(location=0) out vec4 rgba;
void main() {
 // A disabled native stage has the documented NV2A semantic value.
 // No texture/sampler owner is created or sampled for that stage.
#if SSX3_NATIVE_PATCH_DISABLED & 1
 vec4 base=vec4(0.0,0.0,0.0,1.0);
#else
 vec4 base=texture(base_texture,uv);
#endif
#if SSX3_NATIVE_PATCH_DISABLED & 2
 vec4 detail=vec4(0.0,0.0,0.0,1.0);
#else
 vec4 detail=texture(detail_texture,reflection_uv);
#endif
 precise vec4 first=clamp(primary+primary,-1.0,1.0);
 precise vec3 stage=clamp(base.rgb*first.rgb+detail.rgb,-1.0,1.0);
 precise vec3 combined=stage*base.a;
 precise float f=clamp(fog_factor,0.0,1.0);
 rgba=vec4(clamp(f*max(combined,vec3(0.0))+(1.0-f)*raster.fog_color.rgb,0.0,1.0),base.a);
 native_finish_fragment(rgba);
}
