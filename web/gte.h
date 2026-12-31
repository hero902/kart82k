#pragma once

struct gte { int m[9], t[3], cx, cy, focal; };
extern struct gte gte;

static inline int gte_limit(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static inline void gte_matrix(const short m[9], int tx, int ty, int tz)
{
    for (int i = 0; i < 9; i++) gte.m[i] = m[i];
    gte.t[0] = tx; gte.t[1] = ty; gte.t[2] = tz;
}

static inline void gte_screen(int cx, int cy, int focal)
{
    gte.cx = cx; gte.cy = cy; gte.focal = focal;
}

static inline u32 gte_view(const struct svec *v, int *x, int *y, int *z)
{
    int out[3];
    for (int i = 0; i < 3; i++) {
        const int *m = gte.m + i * 3;
        out[i] = (((long long)gte.t[i] << 12) + m[0] * v->x + m[1] * v->y + (long long)m[2] * v->z) >> 12;
    }
    *x = out[0]; *y = out[1]; *z = out[2];
    int depth = gte_limit(out[2], 0, 65535);
    long long q = gte.focal < depth * 2 ? (((long long)gte.focal << 17) / depth + 1) >> 1 : 0x1ffff;
    if (q > 0x1ffff) q = 0x1ffff;
    int sx = (((long long)gte.cx << 16) + gte_limit(out[0], -32768, 32767) * q) >> 16;
    int sy = (((long long)gte.cy << 16) + gte_limit(out[1], -32768, 32767) * q) >> 16;
    return XY(gte_limit(sx, -1024, 1023), gte_limit(sy, -1024, 1023));
}

static inline u32 gte_project(const struct svec *v)
{
    int x, y, z;
    return gte_view(v, &x, &y, &z);
}

static inline void gte_project3(const struct svec *v, u32 *out)
{
    for (int i = 0; i < 3; i++) out[i] = gte_project(v + i);
}

static inline int gte_facing(u32 a, u32 b, u32 c)
{
    int ax = (short)a, ay = (int)a >> 16, bx = (short)b, by = (int)b >> 16, cx = (short)c, cy = (int)c >> 16;
    return ax * (by - cy) + bx * (cy - ay) + cx * (ay - by);
}
