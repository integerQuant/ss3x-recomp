#version 450
#extension GL_GOOGLE_include_directive : require
#define FXAA_PC 1
#define FXAA_GLSL_130 1
#define FXAA_QUALITY__PRESET 12
#define FXAA_GATHER4_ALPHA 0
#include "fxaa_reference.glsl"
layout(push_constant) uniform Push { vec4 metrics; } pc;
layout(set=0,binding=0) uniform sampler2D color_tex;
layout(location=0) out vec4 result;
void main(){ vec2 uv=gl_FragCoord.xy*pc.metrics.xy; result=FxaaPixelShader(uv,vec4(0.0),color_tex,color_tex,color_tex,pc.metrics.xy,vec4(0.0),vec4(0.0),vec4(0.0),0.75,0.166,0.0833,0.0,0.0,0.0,vec4(0.0)); result.a=texelFetch(color_tex,ivec2(gl_FragCoord.xy),0).a; }
