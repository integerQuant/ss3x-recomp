#version 450
#extension GL_GOOGLE_include_directive : require
#include "native_glyph_common.glsl"
layout(location=0) out vec4 primary;
layout(location=1) out vec2 uv;
void main(){
 float clip_w;gl_Position=glyph_position(clip_w);
 primary=color_in.bgra;
 uv=billboard?billboard_uv_in:offset_or_uv_in;
}
