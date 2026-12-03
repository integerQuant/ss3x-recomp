#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
layout(location=0) in vec4 primary;
layout(location=2) in float fog_factor;
layout(set=0,binding=1) uniform sampler2D sprite_texture;
layout(location=0) out vec4 rgba;
void main() {
 vec4 texel=texture(sprite_texture,gl_PointCoord);
 precise vec4 colored=clamp(texel*primary,-1.0,1.0);
 precise float f=clamp(fog_factor,0.0,1.0);
 /* 30E0F8 uses zero for final C; the adjacent wrapped effect uses fog RGB. */
 rgba=vec4(clamp(f*colored.rgb,0.0,1.0),clamp(colored.a,0.0,1.0));
 native_finish_fragment(rgba);
}
