#include "game.h"

#define MAGIC 0x5452414b
#define FRAME 1000
#define OLD_SIZE 52
#define SIZE 124

struct records records;
int save_state;
static union { struct records r; u8 bytes[128]; u32 words[32]; } slot;

static u32 checksum(int size)
{
    u32 sum = 0x1234;
    for (int i = 0; i < size; i++) sum = sum * 31 + slot.bytes[i];
    return sum;
}

static int read_slot(int frame)
{
    for (int i = 0; i < 3; i++)
        if (card_frame(frame, slot.bytes, 0)) return 1;
    return 0;
}

static void defaults(void)
{
    setup = (struct setup){ 10, 10, 3, 0, 1, 1, RIVALS, 1, { 0, 0 } };
    for (int i = 0; i < 2; i++) {
        default_controls(i);
        paint[i] = (struct paint){ 0, 12, 0, 13, P_STRIPES, i ? 2 : 1 };
        players[i].kart = i;
    }
}

static int limit(int v, int top) { return v < top ? v : 0; }

static void apply(void)
{
    setup = records.setup;
    setup.view[0] = limit(setup.view[0], 3);
    setup.view[1] = limit(setup.view[1], 3);
    sharp = records.sharp & 1;
    fast = records.fast & 1;
    for (int i = 0; i < 2; i++) {
        controls[i] = records.controls[i];
        if (!records.layout && controls[i].button[ACT_BRAKE] == 15 && controls[i].button[ACT_RESPAWN] == 8) {
            controls[i].button[ACT_BRAKE] = 8;
            controls[i].button[ACT_RESPAWN] = 0;
        }
        for (int k = 0; k < TUNES; k++) tune[i][k] = limit_to(records.tune[i][k], 3);
        paint[i] = records.paint[i];
        paint[i].body = limit(paint[i].body, COLORS);
        paint[i].trim = limit(paint[i].trim, COLORS);
        paint[i].helmet = limit(paint[i].helmet, COLORS);
        paint[i].rims = limit(paint[i].rims, COLORS);
        paint[i].pattern = limit(paint[i].pattern, PATTERNS);
        paint[i].number = limit(paint[i].number, 100);
        players[i].kart = limit(records.karts[i], KARTS);
        const struct paint *p = &paint[i];
        int stock = !p->body && p->trim == 12 && !p->helmet && p->rims == 13 && p->pattern == P_STRIPES;
        livery[i] = records.liveries[i] ? limit(records.liveries[i] - 1, LIVERIES + 1) : stock ? 0 : CUSTOM;
    }
}

void load_records(void)
{
    int complete = 0;
    records.magic = MAGIC;
    records.assist = records.music = records.rumble = 1;
    defaults();
    for (int i = 0; i < 2; i++) {
        if (!read_slot(FRAME + i)) continue;
        if (slot.r.magic != MAGIC) continue;
        save_state = 1;
        if (slot.r.old_sum != checksum(OLD_SIZE) || slot.r.count <= records.count) continue;
        records = slot.r;
        complete = slot.words[SIZE / 4] == checksum(SIZE);
    }
    level = records.level & 3;
    manual = records.manual & 1;
    assist = records.assist & 1;
    if (complete) apply();
    else if (records.count) {
        setup.music = records.music ? 10 : 0;
        setup.rumble = records.rumble ? 3 : 0;
    }
}

void save_records(void)
{
    if (!save_state) return;
    int frame = FRAME + ((records.count + 1) & 1);
    if (!read_slot(frame)) return;
    if (slot.r.magic != MAGIC) {
        save_state = 0;
        return;
    }
    records.count++;
    records.level = level;
    records.manual = manual;
    records.assist = assist;
    records.music = setup.music > 0;
    records.rumble = setup.rumble > 0;
    for (int i = 0; i < 2; i++) {
        records.controls[i] = controls[i];
        for (int k = 0; k < TUNES; k++) records.tune[i][k] = tune[i][k];
        records.paint[i] = paint[i];
        records.karts[i] = players[i].kart;
        records.liveries[i] = livery[i] + 1;
    }
    records.setup = setup;
    records.layout = 1;
    records.sharp = sharp;
    records.fast = fast;
    for (int i = 0; i < 128; i++) slot.bytes[i] = 0;
    slot.r = records;
    slot.r.old_sum = checksum(OLD_SIZE);
    slot.words[SIZE / 4] = checksum(SIZE);
    for (int i = 0; i < 3; i++)
        if (card_frame(frame, slot.bytes, 1)) return;
    records.count--;
}
