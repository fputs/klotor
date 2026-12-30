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

    vec3 n = normalize(v_normal);
    float hemi = 0.55 + 0.45 * clamp(dot(n, normalize(vec3(0.3, 0.4, 0.85))), -1.0, 1.0);

    vec3 lit;
    // Bit 0: mesh has lightmap, and bit 16: lightmaps not disabled by user toggle
    bool use_lm = ((u_flags & 1u) != 0u) && ((u_flags & 16u) == 0u);
    if (use_lm) {
        vec3 lm = texture(u_lightmap, v_uv1).rgb;
        // Odyssey lightmaps are slightly dark in raw linear space; lift gently without clipping highlights.
        lit = diff.rgb * (lm * 1.22 + vec3(0.03));
    } else {
        lit = diff.rgb * hemi;
    }

    bool is_transparent = ((u_flags & 96u) != 0u);
    out_color = vec4(lit, is_transparent ? diff.a : 1.0);
}
