typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

#ifndef LC
#define LC 0
#endif
#ifndef PB
#define PB 0
#endif

extern const u8 packed[];

#define PROBS ((u16 *)0x801c0000)
#define STATES 12

enum {
    IS_MATCH = 0, IS_REP = IS_MATCH + (STATES << 4), IS_REP0 = IS_REP + STATES, IS_REP1 = IS_REP0 + STATES,
    IS_REP2 = IS_REP1 + STATES, IS_REP0_LONG = IS_REP2 + STATES, SLOT = IS_REP0_LONG + (STATES << 4),
    SPECIAL = SLOT + 256, ALIGN = SPECIAL + 128, LEN = ALIGN + 16, LEN_SIZE = 2 + 128 + 128 + 256,
    REP_LEN = LEN + LEN_SIZE, LITERAL = REP_LEN + LEN_SIZE, TOTAL = LITERAL + (0x300 << LC)
};

static const u8 *in;
static u32 range, code;

static u32 bit(u16 *p)
{
    u32 v = *p, bound = (range >> 11) * v, out;
    if (code < bound) {
        range = bound;
        *p = v + ((2048 - v) >> 5);
        out = 0;
    } else {
        range -= bound;
        code -= bound;
        *p = v - (v >> 5);
        out = 1;
    }
    if (range < (1u << 24)) {
        range <<= 8;
        code = (code << 8) | *in++;
    }
    return out;
}

static u32 tree(u16 *p, int bits)
{
    u32 m = 1;
    for (int i = bits; i; i--) m = (m << 1) + bit(p + m);
    return m - (1u << bits);
}

static u32 reverse(u16 *p, int bits)
{
    u32 m = 1, out = 0;
    for (int i = 0; i < bits; i++) {
        u32 b = bit(p + m);
        m = (m << 1) + b;
        out |= b << i;
    }
    return out;
}

static u32 length(u16 *p, u32 pos)
{
    if (!bit(p)) return tree(p + 2 + (pos << 3), 3);
    if (!bit(p + 1)) return 8 + tree(p + 130 + (pos << 3), 3);
    return 16 + tree(p + 258, 8);
}

void unpack(u8 *out)
{
    u16 *p = PROBS;
    u8 *start = out, *end;
    u32 rep0 = 0, rep1 = 0, rep2 = 0, rep3 = 0, state = 0;

    for (int i = 0; i < TOTAL; i++) p[i] = 1024;
    end = out + (packed[0] | (packed[1] << 8) | (packed[2] << 16));
    in = packed + 4;
    range = 0xffffffff;
    code = 0;
    for (int i = 0; i < 4; i++) code = (code << 8) | *in++;

    while (out < end) {
        u32 pos = (out - start) & ((1 << PB) - 1);
        if (!bit(p + IS_MATCH + (state << 4) + pos)) {
            u16 *lit = p + LITERAL + 0x300 * (LC && out > start ? out[-1] >> (8 - LC) : 0);
            u32 m = 1;
            if (state >= 7) {
                u32 match = out[-(int)rep0 - 1];
                do {
                    u32 b = (match >> 7) & 1, got;
                    match <<= 1;
                    got = bit(lit + ((1 + b) << 8) + m);
                    m = (m << 1) | got;
                    if (b != got) break;
                } while (m < 0x100);
            }
            while (m < 0x100) m = (m << 1) | bit(lit + m);
            *out++ = m;
            state = state < 4 ? 0 : state < 10 ? state - 3 : state - 6;
            continue;
        }
        u32 len;
        if (bit(p + IS_REP + state)) {
            if (!bit(p + IS_REP0 + state)) {
                if (!bit(p + IS_REP0_LONG + (state << 4) + pos)) {
                    state = state < 7 ? 9 : 11;
                    *out = out[-(int)rep0 - 1];
                    out++;
                    continue;
                }
            } else {
                u32 d;
                if (!bit(p + IS_REP1 + state)) d = rep1;
                else {
                    if (!bit(p + IS_REP2 + state)) d = rep2;
                    else {
                        d = rep3;
                        rep3 = rep2;
                    }
                    rep2 = rep1;
                }
                rep1 = rep0;
                rep0 = d;
            }
            len = length(p + REP_LEN, pos);
            state = state < 7 ? 8 : 11;
        } else {
            rep3 = rep2;
            rep2 = rep1;
            rep1 = rep0;
            len = length(p + LEN, pos);
            state = state < 7 ? 7 : 10;
            u32 slot = tree(p + SLOT + ((len > 3 ? 3 : len) << 6), 6);
            rep0 = slot;
            if (slot >= 4) {
                int bits = (slot >> 1) - 1;
                rep0 = (2 | (slot & 1)) << bits;
                if (slot < 14) rep0 += reverse(p + SPECIAL + rep0 - slot, bits);
                else {
                    u32 extra = 0;
                    for (int i = bits - 4; i; i--) {
                        range >>= 1;
                        u32 t = code >= range;
                        if (t) code -= range;
                        extra = (extra << 1) | t;
                        if (range < (1u << 24)) {
                            range <<= 8;
                            code = (code << 8) | *in++;
                        }
                    }
                    rep0 += (extra << 4) + reverse(p + ALIGN, 4);
                }
            }
        }
        for (len += 2; len && out < end; len--) {
            *out = out[-(int)rep0 - 1];
            out++;
        }
    }
}
