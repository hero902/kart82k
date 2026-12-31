# Kart82K

A 3D kart racer for the original PlayStation that starts from a memory card, with no disc and no modchip. The whole game fits in 82 kB. By M.A., 2026.

## ▶ [PLAY THE DEMO IN YOUR BROWSER](https://hero902.github.io/kart82k/)

[![Click to play the demo](docs/demo.png)](https://hero902.github.io/kart82k/)

> [!CAUTION]
> # THIS IS ONLY A DEMO, NOT THE FULL GAME
> The browser version is a small taste, played on a keyboard. The full game runs on a **PlayStation**: see [Play it](#play-it).
>
> | | Browser demo | Full game |
> |---|---|---|
> | Tracks | **1** | **9** |
> | Karts | **3** | **6**, with liveries and a paint shop |
> | Modes | One race | Quick race, Grand Prix, time trial, two players |
> | Tuning and options | No | Yes |

## The full game

![Title screen](docs/title.png) ![Race](docs/race.png)
![Kart select](docs/karts.png) ![Night City](docs/night.png)

## What is in it
- 9 tracks, 3 cups, 6 karts with 4 liveries each, and a paint shop
- Quick race, Grand Prix, time trial with ghost, and two-player split screen
- Power-ups, boost pads, slipstream, weather, and four rival levels
- Tuning, remappable buttons, analog stick settings, DualShock vibration
- Saved records, trophies and settings
- A picture mode that reduces false colours on composite video

## Play it
You need something that can hold a full memory card image, such as a MemCard PRO, sd2psx or LinkRetro.

1. Find your console's model on the label underneath and take its image from the table.
2. Copy it to the card as a full image, for **slot 1**.
3. Turn the console on without a disc and open the Memory Card screen.

If a model appears more than once, try each image: they are for different BIOS versions, and a wrong one is not expected to start.

| Model | Region | BIOS | Image |
|---|---|---|---|
| SCPH-1000 | Japan | 1.0 | [download](release/Kart82K_Japan_BIOS-1.0_SCPH-1000.mcd) |
| SCPH-3000 | Japan | 1.1 | [download](release/Kart82K_Japan_BIOS-1.1_SCPH-3000.mcd) |
| SCPH-1001 | America | 2.0 | [download](release/Kart82K_America_BIOS-2.0_SCPH-1001.mcd) |
| SCPH-1002 | Europe | 2.0 | [download](release/Kart82K_Europe_BIOS-2.0_SCPH-1002.mcd) |
| SCPH-1001 | America | 2.1 | [download](release/Kart82K_America_BIOS-2.1_SCPH-1001.mcd) |
| SCPH-1002 | Europe | 2.1 | [download](release/Kart82K_Europe_BIOS-2.1_SCPH-1002.mcd) |
| SCPH-3500 | Japan | 2.1 | [download](release/Kart82K_Japan_BIOS-2.1_SCPH-3500.mcd) |
| SCPH-1001, SCPH-5003 | America | 2.2 | [download](release/Kart82K_America_BIOS-2.2_SCPH-1001-5003.mcd) |
| SCPH-1002 | Europe | 2.2 | [download](release/Kart82K_Europe_BIOS-2.2_SCPH-1002.mcd) |
| SCPH-5000 | Japan | 2.2 | [download](release/Kart82K_Japan_BIOS-2.2_SCPH-5000.mcd) |
| SCPH-5500 | Japan | 3.0 | [download](release/Kart82K_Japan_BIOS-3.0_SCPH-5500.mcd) |
| SCPH-5001, SCPH-5501, SCPH-5503, SCPH-7003 | America | 3.0 | [download](release/Kart82K_America_BIOS-3.0_SCPH-5001-5501-5503-7003.mcd) |
| SCPH-5502, SCPH-5552 | Europe | 3.0 | [download](release/Kart82K_Europe_BIOS-3.0_SCPH-5502-5552.mcd) |
| SCPH-7000, SCPH-7500, SCPH-9000 | Japan | 4.0 | [download](release/Kart82K_Japan_BIOS-4.0_SCPH-7000-7500-9000.mcd) |
| SCPH-7000W | America | 4.1 | [download](release/Kart82K_America_BIOS-4.1_SCPH-7000W.mcd) |
| SCPH-7001, SCPH-7501, SCPH-7503, SCPH-9001, SCPH-9003, SCPH-9903 | America | 4.1 | [download](release/Kart82K_America_BIOS-4.1_SCPH-7001-7501-7503-9001-9003-9903.mcd) |
| SCPH-7002, SCPH-7502, SCPH-9002 | Europe | 4.1 | [download](release/Kart82K_Europe_BIOS-4.1_SCPH-7002-7502-9002.mcd) |
| SCPH-100 | Japan | 4.3 | [download](release/Kart82K_Japan_BIOS-4.3_SCPH-100.mcd) |
| SCPH-101 | America | 4.4 | [download](release/Kart82K_America_BIOS-4.4_SCPH-101.mcd) |
| SCPH-102 | Europe | 4.4 | [download](release/Kart82K_Europe_BIOS-4.4_SCPH-102.mcd) |
| SCPH-101, SCPH-103 | America | 4.5 | [download](release/Kart82K_America_BIOS-4.5_SCPH-101-103.mcd) |
| SCPH-102 | Europe | 4.5 | [download](release/Kart82K_Europe_BIOS-4.5_SCPH-102.mcd) |

**BIOS 2.0** also needs a second memory card, with any content, in slot 2.

> **Warning:** the image replaces everything on that memory card, and the card will not work for normal saves. Use a virtual card or one you can wipe.

European consoles run at 50 Hz with the same game speed. Options has a 60 Hz setting for TVs that accept it.

Every image has been started in an emulator, using a stand-in for the console's own menu. The game was developed on an SCPH-9000; other models have not been tried on real hardware. Reports are welcome.

For a LinkRetro microSD, this script picks the image for your model and keeps saved records:

    tools/install.sh /Volumes/NAME 9000

## Controls

| Button | Action |
|---|---|
| Cross | Gas |
| L2 | Brake |
| R2 | Use item |
| Circle | Handbrake |
| Triangle | Camera |
| R1 / L1 | Gear up / down |
| Select | Back on track |
| Start | Pause |

Everything except steering on the D-pad and Start can be changed in Options.

## Build
Needs Docker.

    ./dev tools/setup.sh
    ./dev make -C src            # one image, for testing
    ./dev make -C src release    # every image, into release/
    ./dev python3 tests/run_all.py
    python3 web/build.py         # browser demo, into docs/index.html (needs clang and lld)

The game is bare-metal C and MIPS assembly without an SDK. Textures, sounds and music are generated by `src/art.py` and `src/sound.py`. The tests play the game in an emulator. The browser demo is the same C code compiled to WebAssembly, with small stand-ins for the console's graphics and sound chips in `web/`.

## Licence
MIT, see [LICENSE](LICENSE). Parts by other people are listed in [THIRD-PARTY.md](THIRD-PARTY.md).

This is an unofficial fan project. It is not made, approved or supported by Sony or any other company. PlayStation is a trademark of Sony Interactive Entertainment.
