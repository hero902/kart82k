#pragma once
#include "psx.h"

struct svec { short x, y, z, pad; };

#ifdef WEB
#include "../web/gte.h"
#else
#define GTE_CTC(reg, val) __asm__ volatile("ctc2 %0, $" #reg : : "r"(val))

static inline void gte_matrix(const short m[9], int tx, int ty, int tz)
{
    GTE_CTC(0, (u16)m[0] | ((u32)(u16)m[1] << 16));
    GTE_CTC(1, (u16)m[2] | ((u32)(u16)m[3] << 16));
    GTE_CTC(2, (u16)m[4] | ((u32)(u16)m[5] << 16));
    GTE_CTC(3, (u16)m[6] | ((u32)(u16)m[7] << 16));
    GTE_CTC(4, (int)m[8]);
    GTE_CTC(5, tx);
    GTE_CTC(6, ty);
    GTE_CTC(7, tz);
}

static inline void gte_screen(int cx, int cy, int focal)
{
    GTE_CTC(24, cx << 16);
    GTE_CTC(25, cy << 16);
    GTE_CTC(26, focal);
    __asm__ volatile("nop; nop");
}

static inline u32 gte_project(const struct svec *v)
{
    u32 out;
    __asm__ volatile(
        "lwc2 $0, 0(%1); lwc2 $1, 4(%1); nop; nop;"
        "cop2 0x0180001; nop;"
        "mfc2 %0, $14; nop"
        : "=r"(out) : "r"(v) : "memory");
    return out;
}

static inline void gte_project3(const struct svec *v, u32 *out)
{
    __asm__ volatile(
        "lwc2 $0, 0(%0); lwc2 $1, 4(%0);"
        "lwc2 $2, 8(%0); lwc2 $3, 12(%0);"
        "lwc2 $4, 16(%0); lwc2 $5, 20(%0); nop; nop;"
        "cop2 0x0280030; nop;"
        "swc2 $12, 0(%1); swc2 $13, 4(%1); swc2 $14, 8(%1)"
        : : "r"(v), "r"(out) : "memory");
}

static inline u32 gte_view(const struct svec *v, int *x, int *y, int *z)
{
    u32 out;
    __asm__ volatile(
        "lwc2 $0, 0(%4); lwc2 $1, 4(%4); nop; nop;"
        "cop2 0x0180001; nop;"
        "mfc2 %0, $14; mfc2 %1, $25; mfc2 %2, $26; mfc2 %3, $27; nop"
        : "=&r"(out), "=&r"(*x), "=&r"(*y), "=&r"(*z) : "r"(v) : "memory");
    return out;
}

static inline int gte_facing(u32 a, u32 b, u32 c)
{
    int area;
    __asm__ volatile(
        "mtc2 %1, $12; mtc2 %2, $13; mtc2 %3, $14; nop; nop;"
        "cop2 0x1400006; nop;"
        "mfc2 %0, $24; nop"
        : "=r"(area) : "r"(a), "r"(b), "r"(c));
    return area;
}
#endif
