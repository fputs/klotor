#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>

#define KL_MAX_TEXTURES 4096
#define KL_MAX_MESHES   8192
#define KL_MAX_BONES    32
#define KL_UI_FLOATS_PER_VERT 8u
#define KL_PART_FLOATS_PER_VERT 9u

typedef struct {
    float vp[16];
    float vp_x;
    float vp_y;
    float vp_w;
    float vp_h;
    uint32_t tex_id;
    uint32_t flags;
    uint32_t first_vert;
    uint32_t vert_count;
} KlPartBatch;

typedef struct {
    uint32_t tex_id;
    uint32_t flags;
    int32_t clip_x;
    int32_t clip_y;
    int32_t clip_w;
    int32_t clip_h;
    uint32_t first_vert;
    uint32_t vert_count;
} KlUiBatch;

typedef struct {
    SDL_GPUTexture *tex;
    uint32_t w;
    uint32_t h;
} KlTexture;

typedef struct {
    SDL_GPUBuffer *vb;
    SDL_GPUBuffer *ib;
    uint32_t vert_count;
    uint32_t idx_count;
    bool is_skinned;
} KlMesh;

static struct {
    bool initialized;
    bool headless;
    SDL_GPUShaderFormat shader_format;
    uint32_t width;
    uint32_t height;
    SDL_Window *window;
    SDL_GPUDevice *device;
    SDL_GPUGraphicsPipeline *pipeline_solid;
    SDL_GPUGraphicsPipeline *pipeline_alpha;
    SDL_GPUGraphicsPipeline *pipeline_additive;
    SDL_GPUGraphicsPipeline *pipeline_wire;
    SDL_GPUGraphicsPipeline *pipeline_skinned_solid;
    SDL_GPUGraphicsPipeline *pipeline_skinned_alpha;
    SDL_GPUGraphicsPipeline *pipeline_skinned_additive;
    SDL_GPUGraphicsPipeline *pipeline_video;
    SDL_GPUGraphicsPipeline *pipeline_hud;
    SDL_GPUGraphicsPipeline *pipeline_ui_alpha;
    SDL_GPUGraphicsPipeline *pipeline_ui_additive;
    SDL_GPUGraphicsPipeline *pipeline_part_alpha;
    SDL_GPUGraphicsPipeline *pipeline_part_additive;
    SDL_GPUSampler *sampler;
    SDL_GPUSampler *sampler_ui;
    SDL_GPUSampler *sampler_ui_repeat;
    SDL_GPUSampler *sampler_ui_nearest;
    SDL_GPUTexture *color_target;
    SDL_GPUTexture *depth_target;
    SDL_GPUTexture *hud_tex;
    uint32_t hud_w;
    uint32_t hud_h;
    bool hud_active;
    char hud_last_text[256];

    float *ui_verts;
    uint32_t ui_vert_count;
    uint32_t ui_vert_cap;
    KlUiBatch *ui_batches;
    uint32_t ui_batch_count;
    uint32_t ui_batch_cap;
    SDL_GPUBuffer *ui_vb;
    uint32_t ui_vb_bytes;

    float *part_verts;
    uint32_t part_vert_count;
    uint32_t part_vert_cap;
    KlPartBatch *part_batches;
    uint32_t part_batch_count;
    uint32_t part_batch_cap;
    SDL_GPUBuffer *part_vb;
    uint32_t part_vb_bytes;

    SDL_GPUCommandBuffer *frame_cmd;
    SDL_GPURenderPass *frame_pass;
    bool has_drawn_frame;
    float cur_vp_x;
    float cur_vp_y;
    float cur_vp_w;
    float cur_vp_h;

    KlTexture textures[KL_MAX_TEXTURES];
    uint32_t texture_count;
    KlMesh meshes[KL_MAX_MESHES];
    uint32_t mesh_count;

    bool mouse_captured;
    bool left_mouse_down;
    bool right_mouse_down;
    bool text_input_active;
    float cursor_x;
    float cursor_y;
    bool quit_requested;
} g = {0};

static char *kl_dup_str(const uint8_t *p, size_t n) {
    if (!p || n == 0 || n > 65536) return NULL;
    char *s = (char *)malloc(n + 1);
    if (!s) return NULL;
    memcpy(s, p, n);
    s[n] = '\0';
    return s;
}

static bool kl_create_targets(uint32_t w, uint32_t h) {
    if (g.color_target) {
        SDL_ReleaseGPUTexture(g.device, g.color_target);
        g.color_target = NULL;
    }
    if (g.depth_target) {
        SDL_ReleaseGPUTexture(g.device, g.depth_target);
        g.depth_target = NULL;
    }

    SDL_GPUTextureCreateInfo ci = {0};
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ci.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ci.width = w;
    ci.height = h;
    ci.layer_count_or_depth = 1;
    ci.num_levels = 1;
    ci.sample_count = SDL_GPU_SAMPLECOUNT_1;
    g.color_target = SDL_CreateGPUTexture(g.device, &ci);
    if (!g.color_target) {
        fprintf(stderr, "klotor: SDL_CreateGPUTexture(color) failed: %s\n", SDL_GetError());
        return false;
    }

    SDL_GPUTextureCreateInfo di = {0};
    di.type = SDL_GPU_TEXTURETYPE_2D;
    di.format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    di.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    di.width = w;
    di.height = h;
    di.layer_count_or_depth = 1;
    di.num_levels = 1;
    di.sample_count = SDL_GPU_SAMPLECOUNT_1;
    g.depth_target = SDL_CreateGPUTexture(g.device, &di);
    if (!g.depth_target) {
        fprintf(stderr, "klotor: SDL_CreateGPUTexture(depth) failed: %s\n", SDL_GetError());
        return false;
    }

    g.width = w;
    g.height = h;
    return true;
}

uint32_t kl_gpu_init(uint32_t win_w, uint32_t win_h, uint32_t headless, const uint8_t *title, size_t title_len) {
    memset(&g, 0, sizeof(g));
    g.headless = (headless != 0);
    g.width = win_w > 0 ? win_w : 1280;
    g.height = win_h > 0 ? win_h : 720;
    const char *env_w = SDL_getenv("KLOTOR_WIDTH");
    const char *env_h = SDL_getenv("KLOTOR_HEIGHT");
    if (env_w && env_h) {
        int ew = atoi(env_w);
        int eh = atoi(env_h);
        if (ew >= 320 && ew <= 7680 && eh >= 240 && eh <= 4320) {
            g.width = (uint32_t)ew;
            g.height = (uint32_t)eh;
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "klotor: SDL_Init(VIDEO) failed: %s\n", SDL_GetError());
        return 0;
    }

    /* Prefer SPIR-V (Vulkan on both Linux and Windows); fall back to DXIL on D3D12-only Windows. */
    g.shader_format = SDL_GPU_SHADERFORMAT_SPIRV;
    g.device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, NULL);
    if (!g.device) {
        g.shader_format = SDL_GPU_SHADERFORMAT_DXIL;
        g.device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXIL, false, NULL);
    }
    if (!g.device) {
        fprintf(stderr, "klotor: SDL_CreateGPUDevice failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 0;
    }

    if (!g.headless) {
        char *t = kl_dup_str(title, title_len);
        g.window = SDL_CreateWindow(
            t ? t : "KlotOR",
            (int)g.width,
            (int)g.height,
            SDL_WINDOW_RESIZABLE
        );
        free(t);
        if (!g.window) {
            fprintf(stderr, "klotor: SDL_CreateWindow failed: %s\n", SDL_GetError());
            SDL_DestroyGPUDevice(g.device);
            SDL_Quit();
            return 0;
        }
        if (!SDL_ClaimWindowForGPUDevice(g.device, g.window)) {
            fprintf(stderr, "klotor: SDL_ClaimWindowForGPUDevice failed: %s\n", SDL_GetError());
            SDL_DestroyWindow(g.window);
            SDL_DestroyGPUDevice(g.device);
            SDL_Quit();
            return 0;
        }
    }

    SDL_GPUSamplerCreateInfo si = {0};
    si.min_filter = SDL_GPU_FILTER_LINEAR;
    si.mag_filter = SDL_GPU_FILTER_LINEAR;
    si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    si.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    si.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    si.max_anisotropy = 8.0f;
    si.enable_anisotropy = true;
    g.sampler = SDL_CreateGPUSampler(g.device, &si);
    if (!g.sampler) {
        fprintf(stderr, "klotor: SDL_CreateGPUSampler failed: %s\n", SDL_GetError());
        return 0;
    }

    SDL_GPUSamplerCreateInfo sui = {0};
    sui.min_filter = SDL_GPU_FILTER_LINEAR;
    sui.mag_filter = SDL_GPU_FILTER_LINEAR;
    sui.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    sui.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sui.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sui.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    g.sampler_ui = SDL_CreateGPUSampler(g.device, &sui);

    sui.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    sui.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    g.sampler_ui_repeat = SDL_CreateGPUSampler(g.device, &sui);

    SDL_GPUSamplerCreateInfo sun = {0};
    sun.min_filter = SDL_GPU_FILTER_NEAREST;
    sun.mag_filter = SDL_GPU_FILTER_NEAREST;
    sun.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    sun.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sun.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sun.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    g.sampler_ui_nearest = SDL_CreateGPUSampler(g.device, &sun);
    if (!g.sampler_ui || !g.sampler_ui_repeat || !g.sampler_ui_nearest) {
        fprintf(stderr, "klotor: SDL_CreateGPUSampler(ui) failed: %s\n", SDL_GetError());
        return 0;
    }

    if (!kl_create_targets(g.width, g.height)) {
        return 0;
    }

    g.initialized = true;
    return 1;
}

uint32_t kl_gpu_shader_format(void) {
    return (g.shader_format == SDL_GPU_SHADERFORMAT_DXIL) ? 1u : 0u;
}

void kl_gpu_shutdown(void) {
    if (!g.initialized) return;
    SDL_WaitForGPUIdle(g.device);

    for (uint32_t i = 0; i < g.mesh_count; i++) {
        if (g.meshes[i].vb) SDL_ReleaseGPUBuffer(g.device, g.meshes[i].vb);
        if (g.meshes[i].ib) SDL_ReleaseGPUBuffer(g.device, g.meshes[i].ib);
    }
    for (uint32_t i = 0; i < g.texture_count; i++) {
        if (g.textures[i].tex) SDL_ReleaseGPUTexture(g.device, g.textures[i].tex);
    }
    if (g.pipeline_solid) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_solid);
    if (g.pipeline_alpha) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_alpha);
    if (g.pipeline_additive) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_additive);
    if (g.pipeline_wire) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_wire);
    if (g.pipeline_skinned_solid) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_skinned_solid);
    if (g.pipeline_skinned_alpha) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_skinned_alpha);
    if (g.pipeline_skinned_additive) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_skinned_additive);
    if (g.pipeline_video) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_video);
    if (g.pipeline_hud) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_hud);
    if (g.pipeline_ui_alpha) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_ui_alpha);
    if (g.pipeline_ui_additive) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_ui_additive);
    if (g.pipeline_part_alpha) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_part_alpha);
    if (g.pipeline_part_additive) SDL_ReleaseGPUGraphicsPipeline(g.device, g.pipeline_part_additive);
    if (g.ui_vb) SDL_ReleaseGPUBuffer(g.device, g.ui_vb);
    free(g.ui_verts);
    free(g.ui_batches);
    if (g.part_vb) SDL_ReleaseGPUBuffer(g.device, g.part_vb);
    free(g.part_verts);
    free(g.part_batches);
    if (g.hud_tex) SDL_ReleaseGPUTexture(g.device, g.hud_tex);
    if (g.sampler) SDL_ReleaseGPUSampler(g.device, g.sampler);
    if (g.sampler_ui) SDL_ReleaseGPUSampler(g.device, g.sampler_ui);
    if (g.sampler_ui_repeat) SDL_ReleaseGPUSampler(g.device, g.sampler_ui_repeat);
    if (g.sampler_ui_nearest) SDL_ReleaseGPUSampler(g.device, g.sampler_ui_nearest);
    if (g.color_target) SDL_ReleaseGPUTexture(g.device, g.color_target);
    if (g.depth_target) SDL_ReleaseGPUTexture(g.device, g.depth_target);

    if (g.window) {
        SDL_ReleaseWindowFromGPUDevice(g.device, g.window);
        SDL_DestroyWindow(g.window);
    }
    if (g.device) {
        SDL_DestroyGPUDevice(g.device);
    }
    SDL_Quit();
    memset(&g, 0, sizeof(g));
}

static void kl_fill_blend(SDL_GPUColorTargetDescription *ctd, int blend_mode) {
    ctd->format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    if (blend_mode == 1) {
        ctd->blend_state.enable_blend = true;
        ctd->blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        ctd->blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        ctd->blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        ctd->blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        ctd->blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        ctd->blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    } else if (blend_mode == 2) {
        ctd->blend_state.enable_blend = true;
        ctd->blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        ctd->blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        ctd->blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        ctd->blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        ctd->blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        ctd->blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    }
}

static SDL_GPUGraphicsPipeline *kl_make_pipeline(
    SDL_GPUShader *vs,
    SDL_GPUShader *fs,
    SDL_GPUFillMode fill_mode,
    int blend_mode,
    bool skinned
) {
    SDL_GPUVertexBufferDescription vbd = {0};
    vbd.slot = 0;
    vbd.pitch = (skinned ? 18u : 10u) * (uint32_t)sizeof(float);
    vbd.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

    SDL_GPUVertexAttribute attrs[6] = {0};
    attrs[0].location = 0;
    attrs[0].buffer_slot = 0;
    attrs[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    attrs[0].offset = 0;

    attrs[1].location = 1;
    attrs[1].buffer_slot = 0;
    attrs[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    attrs[1].offset = 3u * (uint32_t)sizeof(float);

    attrs[2].location = 2;
    attrs[2].buffer_slot = 0;
    attrs[2].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attrs[2].offset = 6u * (uint32_t)sizeof(float);

    attrs[3].location = 3;
    attrs[3].buffer_slot = 0;
    attrs[3].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attrs[3].offset = 8u * (uint32_t)sizeof(float);

    attrs[4].location = 4;
    attrs[4].buffer_slot = 0;
    attrs[4].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
    attrs[4].offset = 10u * (uint32_t)sizeof(float);

    attrs[5].location = 5;
    attrs[5].buffer_slot = 0;
    attrs[5].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
    attrs[5].offset = 14u * (uint32_t)sizeof(float);

    SDL_GPUColorTargetDescription ctd = {0};
    kl_fill_blend(&ctd, blend_mode);

    SDL_GPUGraphicsPipelineCreateInfo pi = {0};
    pi.vertex_shader = vs;
    pi.fragment_shader = fs;
    pi.vertex_input_state.vertex_buffer_descriptions = &vbd;
    pi.vertex_input_state.num_vertex_buffers = 1;
    pi.vertex_input_state.vertex_attributes = attrs;
    pi.vertex_input_state.num_vertex_attributes = skinned ? 6u : 4u;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.fill_mode = fill_mode;
    pi.rasterizer_state.cull_mode = (blend_mode == 0 && fill_mode == SDL_GPU_FILLMODE_FILL)
        ? SDL_GPU_CULLMODE_BACK
        : SDL_GPU_CULLMODE_NONE;
    pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    pi.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    pi.depth_stencil_state.enable_depth_test = true;
    pi.depth_stencil_state.enable_depth_write = (blend_mode == 0);
    pi.target_info.color_target_descriptions = &ctd;
    pi.target_info.num_color_targets = 1;
    pi.target_info.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    pi.target_info.has_depth_stencil_target = true;

    return SDL_CreateGPUGraphicsPipeline(g.device, &pi);
}

uint32_t kl_gpu_load_shaders(const uint8_t *vert_spv, size_t vert_len, const uint8_t *frag_spv, size_t frag_len) {
    if (!g.initialized || !vert_spv || !frag_spv || vert_len == 0 || frag_len == 0) {
        return 0;
    }

    SDL_GPUShaderCreateInfo vsi = {0};
    vsi.code = vert_spv;
    vsi.code_size = vert_len;
    vsi.entrypoint = "main";
    vsi.format = g.shader_format;
    vsi.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    vsi.num_uniform_buffers = 1;
    SDL_GPUShader *vs = SDL_CreateGPUShader(g.device, &vsi);
    if (!vs) {
        fprintf(stderr, "klotor: vertex SDL_CreateGPUShader failed: %s\n", SDL_GetError());
        return 0;
    }

    SDL_GPUShaderCreateInfo fsi = {0};
    fsi.code = frag_spv;
    fsi.code_size = frag_len;
    fsi.entrypoint = "main";
    fsi.format = g.shader_format;
    fsi.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    fsi.num_samplers = 2;
    fsi.num_uniform_buffers = 1;
    SDL_GPUShader *fs = SDL_CreateGPUShader(g.device, &fsi);
    if (!fs) {
        fprintf(stderr, "klotor: fragment SDL_CreateGPUShader failed: %s\n", SDL_GetError());
        SDL_ReleaseGPUShader(g.device, vs);
        return 0;
    }

    g.pipeline_solid = kl_make_pipeline(vs, fs, SDL_GPU_FILLMODE_FILL, 0, false);
    g.pipeline_alpha = kl_make_pipeline(vs, fs, SDL_GPU_FILLMODE_FILL, 1, false);
    g.pipeline_additive = kl_make_pipeline(vs, fs, SDL_GPU_FILLMODE_FILL, 2, false);
    g.pipeline_wire = kl_make_pipeline(vs, fs, SDL_GPU_FILLMODE_LINE, 0, false);

    SDL_ReleaseGPUShader(g.device, vs);
    SDL_ReleaseGPUShader(g.device, fs);

    if (!g.pipeline_solid) {
        fprintf(stderr, "klotor: SDL_CreateGPUGraphicsPipeline(solid) failed: %s\n", SDL_GetError());
        return 0;
    }
    return 1;
}

uint32_t kl_gpu_load_skinned_shader(const uint8_t *vert_spv, size_t vert_len, const uint8_t *frag_spv, size_t frag_len) {
    if (!g.initialized || !vert_spv || !frag_spv || vert_len == 0 || frag_len == 0) {
        return 0;
    }

    SDL_GPUShaderCreateInfo vsi = {0};
    vsi.code = vert_spv;
    vsi.code_size = vert_len;
    vsi.entrypoint = "main";
    vsi.format = g.shader_format;
    vsi.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    vsi.num_uniform_buffers = 1;
    SDL_GPUShader *vs = SDL_CreateGPUShader(g.device, &vsi);
    if (!vs) {
        fprintf(stderr, "klotor: skinned vertex shader failed: %s\n", SDL_GetError());
        return 0;
    }

    SDL_GPUShaderCreateInfo fsi = {0};
    fsi.code = frag_spv;
    fsi.code_size = frag_len;
    fsi.entrypoint = "main";
    fsi.format = g.shader_format;
    fsi.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    fsi.num_samplers = 2;
    fsi.num_uniform_buffers = 1;
    SDL_GPUShader *fs = SDL_CreateGPUShader(g.device, &fsi);
    if (!fs) {
        fprintf(stderr, "klotor: skinned fragment shader failed: %s\n", SDL_GetError());
        SDL_ReleaseGPUShader(g.device, vs);
        return 0;
    }

    g.pipeline_skinned_solid = kl_make_pipeline(vs, fs, SDL_GPU_FILLMODE_FILL, 0, true);
    g.pipeline_skinned_alpha = kl_make_pipeline(vs, fs, SDL_GPU_FILLMODE_FILL, 1, true);
    g.pipeline_skinned_additive = kl_make_pipeline(vs, fs, SDL_GPU_FILLMODE_FILL, 2, true);

    SDL_ReleaseGPUShader(g.device, vs);
    SDL_ReleaseGPUShader(g.device, fs);

    if (!g.pipeline_skinned_solid) {
        fprintf(stderr, "klotor: SDL_CreateGPUGraphicsPipeline(skinned) failed: %s\n", SDL_GetError());
        return 0;
    }
    return 1;
}

uint32_t kl_gpu_load_video_shaders(const uint8_t *vert_spv, size_t vert_len, const uint8_t *frag_spv, size_t frag_len) {
    if (!g.initialized || !vert_spv || !frag_spv || vert_len == 0 || frag_len == 0) {
        return 0;
    }

    SDL_GPUShaderCreateInfo vsi = {0};
    vsi.code = vert_spv;
    vsi.code_size = vert_len;
    vsi.entrypoint = "main";
    vsi.format = g.shader_format;
    vsi.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    vsi.num_uniform_buffers = 0;
    SDL_GPUShader *vs = SDL_CreateGPUShader(g.device, &vsi);
    if (!vs) {
        fprintf(stderr, "klotor: video vertex shader failed: %s\n", SDL_GetError());
        return 0;
    }

    SDL_GPUShaderCreateInfo fsi = {0};
    fsi.code = frag_spv;
    fsi.code_size = frag_len;
    fsi.entrypoint = "main";
    fsi.format = g.shader_format;
    fsi.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    fsi.num_samplers = 1;
    fsi.num_uniform_buffers = 1;
    SDL_GPUShader *fs = SDL_CreateGPUShader(g.device, &fsi);
    if (!fs) {
        fprintf(stderr, "klotor: video fragment shader failed: %s\n", SDL_GetError());
        SDL_ReleaseGPUShader(g.device, vs);
        return 0;
    }

    SDL_GPUColorTargetDescription ctd = {0};
    ctd.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

    SDL_GPUGraphicsPipelineCreateInfo pi = {0};
    pi.vertex_shader = vs;
    pi.fragment_shader = fs;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    pi.depth_stencil_state.enable_depth_test = false;
    pi.depth_stencil_state.enable_depth_write = false;
    pi.target_info.color_target_descriptions = &ctd;
    pi.target_info.num_color_targets = 1;
    pi.target_info.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    pi.target_info.has_depth_stencil_target = true;

    g.pipeline_video = SDL_CreateGPUGraphicsPipeline(g.device, &pi);

    SDL_GPUColorTargetDescription hud_ctd = {0};
    kl_fill_blend(&hud_ctd, 1);
    pi.target_info.color_target_descriptions = &hud_ctd;
    pi.target_info.has_depth_stencil_target = false;
    g.pipeline_hud = SDL_CreateGPUGraphicsPipeline(g.device, &pi);

    SDL_ReleaseGPUShader(g.device, vs);
    SDL_ReleaseGPUShader(g.device, fs);

    if (!g.pipeline_video) {
        fprintf(stderr, "klotor: SDL_CreateGPUGraphicsPipeline(video) failed: %s\n", SDL_GetError());
        return 0;
    }
    return 1;
}

uint32_t kl_gpu_load_ui_shaders(const uint8_t *vert_spv, size_t vert_len, const uint8_t *frag_spv, size_t frag_len) {
    if (!g.initialized || !vert_spv || !frag_spv || vert_len == 0 || frag_len == 0) {
        return 0;
    }

    SDL_GPUShaderCreateInfo vsi = {0};
    vsi.code = vert_spv;
    vsi.code_size = vert_len;
    vsi.entrypoint = "main";
    vsi.format = g.shader_format;
    vsi.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    vsi.num_uniform_buffers = 1;
    SDL_GPUShader *vs = SDL_CreateGPUShader(g.device, &vsi);
    if (!vs) {
        fprintf(stderr, "klotor: ui vertex shader failed: %s\n", SDL_GetError());
        return 0;
    }

    SDL_GPUShaderCreateInfo fsi = {0};
    fsi.code = frag_spv;
    fsi.code_size = frag_len;
    fsi.entrypoint = "main";
    fsi.format = g.shader_format;
    fsi.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    fsi.num_samplers = 1;
    fsi.num_uniform_buffers = 0;
    SDL_GPUShader *fs = SDL_CreateGPUShader(g.device, &fsi);
    if (!fs) {
        fprintf(stderr, "klotor: ui fragment shader failed: %s\n", SDL_GetError());
        SDL_ReleaseGPUShader(g.device, vs);
        return 0;
    }

    SDL_GPUVertexBufferDescription vbd = {0};
    vbd.slot = 0;
    vbd.pitch = KL_UI_FLOATS_PER_VERT * (uint32_t)sizeof(float);
    vbd.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

    SDL_GPUVertexAttribute attrs[3] = {0};
    attrs[0].location = 0;
    attrs[0].buffer_slot = 0;
    attrs[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attrs[0].offset = 0;

    attrs[1].location = 1;
    attrs[1].buffer_slot = 0;
    attrs[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attrs[1].offset = 2u * (uint32_t)sizeof(float);

    attrs[2].location = 2;
    attrs[2].buffer_slot = 0;
    attrs[2].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
    attrs[2].offset = 4u * (uint32_t)sizeof(float);

    SDL_GPUColorTargetDescription ctd_alpha = {0};
    kl_fill_blend(&ctd_alpha, 1);

    SDL_GPUGraphicsPipelineCreateInfo pi = {0};
    pi.vertex_shader = vs;
    pi.fragment_shader = fs;
    pi.vertex_input_state.vertex_buffer_descriptions = &vbd;
    pi.vertex_input_state.num_vertex_buffers = 1;
    pi.vertex_input_state.vertex_attributes = attrs;
    pi.vertex_input_state.num_vertex_attributes = 3;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    pi.depth_stencil_state.enable_depth_test = false;
    pi.depth_stencil_state.enable_depth_write = false;
    pi.target_info.color_target_descriptions = &ctd_alpha;
    pi.target_info.num_color_targets = 1;
    pi.target_info.has_depth_stencil_target = false;

    g.pipeline_ui_alpha = SDL_CreateGPUGraphicsPipeline(g.device, &pi);

    SDL_GPUColorTargetDescription ctd_add = {0};
    kl_fill_blend(&ctd_add, 2);
    pi.target_info.color_target_descriptions = &ctd_add;
    g.pipeline_ui_additive = SDL_CreateGPUGraphicsPipeline(g.device, &pi);

    SDL_ReleaseGPUShader(g.device, vs);
    SDL_ReleaseGPUShader(g.device, fs);

    if (!g.pipeline_ui_alpha) {
        fprintf(stderr, "klotor: SDL_CreateGPUGraphicsPipeline(ui) failed: %s\n", SDL_GetError());
        return 0;
    }
    return 1;
}

uint32_t kl_gpu_load_particle_shaders(const uint8_t *vert_spv, size_t vert_len, const uint8_t *frag_spv, size_t frag_len) {
    if (!g.initialized || !vert_spv || !frag_spv || vert_len == 0 || frag_len == 0) {
        return 0;
    }

    SDL_GPUShaderCreateInfo vsi = {0};
    vsi.code = vert_spv;
    vsi.code_size = vert_len;
    vsi.entrypoint = "main";
    vsi.format = g.shader_format;
    vsi.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    vsi.num_uniform_buffers = 1;
    SDL_GPUShader *vs = SDL_CreateGPUShader(g.device, &vsi);
    if (!vs) {
        fprintf(stderr, "klotor: particle vertex shader failed: %s\n", SDL_GetError());
        return 0;
    }

    SDL_GPUShaderCreateInfo fsi = {0};
    fsi.code = frag_spv;
    fsi.code_size = frag_len;
    fsi.entrypoint = "main";
    fsi.format = g.shader_format;
    fsi.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    fsi.num_samplers = 1;
    fsi.num_uniform_buffers = 0;
    SDL_GPUShader *fs = SDL_CreateGPUShader(g.device, &fsi);
    if (!fs) {
        fprintf(stderr, "klotor: particle fragment shader failed: %s\n", SDL_GetError());
        SDL_ReleaseGPUShader(g.device, vs);
        return 0;
    }

    SDL_GPUVertexBufferDescription vbd = {0};
    vbd.slot = 0;
    vbd.pitch = KL_PART_FLOATS_PER_VERT * (uint32_t)sizeof(float);
    vbd.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

    SDL_GPUVertexAttribute attrs[3] = {0};
    attrs[0].location = 0;
    attrs[0].buffer_slot = 0;
    attrs[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    attrs[0].offset = 0;

    attrs[1].location = 1;
    attrs[1].buffer_slot = 0;
    attrs[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attrs[1].offset = 3u * (uint32_t)sizeof(float);

    attrs[2].location = 2;
    attrs[2].buffer_slot = 0;
    attrs[2].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
    attrs[2].offset = 5u * (uint32_t)sizeof(float);

    SDL_GPUColorTargetDescription ctd_alpha = {0};
    kl_fill_blend(&ctd_alpha, 1);

    SDL_GPUGraphicsPipelineCreateInfo pi = {0};
    pi.vertex_shader = vs;
    pi.fragment_shader = fs;
    pi.vertex_input_state.vertex_buffer_descriptions = &vbd;
    pi.vertex_input_state.num_vertex_buffers = 1;
    pi.vertex_input_state.vertex_attributes = attrs;
    pi.vertex_input_state.num_vertex_attributes = 3;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    pi.depth_stencil_state.enable_depth_test = true;
    pi.depth_stencil_state.enable_depth_write = false;
    pi.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    pi.target_info.color_target_descriptions = &ctd_alpha;
    pi.target_info.num_color_targets = 1;
    pi.target_info.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    pi.target_info.has_depth_stencil_target = true;

    g.pipeline_part_alpha = SDL_CreateGPUGraphicsPipeline(g.device, &pi);

    SDL_GPUColorTargetDescription ctd_add = {0};
    kl_fill_blend(&ctd_add, 2);
    pi.target_info.color_target_descriptions = &ctd_add;
    g.pipeline_part_additive = SDL_CreateGPUGraphicsPipeline(g.device, &pi);

    SDL_ReleaseGPUShader(g.device, vs);
    SDL_ReleaseGPUShader(g.device, fs);

    if (!g.pipeline_part_alpha) {
        fprintf(stderr, "klotor: SDL_CreateGPUGraphicsPipeline(particle) failed: %s\n", SDL_GetError());
        return 0;
    }
    return 1;
}

void kl_gpu_set_viewport(float x, float y, float w, float h) {
    if (!g.frame_pass || w <= 0.0f || h <= 0.0f) return;
    g.cur_vp_x = x;
    g.cur_vp_y = y;
    g.cur_vp_w = w;
    g.cur_vp_h = h;
    SDL_GPUViewport vp = { x, y, w, h, 0.0f, 1.0f };
    SDL_SetGPUViewport(g.frame_pass, &vp);
    int sx = (int)x;
    int sy = (int)y;
    int sw = (int)w;
    int sh = (int)h;
    if (sx < 0) { sw += sx; sx = 0; }
    if (sy < 0) { sh += sy; sy = 0; }
    if (sx + sw > (int)g.width) sw = (int)g.width - sx;
    if (sy + sh > (int)g.height) sh = (int)g.height - sy;
    if (sw < 1) sw = 1;
    if (sh < 1) sh = 1;
    SDL_Rect sc = { sx, sy, sw, sh };
    SDL_SetGPUScissor(g.frame_pass, &sc);
}

void kl_gpu_reset_viewport(void) {
    if (!g.frame_pass) return;
    g.cur_vp_x = 0.0f;
    g.cur_vp_y = 0.0f;
    g.cur_vp_w = (float)g.width;
    g.cur_vp_h = (float)g.height;
    SDL_GPUViewport vp = { 0.0f, 0.0f, (float)g.width, (float)g.height, 0.0f, 1.0f };
    SDL_SetGPUViewport(g.frame_pass, &vp);
    SDL_Rect sc = { 0, 0, (int)g.width, (int)g.height };
    SDL_SetGPUScissor(g.frame_pass, &sc);
}

void kl_gpu_ui_clear(void) {
    g.ui_vert_count = 0;
    g.ui_batch_count = 0;
    g.part_vert_count = 0;
    g.part_batch_count = 0;
}

void kl_gpu_push_particles(
    const float *vp,
    size_t vp_len,
    const float *verts,
    size_t verts_len,
    uint32_t quad_count,
    uint32_t tex_id,
    uint32_t flags
) {
    if (!g.initialized || !vp || vp_len < 16 || !verts || quad_count == 0 || tex_id == 0 || tex_id > g.texture_count) return;
    uint32_t add_verts = quad_count * 6u;
    size_t add_floats = (size_t)add_verts * (size_t)KL_PART_FLOATS_PER_VERT;
    if (verts_len < add_floats) return;

    uint32_t need_verts = g.part_vert_count + add_verts;
    if (need_verts > g.part_vert_cap) {
        uint32_t new_cap = g.part_vert_cap == 0 ? 4096u : g.part_vert_cap;
        while (new_cap < need_verts) new_cap *= 2u;
        float *nb = (float *)realloc(g.part_verts, (size_t)new_cap * (size_t)KL_PART_FLOATS_PER_VERT * sizeof(float));
        if (!nb) return;
        g.part_verts = nb;
        g.part_vert_cap = new_cap;
    }

    uint32_t first_vert = g.part_vert_count;
    memcpy(g.part_verts + (size_t)first_vert * (size_t)KL_PART_FLOATS_PER_VERT, verts, add_floats * sizeof(float));
    g.part_vert_count = need_verts;

    if (g.part_batch_count >= g.part_batch_cap) {
        uint32_t new_cap = g.part_batch_cap == 0 ? 64u : g.part_batch_cap * 2u;
        KlPartBatch *nb = (KlPartBatch *)realloc(g.part_batches, (size_t)new_cap * sizeof(KlPartBatch));
        if (!nb) return;
        g.part_batches = nb;
        g.part_batch_cap = new_cap;
    }
    KlPartBatch *b = &g.part_batches[g.part_batch_count++];
    memcpy(b->vp, vp, 16u * sizeof(float));
    b->vp_x = g.cur_vp_w > 0.0f ? g.cur_vp_x : 0.0f;
    b->vp_y = g.cur_vp_h > 0.0f ? g.cur_vp_y : 0.0f;
    b->vp_w = g.cur_vp_w > 0.0f ? g.cur_vp_w : (float)g.width;
    b->vp_h = g.cur_vp_h > 0.0f ? g.cur_vp_h : (float)g.height;
    b->tex_id = tex_id;
    b->flags = flags;
    b->first_vert = first_vert;
    b->vert_count = add_verts;
}

void kl_gpu_ui_push_quads(
    const float *verts,
    size_t verts_len,
    uint32_t quad_count,
    uint32_t tex_id,
    uint32_t flags,
    int32_t clip_x,
    int32_t clip_y,
    int32_t clip_w,
    int32_t clip_h
) {
    if (!g.initialized || !verts || quad_count == 0 || tex_id == 0 || tex_id > g.texture_count) return;
    uint32_t add_verts = quad_count * 6u;
    size_t add_floats = (size_t)add_verts * (size_t)KL_UI_FLOATS_PER_VERT;
    if (verts_len < add_floats) return;

    uint32_t need_verts = g.ui_vert_count + add_verts;
    if (need_verts > g.ui_vert_cap) {
        uint32_t new_cap = g.ui_vert_cap == 0 ? 4096u : g.ui_vert_cap;
        while (new_cap < need_verts) new_cap *= 2u;
        float *nb = (float *)realloc(g.ui_verts, (size_t)new_cap * (size_t)KL_UI_FLOATS_PER_VERT * sizeof(float));
        if (!nb) return;
        g.ui_verts = nb;
        g.ui_vert_cap = new_cap;
    }

    uint32_t first_vert = g.ui_vert_count;
    memcpy(g.ui_verts + (size_t)first_vert * (size_t)KL_UI_FLOATS_PER_VERT, verts, add_floats * sizeof(float));
    g.ui_vert_count = need_verts;

    /* Coalesce with the previous batch when texture, blend/sampler flags, and scissor clip match. */
    if (g.ui_batch_count > 0) {
        KlUiBatch *prev = &g.ui_batches[g.ui_batch_count - 1];
        if (prev->tex_id == tex_id && prev->flags == flags
            && prev->clip_x == clip_x && prev->clip_y == clip_y
            && prev->clip_w == clip_w && prev->clip_h == clip_h
            && prev->first_vert + prev->vert_count == first_vert) {
            prev->vert_count += add_verts;
            return;
        }
    }

    if (g.ui_batch_count >= g.ui_batch_cap) {
        uint32_t new_cap = g.ui_batch_cap == 0 ? 256u : g.ui_batch_cap * 2u;
        KlUiBatch *nb = (KlUiBatch *)realloc(g.ui_batches, (size_t)new_cap * sizeof(KlUiBatch));
        if (!nb) return;
        g.ui_batches = nb;
        g.ui_batch_cap = new_cap;
    }
    KlUiBatch *b = &g.ui_batches[g.ui_batch_count++];
    b->tex_id = tex_id;
    b->flags = flags;
    b->clip_x = clip_x;
    b->clip_y = clip_y;
    b->clip_w = clip_w;
    b->clip_h = clip_h;
    b->first_vert = first_vert;
    b->vert_count = add_verts;
}

static bool kl_upload_tex_pixels(SDL_GPUTexture *tex, uint32_t w, uint32_t h, const uint8_t *pixels, size_t expected) {
    SDL_GPUTransferBufferCreateInfo tbi = {0};
    tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tbi.size = (Uint32)expected;
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(g.device, &tbi);
    if (!tb) return false;

    void *mapped = SDL_MapGPUTransferBuffer(g.device, tb, false);
    if (mapped) {
        memcpy(mapped, pixels, expected);
        SDL_UnmapGPUTransferBuffer(g.device, tb);
    }

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(g.device);
    SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(cmd);

    SDL_GPUTextureTransferInfo src = {0};
    src.transfer_buffer = tb;
    src.offset = 0;
    src.pixels_per_row = w;
    src.rows_per_layer = h;

    SDL_GPUTextureRegion dst = {0};
    dst.texture = tex;
    dst.w = w;
    dst.h = h;
    dst.d = 1;

    SDL_UploadToGPUTexture(cp, &src, &dst, false);
    SDL_EndGPUCopyPass(cp);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(g.device, tb);
    return true;
}

uint32_t kl_gpu_upload_texture_rgba8(uint32_t w, uint32_t h, const uint8_t *pixels, size_t pixels_len) {
    if (!g.initialized || w == 0 || h == 0 || !pixels || g.texture_count >= KL_MAX_TEXTURES) {
        return 0;
    }
    size_t expected = (size_t)w * (size_t)h * 4;
    if (pixels_len < expected) {
        return 0;
    }

    SDL_GPUTextureCreateInfo ti = {0};
    ti.type = SDL_GPU_TEXTURETYPE_2D;
    ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ti.width = w;
    ti.height = h;
    ti.layer_count_or_depth = 1;
    ti.num_levels = 1;
    ti.sample_count = SDL_GPU_SAMPLECOUNT_1;

    SDL_GPUTexture *tex = SDL_CreateGPUTexture(g.device, &ti);
    if (!tex) {
        fprintf(stderr, "klotor: upload texture failed: %s\n", SDL_GetError());
        return 0;
    }

    if (!kl_upload_tex_pixels(tex, w, h, pixels, expected)) {
        SDL_ReleaseGPUTexture(g.device, tex);
        return 0;
    }

    uint32_t id = g.texture_count + 1;
    g.textures[g.texture_count].tex = tex;
    g.textures[g.texture_count].w = w;
    g.textures[g.texture_count].h = h;
    g.texture_count++;
    return id;
}

uint32_t kl_gpu_update_texture_rgba8(uint32_t tex_id, uint32_t w, uint32_t h, const uint8_t *pixels, size_t pixels_len) {
    if (!g.initialized || tex_id == 0 || tex_id > g.texture_count || !pixels || g.frame_pass != NULL) {
        return 0;
    }
    KlTexture *kt = &g.textures[tex_id - 1];
    if (!kt->tex || kt->w != w || kt->h != h) {
        return 0;
    }
    size_t expected = (size_t)w * (size_t)h * 4;
    if (pixels_len < expected) {
        return 0;
    }
    return kl_upload_tex_pixels(kt->tex, w, h, pixels, expected) ? 1u : 0u;
}

static uint32_t kl_upload_mesh_common(
    const float *verts,
    size_t vert_floats,
    uint32_t vert_count,
    uint32_t floats_per_vert,
    const uint32_t *indices,
    size_t idx_slice_len,
    uint32_t idx_count,
    bool is_skinned
) {
    if (!g.initialized || !verts || !indices || vert_count == 0 || idx_count == 0 || g.mesh_count >= KL_MAX_MESHES) {
        return 0;
    }
    if (vert_floats < (size_t)vert_count * (size_t)floats_per_vert || idx_slice_len < (size_t)idx_count) {
        return 0;
    }

    Uint32 vb_size = (Uint32)((size_t)vert_count * (size_t)floats_per_vert * sizeof(float));
    Uint32 ib_size = (Uint32)((size_t)idx_count * sizeof(uint32_t));

    SDL_GPUBufferCreateInfo vbi = {0};
    vbi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    vbi.size = vb_size;
    SDL_GPUBuffer *vb = SDL_CreateGPUBuffer(g.device, &vbi);

    SDL_GPUBufferCreateInfo ibi = {0};
    ibi.usage = SDL_GPU_BUFFERUSAGE_INDEX;
    ibi.size = ib_size;
    SDL_GPUBuffer *ib = SDL_CreateGPUBuffer(g.device, &ibi);

    if (!vb || !ib) {
        if (vb) SDL_ReleaseGPUBuffer(g.device, vb);
        if (ib) SDL_ReleaseGPUBuffer(g.device, ib);
        return 0;
    }

    SDL_GPUTransferBufferCreateInfo tbi = {0};
    tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tbi.size = vb_size + ib_size;
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(g.device, &tbi);
    if (!tb) {
        SDL_ReleaseGPUBuffer(g.device, vb);
        SDL_ReleaseGPUBuffer(g.device, ib);
        return 0;
    }

    uint8_t *mapped = (uint8_t *)SDL_MapGPUTransferBuffer(g.device, tb, false);
    if (mapped) {
        memcpy(mapped, verts, vb_size);
        memcpy(mapped + vb_size, indices, ib_size);
        SDL_UnmapGPUTransferBuffer(g.device, tb);
    }

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(g.device);
    SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(cmd);

    SDL_GPUTransferBufferLocation vsrc = { .transfer_buffer = tb, .offset = 0 };
    SDL_GPUBufferRegion vdst = { .buffer = vb, .offset = 0, .size = vb_size };
    SDL_UploadToGPUBuffer(cp, &vsrc, &vdst, false);

    SDL_GPUTransferBufferLocation isrc = { .transfer_buffer = tb, .offset = vb_size };
    SDL_GPUBufferRegion idst = { .buffer = ib, .offset = 0, .size = ib_size };
    SDL_UploadToGPUBuffer(cp, &isrc, &idst, false);

    SDL_EndGPUCopyPass(cp);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(g.device, tb);

    uint32_t id = g.mesh_count + 1;
    g.meshes[g.mesh_count].vb = vb;
    g.meshes[g.mesh_count].ib = ib;
    g.meshes[g.mesh_count].vert_count = vert_count;
    g.meshes[g.mesh_count].idx_count = idx_count;
    g.meshes[g.mesh_count].is_skinned = is_skinned;
    g.mesh_count++;
    return id;
}

uint32_t kl_gpu_upload_mesh(
    const float *verts,
    size_t vert_floats,
    uint32_t vert_count,
    const uint32_t *indices,
    size_t idx_slice_len,
    uint32_t idx_count
) {
    return kl_upload_mesh_common(verts, vert_floats, vert_count, 10u, indices, idx_slice_len, idx_count, false);
}

uint32_t kl_gpu_upload_skinned_mesh(
    const float *verts,
    size_t vert_floats,
    uint32_t vert_count,
    const uint32_t *indices,
    size_t idx_slice_len,
    uint32_t idx_count
) {
    return kl_upload_mesh_common(verts, vert_floats, vert_count, 18u, indices, idx_slice_len, idx_count, true);
}

uint32_t kl_gpu_begin_frame(float r, float g_col, float b, float a) {
    if (!g.initialized) return 0;

    if (!g.headless && g.window) {
        int ww = 0, hh = 0;
        SDL_GetWindowSizeInPixels(g.window, &ww, &hh);
        if (ww > 0 && hh > 0 && ((uint32_t)ww != g.width || (uint32_t)hh != g.height)) {
            SDL_WaitForGPUIdle(g.device);
            kl_create_targets((uint32_t)ww, (uint32_t)hh);
        }
    }

    g.frame_cmd = SDL_AcquireGPUCommandBuffer(g.device);
    if (!g.frame_cmd) return 0;

    SDL_GPUColorTargetInfo cti = {0};
    cti.texture = g.color_target;
    cti.clear_color = (SDL_FColor){ r, g_col, b, a };
    cti.load_op = SDL_GPU_LOADOP_CLEAR;
    cti.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPUDepthStencilTargetInfo dti = {0};
    dti.texture = g.depth_target;
    dti.clear_depth = 1.0f;
    dti.load_op = SDL_GPU_LOADOP_CLEAR;
    dti.store_op = SDL_GPU_STOREOP_STORE;
    dti.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    dti.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;

    g.frame_pass = SDL_BeginGPURenderPass(g.frame_cmd, &cti, 1, &dti);
    if (!g.frame_pass) {
        SDL_CancelGPUCommandBuffer(g.frame_cmd);
        g.frame_cmd = NULL;
        return 0;
    }

    g.cur_vp_x = 0.0f;
    g.cur_vp_y = 0.0f;
    g.cur_vp_w = (float)g.width;
    g.cur_vp_h = (float)g.height;
    SDL_GPUViewport vp = { 0.0f, 0.0f, (float)g.width, (float)g.height, 0.0f, 1.0f };
    SDL_SetGPUViewport(g.frame_pass, &vp);
    SDL_Rect sc = { 0, 0, (int)g.width, (int)g.height };
    SDL_SetGPUScissor(g.frame_pass, &sc);
    return 1;
}

void kl_gpu_draw_mesh(
    uint32_t mesh_id,
    const float *mvp,
    size_t mvp_len,
    uint32_t diffuse_tex,
    uint32_t lightmap_tex,
    uint32_t flags
) {
    if (!g.frame_pass || !g.pipeline_solid || mesh_id == 0 || mesh_id > g.mesh_count || !mvp || mvp_len < 16) return;
    if (diffuse_tex == 0 || diffuse_tex > g.texture_count) return;
    if (lightmap_tex == 0 || lightmap_tex > g.texture_count) lightmap_tex = diffuse_tex;

    SDL_GPUGraphicsPipeline *pipe = g.pipeline_solid;
    if ((flags & 4u) != 0u && g.pipeline_wire) {
        pipe = g.pipeline_wire;
    } else if ((flags & 32u) != 0u && g.pipeline_additive) {
        pipe = g.pipeline_additive;
    } else if ((flags & 64u) != 0u && g.pipeline_alpha) {
        pipe = g.pipeline_alpha;
    }
    SDL_BindGPUGraphicsPipeline(g.frame_pass, pipe);

    KlMesh *m = &g.meshes[mesh_id - 1];
    SDL_GPUBufferBinding vbb = { .buffer = m->vb, .offset = 0 };
    SDL_BindGPUVertexBuffers(g.frame_pass, 0, &vbb, 1);

    SDL_GPUBufferBinding ibb = { .buffer = m->ib, .offset = 0 };
    SDL_BindGPUIndexBuffer(g.frame_pass, &ibb, SDL_GPU_INDEXELEMENTSIZE_32BIT);

    SDL_GPUTextureSamplerBinding tsb[2] = {
        { .texture = g.textures[diffuse_tex - 1].tex, .sampler = g.sampler },
        { .texture = g.textures[lightmap_tex - 1].tex, .sampler = g.sampler },
    };
    SDL_BindGPUFragmentSamplers(g.frame_pass, 0, tsb, 2);

    SDL_PushGPUVertexUniformData(g.frame_cmd, 0, mvp, 16 * sizeof(float));
    uint32_t fbuf[4] = { flags, 0, 0, 0 };
    SDL_PushGPUFragmentUniformData(g.frame_cmd, 0, fbuf, sizeof(fbuf));

    SDL_DrawGPUIndexedPrimitives(g.frame_pass, m->idx_count, 1, 0, 0, 0);
}

void kl_gpu_draw_skinned_mesh(
    uint32_t mesh_id,
    const float *mvp,
    size_t mvp_len,
    const float *bones,
    size_t bones_len,
    uint32_t bone_count,
    uint32_t diffuse_tex,
    uint32_t lightmap_tex,
    uint32_t flags
) {
    if (!g.frame_pass || !g.pipeline_skinned_solid || mesh_id == 0 || mesh_id > g.mesh_count || !mvp || mvp_len < 16) return;
    if (diffuse_tex == 0 || diffuse_tex > g.texture_count) return;
    if (lightmap_tex == 0 || lightmap_tex > g.texture_count) lightmap_tex = diffuse_tex;

    SDL_GPUGraphicsPipeline *pipe = g.pipeline_skinned_solid;
    if ((flags & 32u) != 0u && g.pipeline_skinned_additive) {
        pipe = g.pipeline_skinned_additive;
    } else if ((flags & 64u) != 0u && g.pipeline_skinned_alpha) {
        pipe = g.pipeline_skinned_alpha;
    }
    SDL_BindGPUGraphicsPipeline(g.frame_pass, pipe);

    KlMesh *m = &g.meshes[mesh_id - 1];
    SDL_GPUBufferBinding vbb = { .buffer = m->vb, .offset = 0 };
    SDL_BindGPUVertexBuffers(g.frame_pass, 0, &vbb, 1);

    SDL_GPUBufferBinding ibb = { .buffer = m->ib, .offset = 0 };
    SDL_BindGPUIndexBuffer(g.frame_pass, &ibb, SDL_GPU_INDEXELEMENTSIZE_32BIT);

    SDL_GPUTextureSamplerBinding tsb[2] = {
        { .texture = g.textures[diffuse_tex - 1].tex, .sampler = g.sampler },
        { .texture = g.textures[lightmap_tex - 1].tex, .sampler = g.sampler },
    };
    SDL_BindGPUFragmentSamplers(g.frame_pass, 0, tsb, 2);

    /* Pack u_mvp + u_bones[32] (528 floats = 2112 bytes), filling unused bones with identity. */
    float ubo[16 + KL_MAX_BONES * 16];
    memcpy(ubo, mvp, 16 * sizeof(float));
    uint32_t valid = bone_count;
    if (valid > KL_MAX_BONES) valid = KL_MAX_BONES;
    if (!bones || bones_len < (size_t)valid * 16) valid = 0;

    if (valid > 0) {
        memcpy(ubo + 16, bones, (size_t)valid * 16 * sizeof(float));
    }
    for (uint32_t b = valid; b < KL_MAX_BONES; b++) {
        float *dst = ubo + 16 + (size_t)b * 16;
        memset(dst, 0, 16 * sizeof(float));
        dst[0] = 1.0f;
        dst[5] = 1.0f;
        dst[10] = 1.0f;
        dst[15] = 1.0f;
    }

    SDL_PushGPUVertexUniformData(g.frame_cmd, 0, ubo, sizeof(ubo));
    uint32_t fbuf[4] = { flags, 0, 0, 0 };
    SDL_PushGPUFragmentUniformData(g.frame_cmd, 0, fbuf, sizeof(fbuf));

    SDL_DrawGPUIndexedPrimitives(g.frame_pass, m->idx_count, 1, 0, 0, 0);
}

void kl_gpu_draw_fullscreen_tex(uint32_t tex_id, float video_aspect, float view_aspect) {
    if (!g.frame_pass || !g.pipeline_video || tex_id == 0 || tex_id > g.texture_count) return;

    float sx = 1.0f, sy = 1.0f, ox = 0.0f, oy = 0.0f;
    if (video_aspect > 0.01f && view_aspect > 0.01f) {
        if (view_aspect > video_aspect) {
            /* Pillarbox left/right */
            float frac = video_aspect / view_aspect;
            sx = 1.0f / frac;
            ox = (1.0f - frac) * 0.5f;
        } else {
            /* Letterbox top/bottom */
            float frac = view_aspect / video_aspect;
            sy = 1.0f / frac;
            oy = (1.0f - frac) * 0.5f;
        }
    }

    SDL_BindGPUGraphicsPipeline(g.frame_pass, g.pipeline_video);
    SDL_GPUTextureSamplerBinding tsb = {
        .texture = g.textures[tex_id - 1].tex,
        .sampler = g.sampler,
    };
    SDL_BindGPUFragmentSamplers(g.frame_pass, 0, &tsb, 1);

    float ubo[4] = { sx, sy, ox, oy };
    SDL_PushGPUFragmentUniformData(g.frame_cmd, 0, ubo, sizeof(ubo));
    SDL_DrawGPUPrimitives(g.frame_pass, 3, 1, 0, 0);
}

static void kl_font5x7_rows(char ch, uint8_t out[7]) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    static const uint8_t d0[7] = {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E};
    static const uint8_t d1[7] = {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E};
    static const uint8_t d2[7] = {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F};
    static const uint8_t d3[7] = {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E};
    static const uint8_t d4[7] = {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02};
    static const uint8_t d5[7] = {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E};
    static const uint8_t d6[7] = {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E};
    static const uint8_t d7[7] = {0x1F,0x01,0x02,0x04,0x08,0x08,0x08};
    static const uint8_t d8[7] = {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E};
    static const uint8_t d9[7] = {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C};
    static const uint8_t la[7] = {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t lb[7] = {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E};
    static const uint8_t lc[7] = {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E};
    static const uint8_t ld[7] = {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C};
    static const uint8_t le[7] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F};
    static const uint8_t lf[7] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10};
    static const uint8_t lg[7] = {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F};
    static const uint8_t lh[7] = {0x11,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t li[7] = {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E};
    static const uint8_t lj[7] = {0x07,0x02,0x02,0x02,0x12,0x12,0x0C};
    static const uint8_t lk[7] = {0x11,0x12,0x14,0x18,0x14,0x12,0x11};
    static const uint8_t ll[7] = {0x10,0x10,0x10,0x10,0x10,0x10,0x1F};
    static const uint8_t lm[7] = {0x11,0x1B,0x15,0x15,0x11,0x11,0x11};
    static const uint8_t ln[7] = {0x11,0x19,0x15,0x13,0x11,0x11,0x11};
    static const uint8_t lo[7] = {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t lp[7] = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
    static const uint8_t lq[7] = {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D};
    static const uint8_t lr[7] = {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
    static const uint8_t ls[7] = {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
    static const uint8_t lt[7] = {0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
    static const uint8_t lu[7] = {0x11,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t lv[7] = {0x11,0x11,0x11,0x11,0x11,0x0A,0x04};
    static const uint8_t lw[7] = {0x11,0x11,0x11,0x15,0x15,0x1B,0x11};
    static const uint8_t lx[7] = {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11};
    static const uint8_t ly[7] = {0x11,0x11,0x0A,0x04,0x04,0x04,0x04};
    static const uint8_t lz[7] = {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F};
    static const uint8_t sdot[7] = {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C};
    static const uint8_t smin[7] = {0x00,0x00,0x00,0x1F,0x00,0x00,0x00};
    static const uint8_t scol[7] = {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00};
    static const uint8_t scom[7] = {0x00,0x00,0x00,0x00,0x04,0x04,0x08};
    static const uint8_t slb[7]  = {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E};
    static const uint8_t srb[7]  = {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E};
    static const uint8_t slp[7]  = {0x02,0x04,0x08,0x08,0x08,0x04,0x02};
    static const uint8_t srp[7]  = {0x08,0x04,0x02,0x02,0x02,0x04,0x08};
    static const uint8_t sgt[7]  = {0x10,0x08,0x04,0x02,0x04,0x08,0x10};
    static const uint8_t sbar[7] = {0x04,0x04,0x04,0x04,0x04,0x04,0x04};
    static const uint8_t sfs[7]  = {0x01,0x02,0x02,0x04,0x08,0x08,0x10};
    static const uint8_t sund[7] = {0x00,0x00,0x00,0x00,0x00,0x00,0x1F};
    static const uint8_t spl[7]  = {0x00,0x04,0x04,0x1F,0x04,0x04,0x00};
    static const uint8_t seq[7]  = {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00};
    static const uint8_t spc[7]  = {0x00,0x00,0x00,0x00,0x00,0x00,0x00};
    const uint8_t *src = spc;
    switch (ch) {
        case '0': src = d0; break; case '1': src = d1; break; case '2': src = d2; break;
        case '3': src = d3; break; case '4': src = d4; break; case '5': src = d5; break;
        case '6': src = d6; break; case '7': src = d7; break; case '8': src = d8; break;
        case '9': src = d9; break;
        case 'A': src = la; break; case 'B': src = lb; break; case 'C': src = lc; break;
        case 'D': src = ld; break; case 'E': src = le; break; case 'F': src = lf; break;
        case 'G': src = lg; break; case 'H': src = lh; break; case 'I': src = li; break;
        case 'J': src = lj; break; case 'K': src = lk; break; case 'L': src = ll; break;
        case 'M': src = lm; break; case 'N': src = ln; break; case 'O': src = lo; break;
        case 'P': src = lp; break; case 'Q': src = lq; break; case 'R': src = lr; break;
        case 'S': src = ls; break; case 'T': src = lt; break; case 'U': src = lu; break;
        case 'V': src = lv; break; case 'W': src = lw; break; case 'X': src = lx; break;
        case 'Y': src = ly; break; case 'Z': src = lz; break;
        case '.': src = sdot; break; case '-': src = smin; break; case ':': src = scol; break;
        case ',': src = scom; break; case '[': src = slb; break;  case ']': src = srb; break;
        case '(': src = slp; break;  case ')': src = srp; break;  case '>': src = sgt; break;
        case '|': src = sbar; break; case '/': src = sfs; break;  case '_': src = sund; break;
        case '+': src = spl; break;  case '=': src = seq; break;
        default: src = spc; break;
    }
    memcpy(out, src, 7);
}

void kl_gpu_set_debug_hud(const uint8_t *text_ptr, size_t text_len) {
    if (!g.initialized || g.frame_pass != NULL) return;
    if (!text_ptr || text_len == 0) {
        g.hud_active = false;
        g.hud_last_text[0] = '\0';
        return;
    }
    size_t n = text_len < (sizeof(g.hud_last_text) - 1) ? text_len : (sizeof(g.hud_last_text) - 1);
    if (g.hud_active && strlen(g.hud_last_text) == n && memcmp(g.hud_last_text, text_ptr, n) == 0) {
        return;
    }
    memcpy(g.hud_last_text, text_ptr, n);
    g.hud_last_text[n] = '\0';

    const uint32_t hud_w = 536;
    const uint32_t hud_h = 48;
    if (!g.hud_tex) {
        SDL_GPUTextureCreateInfo ci = {0};
        ci.type = SDL_GPU_TEXTURETYPE_2D;
        ci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        ci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        ci.width = hud_w;
        ci.height = hud_h;
        ci.layer_count_or_depth = 1;
        ci.num_levels = 1;
        ci.sample_count = SDL_GPU_SAMPLECOUNT_1;
        g.hud_tex = SDL_CreateGPUTexture(g.device, &ci);
        if (!g.hud_tex) return;
        g.hud_w = hud_w;
        g.hud_h = hud_h;
    }

    size_t byte_len = (size_t)hud_w * (size_t)hud_h * 4;
    uint8_t *rgba = (uint8_t *)malloc(byte_len);
    if (!rgba) return;

    /* Translucent dark slate panel with a 1px cyan accent border */
    for (uint32_t y = 0; y < hud_h; y++) {
        for (uint32_t x = 0; x < hud_w; x++) {
            size_t p = ((size_t)y * hud_w + x) * 4;
            bool border = (x == 0 || y == 0 || x == hud_w - 1 || y == hud_h - 1);
            if (border) {
                rgba[p + 0] = 68;
                rgba[p + 1] = 180;
                rgba[p + 2] = 230;
                rgba[p + 3] = 225;
            } else {
                rgba[p + 0] = 10;
                rgba[p + 1] = 15;
                rgba[p + 2] = 24;
                rgba[p + 3] = 212;
            }
        }
    }

    /* Rasterize up to 2 lines at 2x pixel scale (10x14 glyphs, 12px advance) */
    uint32_t cx = 10;
    uint32_t cy = 8;
    uint32_t line_idx = 0;
    for (size_t i = 0; i < n; i++) {
        char ch = g.hud_last_text[i];
        if (ch == '\n') {
            line_idx++;
            if (line_idx >= 2) break;
            cx = 10;
            cy = 27;
            continue;
        }
        if (cx + 10 >= hud_w - 6) continue;
        uint8_t rows[7];
        kl_font5x7_rows(ch, rows);
        uint8_t cr = (line_idx == 0) ? 236 : 145;
        uint8_t cg = (line_idx == 0) ? 248 : 222;
        uint8_t cb = (line_idx == 0) ? 255 : 255;
        for (uint32_t r = 0; r < 7; r++) {
            uint8_t bits = rows[r];
            for (uint32_t c = 0; c < 5; c++) {
                if ((bits & (uint8_t)(1u << (4u - c))) == 0) continue;
                for (uint32_t sy = 0; sy < 2; sy++) {
                    for (uint32_t sx = 0; sx < 2; sx++) {
                        uint32_t px = cx + c * 2 + sx;
                        uint32_t py = cy + r * 2 + sy;
                        if (px < hud_w && py < hud_h) {
                            size_t p = ((size_t)py * hud_w + px) * 4;
                            rgba[p + 0] = cr;
                            rgba[p + 1] = cg;
                            rgba[p + 2] = cb;
                            rgba[p + 3] = 255;
                        }
                    }
                }
            }
        }
        cx += 12;
    }

    if (kl_upload_tex_pixels(g.hud_tex, hud_w, hud_h, rgba, byte_len)) {
        g.hud_active = true;
    }
    free(rgba);
}

static void kl_render_particle_batches(void) {
    if (g.part_vert_count > 0 && g.part_batch_count > 0 && g.pipeline_part_alpha && g.color_target && g.depth_target) {
        uint32_t pbytes = g.part_vert_count * KL_PART_FLOATS_PER_VERT * (uint32_t)sizeof(float);
        if (!g.part_vb || g.part_vb_bytes < pbytes) {
            if (g.part_vb) SDL_ReleaseGPUBuffer(g.device, g.part_vb);
            uint32_t alloc_bytes = pbytes < 65536u ? 65536u : pbytes * 2u;
            SDL_GPUBufferCreateInfo vbi = {0};
            vbi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
            vbi.size = alloc_bytes;
            g.part_vb = SDL_CreateGPUBuffer(g.device, &vbi);
            g.part_vb_bytes = g.part_vb ? alloc_bytes : 0u;
        }
        if (g.part_vb) {
            SDL_GPUTransferBufferCreateInfo tbi = {0};
            tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
            tbi.size = pbytes;
            SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(g.device, &tbi);
            if (tb) {
                void *mapped = SDL_MapGPUTransferBuffer(g.device, tb, false);
                if (mapped) {
                    memcpy(mapped, g.part_verts, pbytes);
                    SDL_UnmapGPUTransferBuffer(g.device, tb);
                }
                SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(g.frame_cmd);
                if (cp) {
                    SDL_GPUTransferBufferLocation src = { .transfer_buffer = tb, .offset = 0 };
                    SDL_GPUBufferRegion dst = { .buffer = g.part_vb, .offset = 0, .size = pbytes };
                    SDL_UploadToGPUBuffer(cp, &src, &dst, true);
                    SDL_EndGPUCopyPass(cp);
                }
                SDL_ReleaseGPUTransferBuffer(g.device, tb);

                SDL_GPUColorTargetInfo pcti = {0};
                pcti.texture = g.color_target;
                pcti.load_op = SDL_GPU_LOADOP_LOAD;
                pcti.store_op = SDL_GPU_STOREOP_STORE;

                SDL_GPUDepthStencilTargetInfo pdti = {0};
                pdti.texture = g.depth_target;
                pdti.load_op = SDL_GPU_LOADOP_LOAD;
                pdti.store_op = SDL_GPU_STOREOP_STORE;
                pdti.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
                pdti.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;

                SDL_GPURenderPass *ppass = SDL_BeginGPURenderPass(g.frame_cmd, &pcti, 1, &pdti);
                if (ppass) {
                    SDL_GPUBufferBinding vbb = { .buffer = g.part_vb, .offset = 0 };
                    SDL_BindGPUVertexBuffers(ppass, 0, &vbb, 1);

                    for (uint32_t i = 0; i < g.part_batch_count; i++) {
                        KlPartBatch *b = &g.part_batches[i];
                        if (b->tex_id == 0 || b->tex_id > g.texture_count || b->vert_count == 0) continue;
                        float vx = b->vp_w > 0.0f ? b->vp_x : 0.0f;
                        float vy = b->vp_h > 0.0f ? b->vp_y : 0.0f;
                        float vw = b->vp_w > 0.0f ? b->vp_w : (float)g.width;
                        float vh = b->vp_h > 0.0f ? b->vp_h : (float)g.height;
                        SDL_GPUViewport pvp = { vx, vy, vw, vh, 0.0f, 1.0f };
                        SDL_SetGPUViewport(ppass, &pvp);
                        int sx = (int)vx;
                        int sy = (int)vy;
                        int sw = (int)vw;
                        int sh = (int)vh;
                        if (sx < 0) { sw += sx; sx = 0; }
                        if (sy < 0) { sh += sy; sy = 0; }
                        if (sx + sw > (int)g.width) sw = (int)g.width - sx;
                        if (sy + sh > (int)g.height) sh = (int)g.height - sy;
                        if (sw <= 0 || sh <= 0) continue;
                        SDL_Rect psc = { sx, sy, sw, sh };
                        SDL_SetGPUScissor(ppass, &psc);

                        SDL_GPUGraphicsPipeline *pipe = ((b->flags & 1u) != 0u && g.pipeline_part_additive)
                            ? g.pipeline_part_additive
                            : g.pipeline_part_alpha;
                        SDL_BindGPUGraphicsPipeline(ppass, pipe);
                        SDL_PushGPUVertexUniformData(g.frame_cmd, 0, b->vp, 16u * sizeof(float));
                        SDL_GPUTextureSamplerBinding tsb = {
                            .texture = g.textures[b->tex_id - 1].tex,
                            .sampler = g.sampler_ui,
                        };
                        SDL_BindGPUFragmentSamplers(ppass, 0, &tsb, 1);
                        SDL_DrawGPUPrimitives(ppass, b->vert_count, 1, b->first_vert, 0);
                    }
                    SDL_EndGPURenderPass(ppass);
                }
            }
        }
    }
    g.part_vert_count = 0;
    g.part_batch_count = 0;
}

static void kl_render_ui_batches(void) {
    if (g.ui_vert_count > 0 && g.ui_batch_count > 0 && g.pipeline_ui_alpha && g.color_target) {
        uint32_t byte_len = g.ui_vert_count * KL_UI_FLOATS_PER_VERT * (uint32_t)sizeof(float);
        if (!g.ui_vb || g.ui_vb_bytes < byte_len) {
            if (g.ui_vb) SDL_ReleaseGPUBuffer(g.device, g.ui_vb);
            uint32_t alloc_bytes = byte_len < 65536u ? 65536u : byte_len * 2u;
            SDL_GPUBufferCreateInfo vbi = {0};
            vbi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
            vbi.size = alloc_bytes;
            g.ui_vb = SDL_CreateGPUBuffer(g.device, &vbi);
            g.ui_vb_bytes = g.ui_vb ? alloc_bytes : 0u;
        }
        if (g.ui_vb) {
            SDL_GPUTransferBufferCreateInfo tbi = {0};
            tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
            tbi.size = byte_len;
            SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(g.device, &tbi);
            if (tb) {
                void *mapped = SDL_MapGPUTransferBuffer(g.device, tb, false);
                if (mapped) {
                    memcpy(mapped, g.ui_verts, byte_len);
                    SDL_UnmapGPUTransferBuffer(g.device, tb);
                }
                SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(g.frame_cmd);
                if (cp) {
                    SDL_GPUTransferBufferLocation src = { .transfer_buffer = tb, .offset = 0 };
                    SDL_GPUBufferRegion dst = { .buffer = g.ui_vb, .offset = 0, .size = byte_len };
                    SDL_UploadToGPUBuffer(cp, &src, &dst, true);
                    SDL_EndGPUCopyPass(cp);
                }
                SDL_ReleaseGPUTransferBuffer(g.device, tb);

                SDL_GPUColorTargetInfo ucti = {0};
                ucti.texture = g.color_target;
                ucti.load_op = SDL_GPU_LOADOP_LOAD;
                ucti.store_op = SDL_GPU_STOREOP_STORE;
                SDL_GPURenderPass *upass = SDL_BeginGPURenderPass(g.frame_cmd, &ucti, 1, NULL);
                if (upass) {
                    SDL_GPUViewport uvp = { 0.0f, 0.0f, (float)g.width, (float)g.height, 0.0f, 1.0f };
                    SDL_SetGPUViewport(upass, &uvp);
                    SDL_GPUBufferBinding vbb = { .buffer = g.ui_vb, .offset = 0 };
                    SDL_BindGPUVertexBuffers(upass, 0, &vbb, 1);
                    float screen_ubo[4] = { (float)g.width, (float)g.height, 0.0f, 0.0f };
                    SDL_PushGPUVertexUniformData(g.frame_cmd, 0, screen_ubo, sizeof(screen_ubo));

                    for (uint32_t i = 0; i < g.ui_batch_count; i++) {
                        KlUiBatch *b = &g.ui_batches[i];
                        if (b->tex_id == 0 || b->tex_id > g.texture_count || b->vert_count == 0) continue;
                        SDL_GPUGraphicsPipeline *pipe = ((b->flags & 1u) != 0u && g.pipeline_ui_additive)
                            ? g.pipeline_ui_additive
                            : g.pipeline_ui_alpha;
                        SDL_BindGPUGraphicsPipeline(upass, pipe);

                        SDL_Rect sc;
                        if (b->clip_w > 0 && b->clip_h > 0) {
                            int sx = b->clip_x;
                            int sy = b->clip_y;
                            int sw = b->clip_w;
                            int sh = b->clip_h;
                            if (sx < 0) { sw += sx; sx = 0; }
                            if (sy < 0) { sh += sy; sy = 0; }
                            if (sx + sw > (int)g.width) sw = (int)g.width - sx;
                            if (sy + sh > (int)g.height) sh = (int)g.height - sy;
                            if (sw <= 0 || sh <= 0) continue;
                            sc.x = sx; sc.y = sy; sc.w = sw; sc.h = sh;
                        } else {
                            sc.x = 0; sc.y = 0; sc.w = (int)g.width; sc.h = (int)g.height;
                        }
                        SDL_SetGPUScissor(upass, &sc);

                        SDL_GPUSampler *smp = ((b->flags & 4u) != 0u)
                            ? g.sampler_ui_nearest
                            : (((b->flags & 2u) != 0u) ? g.sampler_ui_repeat : g.sampler_ui);
                        SDL_GPUTextureSamplerBinding tsb = {
                            .texture = g.textures[b->tex_id - 1].tex,
                            .sampler = smp,
                        };
                        SDL_BindGPUFragmentSamplers(upass, 0, &tsb, 1);
                        SDL_DrawGPUPrimitives(upass, b->vert_count, 1, b->first_vert, 0);
                    }
                    SDL_EndGPURenderPass(upass);
                }
            }
        }
    }
    g.ui_vert_count = 0;
    g.ui_batch_count = 0;
}

void kl_gpu_flush_ui(void) {
    if (!g.initialized || !g.frame_cmd || !g.color_target || !g.depth_target) return;
    if (g.frame_pass) {
        SDL_EndGPURenderPass(g.frame_pass);
        g.frame_pass = NULL;
    }
    kl_render_particle_batches();
    kl_render_ui_batches();

    SDL_GPUColorTargetInfo cti = {0};
    cti.texture = g.color_target;
    cti.load_op = SDL_GPU_LOADOP_LOAD;
    cti.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPUDepthStencilTargetInfo dti = {0};
    dti.texture = g.depth_target;
    dti.clear_depth = 1.0f;
    dti.load_op = SDL_GPU_LOADOP_CLEAR;
    dti.store_op = SDL_GPU_STOREOP_STORE;
    dti.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    dti.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;

    g.frame_pass = SDL_BeginGPURenderPass(g.frame_cmd, &cti, 1, &dti);
    if (g.frame_pass) {
        g.cur_vp_x = 0.0f;
        g.cur_vp_y = 0.0f;
        g.cur_vp_w = (float)g.width;
        g.cur_vp_h = (float)g.height;
        SDL_GPUViewport vp = { 0.0f, 0.0f, (float)g.width, (float)g.height, 0.0f, 1.0f };
        SDL_SetGPUViewport(g.frame_pass, &vp);
        SDL_Rect sc = { 0, 0, (int)g.width, (int)g.height };
        SDL_SetGPUScissor(g.frame_pass, &sc);
    }
}

void kl_gpu_end_frame(void) {
    if (!g.frame_cmd) return;
    if (g.frame_pass) {
        SDL_EndGPURenderPass(g.frame_pass);
        g.frame_pass = NULL;
    }

    kl_render_particle_batches();
    kl_render_ui_batches();

    if (g.hud_active && g.pipeline_hud && g.hud_tex && g.color_target && g.width > 0 && g.height > 0) {
        SDL_GPUColorTargetInfo hcti = {0};
        hcti.texture = g.color_target;
        hcti.load_op = SDL_GPU_LOADOP_LOAD;
        hcti.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass *hpass = SDL_BeginGPURenderPass(g.frame_cmd, &hcti, 1, NULL);
        if (hpass) {
            SDL_GPUViewport hvp = {
                .x = 12.0f,
                .y = 12.0f,
                .w = (float)g.hud_w,
                .h = (float)g.hud_h,
                .min_depth = 0.0f,
                .max_depth = 1.0f,
            };
            SDL_SetGPUViewport(hpass, &hvp);
            SDL_BindGPUGraphicsPipeline(hpass, g.pipeline_hud);
            SDL_GPUTextureSamplerBinding tsb = {
                .texture = g.hud_tex,
                .sampler = g.sampler,
            };
            SDL_BindGPUFragmentSamplers(hpass, 0, &tsb, 1);
            float ubo[4] = { 1.0f, 1.0f, 0.0f, 0.0f };
            SDL_PushGPUFragmentUniformData(g.frame_cmd, 0, ubo, sizeof(ubo));
            SDL_DrawGPUPrimitives(hpass, 3, 1, 0, 0);
            SDL_EndGPURenderPass(hpass);
        }
    }

    if (!g.headless && g.window) {
        SDL_GPUTexture *swap = NULL;
        Uint32 sw = 0, sh = 0;
        if (SDL_WaitAndAcquireGPUSwapchainTexture(g.frame_cmd, g.window, &swap, &sw, &sh) && swap != NULL) {
            SDL_GPUBlitInfo bi = {0};
            bi.source.texture = g.color_target;
            bi.source.w = g.width;
            bi.source.h = g.height;
            bi.destination.texture = swap;
            bi.destination.w = sw;
            bi.destination.h = sh;
            bi.load_op = SDL_GPU_LOADOP_DONT_CARE;
            bi.filter = SDL_GPU_FILTER_LINEAR;
            SDL_BlitGPUTexture(g.frame_cmd, &bi);
        }
    }

    SDL_SubmitGPUCommandBuffer(g.frame_cmd);
    g.frame_cmd = NULL;
    g.has_drawn_frame = true;
}

/*
 * state layout (17 floats):
 *   [0]  move_forward (-1..+1)
 *   [1]  move_right   (-1..+1)
 *   [2]  move_up      (-1..+1)
 *   [3]  speed_mult   (1 or 3.5)
 *   [4]  mouse_dx
 *   [5]  mouse_dy
 *   [6]  viewport_w
 *   [7]  viewport_h
 *   [8]  toggle_lightmaps (L)
 *   [9]  toggle_walkmesh  (M)
 *   [10] toggle_camera    (Tab)
 *   [11] interact         (F)
 *   [12] lip_demo         (T)
 *   [13] wheel_delta
 *   [14] drop_pc          (G)
 *   [15] toggle_mirror    (F9)
 *   [16] qa_snapshot      (F10)
 * returns 0 to quit, 1 to keep running.
 */
uint32_t kl_gpu_poll_input(float *state, size_t state_len) {
    if (!state || state_len < 10) return 0;
    size_t clear_n = state_len < 17 ? state_len : 17;
    for (size_t i = 0; i < clear_n; i++) state[i] = 0.0f;
    state[3] = 1.0f;
    state[6] = (float)g.width;
    state[7] = (float)g.height;

    if (g.headless) {
        return 1;
    }

    float mdx = 0.0f, mdy = 0.0f, wheel = 0.0f;
    bool t_lm = false, t_wm = false, t_cam = false, t_act = false, t_lip = false, t_drop = false;
    bool t_mirror = false, t_snap = false;

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_EVENT_QUIT) {
            g.quit_requested = true;
        } else if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat) {
            if (ev.key.key == SDLK_ESCAPE) {
                if (g.mouse_captured) {
                    g.mouse_captured = false;
                    SDL_SetWindowRelativeMouseMode(g.window, false);
                } else {
                    g.quit_requested = true;
                }
            } else if (ev.key.key == SDLK_L) {
                t_lm = true;
            } else if (ev.key.key == SDLK_M) {
                t_wm = true;
            } else if (ev.key.key == SDLK_TAB) {
                t_cam = true;
            } else if (ev.key.key == SDLK_F) {
                t_act = true;
            } else if (ev.key.key == SDLK_T) {
                t_lip = true;
            } else if (ev.key.key == SDLK_G) {
                t_drop = true;
            } else if (ev.key.key == SDLK_F9) {
                t_mirror = true;
            } else if (ev.key.key == SDLK_F10) {
                t_snap = true;
            }
        } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            if (ev.button.button == SDL_BUTTON_RIGHT) {
                g.right_mouse_down = true;
                g.mouse_captured = true;
                SDL_SetWindowRelativeMouseMode(g.window, true);
            } else if (ev.button.button == SDL_BUTTON_LEFT) {
                g.left_mouse_down = true;
            }
        } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP) {
            if (ev.button.button == SDL_BUTTON_RIGHT) {
                g.right_mouse_down = false;
                g.mouse_captured = false;
                SDL_SetWindowRelativeMouseMode(g.window, false);
            } else if (ev.button.button == SDL_BUTTON_LEFT) {
                g.left_mouse_down = false;
            }
        } else if (ev.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
            g.left_mouse_down = false;
            g.right_mouse_down = false;
            if (g.mouse_captured) {
                g.mouse_captured = false;
                SDL_SetWindowRelativeMouseMode(g.window, false);
            }
        } else if (ev.type == SDL_EVENT_MOUSE_MOTION && g.mouse_captured) {
            mdx += ev.motion.xrel;
            mdy += ev.motion.yrel;
        } else if (ev.type == SDL_EVENT_MOUSE_WHEEL) {
            wheel += ev.wheel.y;
        }
    }

    const bool *keys = SDL_GetKeyboardState(NULL);
    if (keys) {
        if (keys[SDL_SCANCODE_W]) state[0] += 1.0f;
        if (keys[SDL_SCANCODE_S]) state[0] -= 1.0f;
        if (keys[SDL_SCANCODE_D]) state[1] += 1.0f;
        if (keys[SDL_SCANCODE_A]) state[1] -= 1.0f;
        if (keys[SDL_SCANCODE_E] || keys[SDL_SCANCODE_SPACE]) state[2] += 1.0f;
        if (keys[SDL_SCANCODE_Q] || keys[SDL_SCANCODE_C]) state[2] -= 1.0f;
        if (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]) state[3] = 3.5f;
        if (keys[SDL_SCANCODE_LEFT])  mdx -= 8.0f;
        if (keys[SDL_SCANCODE_RIGHT]) mdx += 8.0f;
        if (keys[SDL_SCANCODE_UP])    mdy -= 6.0f;
        if (keys[SDL_SCANCODE_DOWN])  mdy += 6.0f;
    }
    if (g.left_mouse_down && g.right_mouse_down) {
        state[0] += 1.0f;
    }

    state[4] = mdx;
    state[5] = mdy;
    state[8] = t_lm ? 1.0f : 0.0f;
    state[9] = t_wm ? 1.0f : 0.0f;
    if (state_len >= 14) {
        state[10] = t_cam ? 1.0f : 0.0f;
        state[11] = t_act ? 1.0f : 0.0f;
        state[12] = t_lip ? 1.0f : 0.0f;
        state[13] = wheel;
    }
    if (state_len >= 15) {
        state[14] = t_drop ? 1.0f : 0.0f;
    }
    if (state_len >= 17) {
        state[15] = t_mirror ? 1.0f : 0.0f;
        state[16] = t_snap ? 1.0f : 0.0f;
    }
    return g.quit_requested ? 0 : 1;
}

void kl_gpu_set_text_input(uint32_t enabled) {
    if (!g.initialized || g.headless || !g.window) return;
    bool want = (enabled != 0u);
    if (want == g.text_input_active) return;
    if (want) {
        SDL_StartTextInput(g.window);
    } else {
        SDL_StopTextInput(g.window);
    }
    g.text_input_active = want;
}

static uint32_t kl_map_sdl_key(SDL_Keycode sym) {
    switch (sym) {
        case SDLK_ESCAPE: return 1u;
        case SDLK_RETURN: case SDLK_KP_ENTER: return 2u;
        case SDLK_SPACE: return 3u;
        case SDLK_BACKSPACE: return 4u;
        case SDLK_TAB: return 5u;
        case SDLK_UP: return 6u;
        case SDLK_DOWN: return 7u;
        case SDLK_LEFT: return 8u;
        case SDLK_RIGHT: return 9u;
        case SDLK_0: case SDLK_KP_0: return 10u;
        case SDLK_1: case SDLK_KP_1: return 11u;
        case SDLK_2: case SDLK_KP_2: return 12u;
        case SDLK_3: case SDLK_KP_3: return 13u;
        case SDLK_4: case SDLK_KP_4: return 14u;
        case SDLK_5: case SDLK_KP_5: return 15u;
        case SDLK_6: case SDLK_KP_6: return 16u;
        case SDLK_7: case SDLK_KP_7: return 17u;
        case SDLK_8: case SDLK_KP_8: return 18u;
        case SDLK_9: case SDLK_KP_9: return 19u;
        case SDLK_I: return 20u;
        case SDLK_U: return 21u;
        case SDLK_J: return 22u;
        case SDLK_M: return 23u;
        case SDLK_C: return 24u;
        case SDLK_P: return 25u;
        case SDLK_B: return 26u;
        case SDLK_O: return 27u;
        case SDLK_F: return 28u;
        case SDLK_T: return 29u;
        case SDLK_G: return 30u;
        case SDLK_Q: return 31u;
        case SDLK_E: return 32u;
        case SDLK_L: return 33u;
        case SDLK_F3: return 40u;
        case SDLK_F6: return 41u;
        case SDLK_F7: return 42u;
        case SDLK_F9: return 43u;
        case SDLK_F10: return 44u;
        case SDLK_DELETE: return 45u;
        case SDLK_HOME: return 46u;
        case SDLK_END: return 47u;
        case SDLK_PAGEUP: return 48u;
        case SDLK_PAGEDOWN: return 49u;
        default: return 0u;
    }
}

uint32_t kl_gpu_poll_ui_input(
    float *out_floats,
    size_t floats_len,
    uint32_t *out_keys,
    size_t keys_len,
    uint8_t *out_text,
    size_t text_len
) {
    if (!out_floats || floats_len < 24) return 0;
    for (size_t i = 0; i < 24; i++) out_floats[i] = 0.0f;
    out_floats[3] = 1.0f;
    out_floats[6] = (float)g.width;
    out_floats[7] = (float)g.height;
    out_floats[8] = g.cursor_x;
    out_floats[9] = g.cursor_y;
    out_floats[23] = 1.0f;

    if (g.headless) {
        return 1;
    }

    float mdx = 0.0f, mdy = 0.0f, wheel = 0.0f;
    bool l_pressed = false, l_dbl = false, l_released = false, r_pressed = false;
    size_t kcnt = 0;
    size_t tcnt = 0;

    float sx = 1.0f, sy = 1.0f;
    if (g.window) {
        int lw = 0, lh = 0;
        SDL_GetWindowSize(g.window, &lw, &lh);
        if (lw > 0 && lh > 0) {
            sx = (float)g.width / (float)lw;
            sy = (float)g.height / (float)lh;
        }
    }

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_EVENT_QUIT) {
            g.quit_requested = true;
        } else if (ev.type == SDL_EVENT_KEY_DOWN) {
            uint32_t code = kl_map_sdl_key(ev.key.key);
            bool allow_repeat = (code == 4u || code == 6u || code == 7u || code == 8u || code == 9u || code == 45u);
            if (code != 0u && (!ev.key.repeat || allow_repeat)) {
                if (code == 1u && g.mouse_captured) {
                    g.mouse_captured = false;
                    g.right_mouse_down = false;
                    SDL_SetWindowRelativeMouseMode(g.window, false);
                } else if (out_keys && kcnt < keys_len) {
                    out_keys[kcnt++] = code;
                }
            }
        } else if (ev.type == SDL_EVENT_TEXT_INPUT) {
            if (out_text && text_len > 0 && ev.text.text) {
                size_t slen = strlen(ev.text.text);
                for (size_t i = 0; i < slen && tcnt < text_len; i++) {
                    out_text[tcnt++] = (uint8_t)ev.text.text[i];
                }
            }
        } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            g.cursor_x = ev.button.x * sx;
            g.cursor_y = ev.button.y * sy;
            if (ev.button.button == SDL_BUTTON_RIGHT) {
                g.right_mouse_down = true;
                r_pressed = true;
                g.mouse_captured = true;
                SDL_SetWindowRelativeMouseMode(g.window, true);
            } else if (ev.button.button == SDL_BUTTON_LEFT) {
                g.left_mouse_down = true;
                l_pressed = true;
                if (ev.button.clicks >= 2) l_dbl = true;
            }
        } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP) {
            g.cursor_x = ev.button.x * sx;
            g.cursor_y = ev.button.y * sy;
            if (ev.button.button == SDL_BUTTON_RIGHT) {
                g.right_mouse_down = false;
                g.mouse_captured = false;
                SDL_SetWindowRelativeMouseMode(g.window, false);
            } else if (ev.button.button == SDL_BUTTON_LEFT) {
                g.left_mouse_down = false;
                l_released = true;
            }
        } else if (ev.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
            g.left_mouse_down = false;
            g.right_mouse_down = false;
            if (g.mouse_captured) {
                g.mouse_captured = false;
                SDL_SetWindowRelativeMouseMode(g.window, false);
            }
            out_floats[23] = 0.0f;
        } else if (ev.type == SDL_EVENT_MOUSE_MOTION) {
            if (g.mouse_captured) {
                mdx += ev.motion.xrel;
                mdy += ev.motion.yrel;
            } else {
                g.cursor_x = ev.motion.x * sx;
                g.cursor_y = ev.motion.y * sy;
            }
        } else if (ev.type == SDL_EVENT_MOUSE_WHEEL) {
            wheel += ev.wheel.y;
        }
    }

    const bool *keys = SDL_GetKeyboardState(NULL);
    if (keys && !g.text_input_active) {
        if (keys[SDL_SCANCODE_W]) out_floats[0] += 1.0f;
        if (keys[SDL_SCANCODE_S]) out_floats[0] -= 1.0f;
        if (keys[SDL_SCANCODE_D]) out_floats[1] += 1.0f;
        if (keys[SDL_SCANCODE_A]) out_floats[1] -= 1.0f;
        if (keys[SDL_SCANCODE_E]) out_floats[2] += 1.0f;
        if (keys[SDL_SCANCODE_Q]) out_floats[2] -= 1.0f;
        if (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]) {
            out_floats[3] = 3.5f;
            out_floats[17] = 1.0f;
        }
        if (keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_RCTRL]) out_floats[18] = 1.0f;
        if (keys[SDL_SCANCODE_LALT] || keys[SDL_SCANCODE_RALT]) out_floats[22] = 1.0f;
        if (keys[SDL_SCANCODE_LEFT])  mdx -= 8.0f;
        if (keys[SDL_SCANCODE_RIGHT]) mdx += 8.0f;
        if (keys[SDL_SCANCODE_UP])    mdy -= 6.0f;
        if (keys[SDL_SCANCODE_DOWN])  mdy += 6.0f;
    } else if (keys) {
        if (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]) out_floats[17] = 1.0f;
        if (keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_RCTRL]) out_floats[18] = 1.0f;
    }
    if (g.left_mouse_down && g.right_mouse_down) {
        out_floats[0] += 1.0f;
    }

    out_floats[4] = mdx;
    out_floats[5] = mdy;
    out_floats[8] = g.cursor_x;
    out_floats[9] = g.cursor_y;
    out_floats[10] = g.left_mouse_down ? 1.0f : 0.0f;
    out_floats[11] = l_pressed ? 1.0f : 0.0f;
    out_floats[12] = l_dbl ? 1.0f : 0.0f;
    out_floats[13] = l_released ? 1.0f : 0.0f;
    out_floats[14] = g.right_mouse_down ? 1.0f : 0.0f;
    out_floats[15] = r_pressed ? 1.0f : 0.0f;
    out_floats[16] = wheel;
    out_floats[19] = (float)kcnt;
    out_floats[20] = (float)tcnt;
    out_floats[21] = g.mouse_captured ? 1.0f : 0.0f;
    return g.quit_requested ? 0 : 1;
}

uint32_t kl_gpu_save_screenshot_ppm(const uint8_t *path_ptr, size_t path_len) {
    if (!g.initialized || !g.color_target || !g.has_drawn_frame) return 0;
    char *path = kl_dup_str(path_ptr, path_len);
    if (!path) return 0;

    Uint32 byte_size = g.width * g.height * 4;
    SDL_GPUTransferBufferCreateInfo tbi = {0};
    tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    tbi.size = byte_size;
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(g.device, &tbi);
    if (!tb) {
        free(path);
        return 0;
    }

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(g.device);
    SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(cmd);

    SDL_GPUTextureRegion src = {0};
    src.texture = g.color_target;
    src.w = g.width;
    src.h = g.height;
    src.d = 1;

    SDL_GPUTextureTransferInfo dst = {0};
    dst.transfer_buffer = tb;
    dst.offset = 0;
    dst.pixels_per_row = g.width;
    dst.rows_per_layer = g.height;

    SDL_DownloadFromGPUTexture(cp, &src, &dst);
    SDL_EndGPUCopyPass(cp);

    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (fence) {
        SDL_WaitForGPUFences(g.device, true, &fence, 1);
        SDL_ReleaseGPUFence(g.device, fence);
    } else {
        SDL_WaitForGPUIdle(g.device);
    }

    const uint8_t *rgba = (const uint8_t *)SDL_MapGPUTransferBuffer(g.device, tb, false);
    if (!rgba) {
        SDL_ReleaseGPUTransferBuffer(g.device, tb);
        free(path);
        return 0;
    }

    /* SDL_IOFromFile handles UTF-8 file paths portably on both Windows and Linux. */
    SDL_IOStream *io = SDL_IOFromFile(path, "wb");
    free(path);
    if (!io) {
        SDL_UnmapGPUTransferBuffer(g.device, tb);
        SDL_ReleaseGPUTransferBuffer(g.device, tb);
        return 0;
    }

    char header[64];
    int hlen = snprintf(header, sizeof(header), "P6\n%u %u\n255\n", g.width, g.height);
    if (hlen > 0) {
        SDL_WriteIO(io, header, (size_t)hlen);
    }

    uint8_t *row = (uint8_t *)malloc((size_t)g.width * 3);
    if (row) {
        for (uint32_t y = 0; y < g.height; y++) {
            const uint8_t *src_row = rgba + (size_t)y * (size_t)g.width * 4;
            for (uint32_t x = 0; x < g.width; x++) {
                row[x * 3 + 0] = src_row[x * 4 + 0];
                row[x * 3 + 1] = src_row[x * 4 + 1];
                row[x * 3 + 2] = src_row[x * 4 + 2];
            }
            SDL_WriteIO(io, row, (size_t)g.width * 3);
        }
        free(row);
    }

    SDL_CloseIO(io);
    SDL_UnmapGPUTransferBuffer(g.device, tb);
    SDL_ReleaseGPUTransferBuffer(g.device, tb);
    return 1;
}

uint64_t kl_gpu_now_ns(void) {
    return SDL_GetTicksNS();
}

void kl_gpu_sleep_ms(uint32_t ms) {
    SDL_Delay(ms);
}

static uint32_t kl_crc32_update(uint32_t crc, const uint8_t *buf, size_t len) {
    uint32_t c = crc ^ 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        c ^= buf[i];
        for (int b = 0; b < 8; b++) {
            c = (c & 1u) ? ((c >> 1) ^ 0xEDB88320u) : (c >> 1);
        }
    }
    return c ^ 0xFFFFFFFFu;
}

static void kl_put_be32(uint8_t *dst, uint32_t v) {
    dst[0] = (uint8_t)((v >> 24) & 0xFFu);
    dst[1] = (uint8_t)((v >> 16) & 0xFFu);
    dst[2] = (uint8_t)((v >> 8) & 0xFFu);
    dst[3] = (uint8_t)(v & 0xFFu);
}

static bool kl_png_write_chunk(SDL_IOStream *io, const char type[4], const uint8_t *data, size_t len) {
    uint8_t hdr[8];
    kl_put_be32(hdr, (uint32_t)len);
    memcpy(hdr + 4, type, 4);
    if (SDL_WriteIO(io, hdr, 8) != 8) return false;
    if (len > 0 && SDL_WriteIO(io, data, len) != len) return false;
    uint32_t crc = kl_crc32_update(0u, (const uint8_t *)type, 4);
    if (len > 0) crc = kl_crc32_update(crc, data, len);
    uint8_t cbuf[4];
    kl_put_be32(cbuf, crc);
    return SDL_WriteIO(io, cbuf, 4) == 4;
}

/* Download offscreen color target and atomically write a standard RGB24 PNG (stored DEFLATE, zero external deps). */
uint32_t kl_gpu_save_screenshot_png(const uint8_t *path_ptr, size_t path_len) {
    if (!g.initialized || !g.color_target || !g.has_drawn_frame) return 0;
    char *path = kl_dup_str(path_ptr, path_len);
    if (!path) return 0;

    char *tmp_path = (char *)malloc(path_len + 5);
    if (!tmp_path) {
        free(path);
        return 0;
    }
    memcpy(tmp_path, path, path_len);
    memcpy(tmp_path + path_len, ".tmp", 5);

    Uint32 byte_size = g.width * g.height * 4;
    SDL_GPUTransferBufferCreateInfo tbi = {0};
    tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    tbi.size = byte_size;
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(g.device, &tbi);
    if (!tb) {
        free(tmp_path);
        free(path);
        return 0;
    }

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(g.device);
    SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion src = {0};
    src.texture = g.color_target;
    src.w = g.width;
    src.h = g.height;
    src.d = 1;
    SDL_GPUTextureTransferInfo dst = {0};
    dst.transfer_buffer = tb;
    dst.pixels_per_row = g.width;
    dst.rows_per_layer = g.height;
    SDL_DownloadFromGPUTexture(cp, &src, &dst);
    SDL_EndGPUCopyPass(cp);

    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (fence) {
        SDL_WaitForGPUFences(g.device, true, &fence, 1);
        SDL_ReleaseGPUFence(g.device, fence);
    } else {
        SDL_WaitForGPUIdle(g.device);
    }

    const uint8_t *rgba = (const uint8_t *)SDL_MapGPUTransferBuffer(g.device, tb, false);
    if (!rgba) {
        SDL_ReleaseGPUTransferBuffer(g.device, tb);
        free(tmp_path);
        free(path);
        return 0;
    }

    size_t row_bytes = 1u + (size_t)g.width * 3u;
    size_t raw_len = row_bytes * (size_t)g.height;
    uint8_t *raw = (uint8_t *)malloc(raw_len);
    size_t num_blocks = (raw_len + 65534u) / 65535u;
    if (num_blocks == 0) num_blocks = 1;
    size_t zlib_len = 2u + raw_len + num_blocks * 5u + 4u;
    uint8_t *zlib = (uint8_t *)malloc(zlib_len);
    bool ok = false;

    if (raw && zlib) {
        uint32_t s1 = 1u, s2 = 0u;
        for (uint32_t y = 0; y < g.height; y++) {
            uint8_t *out_row = raw + (size_t)y * row_bytes;
            const uint8_t *in_row = rgba + (size_t)y * (size_t)g.width * 4u;
            out_row[0] = 0u;
            for (uint32_t x = 0; x < g.width; x++) {
                out_row[1u + (size_t)x * 3u + 0u] = in_row[(size_t)x * 4u + 0u];
                out_row[1u + (size_t)x * 3u + 1u] = in_row[(size_t)x * 4u + 1u];
                out_row[1u + (size_t)x * 3u + 2u] = in_row[(size_t)x * 4u + 2u];
            }
            for (size_t k = 0; k < row_bytes; k++) {
                s1 = (s1 + out_row[k]) % 65521u;
                s2 = (s2 + s1) % 65521u;
            }
        }

        size_t zp = 0;
        zlib[zp++] = 0x78u;
        zlib[zp++] = 0x01u;
        size_t off = 0;
        while (off < raw_len) {
            size_t chunk = raw_len - off;
            if (chunk > 65535u) chunk = 65535u;
            bool is_final = (off + chunk >= raw_len);
            zlib[zp++] = is_final ? 0x01u : 0x00u;
            zlib[zp++] = (uint8_t)(chunk & 0xFFu);
            zlib[zp++] = (uint8_t)((chunk >> 8) & 0xFFu);
            uint16_t nlen = (uint16_t)(~chunk);
            zlib[zp++] = (uint8_t)(nlen & 0xFFu);
            zlib[zp++] = (uint8_t)((nlen >> 8) & 0xFFu);
            memcpy(zlib + zp, raw + off, chunk);
            zp += chunk;
            off += chunk;
        }
        kl_put_be32(zlib + zp, (s2 << 16) | s1);
        zp += 4u;

        SDL_IOStream *io = SDL_IOFromFile(tmp_path, "wb");
        if (io) {
            static const uint8_t sig[8] = { 137u, 80u, 78u, 71u, 13u, 10u, 26u, 10u };
            uint8_t ihdr[13] = {0};
            kl_put_be32(ihdr + 0, g.width);
            kl_put_be32(ihdr + 4, g.height);
            ihdr[8] = 8u; /* 8-bit */
            ihdr[9] = 2u; /* RGB */
            ok = (SDL_WriteIO(io, sig, 8) == 8)
                && kl_png_write_chunk(io, "IHDR", ihdr, 13)
                && kl_png_write_chunk(io, "IDAT", zlib, zp)
                && kl_png_write_chunk(io, "IEND", NULL, 0);
            SDL_CloseIO(io);
            if (ok) {
                ok = SDL_RenamePath(tmp_path, path);
            }
        }
    }

    free(zlib);
    free(raw);
    SDL_UnmapGPUTransferBuffer(g.device, tb);
    SDL_ReleaseGPUTransferBuffer(g.device, tb);
    free(tmp_path);
    free(path);
    return ok ? 1u : 0u;
}

uint32_t kl_gpu_mkdir(const uint8_t *path_ptr, size_t path_len) {
    char *path = kl_dup_str(path_ptr, path_len);
    if (!path) return 0;
    bool ok = SDL_CreateDirectory(path);
    free(path);
    return ok ? 1u : 0u;
}

uint32_t kl_gpu_write_file_atomic(
    const uint8_t *path_ptr,
    size_t path_len,
    const uint8_t *data,
    size_t data_len
) {
    char *path = kl_dup_str(path_ptr, path_len);
    if (!path) return 0;
    char *tmp = (char *)malloc(path_len + 5);
    if (!tmp) {
        free(path);
        return 0;
    }
    memcpy(tmp, path, path_len);
    memcpy(tmp + path_len, ".tmp", 5);

    SDL_IOStream *io = SDL_IOFromFile(tmp, "wb");
    bool ok = false;
    if (io) {
        ok = (data_len == 0) || (data && SDL_WriteIO(io, data, data_len) == data_len);
        SDL_CloseIO(io);
        if (ok) {
            ok = SDL_RenamePath(tmp, path);
        }
    }
    free(tmp);
    free(path);
    return ok ? 1u : 0u;
}

uint32_t kl_gpu_append_file(
    const uint8_t *path_ptr,
    size_t path_len,
    const uint8_t *data,
    size_t data_len
) {
    if (!data || data_len == 0) return 1u;
    char *path = kl_dup_str(path_ptr, path_len);
    if (!path) return 0;
    SDL_IOStream *io = SDL_IOFromFile(path, "ab");
    bool ok = false;
    if (io) {
        ok = (SDL_WriteIO(io, data, data_len) == data_len);
        SDL_CloseIO(io);
    }
    free(path);
    return ok ? 1u : 0u;
}
