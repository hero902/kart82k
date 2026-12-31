# Kart82K

PlayStation 1 homebrew in bare-metal C (no SDK, no BIOS calls after boot). It boots from a memory card through FreePSXBoot, unpacks into RAM and never touches the disc. Credit on screen: "BY M.A. 2026".

## Hard limits
- At most 100 kB used on the card (`make` prints "card used"). RAM may use the full 2 MB.
- The game must use exactly 82 kB of the card, because of its name; `card.py` stops the build otherwise.
- `make -C src release` builds the 22 images in `release/`, one per BIOS (`images.py`).
- Owner's console: SCPH-9000 (BIOS 4.0, NTSC-J, 60 Hz), card in slot 1, on a LinkRetro memory card (sd2psx family).
- One-player races should hold 60 fps, two-player 30.

## Commands
- `./dev tools/setup.sh`: once; fetches and builds the card builder and the test emulator into `vendor/`
- `./dev make -C src`: builds `src/Kart82K.mcd`
- `./dev python3 tests/run_all.py`: full test run, a few minutes; screenshots land in `tests/out/`
- `tools/install.sh /Volumes/NAME`: copies the card to the microSD and keeps saved records

`./dev` runs a command in Docker. On Linux with `mipsel-linux-gnu-gcc`, Python 3, numpy and Pillow installed, run the commands without it.

## Source map
- `main.c` states, menus, settings, main loop | `race.c` driving, rivals, items, ranking, ghost
- `view.c` camera, draw order, HUD, showroom | `world.c` road, scenery, weather, particles, clipping
- `model.c` karts, item boxes, rockets | `track.c` layouts, hills, boost pads | `skin.c` liveries
- `gpu.c` display list, DMA, text | `snd.c` SPU driver, music | `pad.c` controllers and raw card access
- `input.c` button mapping, deadzone | `save.c` records | `unpack.c`, `stub.s` LZMA loader
- `art.py` draws every texture and the pixel font; `sound.py` synthesises samples and holds the songs
- `card.py` writes the final card

## Things that will bite you
- The FreePSXBoot builder overwrites the second half of the card with a copy of the first. Anything over about 55 kB breaks unless `card.py` runs afterwards. Never ship the builder's raw output.
- The save magic stays "KART" and the installer still picks up records from the old `MartyKart` and `KartRace` folders, the game's earlier names.
- FreePSXBoot puts the payload at a different frame for some BIOSes; `card.py` finds it by its marker.
- Game logic always runs in 60ths of a second. On 50 Hz consoles (`console_is_pal`, BIOS string ending in E) `gpu_elapsed` returns 6 steps per 5 frames.
- Clipped road polygons are projected in C (`screen()`), unclipped ones by the GTE, and exact divisions round differently. `screen()` sits one pixel high on purpose so pieces overlap instead of leaving a line.
- `showing` is set while a track only runs behind the menus: no rivals, no power crates.
- Saves live in card frames 1000 and 1001 only. A frame is written only if it already starts with "KART"; keep that check, it protects other people's cards.
- `struct records` is a save format. Keep existing offsets (`old_sum` stays at byte 52), add new fields at the end, stay under 124 bytes.
- Real PS1 GPUs drop polygons wider than 1023 or taller than 511 pixels. Emulators may not. `screen()` in `world.c` clamps for this.
- GTE needs view depth above half the focal length, hence the near plane and distance checks before drawing models.
- In `model.c` a box face is visible when `gte_facing(...) < 0`. The opposite sign draws the inside.
- `gpu.c` has a low-latency mode (draw, then show) and falls back to drawing in parallel when frames run late. SELECT in menus or while paused toggles a meter: fps, CPU %, GPU %.
- Constants such as `ROAD` and texture names share one namespace; a clash compiles silently.
- The emulator boots a stand-in for the exploit. Triggering it from the BIOS memory card screen, and real frame rate, can only be checked on the console. Say so rather than claiming it works.

- `players[0].view` is overwritten by the menu demo; the chosen camera lives in `setup.view`.
- `new_record` is 2 while a record is unsaved and 1 once written. Leave a race through `start_race` or `to_menu`, both save it.
- Kart shapes are data in `model.c`: `GROUP` rows are depth-sorted against wheels and driver, rows inside a group run front to rear, `UNDER` rows draw first, `FAR` rows also form the distant model. Look at `tests/showroom.py` output (all karts, five angles) after any change.
- Wheels get their own GTE matrix at 8x vertex scale (`load_wheel`); rotating them in whole model units makes them warp. Visible steering is capped at 22 degrees and shrinks with speed (`wheel_angle`).
- Tuning is per player, -3 to 3 with 0 as stock (`tune`, applied in `top_speed`, `pull_of`, `grip_of` and `drive`). Every slider is a trade-off; keep it that way.
- Default buttons: L2 brake, SELECT back on track. `records.layout` is 0 in saves from before that change, which `apply` converts once.
- Menu screens share `heading_bar(above, title, help, keys)`: small context line, title, one line of help for the selected row, button legend. Button symbols in a legend are the `CROSS_`, `SQUARE_`, `TRIANGLE_`, `CIRCLE_`, `SIDES_`, `UPDOWN_` strings; never spell a face button out as a word. The main menu remembers its row (`main_row`). `tests/menushots.py` renders every screen.
- The console is connected by composite video. `gfx_soften` averages neighbouring pixels at the end of each frame (option PICTURE: SOFT, off when `sharp`); it needs the mask bit set on everything drawn, and `gpu_clut` uploads need it clear again. Judge visual changes with `tests/tvshots.py NAME`, which simulates the composite signal; avoid single-pixel vertical detail and very saturated thin text.
- Factory liveries are in `skin.c`, four per kart; `P_OWN` picks the kart's signature pattern. Rivals share one livery column so their colours never clash.
- `tests/bugs.py` holds one check per fixed bug; add a new one when fixing something.

## Browser demo
- `python3 web/build.py` (clang + wasm-ld) compiles the game's own C with `-DWEB` into one file, `docs/index.html`, served by GitHub Pages from `main` `/docs`. Rebuild and commit it after changing the game.
- `web/`: `gte.h`, `gpu.h`, `spu.c` stand in for the chips, `keys.c` for pad and card, `demo.h` holds what the demo hides (3 karts, one track, title to kart to race, no menus), `page.html` is the page.
- `python3 web/build.py /tmp/game.wasm && node tests/web.mjs /tmp/game.wasm` races with every demo kart.
- `WEB` code must leave the PS1 `kart.bin` byte-identical; compare before and after.
- `screen()` in `world.c` uses `OVERLAP 0` on the web. On the PS1 the overlap can leave a one-pixel line along the middle of the road when seen from the side; `tests/seams.py` only looks at one column and misses it. Likely fix: use the GTE's own point for corners that were not cut.

## Licence
MIT (`LICENSE`); everything shipped with the game must stay compatible and be listed in `THIRD-PARTY.md`.

## Owner's taste
- Keep the retro pixel font everywhere, including the logo.
- Clean code, few comments. Decide sensibly instead of asking, and look at screenshots before calling a visual change done.
- Trees and barriers must stay solid and still; every menu screen has a back option.
- Reply in the language the owner writes in (Slovak or English).

## Ideas not done yet
- Ghost laps are lost at power-off
