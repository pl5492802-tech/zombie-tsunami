/* Desenho de retangulos coloridos na GPU do Xbox 360 (xsdk): uma textura branca 32x32 multiplicada pela cor. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gfx.h"
#include "sprite_shaders.h"
#include "xsdk/gpu.h"
#include "xsdk/log.h"
#include "xsdk/shader.h"
#include "xsdk/text.h"
#include "xsdk/texture.h"

enum {
    CANTOS = 6, FLOATS = 4, PASSO = FLOATS * 4,
    SPRITE_BYTES = CANTOS * PASSO,
    BLOCOS = 4, POR_BLOCO = 512,
    TEX = 32,
};

static XsdkTexture branco;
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

static int criar_textura(void)
{
    static uint32_t pixels[TEX * TEX];
    if (!NT_SUCCESS(xsdk_texture_create(&branco, XSDK_FORMAT_A8R8G8B8, TEX, TEX, 1, true)))
        return 0;
    for (int i = 0; i < TEX * TEX; i++) pixels[i] = 0xFFFFFFFFu;
    xsdk_texture_upload_rows(&branco, 0, 0, TEX, pixels, TEX * 4);
    xsdk_gpu_invalidate(branco.address, branco.size_bytes);
    return 1;
}

int gfx_open(void)
{
    if (!criar_textura()) return 0;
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

/* o campo de 1280x720 fica centrado; x e y sao a sobra de cada lado */
void gfx_frame(int x, int y)
{
    ox = x;
    oy = y;
    tela_w = (float)(1280 + 2 * x);
    tela_h = (float)(720 + 2 * y);
}

void gfx_rect(int x, int y, int w, int h, uint32_t argb)
{
    if (w <= 0 || h <= 0) return;
    if (usados == POR_BLOCO) {
        /* so reescreve um bloco depois que a GPU passou por ele */
        cercas[bloco] = xsdk_gpu_fence();
        bloco = (bloco + 1) % BLOCOS;
        usados = 0;
        if (!NT_SUCCESS(xsdk_gpu_wait(cercas[bloco], 1000)))
            xsdk_log_write("zumbi: a GPU demorou");
    }
    const float u0 = 0.25f, v0 = 0.25f, u1 = 0.75f, v1 = 0.75f;
    float l = (float)(x + ox) - 0.5f, t = (float)(y + oy) - 0.5f, r = l + (float)w, b = t + (float)h;
    const float q[CANTOS][FLOATS] = {
        { l, t, u0, v0 }, { r, t, u1, v0 }, { l, b, u0, v1 },
        { l, b, u0, v1 }, { r, t, u1, v0 }, { r, b, u1, v1 } };
    uint32_t palavras[CANTOS * FLOATS];
    memcpy(palavras, q, sizeof q);
    volatile uint32_t *dst = anel + (bloco * POR_BLOCO + usados) * (SPRITE_BYTES / 4);
    for (int i = 0; i < CANTOS * FLOATS; i++) dst[i] = palavras[i];   /* escritas de 32 bits */
    usados++;

    const float clip[4] = { 2.0f / tela_w, -2.0f / tela_h, -1.0f, 1.0f };
    const float cor[4] = { (float)(argb >> 16 & 255) / 255.0f, (float)(argb >> 8 & 255) / 255.0f,
                           (float)(argb & 255) / 255.0f, (float)(argb >> 24) / 255.0f };
    xsdk_gpu_set_shaders(&vs, &ps);
    xsdk_built_shader_set_literals(&sprite_vert);
    xsdk_built_shader_set_literals(&sprite_frag);
    xsdk_gpu_set_vertex_constants(SPRITE_VERT_PUSH, clip, SPRITE_VERT_PUSH_REGISTERS);
    xsdk_gpu_set_pixel_constants(SPRITE_FRAG_PUSH, cor, SPRITE_FRAG_PUSH_REGISTERS);
    xsdk_gpu_set_texture(SPRITE_FRAG_SAMPLER_0_0, &branco, &amostra);
    xsdk_gpu_set_blend(&mistura);
    xsdk_gpu_set_depth_stencil(&profundidade);
    xsdk_gpu_set_raster(&raster);
    uint32_t endereco = xsdk_gpu_address(dst);
    xsdk_gpu_invalidate(endereco, SPRITE_BYTES);
    xsdk_gpu_set_vertices(0, endereco, SPRITE_BYTES);
    xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, CANTOS);
}

void gfx_text(int x, int y, int escala, uint32_t argb, const char *s)
{
    xsdk_text_draw(x + ox, y + oy, (uint32_t)escala, argb, s);
}
