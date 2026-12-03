#version 450
layout(location=0) in vec4 position_in;
layout(location=1) in vec4 primary_in;
layout(location=2) in vec4 auxiliary_in;
layout(location=3) in vec4 secondary_in;
layout(location=0) out vec4 primary;
layout(location=1) out vec4 secondary;
layout(location=2) out float fog_factor;
void main() {
 gl_Position=vec4(position_in.x,-position_in.y,
                  (position_in.z+position_in.w)*0.5,position_in.w);
 primary=primary_in;secondary=secondary_in;fog_factor=auxiliary_in.x;
}
