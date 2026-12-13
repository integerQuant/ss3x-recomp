#version 450
/* Program 21 writes only position XY and texture coordinate 0. Original
 * vertex-result initialization supplies Z=0 and W=1. Source texture coords
 * are texel units; the actual image extent is supplied by its native owner. */
layout(location=0) in vec2 position_in;
layout(location=1) in vec2 texel_in;
layout(set=0,binding=0,std140) uniform BlitInputs {
 vec4 first_transform[4],final_transform[4];
 vec4 viewport_scale,viewport_bias,target_extent;
 uvec4 alpha_test;
 vec4 texture_extent;
} blit;
layout(location=1) out vec2 uv;
void main() {
    /* This matches the existing native screen-space boundary. Original NV
     * subpixel rounding and texture-center convention require qualification. */
    precise float sx=trunc(position_in.x*16.0)/16.0;
    precise float sy=trunc(position_in.y*16.0)/16.0;
    precise float x=(2.0*sx)/blit.target_extent.x-1.0;
    precise float y=(2.0*sy)/blit.target_extent.y-1.0;
    gl_Position=vec4(x,y,0.0,1.0);
    if(blit.target_extent.w!=1.0)gl_Position.x=gl_Position.x*blit.target_extent.w;
    uv=texel_in/blit.texture_extent.xy;
}
