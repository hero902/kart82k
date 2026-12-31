#pragma once
#include "art.h"
#include "gte.h"

#define SEGS     256
#define HALF     (SEGS / 2)
#define STEP     200
#define ROAD     300
#define KERB     326
#define WALL     620
#define VERGE    900
#define TRACKS   9
#define CUPS     3
#define KARTS    6
#define RIVALS   5
#define RACERS   (RIVALS + 2)
#define BOXES    12
#define PADS     4
#define OILS     10
#define ROCKETS  3
#define TOTAL(l) ((l) * SEGS << 8)

enum { NONE, TURBO, SHIELD, OIL, ROCKET, ZAP, TRIPLE };
enum { DAY, NIGHT, SNOWY, DESERT };
enum { SMOKE, DUST, SPARK, FIRE };

enum { ACT_GAS, ACT_BRAKE, ACT_SLIDE, ACT_ITEM, ACT_CAMERA, ACT_RESPAWN, ACT_UP, ACT_DOWN, ACTIONS };
enum { STICK_LEFT, STICK_RIGHT, STICK_OFF };
enum { P_PLAIN, P_STRIPES, P_SPLIT, P_CHECKER, P_FLAMES, P_CAMO, P_TIGER, P_STARS, P_RACING, P_CARBON, P_OWN, PATTERNS };
#define COLORS 18
#define LIVERIES 4
#define CUSTOM LIVERIES

struct controls { u8 button[ACTIONS], deadzone, sense, smooth, stick, pedals; };
struct paint { u8 body, trim, helmet, rims, pattern, number; };
enum { T_GEARS, T_TYRES, T_WING, T_BRAKES, T_STEER, TUNES };
struct setup { u8 music, sound, rumble, mph, map, weather, opponents, powerups, view[2]; };
struct skin { u32 body, trim, helmet, rims; int pattern, number, clut, kart; };

struct vec { int x, y, z; };
struct point { struct vec v; u32 p; int code; };

struct player {
    int pos_x, pos_z, vel_x, vel_z, speed, heading, steer, seg, along, lateral;
    int y, vy, air, slope;
    int lap, lap_time, total_time, best, halfway, done, place;
    int item, charges, boost, shield, spin, drift, slide, draft;
    int stuck, wrong, notice, bump, banner, warned, zapped, revving;
    int gear, rpm, wheel, kart, view, skidding;
    int cam_heading, cam_tilt, cam_y, shake, fall;
};

struct rival { int s, lane, speed, spin, wait, boost, done, kart, skill, wheel, goal; };
struct rocket { int s, lane, life, target, owner; };
struct oil { struct vec at; int seg; };

extern const char *const track_names[TRACKS];
extern const u8 themes[TRACKS];
extern const struct kart_info { const char *name; int top, accel, grip; u32 color; } karts[KARTS];
extern struct vec center[SEGS];
extern short right_x[SEGS], right_z[SEGS], seg_heading[SEGS];
extern int track, theme, pad_seg[PADS], pad_lane[PADS];
extern struct vec camera;
extern int cam_sin, cam_cos, horizon, focal, near_plane;

int root(int n);
int limit_to(int v, int range);
int angle_diff(int a, int b);
void build_track(int number);
int bend_at(int seg);
struct vec side(int seg, int offset, int lift);
struct vec track_pos(int s, int lane);

void view_load(void);
void transform(struct vec world, struct point *out);
struct vec to_view(struct vec world);
u32 lit(u32 color, int light);
u32 mix(u32 a, u32 b, int amount);
void draw_ground(int seg, int far);
void draw_scenery(int seg, int slot, int ticks);
void draw_backdrop(int heading, int ticks, int height);
void draw_weather(int ticks, int fall, int speed, int height);
void draw_shadow(struct vec at, int size);
void draw_oil(struct vec at);
void draw_boost_pads(int seg, int ticks);
void clip_to_crest(int slot, struct vec at);
void draw_item_box(struct vec at, int angle, int ticks);
void draw_rocket(struct vec at, int angle, int ticks);
void draw_skids(void);
void add_skid(struct vec left, struct vec right, int start);
void reset_effects(void);
void emit(struct vec at, struct vec speed, int kind, int life);
void update_particles(void);
void draw_particles(void);
void draw_kart(struct vec at, int angle, int slope, const struct skin *skin, int turn, int wheel, int detail);

extern const struct color { const char *name; u32 rgb; } colors[COLORS];
extern struct skin skins[2 + KARTS];
extern struct skin ghost_skin;
extern u8 livery[2];
extern int rival_livery;
void build_skins(void);
const struct paint *paint_of(int who);
const char *livery_name(int who);
const struct skin *skin_of(int id);

extern struct player players[2], *me;
extern struct rival rivals[RIVALS];
extern struct rocket rockets[ROCKETS];
extern struct oil oils[OILS];
extern int humans, rival_count, laps, level, manual, assist, mode, cup;
extern struct setup setup;
extern struct controls controls[2];
extern struct paint paint[2];
extern signed char tune[2][TUNES];
extern int countdown, race_time, box_wait[BOXES], order[RACERS], new_record;
extern int ghost_ready, ghost_time;

#define TRIAL (mode == 2)
extern int showing;
extern u8 pal, fast;
#define ITEMS (!showing && !TRIAL && (setup.powerups || mode == 1))

u16 translate(int who, u16 raw);
int steering(int who);
int pedals(int who);

int top_speed(int who);
int pull_of(int who);
int grip_of(int who);
void reset_race(void);
void update_race(void);
int race_over(void);
int racers(void);
int progress(int id);
struct vec box_pos(int box);
struct vec racer_pos(int id);
int ghost_pose(struct vec *at, int *heading);
void respawn(void);

struct records {
    u32 magic;
    int count, best[TRACKS];
    u8 trophy[CUPS], level, manual, assist, music, rumble;
    u32 old_sum;
    struct setup setup;
    struct controls controls[2];
    struct paint paint[2];
    u8 karts[2], liveries[2];
    signed char tune[2][TUNES];
    u8 layout, sharp, fast;
};
extern struct records records;
extern int save_state;
void load_records(void);
void save_records(void);
void default_controls(int who);

#define WHITE  RGB(128, 128, 128)
#define YELLOW RGB(128, 112, 52)
#define SOFT   RGB(84, 90, 112)
#define RED    RGB(134, 40, 28)
#define GREEN  RGB(50, 134, 64)

void draw_view(struct player *p, int top, int height, int steps, int ticks);
void draw_hud(int ticks);
void draw_map(int cx, int cy, int size, int dots, int live);
void frame_panel(int x, int y, int w, int h);
void showroom(int ticks, int only, int aside);
void gauge(int x, int y, int w, int value, int low, int high);
const char *digits(int value);
const char *clock_text(int frames);
const char *ordinal(int n);
