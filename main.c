/*
 * ZUMBI TSUNAMI 360 - demake nao oficial (fan game, sem fins lucrativos)
 * Jogo em C para o Xbox 360 (Aurora / RGH-JTAG), feito com o xsdk. Gera default.xex.
 * Toda a arte e desenhada por codigo (retangulos). Nenhum asset do jogo
 * original da Mobigame foi usado.
 *
 * Controles (controle do Xbox 360):
 *   A      = pular (aperte de novo no ar para pulo duplo)
 *   START  = pausar / iniciar
 *   BACK   = sair
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gfx.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/text.h"

/* ---- tela ---- */
#define SW 1280
#define SH 720
#define SC 2                 /* escala: mundo logico 640x360 */
#define LW (SW / SC)
#define LH (SH / SC)
#define GROUND 290
#define PX 120               /* posicao X do lider da horda */
#define DT (1.0f / 60.0f)

enum { ST_TITLE, ST_PLAY, ST_PAUSE, ST_OVER };
enum { O_NONE, O_HUMAN, O_CAR, O_COIN, O_PIT };

typedef struct {
    int type;
    float x, y, w, h, vx;
    int alive;
} Obj;

#define MAXOBJ 96
static Obj objs[MAXOBJ];

static int state = ST_TITLE;
static int running = 1;
static int n, coins, eaten, best;
static float dist, speed, hy, vy, invuln, shake, scroll, nextSpawn, animT;
static int jumps, jump_req;
static int ox, oy;           /* deslocamento (tremor de tela) */
static unsigned rngs = 12345u;

static int rnd(int m)
{
    rngs = rngs * 1103515245u + 12345u;
    return (int)((rngs >> 16) % (unsigned)m);
}

static unsigned hash(int i)
{
    unsigned h = (unsigned)i * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return h;
}

#define RGB(r, g, b) (0xFF000000u | (uint32_t)(r) << 16 | (uint32_t)(g) << 8 | (uint32_t)(b))

/* retangulo em coordenadas logicas, com recorte manual */
static void R(float x, float y, float w, float h, uint32_t c)
{
    int x0 = (int)(x * SC) + ox, y0 = (int)(y * SC) + oy;
    int x1 = (int)((x + w) * SC) + ox, y1 = (int)((y + h) * SC) + oy;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > SW) x1 = SW;
    if (y1 > SH) y1 = SH;
    if (x1 <= x0 || y1 <= y0) return;
    gfx_rect(x0, y0, x1 - x0, y1 - y0, c);
}

/* texto na fonte do xsdk (10x20 por celula, ampliada k vezes); x e y em coordenadas logicas */
static int text_w(const char *s, int k) { return (int)strlen(s) * 5 * k; }

static void text(int x, int y, int k, uint32_t c, const char *s)
{
    gfx_text(x * SC, y * SC, k, c, s);
}

static void text_c(int y, int k, uint32_t c, const char *s)
{
    text((LW - text_w(s, k)) / 2, y, k, c, s);
}

/* ---- jogo ---- */
static void add_obj(int type, float x, float y, float w, float h, float vx)
{
    int i;
    for (i = 0; i < MAXOBJ; i++) {
        if (!objs[i].alive) {
            objs[i].type = type; objs[i].x = x; objs[i].y = y;
            objs[i].w = w; objs[i].h = h; objs[i].vx = vx; objs[i].alive = 1;
            return;
        }
    }
}

static void coin_arc(float x, int count, float peak)
{
    int i;
    for (i = 0; i < count; i++) {
        float t = (count > 1) ? (float)i / (float)(count - 1) : 0.5f;
        float y = GROUND - 20.0f - 4.0f * peak * t * (1.0f - t);
        add_obj(O_COIN, x + i * 22.0f, y, 7, 7, 0);
    }
}

static void reset_game(void)
{
    memset(objs, 0, sizeof(objs));
    n = 5; coins = 0; eaten = 0;
    dist = 0; speed = 220; hy = GROUND; vy = 0; jumps = 0;
    invuln = 0; shake = 0; nextSpawn = 220; jump_req = 0;
}

static void spawn_pattern(void)
{
    int r = rnd(100), i, k;
    float x = LW + 30.0f, width;
    if (r < 35) {                         /* humanos para comer */
        k = 1 + rnd(4);
        for (i = 0; i < k; i++)
            add_obj(O_HUMAN, x + i * 20.0f, GROUND - 16, 8, 16, 55.0f + rnd(35));
        width = k * 20.0f;
    } else if (r < 62) {                  /* carro + moedas por cima */
        add_obj(O_CAR, x, GROUND - 20, 42, 20, 0);
        coin_arc(x - 8, 5, 52);
        width = 42;
    } else if (r < 78) {                  /* buraco */
        width = 34.0f + rnd(30);
        add_obj(O_PIT, x, GROUND - 4, width, 4, 0);
    } else {                              /* arco de moedas */
        coin_arc(x, 6, 60);
        width = 6 * 22.0f;
    }
    nextSpawn = width + 150.0f + rnd(110);
}

static void hurt(void)
{
    int lose = n / 3;
    if (lose < 1) lose = 1;
    n -= lose;
    invuln = 1.2f;
    shake = 0.3f;
    if (n <= 0) {
        n = 0;
        state = ST_OVER;
        if ((int)(dist / 10) + eaten * 50 + coins * 10 > best)
            best = (int)(dist / 10) + eaten * 50 + coins * 10;
    }
}

static int overlap(float ax0, float ax1, float ay0, float ay1, const Obj *o)
{
    return ax1 > o->x && ax0 < o->x + o->w && ay1 > o->y && ay0 < o->y + o->h;
}

static void update(float dt)
{
    int i;
    animT += dt;
    if (state != ST_PLAY) { jump_req = 0; return; }

    if (jump_req && jumps < 2) {
        vy = (jumps == 0) ? -360.0f : -320.0f;
        jumps++;
    }
    jump_req = 0;
    vy += 950.0f * dt;
    hy += vy * dt;
    if (hy >= GROUND) { hy = GROUND; vy = 0; jumps = 0; }

    speed = 220.0f + dist * 0.02f;
    if (speed > 420.0f) speed = 420.0f;
    dist += speed * dt;
    scroll += speed * dt;
    if (invuln > 0) invuln -= dt;
    if (shake > 0) shake -= dt;

    nextSpawn -= speed * dt;
    if (nextSpawn <= 0) spawn_pattern();

    for (i = 0; i < MAXOBJ; i++) {
        Obj *o = &objs[i];
        if (!o->alive) continue;
        o->x -= (speed - o->vx) * dt;
        if (o->x + o->w < -60) { o->alive = 0; continue; }

        if (o->type == O_CAR || o->type == O_PIT) {
            if (invuln <= 0 && overlap(PX - 6, PX + 14, hy - 22, hy, o)) {
                o->alive = 0;
                hurt();
                if (state != ST_PLAY) return;
            }
        } else {
            if (overlap(PX - 24, PX + 18, hy - 22, hy, o)) {
                o->alive = 0;
                if (o->type == O_HUMAN) { if (n < 99) n++; eaten++; }
                else coins++;
            }
        }
    }
}

/* ---- desenho ---- */
static void draw_zombie(float x, float feet, int idx, int step)
{
    uint32_t skin = RGB(110, 190, 90), dark = RGB(60, 120, 50), eye = RGB(200, 30, 30);
    uint32_t cloth[3];
    int leg = (step + idx) % 2;
    cloth[0] = RGB(120, 70, 50); cloth[1] = RGB(70, 80, 130); cloth[2] = RGB(130, 110, 60);
    R(x + 2, feet - 16, 6, 6, skin);
    R(x + 3, feet - 14, 1, 1, eye);
    R(x + 6, feet - 14, 1, 1, eye);
    R(x + 2, feet - 10, 6, 6, cloth[idx % 3]);
    R(x + 8, feet - 9, 4, 2, skin);
    R(x + 2, feet - 4, 2, 4 - leg, dark);
    R(x + 6, feet - 4, 2, 3 + leg, dark);
}

static void draw_horde(int count, float feet, int blink)
{
    int draw = count > 45 ? 45 : count, i;
    int step = (int)(animT * 10.0f);
    if (blink) return;
    for (i = draw - 1; i >= 0; i--) {
        int col = i / 3, row = i % 3;
        float x = PX - 6.0f - col * 9.0f - row * 4.0f;
        float f = feet + (row - 1) * 3.0f;
        if (i == 0) { x = PX; f = feet; }
        draw_zombie(x, f, i, step);
    }
}

static void draw_world(void)
{
    int i, k;
    uint32_t sky1 = RGB(40, 24, 70), sky2 = RGB(90, 50, 110), sky3 = RGB(160, 80, 120);
    uint32_t bld = RGB(28, 18, 46), win = RGB(230, 200, 90), gr = RGB(70, 52, 40), grtop = RGB(60, 110, 50);
    uint32_t road = RGB(50, 50, 58);

    R(0, 0, LW, 120, sky1);
    R(0, 120, LW, 90, sky2);
    R(0, 210, LW, 150, sky3);
    R(500, 40, 36, 36, RGB(240, 235, 200));        /* lua */
    R(508, 48, 8, 8, RGB(215, 210, 175));

    /* cidade ao fundo (parallax) */
    {
        int base = (int)(scroll * 0.25f) / 44;
        float off = (float)((int)(scroll * 0.25f) % 44);
        for (k = 0; k < 16; k++) {
            unsigned h = hash(base + k);
            float bh = 60.0f + (float)(h % 110);
            float bx = k * 44.0f - off;
            int wy;
            R(bx, GROUND - bh, 38, bh, bld);
            for (wy = 0; wy < (int)(bh / 14) - 1; wy++)
                if ((hash(base + k + wy * 31) % 3) == 0)
                    R(bx + 8, GROUND - bh + 8 + wy * 14, 5, 6, win);
        }
    }

    /* chao */
    R(0, GROUND, LW, LH - GROUND, gr);
    R(0, GROUND, LW, 5, grtop);
    R(0, GROUND + 5, LW, 22, road);
    {
        float off = (float)((int)scroll % 40);
        for (k = -1; k < 17; k++) R(k * 40.0f - off, GROUND + 15, 20, 3, RGB(200, 190, 120));
    }
    for (i = 0; i < MAXOBJ; i++)
        if (objs[i].alive && objs[i].type == O_PIT)
            R(objs[i].x, GROUND, objs[i].w, LH - GROUND, RGB(12, 8, 18));

    /* objetos */
    for (i = 0; i < MAXOBJ; i++) {
        Obj *o = &objs[i];
        if (!o->alive) continue;
        if (o->type == O_HUMAN) {
            int step = (int)(animT * 8.0f + i) % 2;
            R(o->x + 1, o->y, 6, 6, RGB(240, 200, 160));
            R(o->x, o->y + 6, 8, 6, RGB(60, 110, 200));
            R(o->x + 1, o->y + 12, 2, 4 - step, RGB(40, 40, 70));
            R(o->x + 5, o->y + 12, 2, 3 + step, RGB(40, 40, 70));
        } else if (o->type == O_CAR) {
            R(o->x, o->y + 8, o->w, 9, RGB(200, 40, 50));
            R(o->x + 9, o->y, 22, 9, RGB(170, 30, 40));
            R(o->x + 12, o->y + 2, 7, 6, RGB(150, 210, 235));
            R(o->x + 21, o->y + 2, 7, 6, RGB(150, 210, 235));
            R(o->x + 5, o->y + 15, 9, 5, RGB(20, 20, 20));
            R(o->x + 28, o->y + 15, 9, 5, RGB(20, 20, 20));
        } else if (o->type == O_COIN) {
            R(o->x, o->y, 7, 7, RGB(250, 205, 40));
            R(o->x + 2, o->y + 2, 3, 3, RGB(255, 240, 150));
        }
    }

    draw_horde(n, hy, invuln > 0 && ((int)(invuln * 12.0f) % 2) == 0);
}

static void draw_hud(void)
{
    char buf[64];
    uint32_t w = RGB(255, 255, 255), y = RGB(250, 205, 40), g = RGB(130, 230, 100);
    snprintf(buf, sizeof buf, "ZUMBIS: %d", n);               text(10, 8, 2, g, buf);
    snprintf(buf, sizeof buf, "PONTOS: %d", (int)(dist / 10) + eaten * 50 + coins * 10);
    text(10, 26, 2, w, buf);
    snprintf(buf, sizeof buf, "MOEDAS: %d", coins);            text(10, 44, 2, y, buf);
    snprintf(buf, sizeof buf, "RECORDE: %d", best);
    text(LW - text_w(buf, 2) - 10, 8, 2, w, buf);
}

static void draw(void)
{
    ox = oy = 0;
    if (shake > 0) { ox = rnd(9) - 4; oy = rnd(9) - 4; }
    draw_world();
    ox = oy = 0;
    draw_hud();

    if (state == ST_TITLE) {
        R(60, 70, 520, 200, RGB(20, 10, 35));
        text_c(88, 5, RGB(130, 230, 100), "ZUMBI TSUNAMI");
        text_c(135, 2, RGB(250, 205, 40), "DEMAKE NAO OFICIAL PARA XBOX 360");
        text_c(175, 2, RGB(255, 255, 255), "A: PULAR - APERTE DE NOVO NO AR");
        text_c(195, 2, RGB(255, 255, 255), "COMA HUMANOS PARA AUMENTAR A HORDE");
        text_c(215, 2, RGB(255, 255, 255), "PULE CARROS E BURACOS - PEGUE MOEDAS");
        if (((int)(animT * 2.0f)) % 2 == 0)
            text_c(245, 3, RGB(250, 205, 40), "APERTE A PARA COMECAR");
    } else if (state == ST_PAUSE) {
        R(200, 130, 240, 80, RGB(20, 10, 35));
        text_c(150, 4, RGB(255, 255, 255), "PAUSADO");
        text_c(185, 2, RGB(250, 205, 40), "START PARA CONTINUAR");
    } else if (state == ST_OVER) {
        char buf[64];
        R(120, 90, 400, 170, RGB(20, 10, 35));
        text_c(105, 4, RGB(230, 70, 70), "FIM DE JOGO");
        snprintf(buf, sizeof buf, "PONTOS: %d", (int)(dist / 10) + eaten * 50 + coins * 10);
        text_c(150, 3, RGB(255, 255, 255), buf);
        snprintf(buf, sizeof buf, "HUMANOS COMIDOS: %d", eaten);
        text_c(182, 2, RGB(130, 230, 100), buf);
        text_c(215, 2, RGB(250, 205, 40), "A: JOGAR DE NOVO   BACK: SAIR");
    }
}

/* ---- entrada ---- */
static void press_start(void)
{
    if (state == ST_TITLE || state == ST_OVER) { reset_game(); state = ST_PLAY; }
    else if (state == ST_PLAY) state = ST_PAUSE;
    else if (state == ST_PAUSE) state = ST_PLAY;
}

static void press_action(void)
{
    if (state == ST_PLAY) jump_req = 1;
    else if (state == ST_TITLE || state == ST_OVER) { reset_game(); state = ST_PLAY; }
}

static void ler_controles(void)
{
    static uint16_t antes[4];
    int i;
    for (i = 0; i < 4; i++) {
        INPUT_STATE c = { 0 };
        uint16_t b, novo;
        if (XamInputGetState((uint32_t)i, 0, &c) != ERROR_SUCCESS) { antes[i] = 0; continue; }
        b = c.gamepad.buttons;
        novo = (uint16_t)(b & ~antes[i]);
        antes[i] = b;
        if (novo & INPUT_GAMEPAD_BACK) running = 0;
        else if (novo & INPUT_GAMEPAD_START) press_start();
        else if (novo & INPUT_GAMEPAD_A) press_action();
        else if (novo & (INPUT_GAMEPAD_B | INPUT_GAMEPAD_X | INPUT_GAMEPAD_Y)) {
            if (state == ST_TITLE) press_action();
        }
    }
}

int main(void)
{
    uint32_t largura = 0, altura = 0;
    if (!NT_SUCCESS(xsdk_gpu_open())) return 1;
    if (!NT_SUCCESS(xsdk_present_open(XSDK_DISPLAY_720P, 2, 1, &largura, &altura))) return 1;
    if (!NT_SUCCESS(xsdk_text_open()) || !gfx_open()) {
        xsdk_log_write("zumbi: falha ao carregar os graficos");
        return 1;
    }
    reset_game();

    while (running) {
        uint32_t endereco;
        ler_controles();
        update(DT);
        if (!NT_SUCCESS(xsdk_present_begin(&endereco, 5000))) break;
        xsdk_gpu_set_target(largura, altura);
        gfx_frame(((int)largura - SW) / 2, ((int)altura - SH) / 2);
        draw();
        xsdk_gpu_resolve(endereco, largura, altura, 0xFF000000);
        xsdk_present_end();
    }
    /* a saida do titulo libera a GPU e a memoria */
    xsdk_present_close();
    xsdk_text_close();
    xsdk_gpu_close();
    return 0;
}
