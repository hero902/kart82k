#include "game.h"

static const short layouts[TRACKS][16][2] = {
    { { 40, 0 }, { 48, 2048 }, { 40, 0 } },
    { { 20, 0 }, { 24, 1024 }, { 16, 0 }, { 16, -512 }, { 12, 0 }, { 32, 1536 }, { 8, 0 } },
    { { 12, 0 }, { 20, 1024 }, { 8, 0 }, { 20, 1024 }, { 8, 0 }, { 20, -1024 }, { 20, 1024 }, { 20, 0 } },
    { { 24, 0 }, { 16, 1024 }, { 12, 0 }, { 14, -683 }, { 14, 683 }, { 16, 1024 }, { 32, 0 } },
    { { 16, 0 }, { 22, 683 }, { 18, 0 }, { 22, 683 }, { 18, 0 }, { 22, 682 }, { 10, 0 } },
    { { 16, 0 }, { 18, 1024 }, { 10, 0 }, { 18, 1024 }, { 10, 0 }, { 18, -1024 }, { 8, 0 }, { 18, 1024 }, { 12, 0 } },
    { { 22, 0 }, { 11, -1365 }, { 11, 0 }, { 14, 2048 }, { 11, 0 }, { 8, -1024 }, { 17, 0 }, { 12, 1365 }, { 15, 0 }, { 7, 1024 } },
    { { 13, 0 }, { 15, 2048 }, { 9, 0 }, { 10, -1365 }, { 7, 0 }, { 15, 2048 }, { 5, 0 }, { 6, -683 }, { 4, 0 }, { 12, -1365 },
      { 5, 0 }, { 14, 2048 }, { 7, 0 }, { 6, -683 } },
    { { 13, 0 }, { 15, 2048 }, { 5, 0 }, { 8, -1024 }, { 4, 0 }, { 11, 1365 }, { 4, 0 }, { 11, -1365 }, { 5, 0 }, { 9, 1024 },
      { 5, 0 }, { 7, -1024 }, { 3, 0 }, { 15, 2048 }, { 5, 0 }, { 8, -1024 } },
};
static const short hills[TRACKS] = { 90, 50, 150, 110, 130, 60, 420, 520, 600 };
static const u8 crests[TRACKS] = { 1, 1, 1, 1, 1, 1, 2, 3, 3 };

const u8 themes[TRACKS] = { DAY, NIGHT, SNOWY, DESERT, DAY, NIGHT, SNOWY, DESERT, DAY };
const char *const track_names[TRACKS] = {
    "MEADOW", "NIGHT CITY", "SNOW PEAK", "DESERT", "FOREST RING", "MIDNIGHT", "GLACIER", "CANYON", "DEVIL PASS"
};

struct vec center[SEGS];
short right_x[SEGS], right_z[SEGS], seg_heading[SEGS];
int track, theme, pad_seg[PADS], pad_lane[PADS];
static u32 seed = 0x2463534;

int isin(int a)
{
    a &= 4095;
    int x = a & 2047, p = x * (2048 - x);
    int v = 16 * p / ((5 * 2048 * 2048 - 4 * p) >> 12);
    return a < 2048 ? v : -v;
}

int icos(int a) { return isin(a + 1024); }

u32 random(void)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

int root(int n)
{
    int x = n, y = (n + 1) / 2;
    while (y < x) {
        x = y;
        y = (x + n / x) / 2;
    }
    return x;
}

int limit_to(int v, int range) { return v > range ? range : v < -range ? -range : v; }
int angle_diff(int a, int b) { return ((a - b + 2048) & 4095) - 2048; }

int bend_at(int seg)
{
    return angle_diff(seg_heading[(seg + 6) & (SEGS - 1)], seg_heading[seg & (SEGS - 1)]);
}

static void place_boost_pads(void)
{
    int found = 0, last = -60;
    for (int i = 16; i < SEGS - 12 && found < PADS; i++) {
        int straight = 1;
        for (int k = -1; k < 7; k++)
            if (limit_to(bend_at(i + k), 90) != bend_at(i + k)) straight = 0;
        if (!straight || i - last < 48) continue;
        pad_seg[found] = i;
        pad_lane[found] = found % 3 * 150 - 150;
        last = i;
        found++;
    }
    while (found < PADS) pad_seg[found++] = -1;
}

void build_track(int number)
{
    static int curve[HALF], px[SEGS + 1], pz[SEGS + 1];
    int n = 0;

    track = number;
    theme = themes[number];
    for (int part = 0; part < 16; part++)
        for (int k = 0; k < layouts[track][part][0] && n < HALF; k++)
            curve[n++] = layouts[track][part][1] * 256 / layouts[track][part][0];

    for (int pass = 0; pass < 3; pass++) {
        int first = curve[0], before = curve[HALF - 1];
        for (int i = 0; i < HALF; i++) {
            int after = i + 1 < HALF ? curve[i + 1] : first, here = curve[i];
            curve[i] = (before + 2 * here + after) / 4;
            before = here;
        }
    }

    int angle = 0;
    px[0] = pz[0] = 0;
    for (int i = 0; i < SEGS; i++) {
        int turn = curve[i % HALF];
        seg_heading[i] = ((angle + turn / 2) >> 8) & 4095;
        px[i + 1] = px[i] + (isin(seg_heading[i]) * STEP >> 8);
        pz[i + 1] = pz[i] + (icos(seg_heading[i]) * STEP >> 8);
        angle += turn;
    }
    for (int i = 0; i < SEGS; i++)
        center[i] = (struct vec){ (px[i] - px[SEGS] * i / SEGS) >> 4,
                                  hills[track] * (4096 - icos((i % HALF) * crests[track] * 4096 / HALF)) >> 13,
                                  (pz[i] - pz[SEGS] * i / SEGS) >> 4 };
    for (int i = 0; i < SEGS; i++) {
        int dx = center[(i + 1) % SEGS].x - center[(i + SEGS - 1) % SEGS].x;
        int dz = center[(i + 1) % SEGS].z - center[(i + SEGS - 1) % SEGS].z;
        int len = root(dx * dx + dz * dz);
        right_x[i] = dz * 4096 / len;
        right_z[i] = -dx * 4096 / len;
    }
    place_boost_pads();
}

struct vec side(int seg, int offset, int lift)
{
    seg &= SEGS - 1;
    return (struct vec){ center[seg].x + (right_x[seg] * offset >> 12), center[seg].y + lift,
                         center[seg].z + (right_z[seg] * offset >> 12) };
}

struct vec track_pos(int s, int lane)
{
    int i = s >> 8, f = s & 255;
    struct vec a = side(i, lane, 0), b = side(i + 1, lane, 0);
    return (struct vec){ a.x + ((b.x - a.x) * f >> 8), a.y + ((b.y - a.y) * f >> 8), a.z + ((b.z - a.z) * f >> 8) };
}
