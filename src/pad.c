#include "psx.h"

#define JOY_DATA R8(0xbf801040)
#define JOY_STAT R16(0xbf801044)
#define JOY_MODE R16(0xbf801048)
#define JOY_CTRL R16(0xbf80104a)
#define JOY_BAUD R16(0xbf80104e)

struct pad pads[2];
static struct { int step, failures, frames, strength; } link[2];

static void delay(int n)
{
    for (volatile int i = 0; i < n; i++);
}

void pad_init(void)
{
    JOY_CTRL = 0x40;
    JOY_BAUD = 0x88;
    JOY_MODE = 0x0d;
    JOY_CTRL = 0;
}

static void select(int port)
{
    JOY_CTRL = 0x1003 | (port << 13);
    delay(100);
}

static void release(void)
{
    JOY_CTRL = 0;
    delay(100);
}

static int exchange(u8 out, int wait_ack, int timeout)
{
    int t;
    for (t = timeout; (JOY_STAT & 0x80) && t; t--);
    JOY_CTRL |= 0x10;
    I_STAT = ~0x80u;
    for (t = timeout; !(JOY_STAT & 1) && t; t--);
    JOY_DATA = out;
    for (t = timeout; !(JOY_STAT & 2) && t; t--);
    if (!t) return -1;
    int in = JOY_DATA;
    if (wait_ack) {
        for (t = timeout; !(I_STAT & 0x80) && t; t--);
        if (!t) return -1;
    }
    return in;
}

static int transfer(int port, const u8 *tx, int tx_len, u8 *rx)
{
    int id = -1;

    select(port);
    if (exchange(0x01, 1, 2000) >= 0 && (id = exchange(tx[0], 1, 2000)) >= 0) {
        int total = 3 + 2 * (id & 0x0f);
        for (int i = 2; i < total && id >= 0; i++) {
            int in = exchange(i - 1 < tx_len ? tx[i - 1] : 0, i < total - 1, 2000);
            if (in < 0 || (i == 2 && in != 0x5a)) id = -1;
            else if (i >= 3 && i < 9) rx[i - 3] = in;
        }
    }
    release();
    return id;
}

static void poll(int port)
{
    static const u8 setup[4][8] = {
        { 0x43, 0, 1, 0 }, { 0x4d, 0, 0, 1, 0xff, 0xff, 0xff, 0xff },
        { 0x44, 0, 1, 0 }, { 0x43, 0, 0, 0x5a, 0x5a, 0x5a, 0x5a, 0x5a }
    };
    struct pad *p = &pads[port];
    u8 rx[6] = { 0xff, 0xff, 0x80, 0x80, 0x80, 0x80 };
    u16 now = p->held;

    if (link[port].step >= 1 && link[port].step <= 4) {
        transfer(port, setup[link[port].step - 1], 8, rx);
        link[port].step++;
    } else {
        u8 tx[4] = { 0x42, 0, 0, 0 };
        if (link[port].frames) {
            link[port].frames--;
            tx[2] = 1;
            tx[3] = link[port].strength;
        }
        int id = transfer(port, tx, 4, rx);
        if (id >= 0) {
            now = ~(rx[0] | (rx[1] << 8));
            int analog = id == 0x73;
            p->left_x = analog ? rx[4] - 128 : 0;
            p->left_y = analog ? 128 - rx[5] : 0;
            p->right_x = analog ? rx[2] - 128 : 0;
            p->right_y = analog ? 128 - rx[3] : 0;
            p->present = 1;
            if (!link[port].step) link[port].step = 1;
            link[port].failures = 0;
        } else if (++link[port].failures > 30) {
            now = 0;
            p->left_x = p->left_y = p->right_x = p->right_y = p->present = 0;
            link[port].step = 0;
        }
    }
    p->pressed = now & ~p->held;
    p->held = now;
}

void pad_poll(void)
{
    poll(0);
    poll(1);
}

void pad_rumble(int port, int frames, int strength)
{
    link[port].frames = frames;
    link[port].strength = strength;
}

void pad_rumble_stop(void)
{
    link[0].frames = link[1].frames = 0;
}

int card_frame(int frame, u8 *data, int write)
{
    const int slow = 30000;
    int ok = 0, high = frame >> 8, low = frame & 255, sum = high ^ low;

    select(0);
    if (exchange(0x81, 1, slow) < 0 || exchange(write ? 0x57 : 0x52, 1, slow) < 0) goto done;
    if (exchange(0, 1, slow) != 0x5a || exchange(0, 1, slow) != 0x5d) goto done;
    if (exchange(high, 1, slow) < 0 || exchange(low, 1, slow) < 0) goto done;

    if (write) {
        for (int i = 0; i < 128; i++) {
            sum ^= data[i];
            if (exchange(data[i], 1, slow) < 0) goto done;
        }
        if (exchange(sum, 1, slow) < 0) goto done;
        if (exchange(0, 1, slow) != 0x5c || exchange(0, 1, slow) != 0x5d) goto done;
        ok = exchange(0, 0, slow) == 0x47;
    } else {
        if (exchange(0, 1, slow) != 0x5c || exchange(0, 1, slow) != 0x5d) goto done;
        if (exchange(0, 1, slow) != high || exchange(0, 1, slow) != low) goto done;
        for (int i = 0; i < 128; i++) {
            int in = exchange(0, 1, slow);
            if (in < 0) goto done;
            data[i] = in;
            sum ^= in;
        }
        ok = exchange(0, 1, slow) == sum;
        ok = exchange(0, 0, slow) == 0x47 && ok;
    }
done:
    release();
    delay(2000);
    return ok;
}
