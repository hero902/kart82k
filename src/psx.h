#pragma once

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

#define R8(a)  (*(volatile u8 *)(a))
#define R16(a) (*(volatile u16 *)(a))
#define R32(a) (*(volatile u32 *)(a))

#ifdef WEB
extern u32 web_ignored;
#define I_MASK web_ignored
#define DPCR   web_ignored
#else
#define I_STAT R32(0xbf801070)
#define I_MASK R32(0xbf801074)
#define DPCR   R32(0xbf8010f0)
#endif

#define RGB(r, g, b) ((u32)(r) | ((u32)(g) << 8) | ((u32)(b) << 16))
#define XY(x, y) (((u32)((y) & 0xffff) << 16) | ((x) & 0xffff))

#define SCREEN_W 320
#define SCREEN_H 240

enum {
    PAD_SELECT = 0x0001, PAD_START = 0x0008, PAD_UP = 0x0010, PAD_RIGHT = 0x0020, PAD_DOWN = 0x0040, PAD_LEFT = 0x0080,
    PAD_L2 = 0x0100, PAD_R2 = 0x0200, PAD_L1 = 0x0400, PAD_R1 = 0x0800,
    PAD_TRIANGLE = 0x1000, PAD_CIRCLE = 0x2000, PAD_CROSS = 0x4000, PAD_SQUARE = 0x8000
};

enum { SMALL, MEDIUM, BIG };
enum { MIX, ADD, SUBTRACT };

void gpu_init(void);
void gpu_frame_begin(void);
void gpu_frame_end(void);
void gpu_view(int y, int h);
void gpu_clip(int bottom);
void gpu_low_latency(int on);
int gpu_elapsed(void);
void gpu_stats(int *fps, int *cpu, int *gpu);

extern u8 sharp;
void gfx_dither(int on);
void gfx_soften(void);
int console_is_pal(void);
void gpu_rate(int hz);
void gfx_blend(int mode);
void gfx_translucent(int on);
void gfx_quad(u32 a, u32 b, u32 c, u32 d, u32 color);
void gfx_tri(u32 a, u32 b, u32 c, u32 color);
void gfx_quad_shaded(u32 a, u32 ca, u32 b, u32 cb, u32 c, u32 cc, u32 d, u32 cd);
void gfx_tri_shaded(u32 a, u32 ca, u32 b, u32 cb, u32 c, u32 cc);
void gfx_tex_quad(int id, u32 a, int ua, int va, u32 b, int ub, int vb, u32 c, int uc, int vc, u32 d, int ud, int vd, u32 tint);
void gfx_tex_tri(int id, u32 a, int ua, int va, u32 b, int ub, int vb, u32 c, int uc, int vc, u32 tint);
void gfx_use_clut(int n);
void gpu_clut(int n, const u16 *colors);
void gfx_digit_quad(int digit, u32 a, u32 b, u32 c, u32 d, u32 tint);
void gfx_sprite(int id, int x, int y, int w, int h, u32 tint);
void gfx_puff(int id, int x, int y, int radius, u32 tint, int mode);
void gfx_rect(int x, int y, int w, int h, u32 color);
void gfx_blend_rect(int x, int y, int w, int h, u32 color, int mode);
void gfx_gradient(int x, int y, int w, int h, u32 top, u32 bottom);
void gfx_glow(int x, int y, int radius, u32 color);
void gfx_shadow(int x, int y, int rx, int ry);
int gfx_tex_w(int id);
int gfx_tex_h(int id);
int text_width(const char *str, int size);
void text(int x, int y, const char *str, int size, u32 color);
void text_center(int x, int y, const char *str, int size, u32 color);
void text_right(int x, int y, const char *str, int size, u32 color);

struct pad { u16 held, pressed; int left_x, left_y, present, right_x, right_y; };
extern struct pad pads[2];
void pad_init(void);
void pad_poll(void);
void pad_rumble(int port, int frames, int strength);
void pad_rumble_stop(void);
int card_frame(int frame, u8 *data, int write);

enum sfx {
    SFX_MOVE, SFX_OK, SFX_PICKUP, SFX_BOOST, SFX_CRASH, SFX_THUD, SFX_LAP, SFX_COUNT, SFX_GO,
    SFX_ROCKET, SFX_ZAP, SFX_WARN, SFX_SHIELD, SFX_OIL, SFX_WIN, SFX_LAND, SFX_COUNT_ALL
};
void snd_init(void);
void snd_play(int id);
void snd_song(int song);
void snd_update(void);
void snd_volume(int music, int effects);
void snd_engine(int slot, int pitch, int left, int right);
void snd_skid(int level, int pitch);

int isin(int a);
int icos(int a);
u32 random(void);
