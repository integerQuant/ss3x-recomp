#version 450
layout(set=0,binding=0) uniform sampler2D source_color;
layout(location=0) out vec4 result;
void main(){result=texelFetch(source_color,ivec2(gl_FragCoord.xy),0);}
