#version 450

layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv0;
layout(location = 3) in vec2 in_uv1;
layout(location = 4) in vec4 in_joints;
layout(location = 5) in vec4 in_weights;

layout(set = 1, binding = 0) uniform SkinnedVertexUniforms {
    mat4 u_mvp;
    mat4 u_bones[32];
};

layout(location = 0) out vec3 v_normal;
layout(location = 1) out vec2 v_uv0;
layout(location = 2) out vec2 v_uv1;

void main() {
    ivec4 j = clamp(ivec4(in_joints + 0.5), ivec4(0), ivec4(31));
    mat4 skin = u_bones[j.x] * in_weights.x
              + u_bones[j.y] * in_weights.y
              + u_bones[j.z] * in_weights.z
              + u_bones[j.w] * in_weights.w;

    vec4 skinned_pos = skin * vec4(in_pos, 1.0);
    gl_Position = u_mvp * skinned_pos;
    vec3 sn = mat3(skin) * in_normal;
    float sl = length(sn);
    v_normal = sl > 0.0001 ? (sn / sl) : vec3(0.0, 0.0, 1.0);
    v_uv0 = in_uv0;
    v_uv1 = in_uv1;
}
