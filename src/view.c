#include "game.h"

static struct { int rel, id; } line[RACERS + 1];

static int wheel_angle(const struct player *p)
{
    int fast = limit_to(p->speed >> 8, 44);
    return limit_to(p->steer * (256 - (fast < 0 ? 0 : fast) * 3) / 32 + limit_to(p->slide / 40, 110), 256);
}

static void draw_racer(int id, int nearest)
{
    if (id == RACERS) {
        struct vec at;
        int heading;
        if (!ghost_pose(&at, &heading)) return;
        gfx_blend(MIX);
        gfx_translucent(1);
        draw_kart(at, heading, 0, &ghost_skin, 0, 0, 0);
        gfx_translucent(0);
        return;
    }
    struct vec at = racer_pos(id);
    if (id < humans) {
        const struct player *p = &players[id];
        if (p == me && p->view == 2) return;
        struct vec ground = at;
        if (p->air) ground = track_pos((p->seg << 8) + limit_to(p->along, STEP) * 256 / STEP + TOTAL(1), p->lateral);
        ground.x = at.x;
        ground.z = at.z;
        draw_shadow(ground, 62);
        draw_kart(at, p->heading + p->spin * 171, p->air ? 0 : p->slope, skin_of(id), wheel_angle(p), p->wheel, 1);
        if (p->shield) {
            struct point c;
            transform(at, &c);
            if (!(c.code & 1)) gfx_glow((short)c.p, ((int)c.p >> 16) - 28 * focal / c.v.z, 66 * focal / c.v.z, RGB(24, 74, 130));
        }
        return;
    }
    const struct rival *r = &rivals[id - humans];
    int i = (r->s >> 8) & (SEGS - 1), f = r->s & 255;
    int heading = seg_heading[i] + (angle_diff(seg_heading[(i + 1) & (SEGS - 1)], seg_heading[i]) * f >> 8);
    int slope = (center[(i + 1) & (SEGS - 1)].y - center[i].y) * 4096 / STEP;
    draw_shadow(at, 62);
    draw_kart(at, heading + r->spin * 171 + limit_to(r->goal - r->lane, 90), slope, skin_of(id),
              limit_to(bend_at(i) / 6, 110), r->wheel, nearest);
}

static int sort_racers(int s)
{
    int n = 0;
    for (int id = 0; id <= RACERS; id++) {
        int at;
        if (id < racers()) at = progress(id);
        else if (id == RACERS && ghost_ready && TRIAL && !me->done) {
            struct vec g;
            int heading, best = 0x7fffffff, seg = 0;
            if (!ghost_pose(&g, &heading)) continue;
            for (int k = -4; k < 30; k++) {
                int i = (me->seg + k) & (SEGS - 1), dx = (g.x - center[i].x) >> 2, dz = (g.z - center[i].z) >> 2;
                if (dx * dx + dz * dz < best) {
                    best = dx * dx + dz * dz;
                    seg = i;
                }
            }
            at = seg << 8;
        } else continue;
        int rel = (at - s) & (TOTAL(1) - 1);
        if (rel > TOTAL(1) - (3 << 8)) rel -= TOTAL(1);
        int j = n++;
        for (; j && line[j - 1].rel < rel; j--) line[j] = line[j - 1];
        line[j].rel = rel;
        line[j].id = id;
    }
    return n;
}

void draw_view(struct player *p, int top, int height, int steps, int ticks)
{
    static const short back[3] = { 310, 240, -25 }, high[3] = { 190, 145, 78 };
    int split = height < SCREEN_H, far = split ? 24 : 36;

    me = p;
    focal = split ? 160 : 200;
    near_plane = p->view == 2 ? 100 : split ? 130 : 180;
    for (int i = 0; i < steps; i++) {
        p->cam_heading = (p->cam_heading + angle_diff(p->heading, p->cam_heading) / 6) & 4095;
        p->fall += 1 + limit_to(p->speed >> 11, 40) * (p->speed > 0);
        p->cam_y += (p->y - p->cam_y) / 3;
        int rise = limit_to(p->slope / 34, 30);
        p->cam_tilt += (rise > 4 ? 4 : rise) - p->cam_tilt / 8;
    }
    int heading = p->view == 2 ? p->heading : p->cam_heading;
    int jolt = p->shake ? (int)(random() % (p->shake + 1)) - p->shake / 2 : 0;
    cam_sin = isin(heading);
    cam_cos = icos(heading);
    int away = split && p->view != 2 ? back[p->view] - 20 : back[p->view];
    camera.x = (p->pos_x >> 8) - (cam_sin * away >> 12);
    camera.z = (p->pos_z >> 8) - (cam_cos * away >> 12);
    camera.y = ((p->view == 2 ? p->y : p->cam_y) >> 8) + (split && p->view != 2 ? high[p->view] * 5 / 8 : high[p->view]) + jolt;
    horizon = (split ? 40 : 80) + p->cam_tilt / 8 * (split ? 1 : 2) / 2;

    gpu_view(top, height);
    gfx_dither(1);
    draw_backdrop(heading, ticks, height);
    view_load();
    draw_ground(p->seg, far);
    draw_skids();

    int s = progress(p - players), count = sort_racers((s >> 8) << 8), next = 0, detail = split || theme == NIGHT ? 1 : 2;
    for (int k = far - 2; k >= -2; k--) {
        int seg = (p->seg + k) & (SEGS - 1), slot = k + 2;
        draw_scenery(seg, slot, ticks);
        draw_boost_pads(seg, ticks);
        for (int n = 0; n < OILS; n++)
            if (oils[n].seg == seg) draw_oil(oils[n].at);
        if (ITEMS)
            for (int n = 0; n < BOXES; n++)
                if (!box_wait[n] && ((28 + n / 3 * 58) & (SEGS - 1)) == seg) {
                    clip_to_crest(slot, box_pos(n));
                    draw_item_box(box_pos(n), ticks * 14 + n * 300, ticks);
                }
        for (int n = 0; n < ROCKETS; n++)
            if (rockets[n].life && ((rockets[n].s >> 8) & (SEGS - 1)) == seg)
                draw_rocket(track_pos(rockets[n].s, rockets[n].lane), seg_heading[seg], ticks);
        while (next < count && line[next].rel >> 8 > k) next++;
        for (; next < count && line[next].rel >> 8 == k; next++) {
            int id = line[next].id;
            clip_to_crest(slot, id == RACERS ? center[seg] : racer_pos(id));
            draw_racer(id, id < humans || (k < 5 && count - next <= detail + 1));
        }
        gpu_clip(SCREEN_H);
    }
    draw_particles();
    if (setup.weather) draw_weather(ticks, p->fall, p->speed, height);
    gfx_dither(0);
}

void showroom(int ticks, int only, int aside)
{
    gfx_gradient(0, 0, SCREEN_W, 150, RGB(20, 26, 78), RGB(104, 62, 132));
    gfx_gradient(0, 150, SCREEN_W, 90, RGB(66, 60, 92), RGB(12, 12, 24));
    for (int i = -6; i <= 6; i++)
        gfx_tri(XY(160 + i * 14, 150), XY(160 + i * 62, SCREEN_H), XY(163 + i * 62, SCREEN_H), RGB(96, 90, 140));
    focal = 340;
    horizon = only < 0 ? 14 : 2;
    near_plane = 180;
    camera = (struct vec){ 0, 150, -420 };
    cam_sin = 0;
    cam_cos = 4096;
    view_load();
    gfx_dither(1);
    for (int i = 0; i < humans; i++) {
        int pair = humans == 2 && only < 0;
        int x = pair ? i * 190 - 95 : aside;
        if (only >= 0 && i != only) continue;
        struct vec at = { x, 0, pair || aside ? 70 : 0 };
        gfx_glow(160 + x * 3 / 4, 112, 84, RGB(70, 58, 34));
        draw_shadow(at, 66);
        draw_kart(at, ticks * 18 + i * 600, 0, &skins[i], isin(ticks * 20) / 20, ticks * 20, 2);
    }
    gfx_dither(0);
}

static char *number(char *end, int value, int count)
{
    do {
        *--end = '0' + value % 10;
        value /= 10;
    } while (--count > 0 || value);
    return end;
}

const char *digits(int value)
{
    static char out[12];
    return number(out + 11, value, 1);
}

const char *clock_text(int frames)
{
    static char out[14];
    if (!frames) return "-:--.--";
    char *p = number(out + 13, frames % 60 * 100 / 60, 2);
    *--p = '.';
    p = number(p, frames / 60 % 60, 2);
    *--p = ':';
    return number(p, frames / 3600, 1);
}

const char *ordinal(int n) { return n == 1 ? "ST" : n == 2 ? "ND" : n == 3 ? "RD" : "TH"; }

void frame_panel(int x, int y, int w, int h)
{
    gfx_blend_rect(x, y, w, h, RGB(6, 8, 26), MIX);
    gfx_blend_rect(x, y, w, h, RGB(8, 12, 40), MIX);
    gfx_gradient(x, y, w, 3, RGB(255, 214, 60), RGB(226, 84, 30));
}

void draw_map(int cx, int cy, int size, int dots, int live)
{
    static int shown = -1, shown_size, scale, mid_x, mid_y;
    static signed char spot[SEGS][2];

    if (shown != track || shown_size != size) {
        int min_x = 0, max_x = 0, min_z = 0, max_z = 0;
        for (int i = 0; i < SEGS; i += 4) {
            if (center[i].x < min_x) min_x = center[i].x;
            if (center[i].x > max_x) max_x = center[i].x;
            if (center[i].z < min_z) min_z = center[i].z;
            if (center[i].z > max_z) max_z = center[i].z;
        }
        scale = (max_x - min_x > max_z - min_z ? max_x - min_x : max_z - min_z) / size + 1;
        mid_x = (max_x + min_x) / 2 / scale;
        mid_y = (max_z + min_z) / 2 / scale;
        for (int i = 0; i < SEGS; i++) {
            spot[i][0] = center[i].x / scale - mid_x;
            spot[i][1] = mid_y - center[i].z / scale;
        }
        shown = track;
        shown_size = size;
    }
    int ox = cx - mid_x, oy = cy + mid_y;

    for (int i = 0; i < SEGS; i += dots)
        gfx_rect(cx + spot[i][0] - 1, cy + spot[i][1] - 1, 3, 3, i < 4 ? RGB(235, 60, 40) : RGB(214, 218, 232));
    if (!live) return;
    for (int id = racers() - 1; id >= 0; id--) {
        struct vec p = racer_pos(id);
        u32 color = skin_of(id)->body;
        int r = id < humans ? 3 : 2;
        gfx_rect(ox + p.x / scale - r, oy - p.z / scale - r, r * 2 + 1, r * 2 + 1, id < humans ? RGB(255, 255, 255) : RGB(20, 20, 30));
        gfx_rect(ox + p.x / scale - r + 1, oy - p.z / scale - r + 1, r * 2 - 1, r * 2 - 1, color);
    }
}

static const char *const item_names[7] = { "", "TURBO", "SHIELD", "OIL", "ROCKET", "ZAP", "TRIPLE" };

static void lights(int y, int gap)
{
    int lit_count = countdown > 140 ? 1 : countdown > 80 ? 2 : 3, r = gap * 13 / 32;
    if (countdown <= 0) return;
    if (countdown <= 20) {
        text_center(160, y, "GO!", BIG, GREEN);
        return;
    }
    frame_panel(160 - gap * 3 / 2 - 4, y - r + 4, gap * 3 + 8, r * 2 + 11);
    for (int i = 0; i < 3; i++) {
        int on = i < lit_count, x = 160 + (i - 1) * gap;
        for (int k = 0; k < 2; k++) gfx_puff(PUFF, x, y + 11, r, on ? RGB(150, 34, 26) : RGB(30, 32, 44), MIX);
        if (on) gfx_puff(FLARE, x, y + 11, r * 2, RGB(160, 50, 30), ADD);
    }
}

static void messages(int y, int ticks)
{
    if (me->warned && (ticks & 4)) text_center(160, y - 14, "ROCKET!", MEDIUM, RED);
    if (me->wrong > 30 && (ticks & 16)) text_center(160, y, "WRONG WAY", BIG, RED);
    else if (me->notice) text_center(160, y, "BACK ON TRACK", MEDIUM, YELLOW);
    else if (me->banner > 0 && (me->banner & 8)) text_center(160, y, "FINAL LAP", BIG, YELLOW);
    else if (me->banner < 0) text_center(160, y + 26, "PERFECT START!", MEDIUM, YELLOW);
}

void gauge(int x, int y, int w, int value, int low, int high)
{
    int fill = (value - low) * w / (high - low);
    gfx_rect(x, y, w, 7, RGB(44, 46, 66));
    fill = fill > w ? w : fill < 2 ? 2 : fill;
    gfx_gradient(x, y, fill, 7, RGB(255, 196, 54), RGB(232, 96, 36));
}

static void rev_bar(int x, int y, int w)
{
    gfx_rect(x, y, w, 6, RGB(40, 42, 60));
    int fill = me->rpm * w / 9200, hot = me->rpm > 8300 && me->gear < 5;
    gfx_gradient(x, y, fill, 6, hot ? RGB(255, 90, 60) : RGB(110, 240, 150), hot ? RGB(200, 20, 20) : RGB(20, 150, 90));
    gfx_rect(x + w * 9 / 10, y, 2, 6, RGB(255, 80, 60));
}

static int kmh(void) { return (me->speed > 0 ? me->speed : -me->speed) / (setup.mph ? 77 : 48); }

static void lap_counter(int x, int y)
{
    int lap = me->lap > laps ? laps : me->lap;
    text(x, y, "LAP", SMALL, SOFT);
    text(x + 30, y, digits(lap), SMALL, WHITE);
    x += 30 + text_width(digits(lap), SMALL);
    text(x, y, "/", SMALL, SOFT);
    text(x + 8, y, digits(laps), SMALL, SOFT);
}

static void position(int x, int y)
{
    u32 color = me->place == 1 ? YELLOW : WHITE;
    text(x, y, digits(me->place), BIG, color);
    text(x + 18, y, ordinal(me->place), SMALL, color);
}

static void item_slot(int x, int y)
{
    if (!me->item) return;
    frame_panel(x, y, 56, 54);
    gfx_sprite(ICON_TURBO + me->item - TURBO, x + (me->item == TRIPLE ? 5 : 12), y + 6, 32, 32, WHITE);
    if (me->item == TRIPLE) text(x + 41, y + 16, digits(me->charges), MEDIUM, WHITE);
    text_center(x + 29, y + 40, item_names[me->item], SMALL, YELLOW);
}

static void time_row(int y, const char *label, int frames, u32 color)
{
    text(204, y, label, SMALL, SOFT);
    text_right(302, y, clock_text(frames), SMALL, color);
}

static void hud_single(int ticks)
{
    frame_panel(14, 12, 86, TRIAL ? 20 : 46);
    lap_counter(20, 18);
    if (!TRIAL) {
        position(20, 34);
        text(66, 44, "/", SMALL, SOFT);
        text(74, 44, digits(racers()), SMALL, SOFT);
    }

    frame_panel(198, 12, 108, TRIAL && ghost_ready ? 48 : 34);
    time_row(18, "TIME", me->lap_time, WHITE);
    time_row(31, "BEST", records.best[track], YELLOW);
    if (TRIAL && ghost_ready) time_row(44, "GHOST", ghost_time, RGB(70, 120, 150));

    if (setup.map) {
        frame_panel(14, 156, 66, 68);
        draw_map(47, 191, 50, 4, 1);
    }

    frame_panel(202, 184, 104, 40);
    rev_bar(208, 190, 92);
    text(208, 200, digits(me->gear), BIG, me->rpm > 8300 && me->gear < 5 ? RED : YELLOW);
    text_right(268, 202, digits(kmh()), MEDIUM, WHITE);
    text(270, 207, setup.mph ? "MPH" : "KMH", SMALL, SOFT);

    item_slot(121, 12);
    if (me->boost) text_center(160, 158, "BOOST", MEDIUM, YELLOW);
    else if (me->drift > 45) text_center(160, 158, me->drift > 100 ? "SUPER BOOST READY" : "BOOST READY", SMALL, YELLOW);
    else if (me->draft > 40) text_center(160, 158, "SLIPSTREAM", SMALL, RGB(80, 124, 140));
    messages(84, ticks);
    lights(84, 32);
}

static void hud_split(int ticks)
{
    frame_panel(14, 7, 82, 42);
    position(20, 13);
    lap_counter(20, 36);
    frame_panel(238, 84, 68, 30);
    rev_bar(243, 90, 58);
    text_right(302, 98, digits(kmh()), MEDIUM, WHITE);
    if (me->item) {
        frame_panel(268, 7, 38, 39);
        gfx_sprite(ICON_TURBO + me->item - TURBO, 271, 12, 32, 32, WHITE);
        if (me->item == TRIPLE) text(256, 24, digits(me->charges), MEDIUM, WHITE);
    }
    if (me->done) {
        text_center(160, 40, "FINISHED", BIG, YELLOW);
        return;
    }
    if (me->boost) text_center(160, 66, "BOOST", SMALL, YELLOW);
    else if (me->drift > 45) text_center(160, 66, "BOOST READY", SMALL, YELLOW);
    messages(44, ticks);
    lights(6, 22);
}

void draw_hud(int ticks)
{
    if (me->zapped) gfx_blend_rect(0, 0, SCREEN_W, SCREEN_H, RGB(me->zapped * 8, me->zapped * 7, me->zapped * 9), ADD);
    if (humans == 1) hud_single(ticks);
    else hud_split(ticks);
}
