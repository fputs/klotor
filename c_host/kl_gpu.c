#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>

#define KL_MAX_TEXTURES 4096
#define KL_MAX_MESHES   8192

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
} KlMesh;

static struct {
    bool initialized;
    bool headless;
    uint32_t width;
    uint32_t height;
    SDL_Window *window;
    SDL_GPUDevice *device;
    SDL_GPUGraphicsPipeline *pipeline_solid;
    SDL_GPUGraphicsPipeline *pipeline_alpha;
    SDL_GPUGraphicsPipeline *pipeline_additive;
    SDL_GPUGraphicsPipeline *pipeline_wire;
    SDL_GPUSampler *sampler;
    SDL_GPUTexture *color_target;
    SDL_GPUTexture *depth_target;

    SDL_GPUCommandBuffer *frame_cmd;
    SDL_GPURenderPass *frame_pass;
    bool has_drawn_frame;

    KlTexture textures[KL_MAX_TEXTURES];
    uint32_t texture_count;
    KlMesh meshes[KL_MAX_MESHES];
    uint32_t mesh_count;

    bool mouse_captured;
    bool quit_requested;
    bool toggle_lightmaps;
    bool toggle_walkmesh;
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

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "klotor: SDL_Init(VIDEO) failed: %s\n", SDL_GetError());
        return 0;
    }

    g.device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, NULL);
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

    if (!kl_create_targets(g.width, g.height)) {
        return 0;
    }

    g.initialized = true;
    return 1;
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
    if (g.sampler) SDL_ReleaseGPUSampler(g.device, g.sampler);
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

static SDL_GPUGraphicsPipeline *kl_make_pipeline(
    SDL_GPUShader *vs,
    SDL_GPUShader *fs,
    SDL_GPUFillMode fill_mode,
    int blend_mode /* 0=opaque, 1=alpha, 2=additive */
) {
    SDL_GPUVertexBufferDescription vbd = {0};
    vbd.slot = 0;
    vbd.pitch = 10 * sizeof(float);
    vbd.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

    SDL_GPUVertexAttribute attrs[4] = {0};
    attrs[0].location = 0;
    attrs[0].buffer_slot = 0;
    attrs[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    attrs[0].offset = 0;

    attrs[1].location = 1;
    attrs[1].buffer_slot = 0;
    attrs[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    attrs[1].offset = 3 * sizeof(float);

    attrs[2].location = 2;
    attrs[2].buffer_slot = 0;
    attrs[2].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attrs[2].offset = 6 * sizeof(float);

    attrs[3].location = 3;
    attrs[3].buffer_slot = 0;
    attrs[3].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attrs[3].offset = 8 * sizeof(float);

    SDL_GPUColorTargetDescription ctd = {0};
    ctd.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    if (blend_mode == 1) {
        ctd.blend_state.enable_blend = true;
        ctd.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        ctd.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        ctd.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        ctd.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        ctd.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        ctd.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    } else if (blend_mode == 2) {
        ctd.blend_state.enable_blend = true;
        ctd.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        ctd.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        ctd.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        ctd.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        ctd.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        ctd.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    }

    SDL_GPUGraphicsPipelineCreateInfo pi = {0};
    pi.vertex_shader = vs;
    pi.fragment_shader = fs;
    pi.vertex_input_state.vertex_buffer_descriptions = &vbd;
    pi.vertex_input_state.num_vertex_buffers = 1;
    pi.vertex_input_state.vertex_attributes = attrs;
    pi.vertex_input_state.num_vertex_attributes = 4;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.fill_mode = fill_mode;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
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
    vsi.format = SDL_GPU_SHADERFORMAT_SPIRV;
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
    fsi.format = SDL_GPU_SHADERFORMAT_SPIRV;
    fsi.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    fsi.num_samplers = 2;
    fsi.num_uniform_buffers = 1;
    SDL_GPUShader *fs = SDL_CreateGPUShader(g.device, &fsi);
    if (!fs) {
        fprintf(stderr, "klotor: fragment SDL_CreateGPUShader failed: %s\n", SDL_GetError());
        SDL_ReleaseGPUShader(g.device, vs);
        return 0;
    }

    g.pipeline_solid = kl_make_pipeline(vs, fs, SDL_GPU_FILLMODE_FILL, 0);
    g.pipeline_alpha = kl_make_pipeline(vs, fs, SDL_GPU_FILLMODE_FILL, 1);
    g.pipeline_additive = kl_make_pipeline(vs, fs, SDL_GPU_FILLMODE_FILL, 2);
    g.pipeline_wire = kl_make_pipeline(vs, fs, SDL_GPU_FILLMODE_LINE, 0);

    SDL_ReleaseGPUShader(g.device, vs);
    SDL_ReleaseGPUShader(g.device, fs);

    if (!g.pipeline_solid) {
        fprintf(stderr, "klotor: SDL_CreateGPUGraphicsPipeline(solid) failed: %s\n", SDL_GetError());
        return 0;
    }
    return 1;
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

    SDL_GPUTransferBufferCreateInfo tbi = {0};
    tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tbi.size = (Uint32)expected;
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(g.device, &tbi);
    if (!tb) {
        SDL_ReleaseGPUTexture(g.device, tex);
        return 0;
    }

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

    uint32_t id = g.texture_count + 1;
    g.textures[g.texture_count].tex = tex;
    g.textures[g.texture_count].w = w;
    g.textures[g.texture_count].h = h;
    g.texture_count++;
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
    if (!g.initialized || !verts || !indices || vert_count == 0 || idx_count == 0 || g.mesh_count >= KL_MAX_MESHES) {
        return 0;
    }
    if (vert_floats < (size_t)vert_count * 10 || idx_slice_len < (size_t)idx_count) {
        return 0;
    }

    Uint32 vb_size = (Uint32)((size_t)vert_count * 10 * sizeof(float));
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
    g.mesh_count++;
    return id;
}

uint32_t kl_gpu_begin_frame(float r, float g_col, float b, float a) {
    if (!g.initialized || !g.pipeline_solid) return 0;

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
    dti.store_op = SDL_GPU_STOREOP_DONT_CARE;
    dti.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    dti.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;

    g.frame_pass = SDL_BeginGPURenderPass(g.frame_cmd, &cti, 1, &dti);
    if (!g.frame_pass) {
        SDL_CancelGPUCommandBuffer(g.frame_cmd);
        g.frame_cmd = NULL;
        return 0;
    }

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
    if (!g.frame_pass || mesh_id == 0 || mesh_id > g.mesh_count || !mvp || mvp_len < 16) return;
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

void kl_gpu_end_frame(void) {
    if (!g.frame_cmd) return;
    if (g.frame_pass) {
        SDL_EndGPURenderPass(g.frame_pass);
        g.frame_pass = NULL;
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
 * state layout (10 floats):
 *   [0] move_forward (-1..+1)
 *   [1] move_right   (-1..+1)
 *   [2] move_up      (-1..+1)
 *   [3] speed_mult   (1 or 3)
 *   [4] mouse_dx
 *   [5] mouse_dy
 *   [6] viewport_w
 *   [7] viewport_h
 *   [8] toggle_lightmaps (1 if pressed this frame)
 *   [9] toggle_walkmesh  (1 if pressed this frame)
 * returns 0 to quit, 1 to keep running.
 */
uint32_t kl_gpu_poll_input(float *state, size_t state_len) {
    if (!state || state_len < 10) return 0;
    for (size_t i = 0; i < 10; i++) state[i] = 0.0f;
    state[3] = 1.0f;
    state[6] = (float)g.width;
    state[7] = (float)g.height;

    if (g.headless) {
        return 1;
    }

    float mdx = 0.0f, mdy = 0.0f;
    bool t_lm = false, t_wm = false;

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
            }
        } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            if (ev.button.button == SDL_BUTTON_RIGHT || ev.button.button == SDL_BUTTON_LEFT) {
                g.mouse_captured = true;
                SDL_SetWindowRelativeMouseMode(g.window, true);
            }
        } else if (ev.type == SDL_EVENT_MOUSE_MOTION && g.mouse_captured) {
            mdx += ev.motion.xrel;
            mdy += ev.motion.yrel;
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

    state[4] = mdx;
    state[5] = mdy;
    state[8] = t_lm ? 1.0f : 0.0f;
    state[9] = t_wm ? 1.0f : 0.0f;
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

    FILE *f = fopen(path, "wb");
    free(path);
    if (!f) {
        SDL_UnmapGPUTransferBuffer(g.device, tb);
        SDL_ReleaseGPUTransferBuffer(g.device, tb);
        return 0;
    }

    fprintf(f, "P6\n%u %u\n255\n", g.width, g.height);
    uint8_t *row = (uint8_t *)malloc((size_t)g.width * 3);
    if (row) {
        for (uint32_t y = 0; y < g.height; y++) {
            const uint8_t *src_row = rgba + (size_t)y * (size_t)g.width * 4;
            for (uint32_t x = 0; x < g.width; x++) {
                row[x * 3 + 0] = src_row[x * 4 + 0];
                row[x * 3 + 1] = src_row[x * 4 + 1];
                row[x * 3 + 2] = src_row[x * 4 + 2];
            }
            fwrite(row, 1, (size_t)g.width * 3, f);
        }
        free(row);
    }

    fclose(f);
    SDL_UnmapGPUTransferBuffer(g.device, tb);
    SDL_ReleaseGPUTransferBuffer(g.device, tb);
    return 1;
}

uint64_t kl_gpu_now_ns(void) {
    return SDL_GetTicksNS();
}
