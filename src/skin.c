#include "game.h"

#define SKIN_CLUT 48

const struct color colors[COLORS] = {
    { "STOCK", 0 }, { "RED", RGB(230, 50, 42) }, { "ORANGE", RGB(245, 130, 30) }, { "YELLOW", RGB(245, 205, 40) },
    { "LIME", RGB(160, 220, 50) }, { "GREEN", RGB(40, 165, 70) }, { "TEAL", RGB(20, 150, 140) }, { "CYAN", RGB(70, 205, 235) },
    { "BLUE", RGB(45, 105, 235) }, { "NAVY", RGB(30, 45, 125) }, { "PURPLE", RGB(145, 70, 215) }, { "PINK", RGB(245, 110, 180) },
    { "WHITE", RGB(238, 238, 242) }, { "SILVER", RGB(170, 176, 190) }, { "GREY", RGB(96, 98, 110) }, { "BLACK", RGB(38, 38, 46) },
    { "BROWN", RGB(125, 78, 42) }, { "GOLD", RGB(215, 165, 60) },
};
static const struct livery { const char *name; struct paint paint; } liveries[KARTS][LIVERIES] = {
    { { "FOX TAIL", { 0, 12, 0, 13, P_OWN, 1 } }, { "WILDFIRE", { 2, 15, 12, 17, P_FLAMES, 8 } },
      { "NIGHT RUN", { 15, 1, 1, 1, P_RACING, 66 } }, { "CLASSIC", { 12, 1, 1, 13, P_STRIPES, 27 } } },
    { { "THUNDER", { 0, 3, 12, 13, P_OWN, 7 } }, { "AIR SHOW", { 13, 8, 8, 12, P_RACING, 16 } },
      { "FIGHTER", { 5, 16, 15, 14, P_CAMO, 51 } }, { "SKYLINE", { 7, 12, 9, 12, P_SPLIT, 3 } } },
    { { "HONEY", { 0, 3, 3, 13, P_OWN, 22 } }, { "WASP", { 3, 15, 15, 17, P_STRIPES, 5 } },
      { "BLOSSOM", { 11, 12, 12, 12, P_STARS, 88 } }, { "JELLY", { 4, 10, 10, 13, P_CHECKER, 42 } } },
    { { "SUNRISE", { 0, 2, 1, 17, P_OWN, 9 } }, { "HOT ROD", { 10, 2, 2, 17, P_FLAMES, 32 } },
      { "SURFER", { 12, 6, 6, 12, P_SPLIT, 60 } }, { "SAFARI", { 2, 15, 15, 17, P_TIGER, 77 } } },
    { { "FEATHERS", { 0, 13, 0, 17, P_OWN, 13 } }, { "MIDNIGHT", { 9, 17, 17, 17, P_STARS, 4 } },
      { "STEALTH", { 14, 1, 15, 1, P_CARBON, 99 } }, { "BARN OWL", { 16, 12, 16, 17, P_OWN, 20 } } },
    { { "PAWS", { 0, 9, 9, 13, P_OWN, 44 } }, { "RESCUE", { 12, 1, 1, 1, P_CHECKER, 11 } },
      { "GLACIER", { 7, 12, 12, 13, P_CAMO, 30 } }, { "SNOW TIGER", { 9, 2, 2, 17, P_TIGER, 70 } } },
};
struct skin skins[2 + KARTS];
struct skin ghost_skin = { RGB(120, 200, 255), RGB(120, 200, 255), RGB(120, 200, 255), RGB(120, 200, 255), 0, 0, SKIN_CLUT, 0 };
u8 livery[2];
int rival_livery;

const struct paint *paint_of(int who) { return livery[who] == CUSTOM ? &paint[who] : &liveries[players[who].kart][livery[who]].paint; }
const char *livery_name(int who) { return livery[who] == CUSTOM ? "CUSTOM" : liveries[players[who].kart][livery[who]].name; }

static u16 pack(u32 color, int light)
{
    u32 c = lit(color, light);
    u16 v = ((c & 255) >> 3) | ((c >> 11 & 31) << 5) | ((c >> 19 & 31) << 10);
    return v ? v : 0x0421;
}

static void load(int n)
{
    static u32 words[8];
    u16 *clut = (u16 *)words;
    struct skin *s = &skins[n];
    const u16 list[8] = { 0, pack(s->body, 256), pack(s->body, 190), pack(s->body, 300), pack(s->trim, 256), pack(s->trim, 190),
                          pack(RGB(240, 240, 244), 256), pack(RGB(30, 30, 38), 256) };
    for (int i = 0; i < 16; i++) clut[i] = i < 8 ? list[i] : 0;
    s->clut = SKIN_CLUT + n;
    gpu_clut(s->clut, clut);
}

void build_skins(void)
{
    for (int n = 0; n < 2 + KARTS; n++) {
        int kart = n < 2 ? players[n].kart : n - 2;
        const struct paint *p = n < 2 ? paint_of(n) : &liveries[kart][rival_livery].paint;
        u32 base = karts[kart].color;
        skins[n].body = p->body ? colors[p->body].rgb : base;
        skins[n].trim = colors[p->trim ? p->trim : 12].rgb;
        skins[n].helmet = p->helmet ? colors[p->helmet].rgb : skins[n].body;
        skins[n].rims = colors[p->rims ? p->rims : 13].rgb;
        skins[n].pattern = PATTERN_PLAIN + p->pattern + (p->pattern == P_OWN ? kart : 0);
        skins[n].kart = kart;
        skins[n].number = p->number;
        load(n);
    }
}

const struct skin *skin_of(int id)
{
    return id < humans ? &skins[id] : &skins[2 + rivals[id - humans].kart];
}
