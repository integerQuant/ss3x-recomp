#version 450

layout(location = 0) in vec3 position_in;
layout(location = 1) in vec4 bgra_in;
layout(location = 2) in vec2 offset_in;
layout(location = 3) in vec2 uv_in;
layout(location = 0) smooth out vec4 primary;
layout(location = 1) smooth out vec2 uv;

// First 160 bytes are actual source ATTR8..F/c2/c3 raw float32 values.
// The final 16 bytes are native resource width, height, Zmax and zero.
layout(set = 0, binding = 0, std140) uniform LoadingUniforms {
    vec4 attr[8];
    vec4 c2;
    vec4 c3;
    vec4 native_extent;
} source;

// Explicit FP32 instruction intermediates prohibit multiply/add contraction.
// This native precision policy does not claim NV2A internal bit fidelity.
float source_dp4(vec4 a, vec4 b) {
    precise vec4 product = a * b;
    precise float xy = product.x + product.y;
    precise float xyz = xy + product.z;
    precise float xyzw = xyz + product.w;
    return xyzw;
}

void main() {
    // Literal 30BDC8, instructions 0/1: F3 supplies W=1; D3D color is BGRA.
    precise vec4 r11 = vec4(position_in, 1.0);
    primary = clamp(bgra_in.bgra, 0.0, 1.0);

    // Instructions 2..6: current ATTR8..B, followed by the source XY offset.
    precise vec2 r10;
    r10.x = source_dp4(r11, source.attr[0]);
    r10.y = source_dp4(r11, source.attr[1]);
    precise vec4 r9;
    r9.z = source_dp4(r11, source.attr[2]);
    r9.w = source_dp4(r11, source.attr[3]);
    r9.xy = r10 + offset_in;

    // Instruction 7 writes T0.xy; qualified unwritten T0.zw defaults are 0,1.
    uv = uv_in;

    // Instructions 8..11, including paired instruction 10: its RCC input is
    // the W already written by instruction 8, before either paired write.
    precise vec4 clip;
    clip.w = source_dp4(r9, source.attr[7]);
    clip.x = source_dp4(r9, source.attr[4]);
    // The provider proves finite inputs and actual current ATTR11/15 rows
    // (+/-0,+/-0,+/-0,1), so both draws have W=1 and RCC(1) is exactly 1.
    // Other matrix coefficients remain the actual source upload values.
    precise float rcc = 1.0;
    clip.y = source_dp4(r9, source.attr[5]);
    clip.z = source_dp4(r9, source.attr[6]);

    // Instruction 12 moves clip.w through the selected W lane to scalar fog.
    // The exact literal pixel combiner does not consume fog.
    // Instructions 13/14: oPos aliases r12; preserve MUL then MAD inputs.
    precise vec3 scaled = clip.xyz * source.c2.xyz;
    precise vec3 reciprocal_scaled = scaled * rcc;
    precise vec3 window_position = reciprocal_scaled + source.c3.xyz;

    // Original output is already in window coordinates. Normalize against
    // actual native attachments once, with positive-height Vulkan viewport.
    // No GL depth conversion, half-pixel offset or raster-coordinate snapping.
    precise vec2 twice_window = 2.0 * window_position.xy;
    precise vec2 normalized_xy = twice_window / source.native_extent.xy;
    precise vec2 clip_xy = (normalized_xy - vec2(1.0)) * clip.w;
    precise float normalized_z = window_position.z / source.native_extent.z;
    precise float clip_z = normalized_z * clip.w;
    gl_Position = vec4(clip_xy, clip_z, clip.w);
    if(source.native_extent.w!=1.0)gl_Position.x=gl_Position.x*source.native_extent.w;
}
