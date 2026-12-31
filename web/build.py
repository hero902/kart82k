"""Builds the browser demo: docs/index.html, one file with the whole game inside. Needs clang and wasm-ld.
With a file name it writes the bare game there instead, for tests/web.mjs."""
import base64, pathlib, subprocess, sys, tempfile, zlib

here = pathlib.Path(__file__).resolve().parent
src, out = here.parent / "src", here.parent / "docs" / "index.html"
test = sys.argv[1] if len(sys.argv) > 1 else ""
GAME = ["main", "race", "view", "world", "model", "track", "skin", "input", "save", "snd", "gpu"]
EXPORTS = ["web_frame", "web_pause", "web_key", "web_release", "web_picture", "web_sound", "web_sound_length", "web_card", "web_saves", "web_driving"]
FLAGS = ["--target=wasm32", "-O3", "-DWEB", "-ffreestanding", "-fno-builtin", "-nostdlib", "-fno-strict-aliasing", "-Wall", "-Wextra",
         "-Wno-unused-variable", "-Wno-incompatible-library-redeclaration", "-Wl,--no-entry", "-Wl,-z,stack-size=262144"]
if test:
    EXPORTS += ["players", "center", "right_x", "right_z", "seg_heading", "countdown", "track"]
else:
    FLAGS += ["-fvisibility=hidden", "-Wl,--strip-all"]



def words(name, data):
    data += bytes(-len(data) % 4)
    numbers = ",".join(str(int.from_bytes(data[i:i + 4], "little")) for i in range(0, len(data), 4))
    return f"const unsigned {name}[] = {{{numbers}}};\n"


with tempfile.TemporaryDirectory() as tmp:
    tmp = pathlib.Path(tmp)
    (tmp / "data.c").write_text(words("art_data", (src / "art.bin").read_bytes()) + words("sound_data", (src / "sound.bin").read_bytes()))
    sources = [src / f"{name}.c" for name in GAME] + [here / "keys.c", here / "spu.c", tmp / "data.c"]
    exports = [f"-Wl,--export={name}" for name in EXPORTS]
    subprocess.run(["clang", *FLAGS, *exports, *map(str, sources), "-o", str(tmp / "game.wasm")], check=True)
    wasm = (tmp / "game.wasm").read_bytes()

if test:
    pathlib.Path(test).write_bytes(wasm)
    sys.exit()

packed = base64.b64encode(zlib.compress(wasm, 9)).decode()
out.write_text((here / "page.html").read_text().replace("@GAME@", packed))
(out.parent / ".nojekyll").touch()
print(f"{out.name}: {out.stat().st_size / 1000:.0f} kB, game {len(wasm) / 1000:.0f} kB unpacked")
