// Desenho de sprites: o atlas vai para a memoria da GPU e cada sprite e um retangulo texturizado.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gfx.h"
#include "sprite_shaders.h"
#include "ui.h"
#include "xsdk/gpu.h"
#include "xsdk/log.h"
#include "xsdk/shader.h"
#include "xsdk/texture.h"
#include "xsdk/text.h"

extern const uint8_t atlas_data[];
extern const uint32_t atlas_size;

enum {
    CANTOS = 6, FLOATS = 4, PASSO = FLOATS * 4,
    SPRITE_BYTES = CANTOS * PASSO,
    BLOCOS = 4, POR_BLOCO = 512,
    FAIXA = 32,
};

static XsdkTexture atlas;
static XsdkSamplerState amostra;
static XsdkShader vs, ps;
static XsdkBlendState mistura;
static XsdkDepthStencilState profundidade;
static XsdkRasterState raster;
static volatile uint32_t *anel;
static uint32_t bloco, usados, cercas[BLOCOS];
static int ox, oy;
static float tela_w, tela_h;

static const XsdkVertexElement formato[] = {
    { .usage = XSDK_USAGE_POSITION, .format = XSDK_VERTEX_FLOAT2, .offset_bytes = 0 },
    { .usage = XSDK_USAGE_TEXCOORD, .format = XSDK_VERTEX_FLOAT2, .offset_bytes = 8 },
};

/* atlas.bin: "ATL1", largura, altura, 4 bytes, 255 cores ARGB, pares (repeticoes-1, cor) */
static int carregar_atlas(void)
{
    static uint32_t paleta[256];
    const uint8_t *p = atlas_data + 12;
    for (int i = 1; i < 256; i++, p += 4)
        paleta[i] = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    if (!NT_SUCCESS(xsdk_texture_create(&atlas, XSDK_FORMAT_A8R8G8B8, ATLAS_W, ATLAS_H, 1, true)))
        return 0;
    uint32_t *faixa = malloc(ATLAS_W * FAIXA * 4);
    if (!faixa) return 0;
    uint32_t sobra = 0, cor = 0;
    for (int y = 0; y < ATLAS_H; y += FAIXA) {
        for (int i = 0; i < ATLAS_W * FAIXA; i++) {
            if (!sobra) {
                if (p + 2 > atlas_data + atlas_size) { free(faixa); return 0; }
                sobra = p[0] + 1u;
                cor = paleta[p[1]];
                p += 2;
            }
            faixa[i] = cor;
            sobra--;
        }
        xsdk_texture_upload_rows(&atlas, 0, y, FAIXA, faixa, ATLAS_W * 4);
    }
    free(faixa);
    xsdk_gpu_invalidate(atlas.address, atlas.size_bytes);
    return 1;
}

int gfx_open(void)
{
    if (!carregar_atlas()) return 0;
    const XsdkSampler s = { .mag_filter = XSDK_FILTER_POINT, .min_filter = XSDK_FILTER_LINEAR,
        .mip_filter = XSDK_FILTER_POINT, .address_u = XSDK_ADDRESS_CLAMP,
        .address_v = XSDK_ADDRESS_CLAMP, .address_w = XSDK_ADDRESS_CLAMP };
    xsdk_texture_sampler_state(&amostra, &s);
    if (!NT_SUCCESS(xsdk_shader_load(&vs, sprite_vert.container, sprite_vert.container_bytes)) ||
        !NT_SUCCESS(xsdk_shader_load(&ps, sprite_frag.container, sprite_frag.container_bytes)) ||
        !NT_SUCCESS(xsdk_shader_set_vertex_layout(&vs, formato, 2, (const uint32_t[]){ PASSO })))
        return 0;
    anel = xsdk_gpu_alloc(BLOCOS * POR_BLOCO * SPRITE_BYTES);
    if (!anel) return 0;
    const XsdkBlend b = { .color_source = XSDK_BLEND_SRC_ALPHA, .color_dest = XSDK_BLEND_ONE_MINUS_SRC_ALPHA,
        .color_op = XSDK_BLEND_OP_ADD, .alpha_source = XSDK_BLEND_ONE,
        .alpha_dest = XSDK_BLEND_ONE_MINUS_SRC_ALPHA, .alpha_op = XSDK_BLEND_OP_ADD,
        .write_mask = XSDK_WRITE_ALL };
    xsdk_gpu_blend_state(&mistura, &b);
    xsdk_gpu_depth_stencil_state(&profundidade, &(const XsdkDepthStencil){ .depth_test = false });
    xsdk_gpu_raster_state(&raster, &(const XsdkRaster){ .cull = XSDK_CULL_NONE });
    return 1;
}

/* o campo de 1280x720 fica centrado; ox e oy sao a sobra de cada lado */
void gfx_frame(int x, int y)
{
    ox = x;
    oy = y;
    tela_w = (float)(1280 + 2 * x);
    tela_h = (float)(720 + 2 * y);
}

static void quad(float u0, float v0, float u1, float v1, int x, int y, int w, int h, uint32_t argb)
{
    if (w <= 0 || h <= 0) return;
    if (usados == POR_BLOCO) {
        /* so reescreve um bloco depois que a GPU passou por ele */
        cercas[bloco] = xsdk_gpu_fence();
        bloco = (bloco + 1) % BLOCOS;
        usados = 0;
        if (!NT_SUCCESS(xsdk_gpu_wait(cercas[bloco], 1000)))
            xsdk_log_write("jogo: a GPU demorou");
    }
    float l = (float)(x + ox) - 0.5f, t = (float)(y + oy) - 0.5f, r = l + w, b = t + h;
    const float q[CANTOS][FLOATS] = {
        { l, t, u0, v0 }, { r, t, u1, v0 }, { l, b, u0, v1 },
        { l, b, u0, v1 }, { r, t, u1, v0 }, { r, b, u1, v1 } };
    uint32_t palavras[CANTOS * FLOATS];
    memcpy(palavras, q, sizeof q);
    volatile uint32_t *dst = anel + (bloco * POR_BLOCO + usados) * (SPRITE_BYTES / 4);
    for (int i = 0; i < CANTOS * FLOATS; i++) dst[i] = palavras[i];   /* escritas de 32 bits */
    usados++;

    const float clip[4] = { 2.0f / tela_w, -2.0f / tela_h, -1.0f, 1.0f };
    const float cor[4] = { (argb >> 16 & 255) / 255.0f, (argb >> 8 & 255) / 255.0f,
                           (argb & 255) / 255.0f, (argb >> 24) / 255.0f };
    xsdk_gpu_set_shaders(&vs, &ps);
    xsdk_built_shader_set_literals(&sprite_vert);
    xsdk_built_shader_set_literals(&sprite_frag);
    xsdk_gpu_set_vertex_constants(SPRITE_VERT_PUSH, clip, SPRITE_VERT_PUSH_REGISTERS);
    xsdk_gpu_set_pixel_constants(SPRITE_FRAG_PUSH, cor, SPRITE_FRAG_PUSH_REGISTERS);
    xsdk_gpu_set_texture(SPRITE_FRAG_SAMPLER_0_0, &atlas, &amostra);
    xsdk_gpu_set_blend(&mistura);
    xsdk_gpu_set_depth_stencil(&profundidade);
    xsdk_gpu_set_raster(&raster);
    uint32_t endereco = xsdk_gpu_address(dst);
    xsdk_gpu_invalidate(endereco, SPRITE_BYTES);
    xsdk_gpu_set_vertices(0, endereco, SPRITE_BYTES);
    xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, CANTOS);
}

void spr(int id, int x, int y, int w, int h, uint32_t argb)
{
    if (id < 0 || id >= S_TOTAL) return;
    /* o branco e amostrado por dentro, para a borda nao ficar transparente */
    float m = id == S_BRANCO ? 2.0f : 0.0f;
    quad((SPR[id].x + m) / ATLAS_W, (SPR[id].y + m) / ATLAS_H,
         (SPR[id].x + SPR[id].w - m) / ATLAS_W, (SPR[id].y + SPR[id].h - m) / ATLAS_H, x, y, w, h, argb);
}

/* desenha so um pedaco (sx, sy, sw, sh, em pixels do sprite) */
void spr_parte(int id, int sx, int sy, int sw, int sh, int x, int y, int w, int h, uint32_t argb)
{
    if (id < 0 || id >= S_TOTAL) return;
    quad((float)(SPR[id].x + sx) / ATLAS_W, (float)(SPR[id].y + sy) / ATLAS_H,
         (float)(SPR[id].x + sx + sw) / ATLAS_W, (float)(SPR[id].y + sy + sh) / ATLAS_H, x, y, w, h, argb);
}

void txt(int x, int y, int escala, uint32_t argb, const char *s)
{
    xsdk_text_draw(x + ox, y + oy, (uint32_t)escala, argb, s);
}
