/* Stand-in for the PS1 graphics chip: runs the game's own display list on a 1024 x 512 frame store. */

#define VRAM_W 1024
#define INLINE static inline __attribute__((always_inline))

struct corner { int x, y, u, v, r, g, b; };
struct edge { int top, bottom, x, y, dx, dy; };

static u16 vram[VRAM_W * 512];
static u32 picture[SCREEN_W * SCREEN_H];
static struct { int left, top, right, bottom, x, y, page_x, page_y, blend, dither; } draw;
static const signed char dither_table[4][4] = { { -4, 0, -3, 1 }, { 2, -2, 3, -1 }, { -3, 1, -4, 0 }, { 3, -1, 2, -2 } };

static int clamp(int v, int top) { return v < 0 ? 0 : v > top ? top : v; }

INLINE u16 blended(u16 back, int r, int g, int b)
{
    int br = back & 31, bg = back >> 5 & 31, bb = back >> 10 & 31;
    if (draw.blend == 0) r = (br + r) >> 1, g = (bg + g) >> 1, b = (bb + b) >> 1;
    else if (draw.blend == 1) r = clamp(br + r, 31), g = clamp(bg + g, 31), b = clamp(bb + b, 31);
    else if (draw.blend == 2) r = clamp(br - r, 31), g = clamp(bg - g, 31), b = clamp(bb - b, 31);
    else r = clamp(br + (r >> 2), 31), g = clamp(bg + (g >> 2), 31), b = clamp(bb + (b >> 2), 31);
    return r | g << 5 | b << 10;
}

INLINE void plot(int x, int y, int u, int v, int r, int g, int b, const u16 *clut, int textured, int clear_, int dither)
{
    u16 *to = &vram[y * VRAM_W + x];
    int mixed = clear_;
    if (textured) {
        int word = vram[(draw.page_y + (v & 255)) * VRAM_W + draw.page_x + ((u & 255) >> 2)];
        u16 texel = clut[word >> ((u & 3) * 4) & 15];
        if (!texel) return;
        mixed = clear_ && texel >> 15;
        r = (texel & 31) * r >> 4;
        g = (texel >> 5 & 31) * g >> 4;
        b = (texel >> 10 & 31) * b >> 4;
    }
    if (dither) {
        int add = dither_table[y & 3][x & 3];
        r += add, g += add, b += add;
    }
    r = clamp(r, 255) >> 3, g = clamp(g, 255) >> 3, b = clamp(b, 255) >> 3;
    *to = mixed ? blended(*to, r, g, b) : r | g << 5 | b << 10;
}

static struct edge edge_of(const struct corner *a, const struct corner *b)
{
    if (a->y > b->y) { const struct corner *t = a; a = b; b = t; }
    return (struct edge){ a->y, b->y, a->x, a->y, b->x - a->x, b->y - a->y };
}

INLINE int edge_x(const struct edge *e, int y)
{
    int n = (y - e->y) * e->dx;
    return e->x + (n >= 0 ? (n + e->dy - 1) / e->dy : -(-n / e->dy));
}

INLINE void fill(const struct corner *a, const struct corner *b, const struct corner *c, const u16 *clut, int textured, int clear_, int dither)
{
    int area = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y);
    if (!area) return;
    int top = a->y < b->y ? a->y : b->y, bottom = a->y > b->y ? a->y : b->y;
    int low = a->x < b->x ? a->x : b->x, high = a->x > b->x ? a->x : b->x;
    if (c->y < top) top = c->y;
    if (c->y > bottom) bottom = c->y;
    if (c->x < low) low = c->x;
    if (c->x > high) high = c->x;
    if (bottom - top > 2047 || high - low > 2047) return;

    struct edge e[3] = { edge_of(a, b), edge_of(b, c), edge_of(c, a) };
    int first[5] = { a->u, a->v, a->r, a->g, a->b }, across[5], down[5];
    int second[5] = { b->u, b->v, b->r, b->g, b->b }, third[5] = { c->u, c->v, c->r, c->g, c->b };
    for (int i = 0; i < 5; i++) {
        long long p = second[i] - first[i], q = third[i] - first[i];
        across[i] = (p * (c->y - a->y) - q * (b->y - a->y)) * 65536 / area;
        down[i] = (q * (b->x - a->x) - p * (c->x - a->x)) * 65536 / area;
    }

    if (top < draw.top) top = draw.top;
    if (bottom > draw.bottom + 1) bottom = draw.bottom + 1;
    for (int y = top; y < bottom; y++) {
        int from = 1 << 20, to = -(1 << 20);
        for (int i = 0; i < 3; i++) {
            if (y < e[i].top || y >= e[i].bottom) continue;
            int x = edge_x(&e[i], y);
            if (x < from) from = x;
            if (x > to) to = x;
        }
        if (from < draw.left) from = draw.left;
        if (to > draw.right + 1) to = draw.right + 1;
        if (from >= to) continue;
        int at[5];
        for (int i = 0; i < 5; i++) at[i] = (first[i] << 16) + 0x8000 + across[i] * (from - a->x) + down[i] * (y - a->y);
        for (int x = from; x < to; x++) {
            plot(x, y, at[0] >> 16, at[1] >> 16, at[2] >> 16, at[3] >> 16, at[4] >> 16, clut, textured, clear_, dither);
            for (int i = 0; i < 5; i++) at[i] += across[i];
        }
    }
}

static void triangle(const struct corner *a, const struct corner *b, const struct corner *c, const u16 *clut, int clear_, int dither)
{
    if (clut) {
        if (clear_) fill(a, b, c, clut, 1, 1, dither);
        else if (dither) fill(a, b, c, clut, 1, 0, 1);
        else fill(a, b, c, clut, 1, 0, 0);
    } else if (clear_) fill(a, b, c, 0, 0, 1, dither);
    else if (dither) fill(a, b, c, 0, 0, 0, 1);
    else fill(a, b, c, 0, 0, 0, 0);
}

static const u16 *clut_at(u32 word)
{
    return &vram[(word >> 22 & 511) * VRAM_W + (word >> 16 & 63) * 16];
}

static void set_page(u32 word)
{
    draw.page_x = (word & 15) * 64;
    draw.page_y = (word >> 4 & 1) * 256;
    draw.blend = word >> 5 & 3;
}

static void place(struct corner *c, u32 at)
{
    c->x = ((int)(at << 21) >> 21) + draw.x;
    c->y = ((int)(at << 5) >> 21) + draw.y;
}

static void tint(struct corner *c, u32 color)
{
    c->r = color & 255; c->g = color >> 8 & 255; c->b = color >> 16 & 255;
}

static const u32 *polygon(const u32 *p)
{
    int kind = *p >> 24, shaded = kind & 16, textured = kind & 4, corners = kind & 8 ? 4 : 3;
    const u16 *clut = 0;
    struct corner c[4];
    u32 color = *p++;
    for (int i = 0; i < corners; i++) {
        if (i && shaded) color = *p++;
        tint(&c[i], color);
        place(&c[i], *p++);
        c[i].u = c[i].v = 0;
        if (!textured) continue;
        c[i].u = *p & 255;
        c[i].v = *p >> 8 & 255;
        if (i == 0) clut = clut_at(*p);
        if (i == 1) set_page(*p >> 16);
        p++;
    }
    int dither = draw.dither && (shaded || textured);
    triangle(&c[0], &c[1], &c[2], clut, kind & 2, dither);
    if (corners == 4) triangle(&c[1], &c[2], &c[3], clut, kind & 2, dither);
    return p;
}

static const u32 *rectangle(const u32 *p)
{
    int kind = *p >> 24, u = 0, v = 0;
    const u16 *clut = 0;
    struct corner c;
    tint(&c, *p++);
    place(&c, *p++);
    if (kind & 4) {
        u = *p & 255;
        v = *p >> 8 & 255;
        clut = clut_at(*p++);
    }
    int w = *p & 1023, h = *p++ >> 16 & 511;
    for (int y = c.y < draw.top ? draw.top : c.y; y < c.y + h && y <= draw.bottom; y++)
        for (int x = c.x < draw.left ? draw.left : c.x; x < c.x + w && x <= draw.right; x++)
            plot(x, y, u + x - c.x, v + y - c.y, c.r, c.g, c.b, clut, clut != 0, kind & 2, 0);
    return p;
}

static const u32 *command(const u32 *p)
{
    u32 word = *p;
    int kind = word >> 24;
    if (kind >= 0x20 && kind < 0x40) return polygon(p);
    if (kind >= 0x60 && kind < 0x80) return rectangle(p);
    if (kind == 0xe1) {
        set_page(word);
        draw.dither = word >> 9 & 1;
    } else if (kind == 0xe3) {
        draw.left = word & 1023;
        draw.top = word >> 10 & 511;
    } else if (kind == 0xe4) {
        draw.right = word & 1023;
        draw.bottom = word >> 10 & 511;
    } else if (kind == 0xe5) {
        draw.x = (int)(word << 21) >> 21;
        draw.y = (int)(word << 10) >> 21;
    }
    return p + 1;
}

static const u32 *upload(int x, int y, int w, int h, const u32 *data)
{
    const u16 *from = (const u16 *)data;
    for (int row = 0; row < h; row++)
        for (int i = 0; i < w; i++) vram[(y + row) * VRAM_W + x + i] = *from++;
    return data + w * h / 2;
}

void gpu_clut(int n, const u16 *colors)
{
    upload(ART_X + (n & 15) * 16, CLUT_Y + (n >> 4), 16, 1, (const u32 *)colors);
}

int console_is_pal(void) { return 0; }
void gpu_rate(int hz) { (void)hz; }
void gpu_low_latency(int on) { (void)on; }
int gpu_elapsed(void) { return 1; }
void gpu_stats(int *fps, int *cpu, int *gpu) { *fps = *cpu = *gpu = 0; }

void gpu_init(void)
{
    static const u8 rows[3] = ART_ROWS;
    const u32 *data = art_data;
    for (int i = 0; i < 3; i++) data = upload(ART_X + i * 64, 0, 64, rows[i], data);
    upload(ART_X, CLUT_Y, 256, 4, data);
    for (int i = 0; i < GLYPHS; i++) glyph_index[FONT_CHARS[i] - 32] = i + 1;
}

void gpu_frame_end(void)
{
    *last_tag |= 0xffffff;
    for (const u32 *tag = lists[page];; tag = (const u32 *)(*tag & 0xffffff)) {
        const u32 *p = tag + 1, *end = p + (*tag >> 24);
        while (p < end) p = command(p);
        if ((*tag & 0xffffff) == 0xffffff) break;
    }
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        int from = vram[i / SCREEN_W * VRAM_W + i % SCREEN_W], r = from & 31, g = from >> 5 & 31, b = from >> 10 & 31;
        picture[i] = 0xff000000 | RGB(r << 3 | r >> 2, g << 3 | g >> 2, b << 3 | b >> 2);
    }
}

const u32 *web_picture(void) { return picture; }
