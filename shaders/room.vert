#version 450

layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv0;
layout(location = 3) in vec2 in_uv1;

layout(set = 1, binding = 0) uniform VertexUniforms {
    mat4 u_mvp;
};

layout(location = 0) out vec3 v_normal;
layout(location = 1) out vec2 v_uv0;
layout(location = 2) out vec2 v_uv1;

void main() {
    gl_Position = u_mvp * vec4(in_pos, 1.0);
    v_normal = in_normal;
    // TPC rows are stored bottom-to-top (v=0 at row 0), matching SDL_GPU texture row 0 -> v=0 directly.
    v_uv0 = in_uv0;
    v_uv1 = in_uv1;
}
