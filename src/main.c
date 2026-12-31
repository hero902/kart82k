#include "game.h"

enum { TITLE, MAIN, KARTSEL, TRACKSEL, CUPSEL, OPTIONS, CREDITS, RACE, PAUSE, RESULTS, STANDINGS, CHAMPION, PAINT, RACE_SETUP, SCREEN_SETUP, CONTROLS, BUTTONS, TUNING };
enum { QUICK, GRAND_PRIX, TIME_TRIAL, DUEL };

static int state, cursor, ticks, fade, demo, gp_race, points[RACERS], pause_row, main_row, meter, who, waiting, changed;
struct paint paint[2];
static const u8 lap_choices[6] = { 1, 2, 3, 5, 7, 10 };
static const u8 score_table[RACERS] = { 10, 7, 5, 3, 2, 1, 0 };
static const char *const mode_steps[4] = { "QUICK RACE - STEP ", "GRAND PRIX - STEP ", "TIME TRIAL - STEP ", "TWO PLAYERS - STEP " };
static const char *const cup_names[CUPS] = { "ROOKIE CUP", "PRO CUP", "MASTER CUP" };
static const char *const rival_names[RIVALS] = { "MAX", "LIA", "BOB", "ZOE", "KAI" };

#ifdef WEB
#include "../web/demo.h"
#else
#define OPEN_TRACKS TRACKS
#define KART_KEYS   CROSS_ "NEXT  " SQUARE_ "PAINT  R1 TUNING  " TRIANGLE_ "BACK"
#define TITLE_LINE  "9 TRACKS   3 CUPS   2 PLAYERS"
#define TITLE_KEY   "PRESS START"
#define CREDIT_1    "RUNS ON NTSC AND PAL"
#define CREDIT_2    "BOOTED BY FREEPSXBOOT"
#define ABOUT_OPTIONS "RULES - SOUND - CONTROLS"
#define ABOUT_SCREEN  "VOLUME - RUMBLE - MINIMAP"
#define FRAMES_DUE  1
#define RESUMED     0
#define ONE_FRAME   0
#define hidden(row)           0
#define slot(row)             (row)
#define icon_width(kind)      14
#define key_icon(x, y, kind)  0
#endif

static void go(int next, int sound)
{
    state = next;
    cursor = next == MAIN ? main_row : 0;
    fade = 14;
    if (sound >= 0) snd_play(sound);
}

int showing;
u8 pal, fast;

static void show_track(int number)
{
    showing = 1;
    build_track(number);
    rival_count = 0;
    reset_race();
    countdown = 0;
    demo = 256;
    ghost_ready = 0;
}

static void keep_record(void)
{
    if (new_record < 2) return;
    save_records();
    new_record = 1;
}

static void start_race(void)
{
    keep_record();
    showing = 0;
    if (mode != GRAND_PRIX || !gp_race) rival_livery = random() % LIVERIES;
    build_skins();
    humans = mode == DUEL ? 2 : 1;
    rival_count = mode == GRAND_PRIX ? RIVALS : mode == DUEL && setup.opponents > 3 ? 3 : setup.opponents;
    reset_race();
    gpu_low_latency(1);
    state = RACE;
    fade = 14;
}

static void to_menu(void)
{
    keep_record();
    humans = 1;
    show_track(track);
    go(MAIN, SFX_OK);
}

static void change_laps(int by)
{
    int i = 0;
    while (i < 5 && lap_choices[i] != laps) i++;
    laps = lap_choices[(i + by + 6) % 6];
    snd_play(SFX_MOVE);
}

static void next_gp_race(void)
{
    build_track(cup * 3 + gp_race);
    start_race();
}

static void award(void)
{
    for (int n = 0; n < racers(); n++) points[order[n]] += score_table[n];
}

static int gp_place(int id)
{
    int n = 1;
    for (int i = 0; i < racers(); i++)
        if (points[i] > points[id] || (points[i] == points[id] && i < id)) n++;
    return n;
}

static void finish_cup(void)
{
    int n = gp_place(0);
    if (n <= 3 && (!records.trophy[cup] || n < records.trophy[cup])) records.trophy[cup] = n;
    save_records();
    go(CHAMPION, SFX_WIN);
}

static void turn(u8 *value, int by, int low, int high, int wrap)
{
    int v = *value + by;
    if (v > high) v = wrap ? low : high;
    if (v < low) v = wrap ? high : low;
    if (v != *value) changed = 1;
    *value = v;
}

static void save_changes(void)
{
    if (changed) save_records();
    changed = 0;
}

static void paint_input(int step, int move, int ok, int back)
{
    struct paint *p = &paint[who];

    step = !!(pads[who].pressed & PAD_RIGHT) - !!(pads[who].pressed & PAD_LEFT);
    move = !!(pads[who].pressed & PAD_DOWN) - !!(pads[who].pressed & PAD_UP);
    if (move) {
        cursor = (cursor + move + 8) & 7;
        snd_play(SFX_MOVE);
    }
    if (ok && cursor < 6) step = 1;
    if ((step && cursor < 6) || (ok && cursor == 6)) {
        *p = *paint_of(who);
        livery[who] = CUSTOM;
    }
    if (step) {
        if (cursor == 0) turn(&p->pattern, step, 0, PATTERNS - 1, 1);
        if (cursor == 1) turn(&p->body, step, 0, COLORS - 1, 1);
        if (cursor == 2) turn(&p->trim, step, 1, COLORS - 1, 1);
        if (cursor == 3) turn(&p->helmet, step, 0, COLORS - 1, 1);
        if (cursor == 4) turn(&p->rims, step, 1, COLORS - 1, 1);
        if (cursor == 5) turn(&p->number, step, 0, 99, 1);
        snd_play(SFX_MOVE);
    }
    if (ok && cursor == 6) {
        *p = (struct paint){ 1 + random() % (COLORS - 1), 1 + random() % (COLORS - 1), 1 + random() % (COLORS - 1),
                             1 + random() % (COLORS - 1), random() % PATTERNS, 1 + random() % 99 };
        changed = 1;
        snd_play(SFX_PICKUP);
    }
    if (step || ok) build_skins();
    if (back || (ok && cursor == 7)) {
        save_changes();
        go(KARTSEL, SFX_OK);
    }
}

static void tuning_input(int ok, int back)
{
    int step = !!(pads[who].pressed & PAD_RIGHT) - !!(pads[who].pressed & PAD_LEFT);
    int move = !!(pads[who].pressed & PAD_DOWN) - !!(pads[who].pressed & PAD_UP);

    if (move) {
        cursor = (cursor + move + TUNES + 2) % (TUNES + 2);
        snd_play(SFX_MOVE);
    }
    if (step && cursor < TUNES) {
        tune[who][cursor] = limit_to(tune[who][cursor] + step, 3);
        changed = 1;
        snd_play(SFX_MOVE);
    }
    if (ok && cursor == TUNES) {
        for (int i = 0; i < TUNES; i++) tune[who][i] = 0;
        changed = 1;
        snd_play(SFX_PICKUP);
    }
    if (back || (ok && cursor == TUNES + 1)) {
        save_changes();
        go(KARTSEL, SFX_OK);
    }
}

static int settings_rows(void)
{
    static const u8 rows[5] = { 5, 6, 9, 8, ACTIONS + 2 };
    return state == OPTIONS ? rows[0] : rows[state - RACE_SETUP + 1];
}

static void leave_settings(void)
{
    if (state == OPTIONS) {
        save_changes();
        go(MAIN, SFX_OK);
    } else if (state == BUTTONS) {
        go(CONTROLS, SFX_OK);
        cursor = 5;
    } else {
        int from = state == RACE_SETUP ? 0 : state == SCREEN_SETUP ? 1 : 2 + who;
        go(OPTIONS, SFX_OK);
        cursor = from;
    }
}

static void assign_button(void)
{
    struct controls *c = &controls[who];
    u16 now = pads[pads[who].present ? who : 0].pressed;

    if ((pads[0].pressed | pads[1].pressed) & PAD_START) {
        waiting = 0;
        snd_play(SFX_MOVE);
        return;
    }
    now &= ~(PAD_LEFT | PAD_RIGHT);
    if (!now) return;
    int bit = 0;
    while (!(now >> bit & 1)) bit++;
    for (int i = 0; i < ACTIONS; i++)
        if (c->button[i] == bit) c->button[i] = c->button[cursor];
    c->button[cursor] = bit;
    waiting = 0;
    changed = 1;
    snd_play(SFX_PICKUP);
}

static void settings_input(int step, int move, int ok, int back)
{
    struct controls *c = &controls[who];
    int rows = settings_rows();

    if (waiting) {
        assign_button();
        return;
    }
    if (back || (ok && cursor == rows - 1)) {
        leave_settings();
        return;
    }
    if (move) {
        do cursor = (cursor + move + rows) % rows;
        while (hidden(cursor));
        snd_play(SFX_MOVE);
    }
    if (state == OPTIONS) {
        if (!ok) return;
        if (cursor >= 2) who = cursor - 2;
        go(cursor == 0 ? RACE_SETUP : cursor == 1 ? SCREEN_SETUP : CONTROLS, SFX_OK);
        return;
    }
    if (state == BUTTONS) {
        if (ok && cursor < ACTIONS) waiting = 1;
        else if (ok) {
            struct controls keep = *c;
            default_controls(who);
            for (int i = 0; i < ACTIONS; i++) keep.button[i] = c->button[i];
            *c = keep;
            changed = 1;
        }
        if (ok) snd_play(SFX_OK);
        return;
    }
    if (state == CONTROLS && ok && cursor == 5) {
        go(BUTTONS, SFX_OK);
        return;
    }
    if (state == CONTROLS && ok && cursor == 6) {
        default_controls(who);
        changed = 1;
        snd_play(SFX_PICKUP);
        return;
    }
    if (!step || cursor >= (state == CONTROLS ? 5 : rows - 1)) return;
    if (state == RACE_SETUP) {
        if (cursor == 0) level = (level + step + 4) & 3;
        if (cursor == 1) turn(&setup.opponents, step, 0, RIVALS, 1);
        if (cursor == 2) setup.powerups = !setup.powerups;
        if (cursor == 3) manual = !manual;
        if (cursor == 4) assist = !assist;
    } else if (state == SCREEN_SETUP) {
        if (cursor == 0) turn(&setup.music, step, 0, 10, 0);
        if (cursor == 1) turn(&setup.sound, step, 0, 10, 0);
        if (cursor == 2) {
            turn(&setup.rumble, step, 0, 3, 0);
            if (setup.rumble) pad_rumble(0, 14, 85 * setup.rumble);
        }
        if (cursor == 3) setup.mph = !setup.mph;
        if (cursor == 4) setup.map = !setup.map;
        if (cursor == 5) setup.weather = !setup.weather;
        if (cursor == 6) sharp = !sharp;
        if (cursor == 7 && pal) {
            fast = !fast;
            gpu_rate(fast ? 60 : 50);
        }
        snd_volume(setup.music, setup.sound);
    } else {
        if (cursor == 0) turn(&c->deadzone, step * 5, 0, 50, 0);
        if (cursor == 1) turn(&c->sense, step * 10, 50, 200, 0);
        if (cursor == 2) c->smooth = !c->smooth;
        if (cursor == 3) turn(&c->stick, step, 0, 2, 1);
        if (cursor == 4) c->pedals = !c->pedals;
    }
    changed = 1;
    snd_play(SFX_MOVE);
}

static void menu(void)
{
    u16 pressed = pads[0].pressed | (state == KARTSEL && mode == DUEL ? pads[1].pressed & (PAD_TRIANGLE | PAD_CIRCLE) : pads[1].pressed);
    int step = !!(pressed & PAD_RIGHT) - !!(pressed & PAD_LEFT);
    int move = !!(pressed & PAD_DOWN) - !!(pressed & PAD_UP);
    int ok = pressed & (PAD_CROSS | PAD_START), back = pressed & (PAD_TRIANGLE | PAD_CIRCLE);

    switch (state) {
    case TITLE:
        if (ok) go(MAIN, SFX_OK);
        break;
    case MAIN:
        if (move) {
            do main_row = cursor = (cursor + move + 6) % 6;
            while (hidden(cursor));
            snd_play(SFX_MOVE);
        }
        if (ok && cursor < 4) {
            mode = cursor;
            humans = mode == DUEL ? 2 : 1;
            go(KARTSEL, SFX_OK);
        } else if (ok) go(cursor == 4 ? OPTIONS : CREDITS, SFX_OK);
        else if (back) go(TITLE, SFX_MOVE);
        break;
    case KARTSEL:
        for (int i = 0; i < humans; i++) {
            int by = !!(pads[i].pressed & PAD_RIGHT) - !!(pads[i].pressed & PAD_LEFT);
            int style = !!(pads[i].pressed & PAD_DOWN) - !!(pads[i].pressed & PAD_UP);
            if (!by && !style) continue;
            players[i].kart = (players[i].kart + by + KARTS) % KARTS;
            livery[i] = (livery[i] + style + LIVERIES + 1) % (LIVERIES + 1);
            changed = 1;
            build_skins();
            snd_play(SFX_MOVE);
        }
        for (int i = 0; i < humans; i++)
            if (pads[i].pressed & (PAD_SQUARE | PAD_R1)) {
                who = i;
                go(pads[i].pressed & PAD_SQUARE ? PAINT : TUNING, SFX_OK);
                return;
            }
        if (ok || back) save_changes();
        if (ok) {
            humans = 1;
            if (mode == GRAND_PRIX) show_track(cup * 3);
            go(mode == GRAND_PRIX ? CUPSEL : TRACKSEL, SFX_OK);
        } else if (back) {
            humans = 1;
            go(MAIN, SFX_MOVE);
        }
        break;
    case TRACKSEL:
        if (step) {
            show_track((track + step + OPEN_TRACKS) % OPEN_TRACKS);
            snd_play(SFX_MOVE);
        }
        if (move) change_laps(-move);
        if (ok) {
            snd_play(SFX_OK);
            start_race();
        } else if (back) {
            humans = mode == DUEL ? 2 : 1;
            go(KARTSEL, SFX_MOVE);
        }
        break;
    case CUPSEL:
        if (step) {
            cup = (cup + step + CUPS) % CUPS;
            show_track(cup * 3);
            snd_play(SFX_MOVE);
        }
        if (move) change_laps(-move);
        if (ok) {
            gp_race = 0;
            for (int i = 0; i < RACERS; i++) points[i] = 0;
            snd_play(SFX_OK);
            next_gp_race();
        } else if (back) go(KARTSEL, SFX_MOVE);
        break;
    case PAINT:
        paint_input(step, move, ok, back);
        break;
    case TUNING:
        tuning_input(ok, back);
        break;
    case OPTIONS:
    case RACE_SETUP:
    case SCREEN_SETUP:
    case CONTROLS:
    case BUTTONS:
        settings_input(step, move, ok, back);
        break;
    case STANDINGS:
        if (back) {
            to_menu();
            break;
        }
        if (!ok) break;
        if (++gp_race < 3) next_gp_race();
        else finish_cup();
        break;
    case CHAMPION:
        if (ok || back) to_menu();
        break;
    default:
        if (ok || back) go(MAIN, SFX_MOVE);
    }
}

static void race_input(void)
{
    u16 any = pads[0].pressed | pads[1].pressed;

    if (state == RACE) {
        for (int i = 0; i < humans; i++)
            if (translate(i, pads[i].pressed) & PAD_TRIANGLE) players[i].view = setup.view[i] = (setup.view[i] + 1) % 3;
        if (any & PAD_START) {
            state = PAUSE;
            pause_row = 0;
            pad_rumble_stop();
        }
    } else if (state == PAUSE) {
        int move = !!(any & PAD_DOWN) - !!(any & PAD_UP);
        if (move) {
            pause_row = (pause_row + move + 3) % 3;
            snd_play(SFX_MOVE);
        }
        if (any & (PAD_START | PAD_TRIANGLE)) state = RACE;
        else if (any & PAD_CROSS) {
            if (pause_row == 0) state = RACE;
            else if (pause_row == 1) start_race();
            else to_menu();
        }
    } else if (state == RESULTS) {
        if (mode == GRAND_PRIX) {
            if (any & (PAD_CROSS | PAD_START)) go(STANDINGS, SFX_OK);
            else if (any & PAD_TRIANGLE) to_menu();
        } else if (any & (PAD_CROSS | PAD_START)) start_race();
        else if (any & PAD_TRIANGLE) to_menu();
    }
}

static void attract(void)
{
    struct player *p = &players[0];
    demo += 26;
    int seg = (demo >> 8) & (SEGS - 1);
    struct vec at = track_pos(demo & (TOTAL(1) - 1), 0);
    p->seg = seg;
    p->along = (demo & 255) * STEP / 256;
    p->pos_x = at.x << 8;
    p->pos_z = at.z << 8;
    p->y = at.y << 8;
    p->heading = seg_heading[seg] + (angle_diff(seg_heading[(seg + 1) & (SEGS - 1)], seg_heading[seg]) * (demo & 255) >> 8);
    p->slope = (center[(seg + 1) & (SEGS - 1)].y - center[seg].y) * 4096 / STEP;
    p->wheel = ticks * 90;
    p->speed = 26 << 8;
    p->view = 0;
}

static void sounds(void)
{
    static const u8 theme_song[4] = { 1, 2, 3, 4 };
    int racing = state == RACE || state == RESULTS;

    snd_song(!setup.music || state == PAUSE || (state == RACE && countdown > 20) ? -1 : racing ? theme_song[theme] : 0);
    for (int i = 0; i < 2; i++) {
        int pitch = 0, left = 0, right = 0;
        if (racing && i < humans) {
            int volume = state == RACE ? 0x0b00 : 0x0500;
            pitch = 760 + (players[i].rpm - 1000) * 21 / 64;
            left = right = humans == 2 ? volume * 2 / 3 : volume;
        } else if (racing && !TRIAL && countdown <= 20) {
            int near = 0x7fffffff;
            for (int r = 0; r < rival_count; r++) {
                int gap = rivals[r].s - progress(0), distance = gap < 0 ? -gap : gap;
                if (distance > near) continue;
                near = distance;
                int volume = distance < 2200 ? (2200 - distance) * 5 / 4 : 0, across = limit_to(rivals[r].lane - players[0].lateral, 300);
                pitch = 900 + rivals[r].speed / 6;
                left = volume * (300 - across) / 600;
                right = volume * (300 + across) / 600;
            }
        }
        snd_engine(i, pitch, left, right);
    }
    int skid = 0;
    for (int i = 0; i < humans; i++)
        if (state == RACE && players[i].skidding) skid = 0x0c00;
    snd_skid(skid, 1150 + (ticks & 7) * 12);
}

#define CROSS_ "\1"
#define SQUARE_ "\2"
#define TRIANGLE_ "\3"
#define SIDES_ "\4"
#define UPDOWN_ "\5"
#define CIRCLE_ "\6"

static void icon(int x, int y, int kind)
{
    static const u8 round[9][2] = { { 3, 4 }, { 1, 2 }, { 0, 2 }, { 0, 2 }, { 0, 2 }, { 0, 2 }, { 0, 2 }, { 1, 2 }, { 3, 4 } };
    for (int i = 0; i < 9; i++) {
        if (kind == 1) {
            gfx_rect(x + i, y + i, 2, 1, RGB(130, 170, 255));
            gfx_rect(x + 8 - i, y + i, 2, 1, RGB(130, 170, 255));
        } else if (kind == 2) {
            gfx_rect(x, y + i, i && i < 8 ? 2 : 10, 1, RGB(255, 140, 200));
            gfx_rect(x + 8, y + i, 2, 1, RGB(255, 140, 200));
        } else if (kind == 3) {
            gfx_rect(x + 4 - i / 2, y + i, i == 8 ? 10 : 2, 1, RGB(90, 230, 170));
            gfx_rect(x + 4 + i / 2, y + i, 2, 1, RGB(90, 230, 170));
        } else if (kind == 6) {
            gfx_rect(x + round[i][0], y + i, round[i][1], 1, RGB(255, 90, 90));
            gfx_rect(x + 10 - round[i][0] - round[i][1], y + i, round[i][1], 1, RGB(255, 90, 90));
        }
    }
    for (int i = 0; i < 4 && (kind == 4 || kind == 5); i++) {
        if (kind == 4) {
            gfx_rect(x + i, y + 4 - i, 1, i * 2 + 1, RGB(255, 204, 60));
            gfx_rect(x + 9 - i, y + 4 - i, 1, i * 2 + 1, RGB(255, 204, 60));
        } else {
            gfx_rect(x + 4 - i, y + i, i * 2 + 2, 1, RGB(255, 204, 60));
            gfx_rect(x + 4 - i, y + 9 - i, i * 2 + 2, 1, RGB(255, 204, 60));
        }
    }
}

static int legend(int x, int y, const char *str, u32 color)
{
    char word[40];
    int from = x;
    while (*str) {
        if (*str < 7) {
            if (color && !key_icon(x, y, *str)) icon(x, y, *str);
            x += icon_width(*str);
            str++;
            continue;
        }
        int n = 0;
        while (*str >= 7 && n < 39) word[n++] = *str++;
        word[n] = 0;
        if (color) text(x, y, word, SMALL, color);
        x += text_width(word, SMALL);
    }
    return x - from;
}

static void legend_center(int y, const char *str, u32 color)
{
    legend(160 - legend(0, 0, str, 0) / 2, y, str, color);
}

static const char *counted(const char *str, int value, int of)
{
    static char out[40];
    int n = 0;
    while (*str) out[n++] = *str++;
    for (const char *d = digits(value); *d;) out[n++] = *d++;
    out[n++] = '/';
    for (const char *d = digits(of); *d;) out[n++] = *d++;
    out[n] = 0;
    return out;
}

static void heading_bar(const char *above, const char *title, const char *help, const char *keys)
{
    int top = help ? 186 : 206;
    gfx_gradient(0, 12, SCREEN_W, 32, RGB(44, 56, 150), RGB(14, 18, 56));
    gfx_gradient(0, 44, SCREEN_W, 3, RGB(255, 214, 60), RGB(226, 84, 30));
    if (above) text_center(160, 14, above, SMALL, RGB(150, 166, 220));
    text_center(160, above ? 27 : 18, title, above ? MEDIUM : BIG, YELLOW);
    for (int i = 0; i < 2; i++) gfx_blend_rect(0, top, SCREEN_W, 226 - top, RGB(4, 6, 20), MIX);
    if (help) legend_center(191, help, RGB(255, 214, 120));
    legend_center(210, keys, WHITE);
}

static void dim(void)
{
    gfx_blend_rect(0, 47, SCREEN_W, 193, RGB(6, 8, 28), MIX);
}

static void row(int y, const char *label, const char *value, int selected)
{
    if (selected) {
        int glow = 170 + (isin(ticks * 90) >> 6);
        gfx_gradient(46, y - 3, 228, 19, RGB(glow, 78, 34), RGB(112, 24, 18));
    }
    text(58, y - 1, label, MEDIUM, selected ? YELLOW : WHITE);
    if (!value) return;
    text_center(217, y - 1, value, MEDIUM, selected ? WHITE : SOFT);
    if (selected) {
        text(155, y - 1, "<", MEDIUM, YELLOW);
        text(262, y - 1, ">", MEDIUM, YELLOW);
    }
}

static void arrows(int y, int right)
{
    int swing = isin(ticks * 60) >> 10;
    text(18 - swing, y, "<", BIG, YELLOW);
    text(right + swing, y, ">", BIG, YELLOW);
}

static void stat(int y, const char *label, int value)
{
    text(20, y, label, SMALL, SOFT);
    for (int i = 0; i < 10; i++)
        gfx_rect(72 + i * 11, y + 1, 9, 8, i < value ? RGB(250, 190 - i * 12, 44) : RGB(44, 46, 66));
}

static void fact(int y, const char *label, const char *value, u32 color)
{
    text(172, y, label, SMALL, SOFT);
    text_right(300, y, value, SMALL, color);
}

static void draw_results(void)
{
    heading_bar(track_names[track], TRIAL ? "TIME TRIAL" : humans == 1 && players[0].place == 1 ? "YOU WIN!" : "RESULTS", 0,
                mode == GRAND_PRIX ? CROSS_ "STANDINGS   " TRIANGLE_ "MENU" : CROSS_ "RACE AGAIN   " TRIANGLE_ "MENU");
    frame_panel(50, 52, 220, 150);
    if (!TRIAL) {
        for (int n = 0; n < racers(); n++) {
            int id = order[n], y = 59 + n * (humans == 2 ? 18 : 17);
            if (id < humans) gfx_gradient(54, y - 2, 212, 16, id ? RGB(50, 110, 210) : RGB(210, 96, 32), id ? RGB(20, 44, 110) : RGB(112, 30, 18));
            text(62, y, digits(n + 1), SMALL, YELLOW);
            text(70, y, ordinal(n + 1), SMALL, YELLOW);
            gfx_rect(98, y + 2, 10, 8, skin_of(id)->body);
            text(116, y, id >= humans ? rival_names[id - humans] : humans == 1 ? "YOU" : id ? "PLAYER 2" : "PLAYER 1", SMALL, WHITE);
            int time = id < humans ? players[id].done : rivals[id - humans].done;
            text_right(258, y, time ? clock_text(time) : "-:--.--", SMALL, id < humans ? WHITE : SOFT);
        }
    } else {
        draw_map(160, 108, 84, 2, 0);
    }
    text(62, 166, "BEST LAP", SMALL, SOFT);
    int best = players[0].best;
    if (humans == 2 && players[1].best < best) best = players[1].best;
    text_right(258, 166, clock_text(best), SMALL, WHITE);
    text(62, 182, new_record ? "NEW RECORD!" : "TRACK RECORD", SMALL, new_record && (ticks & 16) ? GREEN : SOFT);
    text_right(258, 182, clock_text(records.best[track]), SMALL, YELLOW);
}

static void swatch(int x, int y, u32 color)
{
    gfx_rect(x, y, 12, 10, RGB(230, 232, 240));
    gfx_rect(x + 1, y + 1, 10, 8, color);
}

static void draw_paint(void)
{
    static const char *const labels[8] = { "PATTERN", "BODY", "TRIM", "HELMET", "RIMS", "NUMBER", "RANDOM", "DONE" };
    static const char *const patterns[P_OWN] = { "PLAIN", "STRIPES", "SPLIT", "CHECKER", "FLAMES", "CAMO", "TIGER", "STARS", "RACING", "CARBON" };
    static const char *const own[KARTS] = { "FOX TAIL", "LIGHTNING", "HONEYCOMB", "SUNSHINE", "FEATHERS", "PAW" };
    const struct paint *p = paint_of(who);
    const struct skin *s = &skins[who];
    const char *values[6] = { p->pattern == P_OWN ? own[players[who].kart] : patterns[p->pattern], colors[p->body].name, colors[p->trim].name, colors[p->helmet].name, colors[p->rims].name,
                              p->number ? digits(p->number) : "NONE" };
    const u32 shown[4] = { s->body, s->trim, s->helmet, s->rims };

    heading_bar(humans == 2 ? who ? "PLAYER 2" : "PLAYER 1" : karts[players[who].kart].name, "PAINT SHOP", 0,
                cursor < 6 ? SIDES_ "CHANGE   " TRIANGLE_ "BACK" : CROSS_ "SELECT   " TRIANGLE_ "BACK");
    frame_panel(12, 140, 296, 64);
    for (int i = 0; i < 8; i++) {
        int x = 18 + i / 4 * 146, y = 146 + (i & 3) * 14, on = i == cursor;
        if (on) gfx_gradient(x - 3, y - 2, 142, 14, RGB(210, 90, 34), RGB(112, 24, 18));
        text(x, y, labels[i], SMALL, on ? YELLOW : WHITE);
        if (i < 6) text(x + 62, y, values[i], SMALL, on ? WHITE : SOFT);
        if (i > 0 && i < 5) swatch(x + 122, y, shown[i - 1]);
    }
}

static void draw_tuning(void)
{
    static const char *const labels[TUNES + 2] = { "GEARS", "TYRES", "WING", "BRAKES", "STEERING", "RESET", "BACK" };
    static const char *const help[TUNES + 2] = { "< FAST START         TOP SPEED >", "< EASY SLIDES        MORE GRIP >", "< TOP SPEED      FAST CORNERS >",
                                                 "< SMOOTH        STRONG BRAKES >", "< CALM          SHARP TURNING >", "BACK TO THE STANDARD SETUP", "RETURN TO YOUR KART" };

    heading_bar(humans == 2 ? who ? "PLAYER 2" : "PLAYER 1" : karts[players[who].kart].name, "TUNING", help[cursor],
                cursor < TUNES ? SIDES_ "CHANGE   " TRIANGLE_ "BACK" : CROSS_ "SELECT   " TRIANGLE_ "BACK");
    frame_panel(12, 54, 176, 126);
    for (int i = 0; i < TUNES + 2; i++) {
        int y = 61 + i * 17, on = i == cursor;
        if (on) gfx_gradient(16, y - 3, 168, 16, RGB(210, 90, 34), RGB(112, 24, 18));
        text(22, y, labels[i], SMALL, on ? YELLOW : WHITE);
        if (i >= TUNES) continue;
        for (int k = -3; k <= 3; k++) {
            int at = tune[who][i], lit_ = at > 0 ? k > 0 && k <= at : k < 0 && k >= at;
            int tall = k ? 7 : 11;
            gfx_rect(136 + k * 13, y + 5 - tall / 2, 10, tall, !k ? RGB(220, 224, 236) : lit_ ? RGB(255, 190, 50) : RGB(58, 62, 90));
        }
    }
    frame_panel(196, 132, 112, 48);
    text(202, 138, "SPEED", SMALL, SOFT);
    gauge(250, 140, 52, top_speed(who), 34 << 8, 46 << 8);
    text(202, 152, "ACCEL", SMALL, SOFT);
    gauge(250, 154, 52, pull_of(who), 44, 122);
    text(202, 166, "GRIP", SMALL, SOFT);
    gauge(250, 168, 52, grip_of(who), 0, 240);
}

static const char *button_name(int bit)
{
    static const char *const names[16] = { "SELECT", "L3", "R3", "START", "UP", "RIGHT", "DOWN", "LEFT", "L2", "R2", "L1", "R1", TRIANGLE_, CIRCLE_, CROSS_, SQUARE_ };
    return names[bit & 15];
}

static const char *amount(int value)
{
    static char out[2][6];
    static int turn_;
    char *p = out[turn_ ^= 1];
    const char *d = digits(value);
    int n = 0;
    while (*d) p[n++] = *d++;
    p[n] = 0;
    return p;
}

static void stick_view(int x, int y)
{
    const struct controls *c = &controls[who];
    int raw = c->stick == STICK_RIGHT ? pads[who].right_x : pads[who].left_x, up = c->stick == STICK_RIGHT ? pads[who].right_y : pads[who].left_y;
    int dead = c->deadzone * 26 / 100;
    frame_panel(x, y, 68, 92);
    text_center(x + 34, y + 7, "TEST", SMALL, SOFT);
    gfx_rect(x + 7, y + 20, 54, 54, RGB(36, 40, 66));
    gfx_rect(x + 34 - dead, y + 47 - dead, dead * 2 + 1, dead * 2 + 1, RGB(120, 44, 40));
    gfx_rect(x + 34, y + 20, 1, 54, RGB(70, 76, 110));
    gfx_rect(x + 7, y + 47, 54, 1, RGB(70, 76, 110));
    gfx_rect(x + 32 + raw * 25 / 128, y + 45 - up * 25 / 128, 5, 5, RGB(255, 210, 60));
    int turn_by = steering(who) * 27 / 128;
    gfx_rect(x + 7, y + 79, 54, 7, RGB(36, 40, 66));
    gfx_rect(turn_by < 0 ? x + 34 + turn_by : x + 34, y + 79, turn_by < 0 ? -turn_by : turn_by, 7, RGB(80, 220, 120));
    gfx_rect(x + 34, y + 78, 1, 9, RGB(230, 232, 240));
}

static void draw_settings(void)
{
    static const char *const titles[5] = { "OPTIONS", "RACE RULES", "SOUND AND SCREEN", "STICK AND BUTTONS", "BUTTONS" };
    const char *const help[5][ACTIONS + 2] = {
        { "RIVALS - ITEMS - GEARBOX", ABOUT_SCREEN, "STICK AND BUTTONS OF PLAYER 1", "STICK AND BUTTONS OF PLAYER 2", "RETURN TO THE MAIN MENU" },
        { "HOW FAST THE RIVALS ARE", "HOW MANY KARTS RACE YOU", "POWER CRATES ON THE TRACK", "SHIFT GEARS YOURSELF OR NOT", "HELPS YOU STAY ON THE ROAD", "RETURN TO OPTIONS" },
        { "MUSIC VOLUME", "ENGINE AND EFFECTS VOLUME", "CONTROLLER VIBRATION", "KILOMETRES OR MILES", "SMALL TRACK MAP IN THE RACE", "RAIN AND SNOW", "SOFT IS FOR COMPOSITE - SHARP FOR RGB", pal ? "50 HZ SUITS EVERY EUROPEAN TV" : "SET BY YOUR CONSOLE", "RETURN TO OPTIONS" },
        { "RAISE IT IF THE KART DRIFTS ASIDE", "HOW FAR YOU MUST PUSH THE STICK", "SMOOTH IS CALMER NEAR THE MIDDLE", "WHICH STICK TURNS THE KART",
          "OTHER STICK IS GAS AND BRAKE", "CHOOSE WHAT EACH BUTTON DOES", "BACK TO THE STANDARD CONTROLS", "RETURN TO OPTIONS" },
        { 0 },
    };
    static const char *const levels[4] = { "EASY", "NORMAL", "HARD", "EXTREME" };
    static const char *const strength[4] = { "OFF", "LOW", "MEDIUM", "FULL" };
    static const char *const sticks[3] = { "LEFT", "RIGHT", "OFF" };
    static const char *const actions[ACTIONS + 1] = { "GAS", "BRAKE", "HANDBRAKE", "USE ITEM", "CAMERA", "RESPAWN", "GEAR UP", "GEAR DOWN", "RESET BUTTONS" };
    const struct controls *c = &controls[who];
    int page = state == OPTIONS ? 0 : state - RACE_SETUP + 1;
    const char *on = "ON", *off = "OFF";

    int change = page == 1 ? cursor < 5 : page == 2 ? cursor < 7 + pal : page == 3 && cursor < 5;
    heading_bar(!page ? 0 : page < 3 ? "OPTIONS" : who ? "OPTIONS - PLAYER 2" : "OPTIONS - PLAYER 1", titles[page],
                page < 4 ? help[page][cursor] : cursor < ACTIONS ? "PRESS " CROSS_ "THEN THE NEW BUTTON" : cursor == ACTIONS ? "BACK TO THE STANDARD BUTTONS" : "RETURN TO THE LAST PAGE",
                change ? SIDES_ "CHANGE   " TRIANGLE_ "BACK" : CROSS_ "SELECT   " TRIANGLE_ "BACK");
    if (page == 0) {
        static const char *const items[5] = { "RACE RULES", "SOUND AND SCREEN", "PLAYER 1 CONTROLS", "PLAYER 2 CONTROLS", "BACK" };
        frame_panel(40, 56, 240, 122);
        for (int i = 0; i < 5; i++)
            if (!hidden(i)) row(67 + slot(i) * 22, items[i], 0, i == cursor);
    } else if (page == 1) {
        frame_panel(40, 54, 240, 126);
        row(62, "LEVEL", levels[level], cursor == 0);
        row(82, "RIVALS", digits(setup.opponents), cursor == 1);
        row(102, "ITEMS", setup.powerups ? on : off, cursor == 2);
        row(122, "GEARBOX", manual ? "MANUAL" : "AUTO", cursor == 3);
        row(142, "ASSIST", assist ? on : off, cursor == 4);
        row(162, "BACK", 0, cursor == 5);
    } else if (page == 2) {
        frame_panel(40, 52, 240, 130);
        const char *values[8] = { 0, 0, strength[setup.rumble], setup.mph ? "MPH" : "KMH", setup.map ? on : off, setup.weather ? on : off, sharp ? "SHARP" : "SOFT", pal && !fast ? "50 HZ" : "60 HZ" };
        static const char *const labels[9] = { "MUSIC", "SOUND", "RUMBLE", "SPEED IN", "MINIMAP", "WEATHER", "PICTURE", "TV RATE", "BACK" };
        for (int i = 0; i < 9; i++) {
            if (hidden(i)) continue;
            int y = 57 + slot(i) * 14, on_ = i == cursor;
            if (on_) gfx_gradient(44, y - 2, 232, 14, RGB(210, 90, 34), RGB(112, 24, 18));
            text(52, y, labels[i], SMALL, on_ ? YELLOW : WHITE);
            if (i > 1 && i < 8) text_center(218, y, values[i], SMALL, on_ ? WHITE : SOFT);
            if (on_ && i > 1 && i < 7 + pal) {
                text(172, y, "<", SMALL, YELLOW);
                text(258, y, ">", SMALL, YELLOW);
            }
            if (i > 1) continue;
            int level_ = i ? setup.sound : setup.music;
            for (int k = 0; k < 10; k++) gfx_rect(170 + k * 10, y + 1, 8, 8, k < level_ ? RGB(250, 190 - k * 10, 44) : RGB(44, 46, 66));
        }
    } else if (page == 3) {
        static const char *const labels[8] = { "DEADZONE", "SENSITIVITY", "RESPONSE", "STEER STICK", "STICK PEDALS", "BUTTONS", "RESET ALL", "BACK" };
        const char *values[5] = { amount(c->deadzone), amount(c->sense), c->smooth ? "SMOOTH" : "LINEAR", sticks[c->stick], c->pedals ? on : off };
        frame_panel(14, 54, 216, 126);
        for (int i = 0; i < 8; i++) {
            int y = 61 + i * 15;
            if (i == cursor) gfx_gradient(18, y - 2, 208, 14, RGB(210, 90, 34), RGB(112, 24, 18));
            text(24, y, labels[i], SMALL, i == cursor ? YELLOW : WHITE);
            if (i < 5) text_center(188, y, values[i], SMALL, i == cursor ? WHITE : SOFT);
            if (i < 5 && i == cursor) {
                text(150, y, "<", SMALL, YELLOW);
                text(218, y, ">", SMALL, YELLOW);
            }
        }
        stick_view(238, 54);
        if (!pads[who].present) text_center(272, 154, "NO PAD", SMALL, RED);
    } else {
        frame_panel(40, 51, 240, 134);
        for (int i = 0; i < ACTIONS + 2; i++) {
            int y = 56 + i * 13;
            if (i == cursor) gfx_gradient(44, y - 1, 232, 13, RGB(210, 90, 34), RGB(112, 24, 18));
            text(52, y, i > ACTIONS ? "BACK" : actions[i], SMALL, i == cursor ? YELLOW : WHITE);
            if (i < ACTIONS) legend(180, y, button_name(c->button[i]), i == cursor ? WHITE : SOFT);
        }
        if (waiting) {
            frame_panel(56, 96, 208, 54);
            frame_panel(56, 96, 208, 54);
            text_center(160, 106, "PRESS A BUTTON", MEDIUM, YELLOW);
            text_center(160, 130, "START: CANCEL", SMALL, WHITE);
        }
    }
}

static void draw_menu(void)
{
    static const char *const items[6] = { "QUICK RACE", "GRAND PRIX", "TIME TRIAL", "TWO PLAYERS", "OPTIONS", "CREDITS" };
    static const char *const about[6] = { "ONE RACE ON ANY TRACK", "THREE RACES FOR A TROPHY", "BEAT YOUR BEST LAP AND GHOST", "SPLIT SCREEN - TWO CONTROLLERS",
                                          ABOUT_OPTIONS, "WHO MADE THIS GAME" };
    static const char *const grades[TRACKS] = { "EASY", "EASY", "MEDIUM", "MEDIUM", "EASY", "MEDIUM", "HARD", "EXPERT", "EXPERT" };

    if (state != TITLE && state != KARTSEL && state != PAINT && state != TUNING) dim();
    switch (state) {
    case TITLE:
        gfx_blend_rect(0, 22, SCREEN_W, 86, RGB(10, 10, 40), MIX);
        gfx_gradient(0, 20, SCREEN_W, 3, RGB(255, 214, 60), RGB(226, 84, 30));
        gfx_gradient(0, 107, SCREEN_W, 3, RGB(255, 214, 60), RGB(226, 84, 30));
        gfx_sprite(LOGO, 36, 26, gfx_tex_w(LOGO), gfx_tex_h(LOGO), WHITE);
        text_center(160, 90, TITLE_LINE, SMALL, WHITE);
        if (ticks & 32) text_center(160, 122, TITLE_KEY, BIG, WHITE);
        gfx_blend_rect(100, 206, 120, 19, RGB(4, 6, 20), MIX);
        text_center(160, 209, "BY M.A. 2026", SMALL, WHITE);
        break;
    case MAIN:
        heading_bar(0, "MAIN MENU", about[cursor], CROSS_ "SELECT   " TRIANGLE_ "BACK");
        frame_panel(40, 54, 240, 126);
        for (int i = 0; i < 6; i++)
            if (!hidden(i)) row(62 + slot(i) * 20, items[i], 0, i == cursor);
        break;
    case KARTSEL:
        heading_bar(counted(mode_steps[mode], 1, 2),
                    humans == 2 ? "CHOOSE KARTS" : "CHOOSE YOUR KART", 0, KART_KEYS);
        if (humans == 2) {
            for (int i = 0; i < 2; i++) {
                frame_panel(12 + i * 152, 150, 144, 52);
                text_center(84 + i * 152, 155, i ? "PLAYER 2" : "PLAYER 1", SMALL, SOFT);
                icon(18 + i * 152, 172, 4);
                text_center(90 + i * 152, 169, karts[players[i].kart].name, MEDIUM, YELLOW);
                icon(18 + i * 152, 187, 5);
                text_center(90 + i * 152, 187, livery_name(i), SMALL, WHITE);
            }
            if (!pads[1].present && (ticks & 32)) text_center(160, 54, "CONNECT CONTROLLER 2", SMALL, RED);
            break;
        }
        text_center(160, 53, karts[players[0].kart].name, MEDIUM, WHITE);
        arrows(96, 286);
        frame_panel(12, 156, 176, 46);
        stat(161, "SPEED", (top_speed(0) >> 8) - 34);
        stat(174, "ACCEL", pull_of(0) / 11);
        stat(187, "GRIP", grip_of(0) / 18 + 1);
        frame_panel(196, 156, 112, 46);
        icon(204, 163, 5);
        text(220, 162, "LIVERY", SMALL, SOFT);
        text_center(252, 182, livery_name(0), SMALL, YELLOW);
        break;
    case TRACKSEL:
        heading_bar(counted(mode_steps[mode], 2, 2), "CHOOSE TRACK", 0,
                    CROSS_ "START  " SIDES_ "TRACK  " UPDOWN_ "LAPS  " TRIANGLE_ "BACK");
        frame_panel(12, 54, 144, 146);
        draw_map(84, 127, 90, 2, 0);
        arrows(118, 134);
        frame_panel(164, 54, 144, 146);
        text_center(236, 64, track_names[track], MEDIUM, YELLOW);
        for (int i = 0; i < OPEN_TRACKS; i++)
            gfx_rect(238 - OPEN_TRACKS * 5 + i * 10, 86, 6, 5, i == track ? RGB(255, 200, 40) : RGB(90, 94, 120));
        fact(106, "TRACK", counted("", track + 1, OPEN_TRACKS), WHITE);
        fact(128, "LEVEL", grades[track], track > 6 ? RED : track == 6 ? YELLOW : GREEN);
        fact(150, "LAPS", digits(laps), WHITE);
        icon(210, 150, 5);
        fact(172, "BEST", clock_text(records.best[track]), YELLOW);
        break;
    case CUPSEL:
        heading_bar(counted(mode_steps[mode], 2, 2), "CHOOSE CUP", 0, CROSS_ "START  " SIDES_ "CUP  " UPDOWN_ "LAPS  " TRIANGLE_ "BACK");
        frame_panel(52, 54, 216, 148);
        text_center(160, 63, cup_names[cup], MEDIUM, YELLOW);
        for (int i = 0; i < 3; i++) {
            text(66, 90 + i * 20, digits(i + 1), MEDIUM, SOFT);
            text(88, 90 + i * 20, track_names[cup * 3 + i], MEDIUM, WHITE);
        }
        text(66, 170, "LAPS", MEDIUM, SOFT);
        icon(120, 172, 5);
        text(138, 170, digits(laps), MEDIUM, YELLOW);
        gfx_sprite(records.trophy[cup] ? CUP_GOLD + records.trophy[cup] - 1 : CUP_NONE, 212, 148, 48, 48, WHITE);
        arrows(116, 286);
        break;
    case PAINT:
        draw_paint();
        break;
    case TUNING:
        draw_tuning();
        break;
    case OPTIONS:
    case RACE_SETUP:
    case SCREEN_SETUP:
    case CONTROLS:
    case BUTTONS:
        draw_settings();
        break;
    case CREDITS:
        heading_bar(0, "CREDITS", 0, TRIANGLE_ "BACK");
        frame_panel(26, 62, 268, 134);
        gfx_sprite(LOGO, 36, 66, gfx_tex_w(LOGO), gfx_tex_h(LOGO), WHITE);
        text_center(160, 132, "GAME BY M.A. 2026", MEDIUM, WHITE);
        text_center(160, 153, CREDIT_1, SMALL, SOFT);
        text_center(160, 167, CREDIT_2, SMALL, SOFT);
        text_center(160, 181, "OPEN SOURCE - MIT LICENSE", SMALL, SOFT);
        break;
    case STANDINGS:
        heading_bar(counted("GRAND PRIX - RACE ", gp_race + 1, 3), "STANDINGS", 0, gp_race < 2 ? CROSS_ "NEXT RACE   " TRIANGLE_ "QUIT CUP" : CROSS_ "FINAL RESULT   " TRIANGLE_ "QUIT CUP");
        frame_panel(50, 54, 220, 146);
        for (int id = 0; id < racers(); id++) {
            int n = gp_place(id), y = 40 + n * 22;
            if (!id) gfx_gradient(54, y - 3, 212, 20, RGB(210, 96, 32), RGB(112, 30, 18));
            text(66, y - 1, digits(n), MEDIUM, YELLOW);
            gfx_rect(92, y + 3, 12, 9, skin_of(id)->body);
            text(114, y - 1, id ? rival_names[id - 1] : "YOU", MEDIUM, WHITE);
            text_right(254, y - 1, digits(points[id]), MEDIUM, YELLOW);
        }
        break;
    case CHAMPION: {
        int n = gp_place(0);
        heading_bar("GRAND PRIX", cup_names[cup], 0, CROSS_ "MENU   " TRIANGLE_ "BACK");
        frame_panel(60, 54, 200, 146);
        gfx_glow(160, 100, 66, n == 1 ? RGB(120, 92, 20) : RGB(50, 54, 70));
        gfx_sprite(n <= 3 ? CUP_GOLD + n - 1 : CUP_NONE, 124, 64, 72, 72, WHITE);
        text_center(160, 142, n == 1 ? "CHAMPION!" : n <= 3 ? "WELL DONE" : "TRY AGAIN", BIG, YELLOW);
        text_center(160, 176, n == 1 ? "1ST PLACE" : n == 2 ? "2ND PLACE" : n == 3 ? "3RD PLACE" : "NO TROPHY", MEDIUM, WHITE);
        break;
    }
    }
}

static void draw_pause(void)
{
    static const char *const items[3] = { "RESUME", "RESTART", "QUIT TO MENU" };
    gfx_blend_rect(0, 0, SCREEN_W, SCREEN_H, RGB(0, 0, 10), MIX);
    frame_panel(70, 62, 180, 130);
    text_center(160, 70, "PAUSE", BIG, YELLOW);
    for (int i = 0; i < 3; i++) {
        int y = 106 + i * 23;
        if (i == pause_row) gfx_gradient(82, y - 3, 156, 20, RGB(210, 96, 32), RGB(112, 24, 18));
        text_center(160, y - 1, items[i], MEDIUM, i == pause_row ? YELLOW : WHITE);
    }
    legend_center(177, CROSS_ "SELECT  " TRIANGLE_ "RESUME", WHITE);
}

int main(void)
{
    int steps = FRAMES_DUE;

    if (RESUMED) goto running;
    I_MASK = 0;
    DPCR = 0x07654321;
    gpu_init();
    snd_init();
    pad_init();
    load_records();
    snd_volume(setup.music, setup.sound);
    pal = console_is_pal();
    if (pal && !fast) gpu_rate(50);
    build_skins();
    show_track(0);

running:
    for (;;) {
        pad_poll();
        if ((pads[0].pressed & PAD_SELECT) && state != RACE && !waiting) meter = !meter;
        int racing = state == RACE || state == PAUSE || state == RESULTS;
        if (racing) race_input();
        else menu();
        racing = state == RACE || state == PAUSE || state == RESULTS;

        for (int i = 0; i < steps; i++) {
            ticks++;
            int garage = state == KARTSEL || state == PAINT || state == TUNING;
            if (!racing && !garage) attract();
            if (state == RACE || state == RESULTS) update_race();
            if (state == RACE && race_over() && race_time > players[order[0] < humans ? order[0] : 0].done + 70) {
                int last = 0;
                for (int n = 0; n < humans; n++)
                    if (players[n].done > last) last = players[n].done;
                if (race_time > last + 70) {
                    state = RESULTS;
                    pad_rumble_stop();
                    if (mode == GRAND_PRIX) award();
                    keep_record();
                }
            }
            sounds();
            snd_update();
            pads[0].pressed = pads[1].pressed = 0;
        }

        gpu_frame_begin();
        if (state == KARTSEL || state == PAINT || state == TUNING) showroom(ticks, state == KARTSEL ? -1 : who, state == TUNING ? 116 : 0);
        else if (racing && humans == 2) {
            for (int i = 0; i < 2; i++) {
                draw_view(&players[i], i * 120, 119, steps, ticks);
                if (state != RESULTS) draw_hud(ticks);
            }
            gpu_view(0, SCREEN_H);
            gfx_rect(0, 119, SCREEN_W, 1, 0);
        } else {
            draw_view(&players[0], 0, SCREEN_H, steps, ticks);
            if (racing && state != RESULTS) draw_hud(ticks);
        }
        if (state == PAUSE) draw_pause();
        else if (state == RESULTS) draw_results();
        else if (!racing) draw_menu();
        if (fade) {
            fade--;
            gfx_blend_rect(0, 0, SCREEN_W, SCREEN_H, RGB(fade * 17, fade * 17, fade * 17), SUBTRACT);
        }
        if (meter) {
            int fps, cpu, gpu;
            gpu_stats(&fps, &cpu, &gpu);
            gfx_rect(100, 224, 120, 14, RGB(0, 0, 0));
            text(104, 225, digits(fps), SMALL, YELLOW);
            text(130, 225, digits(cpu), SMALL, WHITE);
            text(162, 225, digits(gpu), SMALL, GREEN);
        }
        gfx_soften();
        gpu_frame_end();
        steps = gpu_elapsed();
        if (ONE_FRAME) return 0;
    }
}
