#version 450
#extension GL_GOOGLE_include_directive : require
layout(push_constant) uniform Push { vec4 metrics; } pc;
#define SMAA_GLSL_3
#define SMAA_PRESET_HIGH
#define SMAA_RT_METRICS pc.metrics
#include "smaa_reference.glsl"
layout(set=0,binding=0) uniform sampler2D color_tex;
layout(set=0,binding=1) uniform sampler2D weights_tex;
layout(location=0) out vec4 result;
void main(){ vec2 uv=gl_FragCoord.xy*pc.metrics.xy; vec4 offset; SMAANeighborhoodBlendingVS(uv,offset); result=SMAANeighborhoodBlendingPS(uv,offset,color_tex,weights_tex); result.a=texelFetch(color_tex,ivec2(gl_FragCoord.xy),0).a; }
