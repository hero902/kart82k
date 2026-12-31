#include "game.h"

struct controls controls[2];

static const u8 standard[ACTIONS] = { 14, 8, 13, 9, 12, 0, 11, 10 };
static const u16 meaning[ACTIONS] = { PAD_CROSS, PAD_SQUARE, PAD_CIRCLE, PAD_R2, PAD_TRIANGLE, PAD_L2, PAD_R1, PAD_L1 };

void default_controls(int who)
{
    struct controls *c = &controls[who];
    for (int i = 0; i < ACTIONS; i++) c->button[i] = standard[i];
    c->deadzone = 15;
    c->sense = 100;
    c->smooth = 0;
    c->stick = STICK_LEFT;
    c->pedals = 1;
}

u16 translate(int who, u16 raw)
{
    u16 out = raw & (PAD_LEFT | PAD_RIGHT | PAD_START | PAD_SELECT);
    for (int i = 0; i < ACTIONS; i++)
        if (raw >> controls[who].button[i] & 1) out |= meaning[i];
    return out;
}

static int axis(const struct controls *c, int raw, int sense)
{
    int size = raw < 0 ? -raw : raw, dead = c->deadzone * 128 / 100;
    if (size <= dead) return 0;
    size = (size - dead) * 128 / (127 - dead);
    if (c->smooth && sense) size = (size + size * size / 128) / 2;
    if (sense) size = size * sense / 100;
    if (size > 128) size = 128;
    return raw < 0 ? -size : size;
}

int steering(int who)
{
    const struct controls *c = &controls[who];
    if (c->stick == STICK_OFF) return 0;
    return axis(c, c->stick == STICK_LEFT ? pads[who].left_x : pads[who].right_x, c->sense);
}

int pedals(int who)
{
    const struct controls *c = &controls[who];
    if (!c->pedals) return 0;
    return axis(c, c->stick == STICK_RIGHT ? pads[who].left_y : pads[who].right_y, 0);
}
