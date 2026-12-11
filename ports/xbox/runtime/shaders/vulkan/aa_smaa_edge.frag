#version 450
#extension GL_GOOGLE_include_directive : require
layout(push_constant) uniform Push { vec4 metrics; } pc;
#define SMAA_GLSL_3
#define SMAA_PRESET_HIGH
#define SMAA_RT_METRICS pc.metrics
#include "smaa_reference.glsl"
layout(set=0,binding=0) uniform sampler2D color_tex;
layout(location=0) out vec4 result;
void main(){ vec2 uv=gl_FragCoord.xy*pc.metrics.xy; vec4 offsets[3]; SMAAEdgeDetectionVS(uv,offsets); result=vec4(SMAALumaEdgeDetectionPS(uv,offsets,color_tex),0.0,0.0); }
