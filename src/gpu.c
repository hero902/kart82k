#define ART_TABLES
#include "art.h"

#ifndef WEB
#define T1_VALUE R32(0xbf801110)
#define T1_MODE  R32(0xbf801114)
#define GP0      R32(0xbf801810)
#define GP1      R32(0xbf801814)
#define D2_MADR  R32(0xbf8010a0)
#define D2_BCR   R32(0xbf8010a4)
#define D2_CHCR  R32(0xbf8010a8)
#endif

#define LIST_WORDS 40960
#define ART_X      640
#define CLUT_Y     256
#define GLYPHS     ((int)sizeof(FONT_CHARS) - 1)

extern const u32 art_data[];

static u32 lists[2][LIST_WORDS];
static u32 *cursor, *last_tag;
static int page, dithering, translucent, low_latency = 1, pending, misses, calm, retries, settle = 10;
static int stat_fps, stat_cpu, stat_gpu, elapsed = 1;
static u16 mark_begin, mark_flip;
static u8 glyph_index[96];
static int lines = 263, rate = 60, debt;
u8 sharp;

#ifdef WEB
#include "../web/gpu.h"
#else
static void gpu_idle(void)
{
    while (!(GP1 & (1 << 26)));
}

static const u32 *upload(int x, int y, int w, int h, const u32 *data)
{
    gpu_idle();
    GP0 = 0xa0000000;
    GP0 = XY(x, y);
    GP0 = XY(w, h);
    for (int i = w * h / 2; i; i--) GP0 = *data++;
    gpu_idle();
    GP0 = 0x01000000;
    return data;
}

static void clear(int y)
{
    gpu_idle();
    GP0 = 0x02000000;
    GP0 = XY(0, y);
    GP0 = XY(SCREEN_W, 256);
}

int console_is_pal(void)
{
    const volatile u8 *version = (const volatile u8 *)0xbfc7ff32;
    if (version[0] != 'S' || version[7] != 'R') return 0;
    int n = 0;
    while (n < 48 && version[n] >= ' ' && version[n] < 127) n++;
    return n && version[n - 1] == 'E';
}

void gpu_rate(int hz)
{
    int top = hz == 50 ? 43 : 16;
    rate = hz;
    lines = hz == 50 ? 314 : 263;
    debt = 0;
    GP1 = 0x07000000 | top | ((top + SCREEN_H) << 10);
    GP1 = 0x08000001 | (hz == 50 ? 8 : 0);
}

void gpu_init(void)
{
    static const u8 rows[3] = ART_ROWS;
    const u32 *data = art_data;

    GP1 = 0x00000000;
    GP1 = 0x06000000 | 0x260 | (0xc60 << 12);
    gpu_rate(60);
    GP0 = 0xe1000400;
    GP0 = 0xe3000000;
    GP0 = 0xe4000000 | (511 << 10) | 1023;
    GP0 = 0xe5000000;
    GP0 = 0xe6000000;
    clear(0);
    clear(256);
    for (int i = 0; i < 3; i++) data = upload(ART_X + i * 64, 0, 64, rows[i], data);
    upload(ART_X, CLUT_Y, 256, 4, data);
    for (int i = 0; i < GLYPHS; i++) glyph_index[FONT_CHARS[i] - 32] = i + 1;
    T1_MODE = 0x100;
    DPCR |= 0x00000800;
    GP1 = 0x04000002;
    GP1 = 0x05000000;
    gpu_idle();
    GP1 = 0x03000000;
}
#endif

static u32 *packet(int words)
{
    static u32 spill[16];
    if (cursor + words + 1 > lists[page] + LIST_WORDS) return spill;
    u32 *tag = cursor;
    cursor += words + 1;
    if (last_tag) *last_tag |= (u32)tag & 0xffffff;
    *tag = (u32)words << 24;
    last_tag = tag;
    return tag + 1;
}

static int view_top, view_h = SCREEN_H, clip_now;

void gpu_clip(int bottom)
{
    if (bottom > view_h) bottom = view_h;
    if (bottom < 1) bottom = 1;
    if (bottom == clip_now) return;
    clip_now = bottom;
    packet(1)[0] = 0xe4000000 | ((page * 256 + view_top + bottom - 1) << 10) | (SCREEN_W - 1);
}

void gpu_view(int y, int h)
{
    u32 top = page * 256 + y;
    view_top = y;
    view_h = h;
    clip_now = -1;
    u32 *p = packet(2);
    p[0] = 0xe3000000 | (top << 10);
    p[1] = 0xe5000000 | (top << 11);
    gpu_clip(h);
}

void gpu_frame_begin(void)
{
    cursor = lists[page];
    last_tag = 0;
    dithering = translucent = 0;
    packet(1)[0] = 0xe6000000 | !sharp;
    gfx_blend(MIX);
    gpu_view(0, SCREEN_H);
}

static void soften(int x, int w, int from)
{
    u32 *p = packet(5);
    p[0] = 0xe1000500 | (from >> 6) | (page << 4);
    p[1] = 0x67000000;
    p[2] = XY(x, 0);
    p[3] = from & 63;
    p[4] = XY(w, SCREEN_H);
}

/* Averages every pixel with its right neighbour: composite video shows single-pixel detail as false colour. */
void gfx_soften(void)
{
    if (sharp) return;
    gpu_view(0, SCREEN_H);
    soften(0, 255, 1);
    soften(255, SCREEN_W - 256, 256);
    packet(1)[0] = 0xe6000000;
    gfx_blend(MIX);
}

#ifndef WEB
static void vsync(void)
{
    I_STAT = ~1u;
    while (!(I_STAT & 1));
}

static void show(int buffer)
{
    GP1 = 0x05000000 | (buffer << 18);
}

static void wait_list(void)
{
    while (D2_CHCR & (1 << 24));
    gpu_idle();
}

void gpu_clut(int n, const u16 *colors)
{
    wait_list();
    upload(ART_X + (n & 15) * 16, CLUT_Y + (n >> 4), 16, 1, (const u32 *)colors);
}

static void send_list(void)
{
    D2_MADR = (u32)lists[page] & 0xffffff;
    D2_BCR = 0;
    D2_CHCR = 0x01000401;
}

void gpu_frame_end(void)
{
    *last_tag |= 0xffffff;
    stat_cpu = (u16)(T1_VALUE - mark_begin) * 100 / lines;
    wait_list();

    if (low_latency) {
        if (pending) {
            vsync();
            show(page ^ 1);
            pending = 0;
        }
        u16 sent = T1_VALUE;
        send_list();
        wait_list();
        stat_gpu = (u16)(T1_VALUE - sent) * 100 / lines;
        vsync();
        show(page);
    } else {
        vsync();
        show(page ^ 1);
        send_list();
        pending = 1;
    }

    u16 now = T1_VALUE;
    int frames = ((u16)(now - mark_flip) + lines / 2) / lines;
    if (frames < 1) frames = 1;
    debt += (frames > 3 ? 3 : frames) * (300 / rate);
    elapsed = debt / 5;
    debt %= 5;
    stat_fps = rate / frames;
    mark_flip = mark_begin = now;
    page ^= 1;

    if (settle) settle--;
    else if (low_latency) {
        if (frames > 1 && ++misses > 1) {
            low_latency = calm = 0;
            retries++;
        }
    } else {
        calm = stat_cpu + stat_gpu < 84 ? calm + 1 : 0;
        if (calm > 150 && retries < 4) {
            low_latency = 1;
            misses = 0;
        }
    }
}

void gpu_low_latency(int on)
{
    low_latency = on;
    misses = retries = 0;
    settle = 10;
}

int gpu_elapsed(void) { return elapsed; }

void gpu_stats(int *fps, int *cpu, int *gpu)
{
    *fps = stat_fps;
    *cpu = stat_cpu;
    *gpu = stat_gpu;
}
#endif

static void draw_mode(int texpage, int blend)
{
    packet(1)[0] = 0xe1000400 | texpage | (blend << 5) | (dithering << 9);
}

void gfx_blend(int mode) { draw_mode(ART_X / 64, mode); }
void gfx_translucent(int on) { translucent = on << 25; }

void gfx_dither(int on)
{
    dithering = on;
    gfx_blend(MIX);
}

void gfx_quad(u32 a, u32 b, u32 c, u32 d, u32 color)
{
    u32 *p = packet(5);
    p[0] = 0x28000000 | translucent | color;
    p[1] = a; p[2] = b; p[3] = c; p[4] = d;
}

void gfx_tri(u32 a, u32 b, u32 c, u32 color)
{
    u32 *p = packet(4);
    p[0] = 0x20000000 | translucent | color;
    p[1] = a; p[2] = b; p[3] = c;
}

void gfx_quad_shaded(u32 a, u32 ca, u32 b, u32 cb, u32 c, u32 cc, u32 d, u32 cd)
{
    u32 *p = packet(8);
    p[0] = 0x38000000 | translucent | ca;
    p[1] = a; p[2] = cb; p[3] = b; p[4] = cc; p[5] = c; p[6] = cd; p[7] = d;
}

void gfx_tri_shaded(u32 a, u32 ca, u32 b, u32 cb, u32 c, u32 cc)
{
    u32 *p = packet(6);
    p[0] = 0x30000000 | translucent | ca;
    p[1] = a; p[2] = cb; p[3] = b; p[4] = cc; p[5] = c;
}

static int clut_override = -1;

void gfx_use_clut(int n) { clut_override = n; }

static u32 clut_word(int n) { return (u32)(((CLUT_Y + (n >> 4)) << 6) | ((ART_X >> 4) + (n & 15))) << 16; }

int gfx_tex_w(int id) { return tex[id].w; }
int gfx_tex_h(int id) { return tex[id].h; }

static void quad_uv(int page, u32 clut, u32 base, u32 a, int ua, int va, u32 b, int ub, int vb, u32 c, int uc, int vc, u32 d, int ud, int vd, u32 tint)
{
    u32 *p = packet(9);
    p[0] = 0x2c000000 | translucent | tint;
    p[1] = a;
    p[2] = clut | (base + ua + (va << 8));
    p[3] = b;
    p[4] = ((u32)(ART_X / 64 + page) << 16) | (base + ub + (vb << 8));
    p[5] = c;
    p[6] = base + uc + (vc << 8);
    p[7] = d;
    p[8] = base + ud + (vd << 8);
}

void gfx_tex_quad(int id, u32 a, int ua, int va, u32 b, int ub, int vb, u32 c, int uc, int vc, u32 d, int ud, int vd, u32 tint)
{
    quad_uv(tex[id].page, clut_word(clut_override < 0 ? tex[id].clut : clut_override), tex[id].x | (tex[id].y << 8),
            a, ua, va, b, ub, vb, c, uc, vc, d, ud, vd, tint);
}

void gfx_digit_quad(int digit, u32 a, u32 b, u32 c, u32 d, u32 tint)
{
    int x = fonts[BIG].glyph[digit].x, y = fonts[BIG].glyph[digit].y, w = fonts[BIG].glyph[digit].w - 1, h = fonts[BIG].h - 1;
    quad_uv(0, clut_word(FONT_CLUT), x | (y << 8), a, 0, 0, b, w, 0, c, 0, h, d, w, h, tint);
}

void gfx_tex_tri(int id, u32 a, int ua, int va, u32 b, int ub, int vb, u32 c, int uc, int vc, u32 tint)
{
    u32 *p = packet(7);
    u32 base = tex[id].x | (tex[id].y << 8);
    p[0] = 0x24000000 | translucent | tint;
    p[1] = a;
    p[2] = clut_word(tex[id].clut) | (base + ua + (va << 8));
    p[3] = b;
    p[4] = ((u32)(ART_X / 64 + tex[id].page) << 16) | (base + ub + (vb << 8));
    p[5] = c;
    p[6] = base + uc + (vc << 8);
}

void gfx_sprite(int id, int x, int y, int w, int h, u32 tint)
{
    int u = tex[id].w - 1, v = tex[id].h - 1;
    if (w == tex[id].w && h == tex[id].h) {
        u32 *p = packet(5);
        p[0] = 0xe1000400 | (ART_X / 64 + tex[id].page) | (dithering << 9);
        p[1] = 0x64000000 | tint;
        p[2] = XY(x, y);
        p[3] = clut_word(tex[id].clut) | tex[id].x | (tex[id].y << 8);
        p[4] = XY(w, h);
        return;
    }
    gfx_tex_quad(id, XY(x, y), 0, 0, XY(x + w, y), u, 0, XY(x, y + h), 0, v, XY(x + w, y + h), u, v, tint);
}

void gfx_puff(int id, int x, int y, int radius, u32 tint, int mode)
{
    if (x + radius < 0 || x - radius > SCREEN_W || radius > 200) return;
    int u = tex[id].w - 1, v = tex[id].h - 1;
    u32 *p = packet(9);
    u32 base = tex[id].x | (tex[id].y << 8);
    p[0] = 0x2e000000 | tint;
    p[1] = XY(x - radius, y - radius);
    p[2] = clut_word(tex[id].clut) | base;
    p[3] = XY(x + radius, y - radius);
    p[4] = ((u32)(ART_X / 64 + tex[id].page) | (mode << 5)) << 16 | (base + u);
    p[5] = XY(x - radius, y + radius);
    p[6] = base + (v << 8);
    p[7] = XY(x + radius, y + radius);
    p[8] = base + u + (v << 8);
}

void gfx_rect(int x, int y, int w, int h, u32 color)
{
    if (w <= 0 || h <= 0) return;
    u32 *p = packet(3);
    p[0] = 0x60000000 | color;
    p[1] = XY(x, y);
    p[2] = XY(w, h);
}

void gfx_blend_rect(int x, int y, int w, int h, u32 color, int mode)
{
    u32 *p = packet(4);
    p[0] = 0xe1000400 | (ART_X / 64) | (mode << 5) | (dithering << 9);
    p[1] = 0x62000000 | color;
    p[2] = XY(x, y);
    p[3] = XY(w, h);
}

void gfx_gradient(int x, int y, int w, int h, u32 top, u32 bottom)
{
    gfx_quad_shaded(XY(x, y), top, XY(x + w, y), top, XY(x, y + h), bottom, XY(x + w, y + h), bottom);
}

static void fan(int x, int y, int rx, int ry, int sides, u32 inner, u32 outer, int mode)
{
    gfx_blend(mode);
    u32 middle = XY(x, y), last = XY(x + rx, y);
    for (int i = 1; i <= sides; i++) {
        int a = i * 4096 / sides;
        u32 next = XY(x + (icos(a) * rx >> 12), y + (isin(a) * ry >> 12));
        u32 *p = packet(6);
        p[0] = 0x32000000 | inner;
        p[1] = middle; p[2] = outer; p[3] = last; p[4] = outer; p[5] = next;
        last = next;
    }
}

void gfx_glow(int x, int y, int radius, u32 color) { fan(x, y, radius, radius, 12, color, 0, ADD); }
void gfx_shadow(int x, int y, int rx, int ry) { fan(x, y, rx, ry, 8, RGB(66, 66, 66), RGB(18, 18, 18), SUBTRACT); }

int text_width(const char *str, int size)
{
    int w = 0;
    for (; *str; str++) {
        int g = glyph_index[*str - 32];
        w += g ? fonts[size].glyph[g - 1].w + fonts[size].scale - 2 : fonts[size].scale * 3;
    }
    return w;
}

void text(int x, int y, const char *str, int size, u32 color)
{
    gfx_blend(MIX);
    for (; *str; str++) {
        int g = glyph_index[*str - 32];
        if (!g) {
            x += fonts[size].scale * 3;
            continue;
        }
        int w = fonts[size].glyph[g - 1].w;
        u32 *p = packet(4);
        p[0] = 0x64000000 | color;
        p[1] = XY(x, y);
        p[2] = clut_word(FONT_CLUT) | fonts[size].glyph[g - 1].x | (fonts[size].glyph[g - 1].y << 8);
        p[3] = XY(w, fonts[size].h);
        x += w + fonts[size].scale - 2;
    }
}

void text_center(int x, int y, const char *str, int size, u32 color) { text(x - text_width(str, size) / 2, y, str, size, color); }
void text_right(int x, int y, const char *str, int size, u32 color) { text(x - text_width(str, size), y, str, size, color); }

void *memcpy(void *to, const void *from, unsigned size)
{
    u8 *d = to;
    const u8 *s = from;
    if (!(((u32)d | (u32)s) & 3))
        for (; size >= 4; size -= 4, d += 4, s += 4) *(u32 *)d = *(const u32 *)s;
    while (size--) *d++ = *s++;
    return to;
}

void *memset(void *to, int value, unsigned size)
{
    u8 *d = to;
    while (size--) *d++ = value;
    return to;
}
