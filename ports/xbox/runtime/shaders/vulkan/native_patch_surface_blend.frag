#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
#ifndef SSX3_NATIVE_PATCH_DISABLED
#define SSX3_NATIVE_PATCH_DISABLED 0
#endif
layout(location=0) in vec4 primary;
layout(location=1) in vec2 uv;
layout(location=2) in float fog_factor;
#if !(SSX3_NATIVE_PATCH_DISABLED & 1)
layout(set=0,binding=1) uniform sampler2D base_texture;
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
 precise vec4 product=base*primary;
 precise vec4 stage=clamp(product+product,-1.0,1.0);
 // Original30D360 final EF is unsigned R0.rgb times texture0 alpha;
 // its independent G input is texture0 alpha, not the stage alpha.
 precise vec3 combined=max(stage.rgb,vec3(0.0))*base.a;
 precise float f=clamp(fog_factor,0.0,1.0);
 rgba=vec4(clamp(f*combined+
                 (1.0-f)*raster.fog_color.rgb,0.0,1.0),
           base.a);
 native_finish_fragment(rgba);
}
