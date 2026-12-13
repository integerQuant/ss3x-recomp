#version 450
#extension GL_GOOGLE_include_directive : require
layout(push_constant) uniform Push { vec4 metrics; } pc;
#define SMAA_GLSL_3
#define SMAA_PRESET_HIGH
#define SMAA_RT_METRICS pc.metrics
#include "smaa_reference.glsl"
layout(set=0,binding=0) uniform sampler2D edges_tex;
layout(set=0,binding=1) uniform sampler2D area_tex;
layout(set=0,binding=2) uniform sampler2D search_tex;
layout(location=0) out vec4 result;
void main(){ vec2 uv=gl_FragCoord.xy*pc.metrics.xy,pixel; vec4 offsets[3]; SMAABlendingWeightCalculationVS(uv,pixel,offsets); result=SMAABlendingWeightCalculationPS(uv,pixel,offsets,edges_tex,area_tex,search_tex,vec4(0.0)); }
