// Plays the browser demo without a browser: node tests/web.mjs GAME.wasm (made by web/build.py GAME.wasm)
import { readFileSync, writeFileSync } from "node:fs";
const [UP, DOWN, LEFT, RIGHT, ITEM, SLIDE, CAMERA, RESPAWN, ENTER, ESC] = Array(10).keys();
const wasm = readFileSync(process.argv[2]);
let failed = 0;
const check = (name, ok, more = "") => { console.log(ok ? "ok  " : "FAIL", name, more); failed += !ok; };

function open() {
    const g = new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports, m = g.memory.buffer;
    const ints = new Int32Array(m), shorts = new Int16Array(m), at = name => g[name].value;
    const game = {
        g, picture: new Uint32Array(m, g.web_picture(), 320 * 240), peak: 0, down: 0, slowest: 0,
        me: n => ints[at("players") / 4 + n], word: (name, n = 0) => ints[at(name) / 4 + n], half: (name, n) => shorts[at(name) / 2 + n],
        run(n = 1) {
            while (n--) {
                const from = performance.now();
                g.web_frame(1);
                const sound = new Float32Array(m, g.web_sound(), g.web_sound_length() * 2);
                game.slowest = Math.max(game.slowest, performance.now() - from);
                for (const v of sound) game.peak = Math.max(game.peak, Math.abs(v));
            }
        },
        tap(...keys) { for (const k of keys) { g.web_key(k, 1); game.run(2); g.web_key(k, 0); game.run(12); } },
        hold(keys) {
            for (const k of [UP, DOWN, LEFT, RIGHT]) if (keys.includes(k) !== !!(game.down >> k & 1)) { g.web_key(k, +keys.includes(k)); game.down ^= 1 << k; }
        },
    };
    game.run(30);
    return game;
}

const wrap = a => ((a % 4096) + 6144) % 4096 - 2048;

function pilot(game, line) {
    const { me, word, half } = game, seg = me(7), t = (seg + 3) & 255;
    const x = word("center", t * 3) + half("right_x", t) * line / 4096, z = word("center", t * 3 + 2) + half("right_z", t) * line / 4096;
    const off = wrap(Math.atan2(x - (me(0) >> 8), z - (me(1) >> 8)) / (2 * Math.PI) * 4096 - me(5));
    const bend = Math.abs(wrap(half("seg_heading", (seg + 9) & 255) - half("seg_heading", seg)));
    const limit = bend < 250 ? 60 : bend < 600 ? 32 : 25, speed = me(4) >> 8;
    return [...(speed < limit ? [UP] : speed > limit + 5 ? [DOWN] : []), ...(off > 50 ? [RIGHT] : off < -50 ? [LEFT] : [])];
}

function gaps(picture) {
    const green = p => (p >> 8 & 255) - ((p & 255) + (p >> 16 & 255)) / 2, grey = p => Math.abs(green(p)) < 12 && (p & 255) < 130;
    let n = 0;
    for (let y = 130; y < 190; y++)
        for (let x = 4; x < 316; x++) {
            const i = y * 320 + x;
            if (green(picture[i]) > 45 && grey(picture[i - 3]) && grey(picture[i + 3]) && grey(picture[i - 960]) && grey(picture[i + 960])) n++;
        }
    return n;
}

for (let number = 0; number < 3; number++) {
    const game = open();
    game.tap(ENTER, ENTER, ENTER);
    for (let i = 0; i < number; i++) game.tap(RIGHT);
    game.tap(DOWN, DOWN, ENTER);
    check(`track ${number + 1} starts`, game.g.web_driving() && game.word("track") === number);
    let frames = 0, seams = 0;
    while (game.g.web_driving() && frames++ < 9000) {
        if (game.word("countdown") < 20) game.hold(pilot(game, frames % 900 < 300 ? 0 : frames % 900 < 600 ? 190 : -190));
        if (frames % 200 === 0) game.tap(ITEM);
        if (frames % 450 === 0) game.tap(CAMERA);
        game.run();
        if (number === 0 && gaps(game.picture) > 12 && !seams++) 0;
    }
    check(`track ${number + 1} finishes`, !game.g.web_driving() && game.me(19) > 0, `${(game.me(16) / 60).toFixed(1)} s, place ${game.me(20)}, slowest frame ${game.slowest.toFixed(1)} ms`);
    if (number === 0) check("no gaps in the road", !seams, `${seams} of ${frames} pictures`);
    check(`track ${number + 1} has sound`, game.peak > 0.05 && game.peak < 1, game.peak.toFixed(2));
    game.hold([]);
    game.run(20);
    check("record is saved", game.g.web_saves() > 0);
    game.tap(ESC);
}

const game = open();
game.tap(ENTER, ENTER, ENTER, ENTER);
game.g.web_pause();
game.run(5);
check("leaving the page pauses the race", !game.g.web_driving());
game.tap(ESC);
check("Esc resumes", game.g.web_driving());
process.exit(failed ? 1 : 0);
