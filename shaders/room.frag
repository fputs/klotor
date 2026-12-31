#version 450

layout(location = 0) in vec3 v_normal;
layout(location = 1) in vec2 v_uv0;
layout(location = 2) in vec2 v_uv1;

layout(set = 2, binding = 0) uniform sampler2D u_diffuse;
layout(set = 2, binding = 1) uniform sampler2D u_lightmap;

layout(set = 3, binding = 0) uniform FragUniforms {
    uint u_flags;
    uint u_pad0;
    uint u_pad1;
    uint u_pad2;
};

layout(location = 0) out vec4 out_color;

void main() {
    // Bit 2: walkmesh debug overlay (translucent green/orange shading)
    if ((u_flags & 4u) != 0u) {
        bool walkable = (u_flags & 8u) != 0u;
        vec3 col = walkable ? vec3(0.15, 0.9, 0.35) : vec3(0.95, 0.3, 0.15);
        out_color = vec4(col, 1.0);
        return;
    }

    vec4 diff = texture(u_diffuse, v_uv0);
    // Bit 1: punchthrough / alpha-test cutout
    if ((u_flags & 2u) != 0u && diff.a < 0.35) {
        discard;
    }

    float nl = length(v_normal);
    vec3 n = nl > 0.0001 ? (v_normal / nl) : vec3(0.0, 0.0, 1.0);
    float hemi = 0.50 + 0.50 * clamp(dot(n, normalize(vec3(0.25, -0.45, 0.85))), -1.0, 1.0);

    vec3 lit;
    // Bit 0: mesh has lightmap, and bit 16: lightmaps not disabled by user toggle; bit 128: opaque self-illuminated
    bool use_lm = ((u_flags & 1u) != 0u) && ((u_flags & 16u) == 0u);
    bool is_transparent = ((u_flags & 96u) != 0u);
    bool self_illum = ((u_flags & 128u) != 0u) && !is_transparent;
    if (use_lm) {
        vec3 lm = texture(u_lightmap, v_uv1).rgb;
        lit = diff.rgb * lm;
    } else if (self_illum) {
        lit = diff.rgb;
    } else {
        lit = diff.rgb * hemi;
    }

    out_color = vec4(lit, is_transparent ? diff.a : 1.0);
}
