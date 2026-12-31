#include "game.h"

#define DETAIL   11
#define MAX_ROWS 48
#define SKIDS    40
#define PARTICLES 56

struct vec camera;
int cam_sin, cam_cos, horizon, focal, near_plane;

enum { L_VERGE, L_WALL, L_KERB, L_ROAD, MIDDLE, R_ROAD, R_KERB, R_WALL, R_VERGE, L_TOP, R_TOP, L_BASE, R_BASE, POINTS };
struct row { struct point t[POINTS]; int half, rel, raised; };
static struct row rows[MAX_ROWS];
static short crest[SEGS / 2];

static const struct look { u32 sky_top, sky_low, far_hill, near_hill, ground, grass, verge, road; int grass_tex, road_tex, wall_tex; } looks[4] = {
    { RGB(44, 112, 206), RGB(178, 218, 240), RGB(122, 158, 196), RGB(88, 142, 118), RGB(84, 148, 58), RGB(82, 148, 54), RGB(64, 124, 46), RGB(98, 98, 106), GRASS, TARMAC, BARRIER },
    { RGB(8, 10, 38), RGB(84, 52, 112), RGB(44, 38, 82), RGB(26, 28, 62), RGB(22, 44, 46), RGB(24, 58, 50), RGB(18, 44, 42), RGB(50, 52, 84), GRASS_NIGHT, TARMAC_NIGHT, BARRIER_NIGHT },
    { RGB(96, 128, 182), RGB(208, 220, 234), RGB(160, 178, 206), RGB(186, 200, 220), RGB(202, 212, 228), RGB(206, 216, 234), RGB(188, 202, 224), RGB(106, 110, 134), SNOW, TARMAC_SNOW, BARRIER },
    { RGB(66, 132, 206), RGB(244, 208, 156), RGB(204, 150, 118), RGB(176, 112, 78), RGB(196, 160, 100), RGB(204, 176, 124), RGB(184, 150, 98), RGB(116, 104, 94), SAND, TARMAC_SAND, BARRIER_SAND },
};

void view_load(void)
{
    const short m[9] = { cam_cos, 0, -cam_sin, 0, 4096, 0, cam_sin, 0, cam_cos };
    gte_matrix(m, 0, 0, 0);
    gte_screen(SCREEN_W / 2, horizon, focal);
}

void transform(struct vec w, struct point *o)
{
    struct svec s = { w.x - camera.x, camera.y - w.y, w.z - camera.z, 0 };
    o->p = gte_view(&s, &o->v.x, &o->v.y, &o->v.z);
    o->code = (o->v.z < near_plane) | (o->v.x > o->v.z) << 1 | (-o->v.x > o->v.z) << 2;
}

struct vec to_view(struct vec w)
{
    struct point p;
    transform(w, &p);
    return p.v;
}

u32 mix(u32 a, u32 b, int amount)
{
    u32 out = 0;
    if (amount <= 0) return a;
    for (int k = 0; k < 24; k += 8) {
        int x = (a >> k) & 255, y = (b >> k) & 255;
        out |= (u32)(x + ((y - x) * amount >> 8)) << k;
    }
    return out;
}

u32 lit(u32 color, int light)
{
    if (light <= 256) return (((color & 0xff00ff) * light >> 8) & 0xff00ff) | (((color & 0xff00) * light >> 8) & 0xff00);
    u32 out = 0;
    for (int k = 0; k < 24; k += 8) {
        int v = ((color >> k) & 255) * light >> 8;
        out |= (u32)(v > 235 ? 235 : v) << k;
    }
    return out;
}

struct corner { int x, y, z, u, v; };

static int plane_side(const struct corner *c, int plane)
{
    return plane == 0 ? c->z - near_plane : plane == 1 ? c->z - c->x : c->z + c->x;
}

static int clip(struct corner *p, int n, int codes)
{
    for (int plane = 0; plane < 3; plane++) {
        struct corner out[8];
        int m = 0;
        if (!(codes >> plane & 1)) continue;
        for (int i = 0; i < n; i++) {
            const struct corner *a = &p[i], *b = &p[i + 1 < n ? i + 1 : 0];
            int da = plane_side(a, plane), db = plane_side(b, plane);
            if (da >= 0) out[m++] = *a;
            if ((da >= 0) != (db >= 0)) {
                if (da < 0) {
                    const struct corner *inside = b;
                    int swap = da;
                    b = a;
                    a = inside;
                    da = db;
                    db = swap;
                }
                int t = (da << 12) / (da - db);
                out[m++] = (struct corner){ a->x + ((b->x - a->x) * t >> 12), a->y + ((b->y - a->y) * t >> 12),
                                            a->z + ((b->z - a->z) * t >> 12), a->u + ((b->u - a->u) * t >> 12),
                                            a->v + ((b->v - a->v) * t >> 12) };
            }
        }
        n = m;
        if (n < 3) return 0;
        for (int i = 0; i < n; i++) p[i] = out[i];
    }
    return n;
}

#ifdef WEB
#define LIMIT_X 860
#define LIMIT_Y 1000
#define OVERLAP 0
#else
#define LIMIT_X 500
#define LIMIT_Y 250
#define OVERLAP 1
#endif

static u32 screen(const struct corner *c)
{
    int scale = ((focal << 17) / (c->z > 0 ? c->z : 1) + 1) >> 1;
    return XY(SCREEN_W / 2 + limit_to(c->x * scale >> 16, LIMIT_X), horizon + 20 - OVERLAP + limit_to((c->y * scale >> 16) - 20, LIMIT_Y));
}

static void face(const struct point *a, const struct point *b, const struct point *c, const struct point *d, u32 color)
{
    if (a->code & b->code & c->code & d->code) return;
    int codes = a->code | b->code | c->code | d->code;
    if (!codes) {
        gfx_quad(a->p, b->p, d->p, c->p, color);
        return;
    }
    const struct point *in[4] = { a, b, c, d };
    struct corner p[8];
    for (int i = 0; i < 4; i++) p[i] = (struct corner){ in[i]->v.x, in[i]->v.y, in[i]->v.z, 0, 0 };
    int n = clip(p, 4, codes);
    if (!n) return;
    u32 first = screen(&p[0]), last = screen(&p[1]);
    for (int i = 2; i < n; i++) {
        u32 next = screen(&p[i]);
        gfx_tri(first, last, next, color);
        last = next;
    }
}

static void tex_face(int id, const struct point *a, const struct point *b, const struct point *c, const struct point *d,
                     int u0, int v0, int u1, int v1, u32 tint)
{
    if (a->code & b->code & c->code & d->code) return;
    int codes = a->code | b->code | c->code | d->code;
    if (!codes) {
        gfx_tex_quad(id, a->p, u0, v0, b->p, u1, v0, d->p, u0, v1, c->p, u1, v1, tint);
        return;
    }
    const struct point *in[4] = { a, b, c, d };
    struct corner p[8];
    for (int i = 0; i < 4; i++)
        p[i] = (struct corner){ in[i]->v.x, in[i]->v.y, in[i]->v.z, i == 1 || i == 2 ? u1 : u0, i > 1 ? v1 : v0 };
    int n = clip(p, 4, codes);
    if (!n) return;
    u32 first = screen(&p[0]), last = screen(&p[1]);
    for (int i = 2; i < n; i++) {
        u32 next = screen(&p[i]);
        gfx_tex_tri(id, first, p[0].u, p[0].v, last, p[i - 1].u, p[i - 1].v, next, p[i].u, p[i].v, tint);
        last = next;
    }
}

static void build_row(struct row *r, int half, int rel)
{
    static const short offsets[POINTS] = { -VERGE, -WALL, -KERB, -ROAD, 0, ROAD, KERB, WALL, VERGE, -WALL, WALL, -VERGE, VERGE };
    int i = (half >> 1) & (SEGS - 1), j = (i + (half & 1)) & (SEGS - 1);
    struct vec c = { (center[i].x + center[j].x) >> 1, (center[i].y + center[j].y) >> 1, (center[i].z + center[j].z) >> 1 };
    int rx = (right_x[i] + right_x[j]) >> 1, rz = (right_z[i] + right_z[j]) >> 1;

    r->half = half;
    r->rel = rel;
    r->raised = c.y > 40;
    for (int n = 0; n < POINTS; n++) {
        if (n >= L_BASE && !r->raised) {
            r->t[n] = r->t[n == L_BASE ? L_VERGE : R_VERGE];
            continue;
        }
        int y = n >= L_BASE ? -10 : n >= L_TOP ? c.y + 38 : c.y;
        transform((struct vec){ c.x + (rx * offsets[n] >> 12), y, c.z + (rz * offsets[n] >> 12) }, &r->t[n]);
    }
}

static void draw_strip(const struct row *a, const struct row *b, int far)
{
    const struct look *k = &looks[theme];
    const struct point *p = a->t, *q = b->t;
    int step = b->rel - a->rel;
    int fog = a->rel / 2 > DETAIL ? limit_to((a->rel / 2 - DETAIL) * 210 / (far - DETAIL), 210) : 0;
    int band = a->half >> (step > 4 ? 3 : 2) & 1;
    u32 white = theme == NIGHT ? RGB(128, 130, 176) : RGB(228, 228, 226), red = theme == NIGHT ? RGB(150, 40, 70) : RGB(206, 48, 42);
    u32 kerb = mix(band ? white : red, k->sky_low, fog);

    if (a->raised || b->raised) {
        u32 earth = mix(lit(k->verge, 150), k->sky_low, fog);
        face(&p[L_BASE], &q[L_BASE], &q[L_VERGE], &p[L_VERGE], earth);
        face(&p[R_BASE], &q[R_BASE], &q[R_VERGE], &p[R_VERGE], earth);
    }
    u32 verge = mix(k->verge, k->sky_low, fog);
    face(&p[L_VERGE], &p[L_WALL], &q[L_WALL], &q[L_VERGE], verge);
    face(&p[R_WALL], &p[R_VERGE], &q[R_VERGE], &q[R_WALL], verge);

    if (step <= 2) {
        int v0 = (a->half & 1) * 32, v1 = v0 + step * 32 - 1;
        const u32 plain = RGB(128, 128, 128);
        tex_face(k->grass_tex, &p[L_WALL], &p[L_KERB], &q[L_KERB], &q[L_WALL], 0, v0, 63, v1, plain);
        tex_face(k->grass_tex, &p[R_WALL], &p[R_KERB], &q[R_KERB], &q[R_WALL], 0, v0, 63, v1, plain);
        tex_face(k->road_tex, &p[L_ROAD], &p[MIDDLE], &q[MIDDLE], &q[L_ROAD], 0, v0, 63, v1, plain);
        tex_face(k->road_tex, &p[R_ROAD], &p[MIDDLE], &q[MIDDLE], &q[R_ROAD], 0, v0, 63, v1, plain);
        int u0 = (a->half & 3) * 16, u1 = u0 + step * 16 - 1;
        tex_face(k->wall_tex, &p[L_TOP], &q[L_TOP], &q[L_WALL], &p[L_WALL], u0, 0, u1, 31, plain);
        tex_face(k->wall_tex, &p[R_TOP], &q[R_TOP], &q[R_WALL], &p[R_WALL], u0, 0, u1, 31, plain);
    } else {
        u32 grass = mix(k->grass, k->sky_low, fog), road = mix(k->road, k->sky_low, fog);
        face(&p[L_WALL], &p[L_KERB], &q[L_KERB], &q[L_WALL], grass);
        face(&p[R_KERB], &p[R_WALL], &q[R_WALL], &q[R_KERB], grass);
        face(&p[L_ROAD], &p[R_ROAD], &q[R_ROAD], &q[L_ROAD], road);
        u32 wall = mix(band ? white : red, k->sky_low, fog);
        face(&p[L_TOP], &q[L_TOP], &q[L_WALL], &p[L_WALL], wall);
        face(&p[R_TOP], &q[R_TOP], &q[R_WALL], &p[R_WALL], wall);
    }
    face(&p[L_KERB], &p[L_ROAD], &q[L_ROAD], &q[L_KERB], kerb);
    face(&p[R_ROAD], &p[R_KERB], &q[R_KERB], &q[R_ROAD], kerb);
}

void draw_ground(int seg, int far)
{
    int count = 0, half = seg * 2;

    for (int rel = focal < 200 ? -4 : -3; rel <= far * 2 && count < MAX_ROWS;) {
        build_row(&rows[count++], (half + rel) & (SEGS * 2 - 1), rel);
        int at = half + rel;
        if (rel < 6) rel++;
        else if (rel < DETAIL * 2 || (at & 3)) rel += 2;
        else if (rel < 40 || (at & 7)) rel += 4;
        else rel += 8;
    }

    int low = 1000, n = 0;
    for (int k = 0; k < far + 2; k++) {
        while (n < count && rows[n].rel < (k - 2) * 2 - 1) {
            int y = (int)rows[n].t[MIDDLE].p >> 16;
            if (!(rows[n].t[MIDDLE].code & 1) && y < low) low = y;
            n++;
        }
        crest[k] = low;
    }
    for (int i = count - 2; i >= 0; i--) draw_strip(&rows[i], &rows[i + 1], far);
}

void clip_to_crest(int slot, struct vec at)
{
    struct point p;
    transform(at, &p);
    gpu_clip(((int)p.p >> 16) > crest[slot] + 1 && p.v.z > 400 ? crest[slot] : SCREEN_H);
}

static void billboard(int id, struct vec at, int width, int height, int mirror, u32 tint)
{
    struct point p;
    transform(at, &p);
    if (p.v.z < near_plane || p.v.z > 9000) return;
    int w = width * focal / p.v.z, h = height * focal / p.v.z;
    int x = (short)p.p, y = (int)p.p >> 16;
    if (x + w / 2 < 0 || x - w / 2 > SCREEN_W || h < 2) return;
    int u0 = mirror ? gfx_tex_w(id) - 1 : 0, u1 = mirror ? 0 : gfx_tex_w(id) - 1, v = gfx_tex_h(id) - 1;
    gfx_tex_quad(id, XY(x - w / 2, y - h), u0, 0, XY(x + w / 2, y - h), u1, 0, XY(x - w / 2, y), u0, v, XY(x + w / 2, y), u1, v, tint);
}

static void panel(int id, struct vec a, struct vec b, int low, int high, int u0, int u1, u32 tint)
{
    struct point p[4];
    a.y += high;
    b.y += high;
    transform(a, &p[0]);
    transform(b, &p[1]);
    a.y += low - high;
    b.y += low - high;
    transform(b, &p[2]);
    transform(a, &p[3]);
    tex_face(id, &p[0], &p[1], &p[2], &p[3], u0, 0, u1, gfx_tex_h(id) - 1, tint);
}

static void wall(struct vec a, struct vec b, int low, int high, u32 color)
{
    struct point p[4];
    a.y += high;
    b.y += high;
    transform(a, &p[0]);
    transform(b, &p[1]);
    a.y += low - high;
    b.y += low - high;
    transform(b, &p[2]);
    transform(a, &p[3]);
    face(&p[0], &p[1], &p[2], &p[3], color);
}

static void building(int seg, int s, u32 hash, int far)
{
    struct vec a = side(seg, s * (WALL + 90), 0), b = side(seg + 1, s * (WALL + 90), 0);
    struct vec c = side(seg, s * (WALL + 270), 0);
    int floors = 2 + (hash >> 4) % 3;
    if (far) {
        panel(FACADE, a, c, -10, floors * 150, 0, 60, RGB(92, 92, 104));
        panel(FACADE, a, b, -10, floors * 150, 0, 60, RGB(132, 132, 140));
        return;
    }
    struct vec base[3] = { a, b, c };
    struct point low[3], high[3];
    int bottom = gfx_tex_h(FACADE) - 1;
    for (int f = 0; f <= floors; f++) {
        for (int i = 0; i < 3; i++) {
            low[i] = high[i];
            transform((struct vec){ base[i].x, base[i].y + (f ? f * 150 : -10), base[i].z }, &high[i]);
        }
        if (!f) continue;
        tex_face(FACADE, &high[0], &high[2], &low[2], &low[0], 0, 0, 60, bottom, RGB(92, 92, 104));
        tex_face(FACADE, &high[0], &high[1], &low[1], &low[0], 0, 0, 60, bottom, RGB(132, 132, 140));
    }
}

static void lamp(int seg, int s)
{
    struct vec at = side(seg, s * (WALL + 24), 0);
    struct point p;
    transform(at, &p);
    if (p.v.z < near_plane || p.v.z > 5000 || p.v.x > p.v.z || -p.v.x > p.v.z) return;
    int h = 230 * focal / p.v.z, w = 10 * focal / p.v.z + 1;
    int x = (short)p.p, y = (int)p.p >> 16;
    gfx_rect(x - w / 2, y - h, w, h, RGB(74, 78, 104));
    gfx_puff(FLARE, x, y - h, 90 * focal / p.v.z + 3, RGB(150, 116, 50), ADD);
    gfx_rect(x - w, y - h - w / 2, w * 2, w, RGB(255, 236, 170));
}

static void grandstand(int seg, int s)
{
    struct vec a = side(seg, s * (WALL + 40), 0), b = side(seg + 2, s * (WALL + 40), 0);
    struct vec c = side(seg, s * (WALL + 250), 190), d = side(seg + 2, s * (WALL + 250), 190);
    struct point p[4];
    u32 shade = theme == NIGHT ? RGB(92, 92, 116) : RGB(128, 128, 128);

    wall(a, b, 0, 46, theme == NIGHT ? RGB(50, 52, 84) : RGB(150, 154, 168));
    a.y += 46;
    b.y += 46;
    transform(c, &p[0]);
    transform(d, &p[1]);
    transform(b, &p[2]);
    transform(a, &p[3]);
    tex_face(CROWD, &p[0], &p[1], &p[2], &p[3], 0, 0, 63, 63, shade);
    struct vec e = side(seg, s * (WALL + 250), 330), f = side(seg + 2, s * (WALL + 250), 330);
    struct vec g = side(seg, s * (WALL + 90), 300), h = side(seg + 2, s * (WALL + 90), 300);
    transform(g, &p[0]);
    transform(h, &p[1]);
    transform(f, &p[2]);
    transform(e, &p[3]);
    face(&p[0], &p[1], &p[2], &p[3], theme == NIGHT ? RGB(70, 34, 70) : RGB(196, 44, 44));
    wall(side(seg, s * (WALL + 250), 0), side(seg, s * (WALL + 244), 0), 0, 330, RGB(110, 112, 126));
}

static void gate(void)
{
    u32 steel = theme == NIGHT ? RGB(96, 98, 140) : RGB(176, 180, 194), plain = RGB(128, 128, 128);
    for (int s = -1; s <= 1; s += 2)
        wall(side(0, s * (ROAD + 60) - 14, 0), side(0, s * (ROAD + 60) + 14, 0), 0, 330, steel);
    int edge[4] = { -ROAD - 60, -130, 130, ROAD + 60 };
    for (int n = 0; n < 3; n++)
        panel(n == 1 ? START : CHECKER, side(0, edge[n], 0), side(0, edge[n + 1], 0), 236, 330, 0, 63, plain);
    struct point p[4];
    for (int n = 0; n < 2; n++) {
        int x0 = n ? 0 : -ROAD, x1 = n ? ROAD : 0;
        struct vec a = track_pos(0, x0), b = track_pos(0, x1), c = track_pos(80, x1), d = track_pos(80, x0);
        a.y += 2; b.y += 2; c.y += 2; d.y += 2;
        transform(a, &p[0]);
        transform(b, &p[1]);
        transform(c, &p[2]);
        transform(d, &p[3]);
        tex_face(CHECKER, &p[0], &p[1], &p[2], &p[3], 0, 0, 63, 15, plain);
    }
}

void draw_scenery(int seg, int slot, int ticks)
{
    const u32 plain = RGB(128, 128, 128);
    int far = slot - 2 > DETAIL;
    (void)ticks;

    clip_to_crest(slot, center[seg]);
    if (!seg) gate();
    for (int s = -1; s <= 1; s += 2) {
        u32 hash = (u32)(seg * 2 + (s > 0) + track * 512 + 1) * 2654435761u;
        int bend = bend_at(seg - 2);

        if (seg >= 6 && seg <= 26) {
            if (!(seg & 3) && (s > 0 || theme != DESERT)) grandstand(seg, s);
            continue;
        }
        if (bend * s < -150 && !(seg % 3)) {
            struct vec a = side(seg, s * (WALL + 30) - 80, 0), b = side(seg, s * (WALL + 30) + 80, 0);
            panel(ARROW, a, b, 44, 124, bend > 0 ? 0 : 63, bend > 0 ? 63 : 0, theme == NIGHT ? RGB(140, 140, 150) : plain);
        } else if (seg % 14 == 3) {
            struct vec a = side(seg, s * (WALL + 14), 0), b = side(seg + 1, s * (WALL + 14), 0);
            int id = BOARD_A + (seg / 14 + (s > 0)) % 3;
            panel(id, s < 0 ? a : b, s < 0 ? b : a, 42, 128, 0, 63, theme == NIGHT ? RGB(140, 140, 150) : plain);
            continue;
        }
        if (theme == NIGHT) {
            if ((seg & 3) == 1) building(seg, s, hash, far);
            if (seg % 6 == 0) lamp(seg, s);
            continue;
        }
        int dense = track == 4 || track == 8;
        if (!dense && (hash >> 28) < (theme == DESERT ? 10 : 6)) continue;
        if (far && (seg & 1)) continue;
        struct vec at = side(seg, s * (WALL + 70 + (int)(hash >> 9 & 127)), 0);
        int size = 200 + (hash >> 17 & 127);
        if (theme == SNOWY) billboard(PINE_SNOW, at, size, size * 5 / 4, hash & 1024, plain);
        else if (theme == DESERT) billboard(CACTUS, at, size * 3 / 4, size * 3 / 4, hash & 1024, plain);
        else if (dense || (hash & 2048)) billboard(PINE, at, size, size * 5 / 4, hash & 1024, plain);
        else billboard(TREE, at, size, size, hash & 1024, plain);
    }
    gpu_clip(SCREEN_H);
}

void draw_backdrop(int heading, int ticks, int height)
{
    const struct look *k = &looks[theme];

    gfx_gradient(0, 0, SCREEN_W, horizon, k->sky_top, k->sky_low);
    if (theme == NIGHT) {
        for (int i = 0; i < 44; i++) {
            u32 h = (i + 1) * 2654435761u;
            int x = SCREEN_W / 2 + angle_diff(h >> 8 & 4095, heading) * focal / 652, y = (h >> 21) % 80;
            if (x > 0 && x < SCREEN_W && ((ticks >> 4) + i) % 9 && y < horizon - 24) gfx_rect(x, y, 2, 2, RGB(210, 212, 240));
        }
    }
    int x = SCREEN_W / 2 + angle_diff(theme == NIGHT ? 700 : 400, heading) * focal / 652;
    int y = horizon - (theme == DESERT ? 34 : 56);
    if (x > -80 && x < SCREEN_W + 80) {
        static const u32 halo[4] = { RGB(96, 88, 50), RGB(48, 52, 86), RGB(56, 56, 56), RGB(120, 76, 30) };
        gfx_glow(x, y, 62, halo[theme]);
        gfx_puff(PUFF, x, y, theme == NIGHT ? 11 : 14, theme == NIGHT ? RGB(128, 130, 144) : RGB(160, 150, 100), ADD);
        gfx_puff(PUFF, x, y, theme == NIGHT ? 11 : 14, theme == NIGHT ? RGB(100, 104, 120) : RGB(160, 150, 110), ADD);
    }
    if (theme != NIGHT) {
        u32 tint = theme == DESERT ? RGB(152, 140, 128) : RGB(156, 158, 162);
        for (int i = 0; i < 7; i++) {
            int cx = SCREEN_W / 2 + angle_diff(i * 585 + ticks / 4, heading) * focal / 652;
            int cy = horizon - 38 - i * 23 % 30, r = 7 + i * 5 % 6;
            if (cx < -50 || cx > SCREEN_W + 50) continue;
            gfx_puff(PUFF, cx - r, cy + 2, r, tint, MIX);
            gfx_puff(PUFF, cx + r + 2, cy + 3, r - 1, tint, MIX);
            gfx_puff(PUFF, cx, cy - 2, r + 3, tint, MIX);
        }
    }
    for (int layer = 0; layer < 2; layer++) {
        int count = layer ? 16 : 11, span = 4096 / count;
        u32 color = layer ? k->near_hill : k->far_hill;
        for (int i = 0; i < count; i++) {
            int a = i * span + layer * 97;
            int px = SCREEN_W / 2 + angle_diff(a, heading) * focal / 652, half = span * focal / 652;
            int tall = layer ? 9 + i * 13 % 14 : 22 + i * 17 % 24;
            if (px + half < 0 || px - half > SCREEN_W) continue;
            u32 top = XY(px, horizon - tall), left = XY(px - half, horizon), right = XY(px + half, horizon), mid = XY(px + half / 4, horizon);
            u32 base = mix(color, k->sky_low, 120);
            gfx_tri_shaded(left, base, top, lit(color, 276), mid, base);
            gfx_tri_shaded(mid, base, top, lit(color, 222), right, base);
            if (!layer && theme != DESERT) {
                u32 snow = theme == NIGHT ? RGB(92, 88, 140) : RGB(228, 234, 242);
                int c = tall / 3;
                gfx_quad(top, XY(px + half * c / tall, horizon - tall + c), XY(px - half * c / tall, horizon - tall + c), XY(px + half / 12, horizon - tall + c * 3 / 2), snow);
            }
        }
    }
    int middle = horizon + (height - horizon) / 4;
    gfx_gradient(0, horizon, SCREEN_W, middle - horizon, mix(k->ground, k->sky_low, 190), k->ground);
    gfx_rect(0, middle, SCREEN_W, height - middle, k->ground);
}

void draw_weather(int ticks, int fall, int speed, int height)
{
    int rush = 1 + (speed >> 11);
    if (theme == SNOWY) {
        for (int i = 0; i < 54; i++) {
            u32 h = (i + 5) * 2654435761u;
            int y = ((h >> 20) + fall * (2 + (i & 1)) / 3) % (height + 8) - 4;
            int x = ((h >> 8) % 352 + (isin(ticks * 12 + i * 300) >> 9)) % 352 - 16;
            int r = 2 + !(i % 4);
            gfx_rect(x, y, r, r, RGB(238, 242, 250));
        }
    } else if (track == 5) {
        gfx_blend(MIX);
        gfx_translucent(1);
        for (int i = 0; i < 30; i++) {
            u32 h = (i + 9) * 2654435761u;
            int y = ((h >> 20) + ticks * (13 + (i & 3))) % (height + 30) - 24;
            int x = (h >> 8) % 340 - 10, drift = (x - 160) * rush / 60;
            gfx_quad(XY(x, y), XY(x + 2, y), XY(x + drift, y + 16), XY(x + drift + 2, y + 16), RGB(150, 164, 214));
        }
        gfx_translucent(0);
    }
}

void draw_shadow(struct vec at, int size)
{
    struct point p;
    transform(at, &p);
    if (p.v.z < near_plane - 40 || p.v.z > 3600 || p.v.x > p.v.z + 60 || -p.v.x > p.v.z + 60) return;
    int r = size * focal / p.v.z;
    gfx_shadow((short)p.p, (int)p.p >> 16, r, r * p.v.y / p.v.z + 1);
}

static void ground_quad(int id, struct vec at, int size, u32 tint)
{
    struct point p[4];
    at.y += 2;
    for (int i = 0; i < 4; i++) {
        struct vec w = at;
        w.x += i == 1 || i == 2 ? size : -size;
        w.z += i < 2 ? size : -size;
        transform(w, &p[i]);
    }
    tex_face(id, &p[0], &p[1], &p[2], &p[3], 0, 0, 31, 31, tint);
}

void draw_oil(struct vec at) { ground_quad(SPLAT, at, 62, RGB(128, 128, 128)); }

void draw_boost_pads(int seg, int ticks)
{
    for (int i = 0; i < PADS; i++) {
        if (pad_seg[i] != seg) continue;
        int glow = 128 + (isin(ticks * 110) >> 6);
        for (int n = 1; n >= 0; n--) {
            int s = (seg << 8) + n * 128;
            struct vec w[4] = { track_pos(s + 128, pad_lane[i] - 75), track_pos(s + 128, pad_lane[i] + 75),
                                track_pos(s, pad_lane[i] + 75), track_pos(s, pad_lane[i] - 75) };
            struct point p[4];
            for (int c = 0; c < 4; c++) {
                w[c].y += 2;
                transform(w[c], &p[c]);
            }
            tex_face(PAD, &p[0], &p[1], &p[2], &p[3], 0, 0, 63, 63, RGB(glow, glow, glow));
        }
    }
}

static struct { struct vec left, right; int start; } skids[SKIDS];
static int skid_head, skid_count;

void add_skid(struct vec left, struct vec right, int start)
{
    skids[skid_head].left = left;
    skids[skid_head].right = right;
    skids[skid_head].start = start;
    skid_head = (skid_head + 1) % SKIDS;
    if (skid_count < SKIDS) skid_count++;
}

static void mark(struct vec a, struct vec b)
{
    struct point p[4];
    a.y += 1;
    b.y += 1;
    int dx = b.x - a.x, dz = b.z - a.z, len = root(dx * dx + dz * dz) + 1;
    int ox = dz * 8 / len, oz = -dx * 8 / len;
    transform((struct vec){ a.x - ox, a.y, a.z - oz }, &p[0]);
    if (p[0].v.z > 2200) return;
    transform((struct vec){ a.x + ox, a.y, a.z + oz }, &p[1]);
    transform((struct vec){ b.x + ox, b.y, b.z + oz }, &p[2]);
    transform((struct vec){ b.x - ox, b.y, b.z - oz }, &p[3]);
    face(&p[0], &p[1], &p[2], &p[3], RGB(40, 40, 38));
}

void draw_skids(void)
{
    gfx_blend(SUBTRACT);
    gfx_translucent(1);
    for (int i = 1; i < skid_count; i++) {
        int b = (skid_head + SKIDS - i) % SKIDS, a = (b + SKIDS - 1) % SKIDS;
        if (skids[b].start) continue;
        mark(skids[a].left, skids[b].left);
        mark(skids[a].right, skids[b].right);
    }
    gfx_translucent(0);
}

static struct particle { struct vec at, speed; int life, full, kind; } particles[PARTICLES];
static int next_particle;

void reset_effects(void)
{
    skid_count = skid_head = 0;
    for (int i = 0; i < PARTICLES; i++) particles[i].life = 0;
}

void emit(struct vec at, struct vec speed, int kind, int life)
{
    particles[next_particle] = (struct particle){ { at.x << 4, at.y << 4, at.z << 4 }, speed, life, life, kind };
    next_particle = (next_particle + 1) % PARTICLES;
}

void update_particles(void)
{
    for (int i = 0; i < PARTICLES; i++) {
        struct particle *p = &particles[i];
        if (!p->life) continue;
        p->life--;
        p->at.x += p->speed.x;
        p->at.y += p->speed.y;
        p->at.z += p->speed.z;
        if (p->kind == SPARK) p->speed.y -= 6;
    }
}

void draw_particles(void)
{
    static const u32 dust[4] = { RGB(118, 104, 74), RGB(60, 58, 84), RGB(150, 154, 164), RGB(150, 122, 78) };
    for (int i = 0; i < PARTICLES; i++) {
        const struct particle *q = &particles[i];
        struct point p;
        if (!q->life) continue;
        transform((struct vec){ q->at.x >> 4, q->at.y >> 4, q->at.z >> 4 }, &p);
        if (p.v.z < near_plane - 60 || p.v.z > 3000 || p.v.x > p.v.z + 100 || -p.v.x > p.v.z + 100) continue;
        int age = q->full - q->life, fade = q->life * 128 / q->full;
        int size = q->kind == SPARK ? 9 : q->kind == FIRE ? 12 + q->life * 2 : 8 + age;
        int r = size * focal / p.v.z;
        u32 tint = q->kind == SMOKE ? RGB(132, 132, 138) : q->kind == DUST ? dust[theme] :
                   q->kind == SPARK ? RGB(200, 160, 70) : RGB(fade + 90, fade / 2 + 40, fade / 5 + 10);
        gfx_puff(q->kind >= SPARK ? FLARE : PUFF, (short)p.p, (int)p.p >> 16, r < 1 ? 1 : r, tint, q->kind >= SPARK ? ADD : MIX);
    }
}
