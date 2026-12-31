/* Stand-in for the controller ports: keyboard as pad 1, browser storage as the memory card. */
#include "../src/game.h"

enum { K_UP = 1, K_DOWN = 2, K_LEFT = 4, K_RIGHT = 8, K_ITEM = 16, K_SLIDE = 32, K_CAMERA = 64, K_RESPAWN = 128, K_ENTER = 256, K_ESC = 512, K_GEAR_DOWN = 1024, K_GEAR_UP = 2048 };

struct gte gte;
u32 web_ignored;
struct pad pads[2];
static u32 held, tapped, card[2][32];
static int saves;

int web_driving(void);

static u16 buttons(u32 keys)
{
    static const u16 drive[12] = { PAD_CROSS, PAD_L2, PAD_LEFT, PAD_RIGHT, PAD_R2, PAD_CIRCLE, PAD_TRIANGLE, PAD_SELECT, PAD_START, PAD_START, PAD_L1, PAD_R1 };
    static const u16 choose[12] = { PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT, PAD_CROSS, 0, 0, 0, PAD_CROSS, PAD_TRIANGLE, 0, 0 };
    const u16 *map = web_driving() ? drive : choose;
    u16 out = 0;
    for (int i = 0; i < 12; i++)
        if (keys >> i & 1) out |= map[i];
    return out;
}

void web_key(int bit, int down)
{
    if (down) tapped |= ~held & 1u << bit, held |= 1u << bit;
    else held &= ~(1u << bit);
}

void web_release(void) { held = tapped = 0; }

void pad_init(void) { pads[0].present = 1; }

void pad_poll(void)
{
    pads[0].held = buttons(held | tapped);
    pads[0].pressed = buttons(tapped);
    tapped = 0;
}

void pad_rumble(int port, int frames, int strength) { (void)port; (void)frames; (void)strength; }
void pad_rumble_stop(void) { }

int card_frame(int frame, u8 *data, int write)
{
    u32 *slot = card[frame & 1], *words = (u32 *)data;
    if (write) saves++;
    else if (slot[0] != 0x5452414b) slot[0] = 0x5452414b;
    for (int i = 0; i < 32; i++)
        if (write) slot[i] = words[i];
        else words[i] = slot[i];
    return 1;
}

u32 *web_card(void) { return card[0]; }
int web_saves(void) { return saves; }
