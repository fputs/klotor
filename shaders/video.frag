#version 450

layout(location = 0) in vec2 v_uv;

layout(set = 2, binding = 0) uniform sampler2D u_video;

layout(set = 3, binding = 0) uniform VideoFragUniforms {
    // xy = scale, zw = offset to letterbox/pillarbox video into the viewport.
    vec4 u_uv_xform;
};

layout(location = 0) out vec4 out_color;

void main() {
    vec2 uv = (v_uv - u_uv_xform.zw) * u_uv_xform.xy;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
        out_color = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    vec4 c = texture(u_video, uv);
    out_color = c;
}
