#version 450

layout(location = 0) in vec2 in_pos;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec4 in_color;

layout(set = 1, binding = 0) uniform UiVertUniforms {
    vec4 u_screen;
};

layout(location = 0) out vec2 v_uv;
layout(location = 1) out vec4 v_color;

void main() {
    float vw = max(u_screen.x, 1.0);
    float vh = max(u_screen.y, 1.0);
    vec2 ndc = vec2(
        (in_pos.x / vw) * 2.0 - 1.0,
        1.0 - (in_pos.y / vh) * 2.0
    );
    gl_Position = vec4(ndc, 0.0, 1.0);
    v_uv = in_uv;
    v_color = in_color;
}
