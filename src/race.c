#include "game.h"

#define GRAVITY    88
#define GHOST_STEP 2
#define GHOST_MAX  3000

const struct kart_info karts[KARTS] = {
    { "RED FOX", 38 << 8, 80, 6, RGB(230, 55, 45) },
    { "BLUE JET", 42 << 8, 62, 8, RGB(50, 110, 235) },
    { "GREEN BEE", 35 << 8, 105, 4, RGB(60, 190, 80) },
    { "SUN RAY", 40 << 8, 72, 6, RGB(235, 195, 30) },
    { "NIGHT OWL", 44 << 8, 55, 5, RGB(140, 70, 210) },
    { "SNOW CAT", 37 << 8, 92, 8, RGB(190, 225, 235) },
};

struct player players[2], *me = players;
struct rival rivals[RIVALS];
struct rocket rockets[ROCKETS];
struct oil oils[OILS];
int humans = 1, rival_count = RIVALS, laps = 3, level, manual, assist = 1, mode, cup;
struct setup setup;
int countdown, race_time, box_wait[BOXES], order[RACERS], new_record;
int ghost_ready, ghost_time;

static int oil_next, finishers;
static struct pose { short x, y, z, heading; } ghost[2][GHOST_MAX];
static int ghost_length, ghost_track = -1, ghost_slot;

static const short gear_top[6] = { 0, 30, 48, 65, 83, 100 }, gear_pull[6] = { 0, 165, 135, 110, 92, 80 };

signed char tune[2][TUNES];

int top_speed(int who) { return karts[players[who].kart].top + tune[who][T_GEARS] * 150 - tune[who][T_WING] * 80; }
int pull_of(int who) { return karts[players[who].kart].accel * (100 - tune[who][T_GEARS] * 5 - tune[who][T_TYRES] * 2) / 100; }
int grip_of(int who) { return karts[players[who].kart].grip * 18 + tune[who][T_TYRES] * 24 + tune[who][T_WING] * 10; }

int racers(void) { return humans + (TRIAL ? 0 : rival_count); }

int progress(int id)
{
    if (id >= humans) return rivals[id - humans].s;
    const struct player *p = &players[id];
    return (((p->lap - 1) * SEGS + p->seg) << 8) + p->along * 256 / STEP;
}

static int lane_of(int id) { return id < humans ? players[id].lateral : rivals[id - humans].lane; }
static int done_at(int id) { return id < humans ? players[id].done : rivals[id - humans].done; }

struct vec racer_pos(int id)
{
    if (id >= humans) return track_pos(rivals[id - humans].s, rivals[id - humans].lane);
    return (struct vec){ players[id].pos_x >> 8, players[id].y >> 8, players[id].pos_z >> 8 };
}

struct vec box_pos(int box) { return side(28 + box / 3 * 58, box % 3 * 170 - 170, 0); }

static int ahead_of(int a, int b)
{
    int da = done_at(a), db = done_at(b);
    if (da || db) return da && (!db || da < db || (da == db && a < b));
    int pa = progress(a), pb = progress(b);
    return pa > pb || (pa == pb && a < b);
}

static void rank(void)
{
    for (int i = 0; i < racers(); i++) {
        int n = 0;
        for (int k = 0; k < racers(); k++)
            if (k != i && ahead_of(k, i)) n++;
        order[n] = i;
        if (i < humans) players[i].place = n + 1;
    }
}

int race_over(void)
{
    for (int i = 0; i < humans; i++)
        if (!players[i].done) return 0;
    return 1;
}

static void buzz(int frames, int power)
{
    if (setup.rumble) pad_rumble(me - players, frames, power * setup.rumble / 3);
}

void reset_race(void)
{
    static const u8 colors[2][RIVALS] = { { 0, 3, 4, 5, 2 }, { 3, 4, 5, 2, 1 } };

    race_time = finishers = new_record = 0;
    countdown = 200;
    for (int i = 0; i < 2; i++) {
        struct player *p = &players[i];
        int kart = p->kart, view = setup.view[i], lane = humans == 2 ? i * 260 - 130 : 0;
        *p = (struct player){ .kart = kart, .view = view, .seg = 1, .lap = 1, .place = 1, .gear = 1, .rpm = 1000, .lateral = lane };
        struct vec at = side(1, lane, 0);
        p->pos_x = at.x << 8;
        p->pos_z = at.z << 8;
        p->y = p->cam_y = at.y << 8;
        p->heading = p->cam_heading = seg_heading[1];
    }
    for (int i = 0; i < RIVALS; i++) {
        int color = colors[players[0].kart == 0][i];
        if (color == players[0].kart) color = 0;
        rivals[i] = (struct rival){ .s = (3 << 8) + i * 200, .lane = i & 1 ? 140 : -140, .goal = i & 1 ? 140 : -140,
                                    .kart = color, .skill = i, .wait = 300 + random() % 500 };
    }
    for (int i = 0; i < OILS; i++) oils[i].seg = -1;
    for (int i = 0; i < ROCKETS; i++) rockets[i].life = 0;
    for (int i = 0; i < BOXES; i++) box_wait[i] = 0;
    ghost_ready = TRIAL && ghost_track == track;
    reset_effects();
    rank();
}

static void crash(void)
{
    if (me->spin) return;
    if (me->shield) {
        me->shield = me->shield > 60 ? 60 : me->shield;
        snd_play(SFX_SHIELD);
        return;
    }
    me->spin = 48;
    me->speed /= 3;
    me->drift = 0;
    me->shake = 20;
    snd_play(SFX_CRASH);
    buzz(20, 0xd0);
    struct vec at = { me->pos_x >> 8, (me->y >> 8) + 20, me->pos_z >> 8 };
    for (int i = 0; i < 8; i++)
        emit(at, (struct vec){ (int)(random() & 63) - 32, 30 + (random() & 31), (int)(random() & 63) - 32 }, i & 1 ? SPARK : SMOKE, 26);
}

static void hit(int id)
{
    if (id < humans) {
        struct player *keep = me;
        me = &players[id];
        crash();
        me = keep;
        return;
    }
    struct rival *r = &rivals[id - humans];
    struct vec at = track_pos(r->s, r->lane);
    r->spin = 75;
    at.y += 20;
    for (int i = 0; i < 6; i++)
        emit(at, (struct vec){ (int)(random() & 63) - 32, 30 + (random() & 31), (int)(random() & 63) - 32 }, i & 1 ? FIRE : SMOKE, 24);
}

static int next_ahead(int id)
{
    int best = -1;
    for (int i = 0; i < racers(); i++) {
        int gap = progress(i) - progress(id);
        if (i != id && gap > 0 && gap < 24 << 8 && (best < 0 || progress(i) < progress(best))) best = i;
    }
    return best;
}

static void fire_rocket(int id)
{
    for (int i = 0; i < ROCKETS; i++)
        if (!rockets[i].life) {
            rockets[i] = (struct rocket){ progress(id) + 150, lane_of(id), 200, next_ahead(id), id };
            snd_play(SFX_ROCKET);
            return;
        }
}

static void drop_oil(int id)
{
    int s = progress(id) - 190;
    if (s < 0) s += TOTAL(1);
    oils[oil_next] = (struct oil){ track_pos(s, limit_to(lane_of(id), WALL - 90)), (s >> 8) & (SEGS - 1) };
    oil_next = (oil_next + 1) % OILS;
    snd_play(SFX_OIL);
}

static void update_rockets(void)
{
    for (int i = 0; i < ROCKETS; i++) {
        struct rocket *k = &rockets[i];
        if (!k->life) continue;
        k->life--;
        k->s += k->owner < humans ? 120 : 84;
        if (k->target >= 0) k->lane += limit_to(lane_of(k->target) - k->lane, 9);
        if (!(k->life & 1)) {
            struct vec at = track_pos(k->s - 60, k->lane);
            at.y += 30;
            emit(at, (struct vec){ 0, 6, 0 }, k->life & 2 ? FIRE : SMOKE, 14);
        }
        for (int id = 0; id < racers(); id++) {
            int gap = progress(id) - k->s;
            if (id == k->owner || gap < -120 || gap > 120 || limit_to(lane_of(id) - k->lane, 80) != lane_of(id) - k->lane) continue;
            hit(id);
            snd_play(SFX_CRASH);
            k->life = 0;
            break;
        }
        if (k->life && k->target >= 0 && k->target < humans && progress(k->target) > k->s) players[k->target].warned = 6;
    }
}

static void use_item(void)
{
    int id = me - players;
    switch (me->item) {
    case NONE: return;
    case TURBO: me->boost = 90; snd_play(SFX_BOOST); break;
    case TRIPLE: me->boost = 60; snd_play(SFX_BOOST); break;
    case SHIELD: me->shield = 420; snd_play(SFX_SHIELD); break;
    case OIL: drop_oil(id); break;
    case ROCKET: fire_rocket(id); break;
    case ZAP:
        snd_play(SFX_ZAP);
        for (int i = 0; i < humans; i++) players[i].zapped = 26;
        for (int i = 0; i < racers(); i++)
            if (i != id && progress(i) > progress(id) - (6 << 8)) hit(i);
    }
    if (me->item != TRIPLE || --me->charges <= 0) me->item = NONE;
}

void respawn(void)
{
    int best = 0x7fffffff, from = me->seg;
    for (int i = 0; i < SEGS; i++) {
        int dx = ((me->pos_x >> 8) - center[i].x) >> 2, dz = ((me->pos_z >> 8) - center[i].z) >> 2;
        int d = dx * dx + dz * dz, gap = (i - from + SEGS) & (SEGS - 1);
        if (d < best && (gap < 24 || gap > SEGS - 24)) {
            best = d;
            me->seg = i;
        }
    }
    if (from < 24 && me->seg > SEGS - 24 && !me->halfway) me->seg = 0;
    me->pos_x = center[me->seg].x << 8;
    me->pos_z = center[me->seg].z << 8;
    me->y = center[me->seg].y << 8;
    me->heading = me->cam_heading = seg_heading[me->seg];
    me->vel_x = me->vel_z = me->speed = me->slide = me->steer = me->spin = me->drift = me->stuck = me->wrong = 0;
    me->vy = me->air = me->along = me->lateral = 0;
    me->gear = 1;
    me->notice = 100;
    me->shield = 120;
}

static void finish_lap(void)
{
    me->halfway = 0;
    if (!me->best || me->lap_time < me->best) me->best = me->lap_time;
    if (!records.best[track] || me->lap_time < records.best[track]) {
        records.best[track] = me->lap_time;
        new_record = 2;
    }
    if (TRIAL && me->lap_time < GHOST_MAX * GHOST_STEP && (ghost_track != track || me->lap_time < ghost_time)) {
        ghost_track = track;
        ghost_time = me->lap_time;
        ghost_length = me->lap_time / GHOST_STEP;
        ghost_slot ^= 1;
        ghost_ready = 1;
        ghost_skin.kart = me->kart;
    }
    me->lap_time = 0;
    if (me->lap >= laps) {
        me->done = race_time;
        finishers++;
        me->boost = me->shield = 0;
        me->item = NONE;
        snd_play(SFX_WIN);
    } else {
        snd_play(SFX_LAP);
        if (me->lap + 1 == laps && laps > 1) me->banner = 130;
    }
    me->lap++;
}

int ghost_pose(struct vec *at, int *heading)
{
    int i = me->lap_time / GHOST_STEP;
    if (!ghost_ready || i >= ghost_length || me->done) return 0;
    const struct pose *g = &ghost[ghost_slot ^ 1][i];
    *at = (struct vec){ g->x, g->y, g->z };
    *heading = g->heading;
    return 1;
}

static void record_ghost(void)
{
    int i = me->lap_time / GHOST_STEP;
    if (!TRIAL || me->done || i >= GHOST_MAX) return;
    ghost[ghost_slot][i] = (struct pose){ me->pos_x >> 8, me->y >> 8, me->pos_z >> 8, me->heading };
}

static struct vec local(int x, int z)
{
    int s = isin(me->heading), c = icos(me->heading);
    return (struct vec){ (me->pos_x >> 8) + ((x * c + z * s) >> 12), me->y >> 8, (me->pos_z >> 8) + ((z * c - x * s) >> 12) };
}

static void locate(void)
{
    int best = 0x7fffffff, found = me->seg;
    for (int k = -3; k <= 3; k++) {
        int i = (me->seg + k) & (SEGS - 1);
        int ex = (me->pos_x >> 8) - center[i].x, ez = (me->pos_z >> 8) - center[i].z;
        int d = ex * ex + ez * ez;
        if (d < best) {
            best = d;
            found = i;
        }
    }
    if (me->seg > SEGS - 8 && found < 8 && me->halfway) finish_lap();
    else if (me->seg < 8 && found > SEGS - 8) found = me->seg;
    me->seg = found;
    if (found > HALF - 8 && found < SEGS - 24) me->halfway = 1;

    int dx = (me->pos_x >> 8) - center[found].x, dz = (me->pos_z >> 8) - center[found].z;
    me->lateral = (dx * right_x[found] + dz * right_z[found]) >> 12;
    me->along = limit_to((dx * isin(seg_heading[found]) + dz * icos(seg_heading[found])) >> 12, STEP);
}

static void ride_ground(int off)
{
    int near = center[me->seg].y, next = center[(me->seg + (me->along < 0 ? SEGS - 1 : 1)) & (SEGS - 1)].y;
    int ground = (near << 8) + (next - near) * (me->along < 0 ? -me->along : me->along) * 256 / STEP;
    int rise = center[(me->seg + 1) & (SEGS - 1)].y - center[(me->seg + SEGS - 1) & (SEGS - 1)].y;
    int fly = me->y + me->vy - GRAVITY;

    me->slope += (rise * 4096 / (2 * STEP) - me->slope) / 4;
    if (fly > ground + 128 && me->speed > 22 << 8) {
        me->vy -= GRAVITY;
        me->y = fly;
        me->air++;
        return;
    }
    if (me->air > 14) {
        snd_play(SFX_LAND);
        me->shake = 10;
        buzz(8, 0xa0);
        for (int i = 0; i < 6; i++) emit(local(i & 1 ? 36 : -36, -30), (struct vec){ (int)(random() & 31) - 16, 12, 0 }, off ? DUST : SMOKE, 22);
    }
    me->air = 0;
    me->vy += (ground - me->y - me->vy) / 3;
    me->y = ground;
}

static void autopilot(int *target, int *gas)
{
    int aim = (me->seg + 3) & (SEGS - 1);
    int turn = angle_diff(seg_heading[aim], me->heading) + limit_to(-me->lateral / 2, 200);
    *target = limit_to(turn, 128);
    *gas = me->speed < 26 << 8 ? 256 : 0;
}

static void effects(int off, int brake)
{
    int sliding = (limit_to(me->slide, 900) != me->slide || (brake && me->speed > 20 << 8)) && !me->air;

    if (sliding && !off && me->speed > 12 << 8) {
        if (!(race_time & 1)) add_skid(local(-36, -30), local(36, -30), !me->skidding);
        if (!(race_time & 3)) emit(local(race_time & 4 ? 36 : -36, -40), (struct vec){ me->vel_x >> 6, 7, me->vel_z >> 6 }, SMOKE, 24);
        me->skidding = 1;
    } else {
        me->skidding = 0;
    }
    if (off && me->speed > 9 << 8 && !me->air && !(race_time & 3))
        emit(local(race_time & 4 ? 36 : -36, -40), (struct vec){ me->vel_x >> 6, 10, me->vel_z >> 6 }, DUST, 22);
    if (me->boost && !(race_time & 1)) {
        struct vec at = local(race_time & 2 ? 10 : -10, -56);
        at.y += 18;
        emit(at, (struct vec){ me->vel_x >> 5, 2, me->vel_z >> 5 }, FIRE, 9);
    }
}

static void drive(u16 held, u16 pressed, int stick, int pedal)
{
    int who = me - players;
    const signed char *set = tune[who];
    int target = !!(held & PAD_RIGHT) * 128 - !!(held & PAD_LEFT) * 128;
    int gas = held & PAD_CROSS ? 256 : pedal > 0 ? pedal * 2 : 0;
    int brake = held & PAD_SQUARE ? 256 : pedal < 0 ? -pedal * 2 : 0;
    int handbrake = held & PAD_CIRCLE;

    if (stick) target = stick;
    if (me->done) {
        brake = handbrake = pressed = 0;
        autopilot(&target, &gas);
    } else {
        me->lap_time++;
        me->total_time++;
    }
    if (me->spin) {
        me->spin--;
        target = gas = 0;
    }
    me->steer += limit_to(target / 4 - me->steer, 4);
    if (pressed & PAD_R2) use_item();
    if (pressed & PAD_L2) respawn();
    if (me->notice) me->notice--;
    if (me->banner > 0) me->banner--;
    if (me->warned) me->warned--;
    if (me->zapped) me->zapped--;
    if (me->shake) me->shake--;

    int top = top_speed(who), pull_most = pull_of(who);
    if (manual && !me->done) {
        if ((pressed & PAD_R1) && me->gear < 5) me->gear++;
        if ((pressed & PAD_L1) && me->gear > 1) me->gear--;
    } else {
        if (me->rpm > 8300 && me->gear < 5) me->gear++;
        else if (me->gear > 1 && me->speed < top / 100 * gear_top[me->gear - 1] * 4 / 5) me->gear--;
    }
    int reach = top / 100 * gear_top[me->gear];
    int roll = me->speed < 0 ? -me->speed : me->speed;
    me->rpm = 1000 + roll / (reach / 160 + 1) * 50;
    if (me->rpm > 9000) me->rpm = 9000;

    int draft = 0;
    for (int i = 0; i < racers(); i++) {
        int gap = progress(i) - progress(me - players);
        if (gap > 130 && gap < 4 << 8 && limit_to(lane_of(i) - me->lateral, 70) == lane_of(i) - me->lateral) draft = 1;
    }
    me->draft = draft && me->speed > 22 << 8 ? me->draft + 1 : 0;
    if (me->draft > 40 && me->gear == 5) reach += 4 << 8;

    if (gas && me->speed < reach && !me->air) {
        int pull = pull_most * gear_pull[me->gear] / 100 + (me->draft > 40 ? 30 : 0);
        if (me->rpm < 3500) pull = pull * (me->rpm + 1500) / 5000;
        me->speed += pull * gas >> 8;
    }
    if (brake && !me->air) me->speed -= me->speed > 0 ? (190 + set[T_BRAKES] * 18) * brake >> 8 : 40;
    if (handbrake && me->speed > 0) me->speed -= 45;
    me->speed -= (me->speed >> 6) * (me->speed >> 6) / 1400 + (me->speed > 0) * 5;
    if (me->speed > reach) me->speed -= 90;
    if (gas || roll > 3 << 8) me->speed -= center[(me->seg + 1) & (SEGS - 1)].y - center[me->seg].y;

    int off = (me->lateral > KERB || me->lateral < -KERB) && !me->air;
    if (off && !me->boost && me->speed > top / 2) me->speed -= 220;
    if (me->boost) {
        me->boost--;
        if (me->speed < top + (14 << 8)) me->speed += 190;
    }
    if (me->speed < -(10 << 8)) me->speed = -(10 << 8);
    if (me->speed < 0 && !brake) me->speed += 60;
    if (off && me->speed > 8 << 8 && !(race_time & 7)) buzz(3, 0x50);
    if (me->shield) me->shield--;
    if (me->bump) me->bump--;

    int bite = roll < (12 << 8) ? roll : (12 << 8);
    int rate = me->steer * bite / (12 << 8) * (100 - (roll > top ? top : roll) * (45 - set[T_WING] * 4) / top) / 100 * (100 + set[T_STEER] * 6) / 100;
    if (brake && me->speed > 15 << 8) rate = rate * 6 / 5;
    if (handbrake) rate = rate * 3 / 2;
    if (me->air) rate /= 3;
    me->heading = (me->heading + (me->speed < 0 ? -rate : rate)) & 4095;
    int off_line = angle_diff(seg_heading[(me->seg + 3) & (SEGS - 1)], me->heading);
    if (assist && !handbrake && me->speed > 4 << 8 && limit_to(off_line, 900) == off_line)
        me->heading = (me->heading + limit_to(off_line / (limit_to(me->steer, 6) != me->steer ? 48 : 16), 14)) & 4095;

    int fs = isin(me->heading), fc = icos(me->heading);
    me->slide = (me->vel_x * fc - me->vel_z * fs) >> 12;
    int grip = grip_of(who) + 230 + assist * 160 - (brake ? set[T_BRAKES] * 20 : 0);
    if (theme == SNOWY || track == 5) grip = grip * 7 / 8;
    if (handbrake) grip = 70;
    if (off) grip /= 2;
    if (me->air) grip = 0;
    me->slide -= limit_to(me->slide / 3 + (me->slide > 0) - (me->slide < 0), grip);
    me->slide = limit_to(me->slide, 6000);

    me->vel_x = (fs * me->speed + fc * me->slide) >> 12;
    me->vel_z = (fc * me->speed - fs * me->slide) >> 12;
    me->pos_x += me->vel_x;
    me->pos_z += me->vel_z;
    me->wheel = (me->wheel + me->speed / 24) & 4095;

    if (limit_to(me->slide, 900) != me->slide && me->speed > 18 << 8 && !me->air) {
        me->drift++;
        if (!(race_time & 7)) buzz(3, 0x40);
    } else if (!me->air) {
        if (me->drift > 45) {
            me->boost = me->drift > 100 ? 70 : 40;
            snd_play(SFX_BOOST);
        }
        me->drift = 0;
    }

    locate();
    ride_ground(off);
    effects(off, brake);

    int over = me->lateral - limit_to(me->lateral, WALL - 45);
    if (over) {
        me->pos_x -= right_x[me->seg] * over >> 12 << 8;
        me->pos_z -= right_z[me->seg] * over >> 12 << 8;
        int away = angle_diff(seg_heading[me->seg], me->heading);
        if (limit_to(away, 1024) == away) me->heading = (me->heading + away / 12) & 4095;
        if (!me->bump && me->speed > 10 << 8) {
            me->speed = me->speed * 3 / 4;
            me->bump = 30;
            me->shake = 8;
            snd_play(SFX_THUD);
            buzz(8, 0xc0);
        }
        if (me->speed > 10 << 8 && !(race_time & 1)) {
            struct vec at = local(over > 0 ? 44 : -44, 10);
            at.y += 20;
            emit(at, (struct vec){ me->vel_x >> 5, 24 + (random() & 31), me->vel_z >> 5 }, SPARK, 14);
        }
        me->speed -= me->speed / 64;
    }

    me->stuck = gas && !me->done && limit_to(me->speed, 5 << 8) == me->speed ? me->stuck + 1 : 0;
    me->wrong = limit_to(off_line, 1400) != off_line && me->speed > 8 << 8 ? me->wrong + 1 : 0;
    if (limit_to(over, 75) != over || me->stuck > 150 || me->wrong > 180) respawn();

    for (int i = 0; i < PADS; i++)
        if (pad_seg[i] == me->seg && limit_to(me->lateral - pad_lane[i], 95) == me->lateral - pad_lane[i] && me->boost < 30 && !me->air) {
            me->boost = 50;
            snd_play(SFX_BOOST);
        }
    record_ghost();
    if (!ITEMS || me->done) return;

    int s = progress(me - players) & (TOTAL(1) - 1);
    for (int n = 0; n < BOXES; n++) {
        int gap = s - ((28 + n / 3 * 58) << 8);
        if (box_wait[n] || limit_to(gap, 110) != gap || limit_to(me->lateral - (n % 3 * 170 - 170), 72) != me->lateral - (n % 3 * 170 - 170)) continue;
        box_wait[n] = 240;
        if (!me->item) {
            static const u8 front[8] = { OIL, OIL, SHIELD, SHIELD, TURBO, TURBO, ROCKET, OIL };
            static const u8 back[8] = { ROCKET, ROCKET, TURBO, TRIPLE, TRIPLE, ZAP, SHIELD, TURBO };
            me->item = (me->place > 1 + racers() / 3 ? back : front)[random() & 7];
            me->charges = me->item == TRIPLE ? 3 : 1;
        }
        snd_play(SFX_PICKUP);
    }
    for (int n = 0; n < OILS; n++) {
        int gap_x = oils[n].at.x - (me->pos_x >> 8), gap_z = oils[n].at.z - (me->pos_z >> 8);
        if (oils[n].seg < 0 || me->air || limit_to(gap_x, 58) != gap_x || limit_to(gap_z, 58) != gap_z) continue;
        oils[n].seg = -1;
        crash();
    }
}

static void collide(void)
{
    int self = me - players;
    for (int id = 0; id < racers(); id++) {
        if (id == self || (id < humans && id > self)) continue;
        struct vec p = racer_pos(id);
        int ex = (me->pos_x >> 8) - p.x, ez = (me->pos_z >> 8) - p.z, ey = (me->y >> 8) - p.y;
        if (limit_to(ex, 65) != ex || limit_to(ez, 65) != ez || limit_to(ey, 60) != ey) continue;
        me->pos_x += ex * 60;
        me->pos_z += ez * 60;
        if (id < humans) {
            players[id].pos_x -= ex * 60;
            players[id].pos_z -= ez * 60;
        } else {
            struct rival *r = &rivals[id - humans];
            if (progress(id) <= progress(self) && r->speed > me->speed * 3 / 4) r->speed = me->speed > 0 ? me->speed * 3 / 4 : 0;
            r->lane = limit_to(r->lane + (r->lane > me->lateral ? 6 : -6), WALL - 60);
        }
        if (me->shield && !(id < humans && players[id].shield)) {
            int spinning = id < humans ? players[id].spin : rivals[id - humans].spin;
            if (!spinning) hit(id);
        } else if (!me->bump) {
            me->speed = me->speed * 7 / 8;
            me->bump = 40;
            snd_play(SFX_THUD);
            buzz(8, 0x90);
        }
    }
}

static void rival_tactics(struct rival *r, int id)
{
    if (--r->wait > 0) return;
    r->wait = 420 + random() % 600 - level * 120;
    int behind = 0, ahead = next_ahead(id);
    for (int i = 0; i < racers(); i++) {
        int gap = progress(id) - progress(i);
        if (gap > 2 << 8 && gap < 9 << 8 && i < humans) behind = 1;
    }
    if (behind) drop_oil(id);
    else if (ahead >= 0 && (ahead >= humans || (int)(random() % 3) <= level)) fire_rocket(id);
    else r->boost = 60;
}

static void update_rival(int i)
{
    static const u8 pace[4] = { 29, 34, 38, 43 };
    struct rival *r = &rivals[i];
    int id = humans + i, front = 0;

    for (int k = 1; k < humans; k++)
        if (progress(k) > progress(front)) front = k;
    int gap = (progress(id) - progress(front)) >> 8;
    int want = pace[level] + r->skill * 3 / 2 + (mode == 1 ? cup : 0) - (gap > 10 ? 4 - level : gap < -10 ? -3 : 0);
    int at = (r->s >> 8) & (SEGS - 1), bend = bend_at(at + 1);

    if (r->boost) {
        r->boost--;
        want += 10;
    }
    want -= (bend < 0 ? -bend : bend) / (110 + level * 30) + (center[(at + 1) & (SEGS - 1)].y - center[at].y) / 9;
    if (r->spin) {
        r->spin--;
        want = 5;
    }
    r->speed += r->speed < want << 8 ? 76 + level * 12 : -130;

    int line = limit_to(bend_at(at + 4) * 2 / 3, 190);
    if (line < 50 && line > -50) line = (i & 1 ? 120 : -120) + (i - 2) * 25;
    for (int k = 0; k < racers(); k++) {
        int lead = progress(k) - r->s, across = lane_of(k) - r->lane;
        if (k != id && lead > 0 && lead < 700 && limit_to(across, 85) == across) line = lane_of(k) + (lane_of(k) > 0 ? -130 : 130);
    }
    r->goal += (line - r->goal) / 12;
    if (!r->spin) r->lane += limit_to((r->goal - r->lane) / 10, 5);

    r->s += r->speed / STEP;
    r->wheel = (r->wheel + r->speed / 24) & 4095;
    if (!r->done && r->s >= TOTAL(laps)) {
        r->done = race_time;
        finishers++;
    }
    if (ITEMS && race_time > 420 && !r->done && !r->spin) rival_tactics(r, id);

    struct vec p = track_pos(r->s, r->lane);
    for (int n = 0; n < OILS; n++) {
        int ex = oils[n].at.x - p.x, ez = oils[n].at.z - p.z;
        if (oils[n].seg < 0 || limit_to(ex, 60) != ex || limit_to(ez, 60) != ez || r->spin) continue;
        oils[n].seg = -1;
        hit(id);
    }
}

static void settle_order(void)
{
    for (int i = 0; i < rival_count; i++) {
        struct rival *r = &rivals[i];
        if (!r->done) r->done = race_time + 1 + (TOTAL(laps) - r->s) / (r->s / race_time + 1);
    }
    rank();
}

static void start_line(int step)
{
    for (int i = 0; i < humans; i++) {
        me = &players[i];
        me->revving = translate(i, pads[i].held) & PAD_CROSS || pedals(i) > 40 ? me->revving + 1 : 0;
        int rev = me->revving * 130;
        me->rpm = 1000 + (rev > 7600 ? 7600 - (me->revving & 4) * 120 : rev);
        if (step == 20 && me->revving > 6 && me->revving < 44) {
            me->boost = 60;
            me->banner = -40;
            snd_play(SFX_BOOST);
        }
    }
}

void update_race(void)
{
    if (countdown > 0) {
        if (countdown > 20 && countdown % 60 == 20) snd_play(countdown == 20 ? SFX_GO : SFX_COUNT);
        if (countdown == 20) snd_play(SFX_GO);
        if (countdown >= 20) start_line(countdown);
        if (--countdown >= 20) return;
    }
    race_time++;
    for (int n = 0; n < BOXES; n++)
        if (box_wait[n]) box_wait[n]--;
    for (int i = 0; i < humans; i++) {
        me = &players[i];
        if (me->banner < 0) me->banner++;
        drive(translate(i, pads[i].held), translate(i, pads[i].pressed), steering(i), pedals(i));
        collide();
    }
    if (!TRIAL)
        for (int i = 0; i < rival_count; i++) update_rival(i);
    update_rockets();
    update_particles();
    if (!race_over()) rank();
    else if (finishers < 100) {
        settle_order();
        finishers = 100;
    }
}
