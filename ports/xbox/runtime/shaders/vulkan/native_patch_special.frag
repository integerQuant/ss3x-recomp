#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
#ifndef SSX3_NATIVE_PATCH_DISABLED
#define SSX3_NATIVE_PATCH_DISABLED 0
#endif
layout(location=0) in vec4 primary;
layout(location=1) in vec2 uv;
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
 rgba=clamp(product+product,0.0,1.0);
 native_finish_fragment(rgba);
}
