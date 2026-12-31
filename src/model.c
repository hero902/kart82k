#include "game.h"

static int turn_cos, turn_sin, tilt_by, painted, lift;
static struct vec origin;
static const struct skin *skin;

static void load_place(void)
{
    const short m[9] = { turn_cos, 0, turn_sin, 0, -4096, -tilt_by, -turn_sin, 0, turn_cos };
    gte_matrix(m, origin.x, origin.y, origin.z);
}

static void place(struct vec at, int angle, int slope)
{
    struct point o;
    transform(at, &o);
    int c = icos(angle), s = isin(angle);
    turn_cos = (c * cam_cos + s * cam_sin) >> 12;
    turn_sin = (s * cam_cos - c * cam_sin) >> 12;
    tilt_by = slope;
    origin = o.v;
    load_place();
    gte_screen(SCREEN_W / 2, horizon, focal);
}

static int depth_of(int x, int z) { return (z * turn_cos - x * turn_sin) >> 12; }

#define FACETS 320
static struct facet { u32 p[4], color; int depth, textured; } facets[FACETS];
static short facet_order[FACETS];
static int sorting, facet_count;

static int depth_at(const struct svec *v)
{
    return v->z * turn_cos - v->x * turn_sin - v->y * (camera.y >> 4) * 8;
}

static inline __attribute__((always_inline)) void put(u32 a, u32 b, u32 c, u32 d, u32 color, int textured, int depth)
{
    if (sorting) {
        if (facet_count < FACETS) facets[facet_count++] = (struct facet){ { a, b, c, d }, color, depth, textured };
    } else if (textured) {
        if (textured > 1) gfx_digit_quad(textured - 2, a, b, c, d, color);
        else gfx_tex_quad(skin->pattern, a, 0, 0, b, 31, 0, c, 0, 31, d, 31, 31, color);
    } else {
        gfx_quad(a, b, c, d, color);
    }
}

static void flush_facets(void)
{
    sorting = 0;
    for (int i = 0; i < facet_count; i++) {
        int j = i;
        for (; j && facets[facet_order[j - 1]].depth < facets[i].depth; j--) facet_order[j] = facet_order[j - 1];
        facet_order[j] = i;
    }
    for (int i = 0; i < facet_count; i++) {
        const struct facet *f = &facets[facet_order[i]];
        put(f->p[0], f->p[1], f->p[2], f->p[3], f->color, f->textured, 0);
    }
}

static void wedge(int x, int y, int z, int w, int h, int d, int top_w, int front_h, u32 color)
{
    static const u8 faces[5][4] = { {2,3,6,7}, {0,1,2,3}, {5,4,7,6}, {4,0,6,2}, {1,5,3,7} };
    static const u16 light[5] = { 290, 200, 138, 158, 172 };
    struct svec v[9];
    u32 p[9];

    y += lift;
    v[0].x = v[4].x = x - w;
    v[1].x = v[5].x = x + w;
    v[2].x = v[6].x = x - top_w;
    v[3].x = v[7].x = v[8].x = x + top_w;
    v[0].y = v[1].y = v[4].y = v[5].y = y;
    v[2].y = v[3].y = y + front_h;
    v[6].y = v[7].y = v[8].y = y + h;
    v[0].z = v[1].z = v[2].z = v[3].z = z + d;
    v[4].z = v[5].z = v[6].z = v[7].z = v[8].z = z - d;
    gte_project3(v, p);
    gte_project3(v + 3, p + 3);
    gte_project3(v + 6, p + 6);
    for (int f = 0; f < 5; f++) {
        const u8 *q = faces[f];
        if (gte_facing(p[q[2]], p[q[3]], p[q[0]]) >= 0) continue;
        int depth = sorting ? (depth_at(&v[q[0]]) + depth_at(&v[q[1]]) + depth_at(&v[q[2]]) + depth_at(&v[q[3]])) / 4 : 0;
        if (painted) {
            int l = light[f] * painted >> 9;
            put(p[q[0]], p[q[1]], p[q[2]], p[q[3]], RGB(l, l, l), 1, depth);
        } else {
            put(p[q[0]], p[q[1]], p[q[2]], p[q[3]], lit(color, light[f]), 0, depth);
        }
    }
}

static void box(int x, int y, int z, int w, int h, int d, u32 color) { wedge(x, y, z, w, h, d, w, h, color); }

enum { GROUP, COAT, TRIM, DARK, BLACK, STEEL, GLASS, LAMP, TAIL, FLAME, KIND = 15, NOSE_NUMBER = 16, WING_NUMBER = 32, FAR = 64, UNDER = 128 };

struct shape { signed char x, y, z; u8 w, h, d, top, front, look; };

static const struct shape fox[] = {
    { 0, 0, 52, 0, 0, 0, 0, 0, GROUP },
    { 0, 5, 68, 30, 4, 4, 30, 4, TRIM }, { 0, 8, 50, 16, 14, 16, 9, 4, COAT | NOSE_NUMBER | FAR },
    { 0, 0, 6, 0, 0, 0, 0, 0, GROUP },
    { 0, 6, 4, 18, 6, 40, 18, 6, DARK | UNDER }, { 0, 12, 20, 15, 12, 14, 10, 9, COAT | FAR }, { 0, 24, 14, 9, 2, 3, 9, 2, BLACK },
    { -24, 0, 0, 0, 0, 0, 0, 0, GROUP }, { -22, 6, -2, 7, 14, 24, 5, 9, COAT },
    { 24, 0, 0, 0, 0, 0, 0, 0, GROUP }, { 22, 6, -2, 7, 14, 24, 5, 9, COAT },
    { 0, 0, -30, 0, 0, 0, 0, 0, GROUP },
    { 0, 12, -28, 19, 18, 10, 19, 18, COAT | FAR }, { 0, 15, -39, 12, 9, 1, 12, 9, DARK },
    { -9, 16, -42, 3, 5, 6, 3, 5, STEEL }, { 9, 16, -42, 3, 5, 6, 3, 5, STEEL },
    { 0, 0, -46, 0, 0, 0, 0, 0, GROUP },
    { -14, 24, -44, 2, 14, 3, 2, 14, DARK | UNDER }, { 14, 24, -44, 2, 14, 3, 2, 14, DARK | UNDER },
    { 0, 36, -46, 34, 9, 9, 34, 6, COAT | WING_NUMBER | FAR },
    { -35, 33, -46, 2, 13, 10, 2, 13, TRIM }, { 35, 33, -46, 2, 13, 10, 2, 13, TRIM },
};
static const struct shape jet[] = {
    { 0, 0, 54, 0, 0, 0, 0, 0, GROUP },
    { -19, 9, 56, 11, 2, 7, 9, 1, TRIM | UNDER }, { 19, 9, 56, 11, 2, 7, 9, 1, TRIM | UNDER },
    { 0, 7, 54, 14, 15, 26, 9, 2, COAT | NOSE_NUMBER | FAR },
    { 0, 0, 6, 0, 0, 0, 0, 0, GROUP },
    { 0, 6, 0, 16, 5, 38, 16, 5, DARK | UNDER }, { 0, 11, 18, 14, 13, 12, 10, 10, COAT | FAR }, { 0, 24, 15, 8, 9, 5, 6, 2, GLASS },
    { -25, 0, -4, 0, 0, 0, 0, 0, GROUP }, { -23, 8, 2, 10, 10, 20, 6, 2, COAT },
    { 25, 0, -4, 0, 0, 0, 0, 0, GROUP }, { 23, 8, 2, 10, 10, 20, 6, 2, COAT },
    { 0, 0, -30, 0, 0, 0, 0, 0, GROUP },
    { 0, 10, -30, 17, 20, 14, 12, 17, COAT | FAR }, { 0, 13, -46, 11, 13, 4, 9, 13, DARK }, { 0, 16, -51, 7, 7, 1, 6, 7, FLAME },
    { 0, 0, -48, 0, 0, 0, 0, 0, GROUP },
    { -15, 26, -44, 2, 26, 10, 2, 8, TRIM | UNDER }, { 15, 26, -44, 2, 26, 10, 2, 8, TRIM | UNDER },
    { 0, 47, -50, 29, 4, 8, 23, 2, COAT | WING_NUMBER | FAR },
};
static const struct shape bee[] = {
    { 0, 0, 46, 0, 0, 0, 0, 0, GROUP },
    { 0, 6, 57, 24, 6, 3, 22, 5, TRIM }, { -13, 15, 53, 5, 7, 3, 4, 6, LAMP }, { 13, 15, 53, 5, 7, 3, 4, 6, LAMP },
    { 0, 8, 38, 20, 20, 16, 13, 12, COAT | NOSE_NUMBER | FAR },
    { -8, 26, 29, 1, 13, 1, 1, 13, BLACK }, { 8, 26, 29, 1, 13, 1, 1, 13, BLACK },
    { -9, 38, 30, 3, 5, 3, 3, 5, TRIM }, { 9, 38, 30, 3, 5, 3, 3, 5, TRIM },
    { 0, 0, 6, 0, 0, 0, 0, 0, GROUP },
    { 0, 6, 0, 20, 6, 32, 20, 6, DARK | UNDER }, { 0, 12, 14, 18, 14, 8, 14, 14, COAT },
    { -24, 0, -2, 0, 0, 0, 0, 0, GROUP }, { -23, 8, -2, 8, 14, 17, 4, 11, COAT },
    { 24, 0, -2, 0, 0, 0, 0, 0, GROUP }, { 23, 8, -2, 8, 14, 17, 4, 11, COAT },
    { 0, 0, -20, 0, 0, 0, 0, 0, GROUP },
    { -14, 24, -19, 2, 32, 2, 2, 32, STEEL }, { 14, 24, -19, 2, 32, 2, 2, 32, STEEL }, { 0, 56, -19, 16, 4, 2, 14, 4, STEEL },
    { 0, 0, -38, 0, 0, 0, 0, 0, GROUP },
    { 0, 10, -36, 22, 22, 15, 14, 26, COAT | WING_NUMBER | FAR }, { 0, 14, -53, 12, 12, 3, 8, 14, TRIM }, { 0, 17, -58, 4, 5, 4, 3, 7, BLACK },
};
static const struct shape sun[] = {
    { 0, 0, 48, 0, 0, 0, 0, 0, GROUP },
    { -16, 17, 61, 4, 7, 3, 4, 7, LAMP }, { 16, 17, 61, 4, 7, 3, 4, 7, LAMP }, { 0, 8, 63, 11, 18, 2, 10, 18, STEEL },
    { 0, 8, 42, 12, 21, 20, 10, 17, COAT | NOSE_NUMBER | FAR },
    { -15, 13, 38, 3, 4, 14, 3, 4, STEEL }, { 15, 13, 38, 3, 4, 14, 3, 4, STEEL },
    { 0, 0, 8, 0, 0, 0, 0, 0, GROUP },
    { 0, 6, 2, 17, 6, 42, 17, 6, DARK | UNDER }, { 0, 12, 12, 18, 16, 11, 16, 16, COAT | FAR }, { 0, 28, 16, 14, 10, 2, 12, 9, GLASS },
    { -20, 0, -4, 0, 0, 0, 0, 0, GROUP }, { -18, 12, -6, 4, 16, 9, 3, 16, COAT },
    { 20, 0, -4, 0, 0, 0, 0, 0, GROUP }, { 18, 12, -6, 4, 16, 9, 3, 16, COAT },
    { 0, 0, -36, 0, 0, 0, 0, 0, GROUP },
    { 0, 10, -34, 21, 25, 18, 16, 27, COAT | WING_NUMBER | FAR }, { 0, 33, -52, 20, 4, 4, 20, 2, TRIM },
    { -14, 16, -53, 4, 5, 1, 4, 5, TAIL }, { 14, 16, -53, 4, 5, 1, 4, 5, TAIL },
    { -6, 9, -55, 3, 5, 5, 3, 5, STEEL }, { 6, 9, -55, 3, 5, 5, 3, 5, STEEL },
};
static const struct shape owl[] = {
    { 0, 0, 54, 0, 0, 0, 0, 0, GROUP },
    { 0, 3, 68, 40, 3, 5, 40, 3, TRIM | UNDER }, { 0, 6, 50, 23, 15, 18, 16, 4, COAT | NOSE_NUMBER | FAR },
    { -32, 0, 38, 10, 0, 0, 0, 0, GROUP }, { -32, 17, 58, 5, 5, 1, 5, 4, LAMP }, { -32, 13, 38, 10, 14, 20, 7, 4, COAT },
    { 32, 0, 38, 10, 0, 0, 0, 0, GROUP }, { 32, 17, 58, 5, 5, 1, 5, 4, LAMP }, { 32, 13, 38, 10, 14, 20, 7, 4, COAT },
    { 0, 0, 6, 0, 0, 0, 0, 0, GROUP },
    { 0, 5, 0, 32, 5, 36, 32, 5, DARK | UNDER }, { 0, 10, 16, 21, 16, 16, 12, 11, COAT | FAR }, { 0, 25, 15, 11, 9, 4, 8, 2, GLASS },
    { -29, 0, 0, 0, 0, 0, 0, 0, GROUP }, { -27, 9, 0, 9, 11, 17, 6, 11, COAT },
    { 29, 0, 0, 0, 0, 0, 0, 0, GROUP }, { 27, 9, 0, 9, 11, 17, 6, 11, COAT },
    { -33, 0, -34, 10, 0, 0, 0, 0, GROUP }, { -33, 13, -34, 11, 17, 20, 8, 10, COAT },
    { 33, 0, -34, 10, 0, 0, 0, 0, GROUP }, { 33, 13, -34, 11, 17, 20, 8, 10, COAT },
    { 0, 0, -36, 0, 0, 0, 0, 0, GROUP },
    { 0, 10, -34, 22, 18, 19, 14, 22, COAT | FAR }, { 0, 26, -32, 1, 21, 14, 1, 3, TRIM }, { 0, 14, -54, 22, 5, 1, 22, 5, TAIL },
    { 0, 0, -58, 0, 0, 0, 0, 0, GROUP },
    { -22, 26, -54, 2, 18, 3, 2, 18, DARK | UNDER }, { 22, 26, -54, 2, 18, 3, 2, 18, DARK | UNDER },
    { 0, 43, -57, 42, 5, 9, 42, 2, COAT | WING_NUMBER | FAR },
};
static const struct shape cat[] = {
    { 0, 0, 48, 0, 0, 0, 0, 0, GROUP },
    { 0, 13, 63, 24, 9, 3, 24, 9, DARK }, { -12, 24, 59, 5, 7, 2, 5, 7, LAMP }, { 12, 24, 59, 5, 7, 2, 5, 7, LAMP },
    { 0, 14, 40, 20, 20, 18, 17, 17, COAT | NOSE_NUMBER | FAR },
    { 0, 0, 6, 0, 0, 0, 0, 0, GROUP },
    { 0, 11, 2, 17, 7, 44, 17, 7, DARK | UNDER }, { 0, 18, 13, 20, 16, 10, 18, 16, COAT | FAR }, { 0, 34, 16, 16, 11, 2, 14, 10, GLASS },
    { -26, 0, 0, 0, 0, 0, 0, 0, GROUP }, { -23, 11, 1, 9, 4, 17, 9, 4, TRIM | UNDER }, { -20, 15, -5, 4, 18, 9, 3, 18, COAT },
    { 26, 0, 0, 0, 0, 0, 0, 0, GROUP }, { 23, 11, 1, 9, 4, 17, 9, 4, TRIM | UNDER }, { 20, 15, -5, 4, 18, 9, 3, 18, COAT },
    { 0, 0, -20, 0, 0, 0, 0, 0, GROUP },
    { -17, 34, -19, 2, 33, 2, 2, 33, DARK }, { 17, 34, -19, 2, 33, 2, 2, 33, DARK }, { 0, 66, -19, 20, 4, 3, 20, 4, TRIM },
    { -10, 69, -18, 5, 6, 3, 5, 6, LAMP }, { 10, 69, -18, 5, 6, 3, 5, 6, LAMP },
    { 0, 0, -36, 0, 0, 0, 0, 0, GROUP },
    { 0, 16, -35, 21, 18, 18, 19, 20, COAT | WING_NUMBER | FAR }, { 0, 17, -55, 9, 17, 3, 7, 17, BLACK },
    { -16, 22, -54, 3, 7, 1, 3, 7, TAIL }, { 16, 22, -54, 3, 7, 1, 3, 7, TAIL },
};

#define SHAPES(name) name, sizeof(name) / sizeof(*name)
static const struct model { u8 lift, covered; struct axle { signed char x, z; u8 radius, width; } front, rear; const struct shape *shapes; int count; } models[KARTS] = {
    { 0, 0, { 34, 36, 12, 7 }, { 36, -30, 15, 10 }, SHAPES(fox) },
    { 0, 0, { 29, 38, 11, 6 }, { 34, -34, 14, 9 }, SHAPES(jet) },
    { 0, 0, { 31, 32, 12, 8 }, { 33, -30, 14, 10 }, SHAPES(bee) },
    { 0, 0, { 31, 46, 11, 5 }, { 37, -30, 20, 12 }, SHAPES(sun) },
    { 0, 1, { 32, 38, 12, 7 }, { 33, -34, 14, 8 }, SHAPES(owl) },
    { 8, 0, { 35, 37, 17, 10 }, { 36, -34, 18, 11 }, SHAPES(cat) },
};

static void number(const struct shape *s, int from_front)
{
    int n = skin->number, count = n > 9 ? 2 : 1;
    if (!n) return;
    int width = limit_to(s->top, from_front ? 10 : 13), reach = limit_to(s->d - (from_front ? 3 : 0), from_front ? 13 : 9);
    int y = s->y + 1 + (s->h + s->front) / 2, tilt = (s->h - s->front) * reach / (2 * s->d);
    for (int i = 0; i < count; i++) {
        int digit = count == 1 ? n : i ? n % 10 : n / 10;
        int x0 = (i * 2 - count) * width / 2, x1 = x0 + width - 1, side = from_front ? -1 : 1;
        int z0 = s->z + reach * side, z1 = s->z - reach * side, y0 = y - tilt * side, y1 = y + tilt * side;
        const struct svec v[4] = { { x0 * side, y0, z0, 0 }, { x1 * side, y0, z0, 0 }, { x0 * side, y1, z1, 0 }, { x1 * side, y1, z1, 0 } };
        u32 p[4];
        for (int k = 0; k < 4; k++) p[k] = gte_project(&v[k]);
        put(p[0], p[1], p[2], p[3], RGB(128, 128, 128), 2 + digit, (depth_at(&v[0]) + depth_at(&v[1]) + depth_at(&v[2]) + depth_at(&v[3])) / 4 - 4096 * 5);
    }
}

static int hidden(const struct shape *s, int away)
{
    int kind = s->look & KIND;
    return !sorting && (away ? kind == LAMP && s->z > 0 : kind == TAIL || kind == FLAME);
}

static void draw_shape(const struct shape *s, int plain, int numbers)
{
    static const u32 tones[10] = { 0, 0, 0, RGB(56, 56, 66), RGB(24, 24, 30), RGB(172, 174, 186), RGB(70, 120, 160), RGB(235, 230, 190), RGB(210, 36, 36), RGB(255, 160, 40) };
    int kind = s->look & KIND;
    painted = kind == COAT && !plain ? 256 : 0;
    wedge(s->x, s->y, s->z, s->w, s->h, s->d, s->top, s->front, kind == COAT ? skin->body : kind == TRIM ? skin->trim : tones[kind]);
    painted = 0;
    if (numbers && s->look & (NOSE_NUMBER | WING_NUMBER)) number(s, s->look & NOSE_NUMBER);
}

static void load_wheel(int x, int y, int z, int yaw)
{
    int sy = yaw ? isin(yaw) : 0, cy = yaw ? icos(yaw) : 4096;
    int c = (turn_cos * cy - turn_sin * sy) >> 15, s = (turn_sin * cy + turn_cos * sy) >> 15;
    const short m[9] = { c, 0, s, tilt_by * sy >> 15, -512, -tilt_by * cy >> 15, -s, 0, c };
    gte_matrix(m, origin.x + ((turn_cos * x + turn_sin * z) >> 12), origin.y - y - (tilt_by * z >> 12),
               origin.z + ((turn_cos * z - turn_sin * x) >> 12));
}

static void disc(const u32 *p, u32 color, int depth)
{
    put(p[0], p[1], p[3], p[2], color, 0, depth);
    put(p[0], p[3], p[5], p[4], color, 0, depth);
    put(p[0], p[5], p[7], p[6], color, 0, depth);
}

static void wheel(int x, int z, int radius, int width, int yaw, int roll)
{
    static const signed char ring[8][2] = {
        { 32, 0 }, { 23, 23 }, { 0, 32 }, { -23, 23 }, { -32, 0 }, { -23, -23 }, { 0, -32 }, { 23, -23 }
    };
    u32 rim[18], *in = rim, *out = rim + 8, hub[18];
    struct svec v[18];
    int s = x < 0 ? -1 : 1, half = width * 8 * s;

    const struct svec middle = { x, radius, z, 0 };
    int depth = depth_at(&middle);
    load_wheel(x, radius, z, yaw);
    for (int i = 0; i < 8; i++) {
        int along = ring[i][0] * radius >> 2, up = ring[i][1] * radius >> 2;
        v[i] = (struct svec){ -half, up, along, 0 };
        v[i + 8] = (struct svec){ half, up, along, 0 };
    }
    v[16] = v[17] = v[15];
    for (int i = 0; i < 18; i += 3) gte_project3(v + i, rim + i);
    for (int i = 0; i < 8; i++) {
        int j = (i + 1) & 7;
        u32 a = s > 0 ? out[i] : out[j], b = s > 0 ? out[j] : out[i], c = s > 0 ? in[i] : in[j], d = s > 0 ? in[j] : in[i];
        if (gte_facing(a, c, b) > 0) put(a, b, c, d, i & 1 ? RGB(34, 34, 40) : RGB(52, 52, 60), 0, depth);
    }
    int front = s > 0 ? gte_facing(out[0], out[2], out[4]) < 0 : gte_facing(out[4], out[2], out[0]) < 0;
    disc(front ? out : in, RGB(28, 28, 34), depth - 1);
    if (front) {
        int c = icos(roll) * radius * 3 >> 14, d = isin(roll) * radius * 3 >> 14;
        for (int i = 0; i < 8; i++)
            v[i] = (struct svec){ half + s, ring[i][1] * radius * 5 >> 5, ring[i][0] * radius * 5 >> 5, 0 };
        for (int i = 0; i < 2; i++) {
            v[8 + i * 4] = (struct svec){ half + 2 * s, d * 6 + c, c * 6 - d, 0 };
            v[9 + i * 4] = (struct svec){ half + 2 * s, d * 6 - c, c * 6 + d, 0 };
            v[10 + i * 4] = (struct svec){ half + 2 * s, -d * 6 + c, -c * 6 - d, 0 };
            v[11 + i * 4] = (struct svec){ half + 2 * s, -d * 6 - c, -c * 6 + d, 0 };
            int turned = c;
            c = -d;
            d = turned;
        }
        v[16] = v[17] = v[15];
        for (int i = 0; i < 18; i += 3) gte_project3(v + i, hub + i);
        disc(hub, skin->rims, depth - 2);
        u32 spoke = lit(skin->rims, 120);
        put(hub[8], hub[9], hub[10], hub[11], spoke, 0, depth - 3);
        put(hub[12], hub[13], hub[14], hub[15], spoke, 0, depth - 3);
    }
    load_place();
}

static void driver(u32 color, int turn, int away)
{
    static const signed char ring[8][2] = { { 0, 12 }, { 8, 8 }, { 12, 0 }, { 8, -8 }, { 0, -12 }, { -8, -8 }, { -12, 0 }, { -8, 8 } };
    const u32 suit = RGB(52, 66, 128), skin = RGB(230, 175, 130);
    const struct svec head = { 0, 56 + lift, -7, 0 };
    int depth = depth_at(&head);
    u32 p[3][8];
    struct svec v[24];

    if (away) box(0, 40, 14, 9, 3, 2, RGB(30, 30, 36));
    wedge(0, 14, -9, 10, 24, 8, 13, 24, suit);
    box(0, 37, -8, 15, 4, 6, lit(color, 250));
    for (int s = -1; s <= 1; s += 2) {
        wedge(s * 14, 28, 0, 3, 9, 10, 3, 6, suit);
        box(s * 9, 31 + s * turn / 64, 12, 3, 4, 3, skin);
    }
    box(0, 41, -7, 4, 4, 4, skin);
    for (int layer = 0; layer < 3; layer++) {
        int scale = layer == 2 ? 5 : layer ? 8 : 7;
        for (int i = 0; i < 8; i++) {
            v[layer * 8 + i] = (struct svec){ ring[i][0] * scale / 8, 44 + lift + layer * 9, -7 + ring[i][1] * scale / 8, 0 };
        }
    }
    for (int i = 0; i < 24; i += 3) gte_project3(v + i, p[0] + i);
    for (int layer = 0; layer < 2; layer++)
        for (int i = 0; i < 8; i++) {
            int j = (i + 1) & 7;
            if (gte_facing(p[layer + 1][i], p[layer + 1][j], p[layer][i]) >= 0) continue;
            int visor = !layer && (i == 7 || i == 0);
            put(p[layer + 1][i], p[layer + 1][j], p[layer][i], p[layer][j],
                     visor ? RGB(34, 60, 96) : i == 3 || i == 4 ? RGB(235, 235, 240) : lit(color, i & 1 ? 280 : 225), 0, depth);
        }
    put(p[2][0], p[2][1], p[2][3], p[2][2], lit(color, 310), 0, depth - 1);
    put(p[2][0], p[2][3], p[2][5], p[2][4], lit(color, 310), 0, depth - 1);
    put(p[2][0], p[2][5], p[2][7], p[2][6], lit(color, 310), 0, depth - 1);
    if (!away) box(0, 40, 14, 9, 3, 2, RGB(30, 30, 36));
}

static void draw_group(const struct shape *s, int count, int away)
{
    for (int i = 0; i < count; i++)
        if (s[i].look & UNDER) draw_shape(&s[i], 0, 0);
    for (int i = 0; i < count; i++) {
        const struct shape *at = &s[away ? i : count - 1 - i];
        if (!(at->look & UNDER) && !hidden(at, away)) draw_shape(at, 0, 1);
    }
}

static void draw_close(const struct model *m, int turn, int roll)
{
    enum { DRIVER = -1, WHEELS = -5, MOST = 20 };
    int order[MOST], depth[MOST], parts = 0, away = turn_cos > 0;

    for (int i = WHEELS; i < m->count; i++) {
        const struct axle *a = i < WHEELS + 2 ? &m->front : &m->rear;
        int z;
        if (i == DRIVER) z = depth_of(0, -6);
        else if (i < 0) z = depth_of(i & 1 ? a->x : -a->x, a->z);
        else if (m->shapes[i].look == GROUP) z = depth_of(m->shapes[i].x, m->shapes[i].z) - m->shapes[i].w;
        else continue;
        int j = parts++;
        for (; j && depth[j - 1] < z; j--) {
            depth[j] = depth[j - 1];
            order[j] = order[j - 1];
        }
        depth[j] = z;
        order[j] = i;
    }
    for (int n = 0; n < parts; n++) {
        int i = order[n], count = 0;
        if (i == DRIVER) {
            lift = m->lift;
            driver(skin->helmet, turn, away);
            lift = 0;
        } else if (i < 0) {
            const struct axle *a = i < WHEELS + 2 ? &m->front : &m->rear;
            if (m->covered && !sorting) box(i & 1 ? a->x : -a->x, 0, a->z, a->width, a->radius * 2 - 6, a->radius - 2, RGB(38, 38, 46));
            else wheel(i & 1 ? a->x : -a->x, a->z, a->radius, a->width, a == &m->front ? turn + (i & 1 ? turn : -turn) / 8 : 0, roll);
        } else {
            while (i + 1 + count < m->count && m->shapes[i + 1 + count].look != GROUP) count++;
            draw_group(&m->shapes[i + 1], count, away);
        }
    }
}

static void far_axle(const struct axle *a)
{
    const u32 tyre = RGB(42, 42, 50);
    box(-a->x, 0, a->z, a->width, a->radius * 2 - 2, a->radius - 1, tyre);
    box(a->x, 0, a->z, a->width, a->radius * 2 - 2, a->radius - 1, tyre);
}

static void far_shapes(const struct model *m, int rear, int away, int plain)
{
    for (int i = 0; i < m->count; i++) {
        const struct shape *s = &m->shapes[away ? i : m->count - 1 - i];
        if (s->look & FAR && (s->z < -20) == rear) draw_shape(s, plain, 0);
    }
}

static void draw_distant(const struct model *m, int plain)
{
    int away = turn_cos > 0;
    for (int pass = 0; pass < 2; pass++) {
        int rear = pass == away;
        far_axle(rear ? &m->rear : &m->front);
        far_shapes(m, rear, away, plain);
        if (pass) continue;
        lift = m->lift;
        wedge(0, 16, -8, 11, 26, 8, 10, 24, RGB(52, 66, 128));
        wedge(0, 42, -8, 10, 19, 10, 7, 15, lit(skin->helmet, 280));
        lift = 0;
    }
}

void draw_kart(struct vec at, int angle, int slope, const struct skin *look, int turn, int roll, int detail)
{
    struct vec v = to_view(at);

    if (v.z < near_plane || v.z > 6500 || v.x > v.z + 80 || -v.x > v.z + 80) return;
    skin = look;
    place(at, angle, slope);
    gfx_use_clut(skin->clut);
    if (v.z > 2400) {
        box(0, 4, 0, 34, 20, 40, look->body);
        box(0, 24, -8, 9, 28, 9, lit(look->helmet, 280));
    } else if (!detail || v.z > 800) {
        draw_distant(&models[look->kart], look == &ghost_skin);
    } else {
        sorting = detail == 2;
        facet_count = 0;
        draw_close(&models[look->kart], turn, roll);
        if (sorting) flush_facets();
    }
    gfx_use_clut(-1);
    view_load();
}

void draw_item_box(struct vec at, int angle, int ticks)
{
    static const u8 faces[5][4] = { {2,3,6,7}, {0,1,2,3}, {5,4,7,6}, {4,0,6,2}, {1,5,3,7} };
    static const u8 light[5] = { 150, 136, 118, 108, 108 };
    struct vec v = to_view(at);
    struct svec c[9];
    u32 p[9];

    if (v.z < near_plane || v.z > 5000 || v.x > v.z + 60 || -v.x > v.z + 60) return;
    if (v.z < 2200) draw_shadow(at, 30);
    int lift = 24 + (isin(ticks * 60) >> 9);
    place(at, angle, 0);
    for (int i = 0; i < 8; i++) c[i] = (struct svec){ i & 1 ? 28 : -28, lift + (i & 2 ? 56 : 0), i & 4 ? -28 : 28, 0 };
    c[8] = c[7];
    gte_project3(c, p);
    gte_project3(c + 3, p + 3);
    gte_project3(c + 6, p + 6);
    for (int f = 0; f < 5; f++) {
        const u8 *q = faces[f];
        if (gte_facing(p[q[2]], p[q[3]], p[q[0]]) < 0)
            gfx_tex_quad(ITEMBOX, p[q[2]], 31, 0, p[q[3]], 0, 0, p[q[0]], 31, 31, p[q[1]], 0, 31, RGB(light[f], light[f], light[f]));
    }
    view_load();
}

void draw_rocket(struct vec at, int angle, int ticks)
{
    struct vec v = to_view(at);
    if (v.z < near_plane || v.z > 6000 || v.x > v.z + 60 || -v.x > v.z + 60) return;
    place(at, angle, 0);
    int away = turn_cos > 0;
    for (int pass = 0; pass < 2; pass++) {
        if (pass != away) box(0, 27, -32 - (ticks & 3) * 4, 6, 9, 9, RGB(255, 170, 30));
        else wedge(0, 25, 32, 4, 11, 10, 2, 6, RGB(230, 50, 40));
        if (!pass) {
            box(0, 24, 0, 8, 14, 24, RGB(235, 235, 240));
            box(0, 29, -16, 20, 3, 7, RGB(230, 50, 40));
        }
    }
    view_load();
}
