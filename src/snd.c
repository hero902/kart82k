#include "sound.h"

#ifdef WEB
#include "../web/spu.h"
#else
#define SPU(a)      R16(0xbf801c00 + (a))
#define KEY_ON(m)   SPU(0x188) = (m)
#define KEY_OFF(m)  SPU(0x18c) = (m)
#endif
#define VOICE(v, a) SPU((v) * 16 + (a))
#define HOLD        0x5fca
#define FADE(rate)  (0xc00a | ((rate) << 8))

enum { V_LEAD, V_ECHO, V_BASS, V_ARP, V_PAD, V_KICK, V_SNARE, V_HAT, V_SFX, V_ENGINE = 12, V_SKID = 14, VOICES = 15 };

extern const u32 sound_data[];

static int song_level = 10, effect_level = 10, song = -1, frame, step, sfx_slot;
static struct { int slide, pitch, life, next; } sfx_voice[4];

static const struct { u16 sample, pitch, volume, adsr1, adsr2; short slide; u8 life; signed char next; } sfx_table[] = {
    [SFX_MOVE]   = { S_SOFT, 5400, 0x0c00, 0x80ff, FADE(10), 0, 5, -1 },
    [SFX_OK]     = { S_PLUCK, 4300, 0x1000, 0x80ff, FADE(12), 0, 6, 16 },
    [SFX_PICKUP] = { S_PLUCK, 5450, 0x1200, 0x80ff, FADE(12), 0, 5, 17 },
    [SFX_BOOST]  = { S_NOISE, 1500, 0x1c00, 0x80ff, FADE(14), 90, 40, -1 },
    [SFX_CRASH]  = { S_CRASH, 1024, 0x3000, 0x80ff, HOLD, 0, 40, -1 },
    [SFX_THUD]   = { S_CRASH, 1500, 0x2000, 0x80ff, FADE(11), -20, 14, -1 },
    [SFX_LAP]    = { S_LEAD, 4300, 0x1000, 0x80ff, FADE(12), 0, 7, 16 },
    [SFX_COUNT]  = { S_LEAD, 2720, 0x1400, 0x80ff, FADE(12), 0, 14, -1 },
    [SFX_GO]     = { S_LEAD, 5440, 0x1400, 0x80ff, FADE(12), 0, 36, -1 },
    [SFX_ROCKET] = { S_NOISE, 3600, 0x2000, 0x80ff, FADE(14), -60, 34, -1 },
    [SFX_ZAP]    = { S_SKID, 7000, 0x2400, 0x80ff, HOLD, -170, 32, 18 },
    [SFX_WARN]   = { S_LEAD, 6400, 0x0e00, 0x80ff, FADE(10), 0, 6, -1 },
    [SFX_SHIELD] = { S_SOFT, 2700, 0x1400, 0x80ff, FADE(14), 110, 26, -1 },
    [SFX_OIL]    = { S_SOFT, 3000, 0x1800, 0x80ff, FADE(12), -90, 20, -1 },
    [SFX_WIN]    = { S_LEAD, 4300, 0x1200, 0x80ff, FADE(12), 0, 9, 19 },
    [SFX_LAND]   = { S_KICK, 1300, 0x2400, 0x80ff, FADE(11), 0, 10, -1 },
    [16]         = { S_PLUCK, 6450, 0x1000, 0x80ff, FADE(13), 0, 16, -1 },
    [17]         = { S_PLUCK, 8170, 0x1200, 0x80ff, FADE(13), 0, 16, -1 },
    [18]         = { S_CRASH, 800, 0x2400, 0x80ff, HOLD, 0, 40, -1 },
    [19]         = { S_LEAD, 5420, 0x1200, 0x80ff, FADE(12), 0, 9, 20 },
    [20]         = { S_LEAD, 6450, 0x1200, 0x80ff, FADE(12), 0, 9, 21 },
    [21]         = { S_LEAD, 8600, 0x1400, 0x80ff, FADE(15), 0, 40, -1 },
};

static void delay(int n)
{
    for (volatile int i = 0; i < n; i++);
}

static void volume(int v, int left, int right)
{
    VOICE(v, 0x0) = left;
    VOICE(v, 0x2) = right;
}

static void key_on(int v, int sample, int pitch, int left, int right, int adsr1, int adsr2)
{
    volume(v, left, right);
    VOICE(v, 0x4) = pitch > 0x3fff ? 0x3fff : pitch;
    VOICE(v, 0x6) = sample >> 3;
    VOICE(v, 0x8) = adsr1;
    VOICE(v, 0xa) = adsr2;
    KEY_ON(1 << v);
}

static void upload(void)
{
    const u16 *data = (const u16 *)sound_data;
    SPU(0x1ac) = 4;
    for (int at = 0; at < SOUND_BYTES; at += 64) {
        SPU(0x1a6) = (0x1010 + at) >> 3;
        for (int i = 0; i < 32; i++) SPU(0x1a8) = *data++;
        SPU(0x1aa) = 0xc010;
        for (int t = 20000; (SPU(0x1ae) & 0x400) && t; t--);
        delay(60);
        SPU(0x1aa) = 0xc000;
        delay(20);
    }
}

void snd_init(void)
{
    static const u16 room[32] = {
        0x007d, 0x005b, 0x6d80, 0x54b8, 0xbed0, 0x0000, 0x0000, 0xba80, 0x5800, 0x5300, 0x04d6, 0x0333, 0x03f0, 0x0227, 0x0374, 0x01ef,
        0x0334, 0x01b5, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x01b4, 0x0136, 0x00b8, 0x005c, 0x8000, 0x8000
    };

    DPCR |= 0x000b0000;
    SPU(0x180) = SPU(0x182) = 0;
    SPU(0x184) = SPU(0x186) = 0;
    SPU(0x1aa) = 0;
    delay(1000);
    KEY_OFF(0xffff);
    SPU(0x18e) = 0x00ff;
    SPU(0x190) = SPU(0x192) = 0;
    SPU(0x194) = SPU(0x196) = 0;
    SPU(0x198) = SPU(0x19a) = 0;
    SPU(0x1b0) = SPU(0x1b2) = 0;
    SPU(0x1b4) = SPU(0x1b6) = 0;
    SPU(0x1aa) = 0xc000;
    delay(1000);
    upload();

    SPU(0x1a2) = 0xfb28;
    for (int i = 0; i < 32; i++) SPU(0x1c0 + i * 2) = room[i];
    SPU(0x198) = (1 << V_LEAD) | (1 << V_ECHO) | (1 << V_ARP) | (1 << V_PAD) | (1 << V_SNARE) | (15 << V_SFX);
    SPU(0x1aa) = 0xc080;
    SPU(0x184) = SPU(0x186) = 0x1a00;
    SPU(0x180) = SPU(0x182) = 0x3800;
}

void snd_volume(int music, int effects)
{
    song_level = music;
    effect_level = effects;
}

static void start_sfx(int id)
{
    int s = sfx_slot = (sfx_slot + 1) & 3, loud = sfx_table[id].volume * effect_level / 10;
    key_on(V_SFX + s, sfx_table[id].sample, sfx_table[id].pitch, loud, loud,
           sfx_table[id].adsr1, sfx_table[id].adsr2);
    sfx_voice[s].pitch = sfx_table[id].pitch;
    sfx_voice[s].slide = sfx_table[id].slide;
    sfx_voice[s].life = sfx_table[id].life;
    sfx_voice[s].next = sfx_table[id].next;
}

void snd_play(int id) { start_sfx(id); }

static void update_sfx(void)
{
    for (int s = 0; s < 4; s++) {
        if (!sfx_voice[s].life) continue;
        int p = sfx_voice[s].pitch += sfx_voice[s].slide;
        if (p < 200) p = sfx_voice[s].pitch = 200;
        if (sfx_voice[s].slide) VOICE(V_SFX + s, 0x4) = p > 0x3fff ? 0x3fff : p;
        if (--sfx_voice[s].life) continue;
        KEY_OFF(1 << (V_SFX + s));
        if (sfx_voice[s].next >= 0) start_sfx(sfx_voice[s].next);
    }
}

static void play_note(int v, int sample, int midi, int left, int right, int adsr2)
{
    key_on(v, sample, note_pitch[midi - 24], left * song_level / 10, right * song_level / 10, 0x80ff, adsr2);
}

static void play_drum(int v, int sample, int pitch, int left, int right, int adsr2)
{
    key_on(v, sample, pitch, left * song_level / 10, right * song_level / 10, 0x80ff, adsr2);
}

static void update_song(void)
{
    static const u16 kicks[5] = { 0x1111, 0x2491, 0x0911, 0x0101, 0x1449 };
    static const u16 snares[5] = { 0x1010, 0x1010, 0x1010, 0x0010, 0x9010 };
    static const u16 hats[5] = { 0x5555, 0xffff, 0x5d5d, 0x4444, 0x7575 };
    static const u16 basses[5] = { 0x5555, 0x3333, 0x5249, 0x0111, 0x1249 };
    static const u8 arps[4] = { 0, 1, 2, 1 };

    if (song < 0) return;
    if (!frame) {
        int s = step & 127, beat = step & 15, style = songs[song].style, again = (step >> 7) & 1;
        int chord = songs[song].chord[s >> 4], root = chord & 127, minor = chord >> 7;
        int tone[3] = { 0, minor ? 3 : 4, 7 };
        int n = songs[song].tune[s];

        if (n && n != 255) {
            play_note(V_LEAD, again ? S_LEAD : S_PLUCK, n, 0x0b00, 0x0800, FADE(13));
            if (again) play_note(V_ECHO, S_SOFT, n - 12, 0x0700, 0x0b00, FADE(13));
        } else if (!n) {
            KEY_OFF((1 << V_LEAD) | (1 << V_ECHO));
        }
        if (!beat) play_note(V_PAD, S_SOFT, root + 24 + tone[1], 0x0600, 0x0600, FADE(15));
        if (basses[style] >> beat & 1)
            play_note(V_BASS, S_BASS, root + (beat == 14 || (style == 1 && (beat & 1)) ? 12 : 0), 0x1700, 0x1700, FADE(13));
        if (style == 3 ? !(beat & 1) : 1)
            play_note(V_ARP, S_PLUCK, root + 24 + tone[arps[beat & 3]] + (beat & 8 ? 12 : 0), 0x0300, 0x0680, FADE(11));
        if (kicks[style] >> beat & 1) play_drum(V_KICK, S_KICK, 1365, 0x2200, 0x2200, HOLD);
        if ((snares[style] >> beat & 1) || (s >= 124 && again)) play_drum(V_SNARE, S_SNARE, 1365, 0x1500, 0x1300, FADE(12));
        if (hats[style] >> beat & 1) play_drum(V_HAT, S_HAT, 1700, beat & 3 ? 0x0600 : 0x0a00, beat & 3 ? 0x0900 : 0x0a00, FADE(10));
        step++;
    }
    frame = (frame + 1) % songs[song].speed;
}

void snd_song(int next)
{
    if (next == song) return;
    song = next;
    frame = step = 0;
    if (next < 0) KEY_OFF(0xff);
}

void snd_engine(int slot, int pitch, int left, int right)
{
    static int running;
    int v = V_ENGINE + slot;
    left = left * effect_level / 10;
    right = right * effect_level / 10;
    if (!left && !right) {
        if (running >> slot & 1) KEY_OFF(1 << v);
        running &= ~(1 << slot);
        return;
    }
    if (!(running >> slot & 1)) {
        key_on(v, S_ENGINE, pitch, left, right, 0x80ff, HOLD);
        running |= 1 << slot;
    }
    VOICE(v, 0x4) = pitch;
    volume(v, left, right);
}

void snd_skid(int level, int pitch)
{
    static int running;
    level = level * effect_level / 10;
    if (!level) {
        if (running) KEY_OFF(1 << V_SKID);
        running = 0;
        return;
    }
    if (!running) key_on(V_SKID, S_SKID, pitch, level, level, 0x80ff, HOLD);
    running = 1;
    VOICE(V_SKID, 0x4) = pitch;
    volume(V_SKID, level, level);
}

void snd_update(void)
{
    update_sfx();
    update_song();
#ifdef WEB
    spu_step();
#endif
}
