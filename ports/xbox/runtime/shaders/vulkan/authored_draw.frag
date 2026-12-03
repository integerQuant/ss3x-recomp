#version 450
layout(location=0) in vec4 color;
layout(location=1) in vec2 uv;
layout(set=0,binding=0) uniform sampler2D tex;
layout(location=0) out vec4 rgba;
void main() { rgba=clamp(color,0.0,1.0)*texture(tex,uv); }
