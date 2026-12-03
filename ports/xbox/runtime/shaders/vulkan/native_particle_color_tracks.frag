#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_fog_fragment.glsl"
layout(location=0) in vec4 primary;
layout(location=2) in float fog_factor;
layout(set=0,binding=1) uniform sampler2D sprite_texture;
layout(location=0) out vec4 rgba;
void main()
{
 precise vec4 colored=clamp(texture(sprite_texture,gl_PointCoord)*primary,-1.0,1.0);
 precise float f=clamp(fog_factor,0.0,1.0);
 precise vec3 rgb=f*colored.rgb+(1.0-f)*raster.fog_color.rgb;
 rgba=vec4(clamp(rgb,0.0,1.0),clamp(colored.a,0.0,1.0));
 native_finish_fragment(rgba);
}
