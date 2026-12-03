#version 450
layout(location=0) in vec4 position_in;
layout(location=1) in vec4 color_in;
layout(location=2) in vec4 texture_in;
layout(location=0) out vec4 color;
layout(location=1) out vec2 uv;
// Authored host shader consuming already CPU-executed original outputs.
// Preserve the source y-down stored-row convention and +/-w depth clipping.
void main() {
    gl_Position=vec4(position_in.x,-position_in.y,
                     (position_in.z+position_in.w)*0.5,position_in.w);
    color=color_in;
    uv=texture_in.xy;
}
