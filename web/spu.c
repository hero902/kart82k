/* Stand-in for the PS1 sound chip: ADPCM voices, envelopes and the reverb unit, 44100 Hz stereo. */
#include "../src/psx.h"
#include "../src/sound.h"
#include "spu.h"

#define VOICES 15
#define STEP_SAMPLES 735
#define ROOM 8192

enum { OFF, ATTACK, DECAY, SUSTAIN, RELEASE };

extern const u32 sound_data[];
volatile u16 spu_regs[256];

static struct voice {
    int phase, level, wait, at, loop, index, position, history[2], block[28], recent[4], ended;
} voices[VOICES];
static short echo[ROOM];
static int echo_at, room_in[2], room_out[2], room_last[2], half;
static float sound[STEP_SAMPLES * 3 * 2];
static int filled;

static int clip(int v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }

static void decode(struct voice *v)
{
    static const int pos[5] = { 0, 60, 115, 98, 122 }, neg[5] = { 0, 0, -52, -55, -60 };
    if (v->ended || v->at < 0x1010 || v->at + 16 > 0x1010 + SOUND_BYTES) {
        for (int i = 0; i < 28; i++) v->block[i] = 0;
        v->phase = OFF;
        return;
    }
    const u8 *from = (const u8 *)sound_data + v->at - 0x1010;
    int shift = from[0] & 15, filter = from[0] >> 4 & 7, flags = from[1];
    if (filter > 4) filter = 4;
    if (flags & 4) v->loop = v->at;
    for (int i = 0; i < 28; i++) {
        int nibble = from[2 + i / 2] >> (i & 1) * 4 & 15;
        int s = (short)(nibble << 12) >> shift;
        s = clip(s + ((v->history[0] * pos[filter] + v->history[1] * neg[filter] + 32) >> 6));
        v->history[1] = v->history[0];
        v->block[i] = v->history[0] = s;
    }
    v->at += 16;
    if (flags & 1) {
        v->at = v->loop;
        if (!(flags & 2)) v->ended = 1;
    }
}

static int next_sample(struct voice *v)
{
    if (v->index >= 28) {
        decode(v);
        v->index = 0;
    }
    return v->block[v->index++];
}

void spu_key_on(u32 mask)
{
    for (int i = 0; i < VOICES; i++) {
        if (!(mask >> i & 1)) continue;
        struct voice *v = &voices[i];
        *v = (struct voice){ .phase = ATTACK, .at = SPU(i * 16 + 6) << 3, .index = 28 };
        v->loop = v->at;
    }
}

void spu_key_off(u32 mask)
{
    for (int i = 0; i < VOICES; i++)
        if (mask >> i & 1 && voices[i].phase) voices[i].phase = RELEASE, voices[i].wait = 0;
}

static void slope(struct voice *v, int shift, int step, int falling, int curved)
{
    if (v->wait-- > 0) return;
    int wait = shift > 11 ? 1 << (shift - 11) : 1;
    step = falling ? -8 + step : 7 - step;
    if (shift < 11) step *= 1 << (11 - shift);
    if (curved && !falling && v->level > 0x6000) wait *= 4;
    if (curved && falling) step = step * v->level >> 15;
    v->wait = wait - 1;
    v->level += step;
    if (v->level < 0) v->level = 0;
    if (v->level > 32767) v->level = 32767;
}

static void envelope(struct voice *v, int first, int second)
{
    if (v->phase == ATTACK) {
        slope(v, first >> 10 & 31, first >> 8 & 3, 0, first >> 15);
        if (v->level == 32767) v->phase = DECAY, v->wait = 0;
    } else if (v->phase == DECAY) {
        slope(v, first >> 4 & 15, 0, 1, 1);
        if (v->level <= ((first & 15) + 1) << 11) v->phase = SUSTAIN, v->wait = 0;
    } else if (v->phase == SUSTAIN) {
        if ((second >> 6 & 127) != 127) slope(v, second >> 8 & 31, second >> 6 & 3, second >> 14 & 1, second >> 15);
    } else {
        slope(v, second & 31, 0, 1, second >> 5 & 1);
        if (!v->level) v->phase = OFF;
    }
}

static int gain(int reg) { return (short)SPU(0x1c0 + reg * 2); }
static short *room(int reg, int back) { return &echo[(echo_at + SPU(0x1c0 + reg * 2) * 4 - back) & (ROOM - 1)]; }
static int times(int a, int b) { return a * b >> 15; }

static void reverb(void)
{
    enum { D1, D2, IIR, COMB1, COMB2, COMB3, COMB4, WALL, ALL1, ALL2, SAME, COMB1_AT = 12, COMB2_AT = 14, SAME_FROM = 16,
           DIFF = 18, COMB3_AT = 20, COMB4_AT = 22, DIFF_FROM = 24, ALL1_AT = 26, ALL2_AT = 28, IN = 30 };
    int in[2] = { times(room_in[0] / 2, gain(IN)), times(room_in[1] / 2, gain(IN + 1)) };
    for (int s = 0; s < 2; s++) {
        int same = *room(SAME + s, 1), diff = *room(DIFF + s, 1);
        int from_same = clip(in[s] + times(*room(SAME_FROM + s, 0), gain(WALL)) - same);
        int from_diff = clip(in[s] + times(*room(DIFF_FROM + (s ^ 1), 0), gain(WALL)) - diff);
        *room(SAME + s, 0) = clip(times(from_same, gain(IIR)) + same);
        *room(DIFF + s, 0) = clip(times(from_diff, gain(IIR)) + diff);
    }
    for (int s = 0; s < 2; s++) {
        int out = clip(times(gain(COMB1), *room(COMB1_AT + s, 0)) + times(gain(COMB2), *room(COMB2_AT + s, 0)) +
                       times(gain(COMB3), *room(COMB3_AT + s, 0)) + times(gain(COMB4), *room(COMB4_AT + s, 0)));
        for (int k = 0; k < 2; k++) {
            int back = SPU(0x1c0 + (D1 + k) * 2) * 4, amount = gain(ALL1 + k), at = k ? ALL2_AT : ALL1_AT;
            int old = *room(at + s, back);
            out = clip(out - times(amount, old));
            *room(at + s, 0) = out;
            out = clip(times(out, amount) + old);
        }
        room_last[s] = room_out[s];
        room_out[s] = out;
    }
    echo_at = (echo_at + 1) & (ROOM - 1);
    room_in[0] = room_in[1] = 0;
}

static void sample(float *to)
{
    int dry[2] = { 0, 0 }, wet[2] = { 0, 0 };
    for (int i = 0; i < VOICES; i++) {
        struct voice *v = &voices[i];
        if (!v->phase) continue;
        v->position += SPU(i * 16 + 4);
        while (v->position >= 4096) {
            v->position -= 4096;
            for (int k = 0; k < 3; k++) v->recent[k] = v->recent[k + 1];
            v->recent[3] = next_sample(v);
        }
        if (!v->phase) continue;
        envelope(v, SPU(i * 16 + 8), SPU(i * 16 + 10));
        float t = v->position / 4096.f, u = 1 - t;
        float value = (u * u * u * v->recent[0] + (3 * t * t * t - 6 * t * t + 4) * v->recent[1] +
                       (3 * u * u * u - 6 * u * u + 4) * v->recent[2] + t * t * t * v->recent[3]) / 6;
        int now = (int)value * v->level >> 15;
        for (int s = 0; s < 2; s++) {
            int part = now * ((short)SPU(i * 16 + s * 2) * 2) >> 15;
            dry[s] += part;
            if (SPU(0x198) >> i & 1) wet[s] += part;
        }
    }
    for (int s = 0; s < 2; s++) room_in[s] += clip(wet[s]);
    half ^= 1;
    if (!half) reverb();
    for (int s = 0; s < 2; s++) {
        int echoed = half ? (room_last[s] + room_out[s]) / 2 : room_last[s];
        int all = clip(clip(dry[s]) + times(echoed, (short)SPU(0x184 + s * 2)));
        to[s] = clip(all * ((short)SPU(0x180 + s * 2) * 2) >> 15) / 32768.f;
    }
}

void spu_step(void)
{
    if (filled >= 3) filled = 0;
    for (int i = 0; i < STEP_SAMPLES; i++) sample(&sound[(filled * STEP_SAMPLES + i) * 2]);
    filled++;
}

const float *web_sound(void) { return sound; }

int web_sound_length(void)
{
    int n = filled * STEP_SAMPLES;
    filled = 0;
    return n;
}
