import os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = HERE + "/out"
os.makedirs(OUT, exist_ok=True)

CHECKS = [
    ("card boots through FreePSXBoot", ["cardboot.py"], r"ALL OK"),
    ("menus and back buttons", ["menus.py"], r"ALL OK"),
    ("paint, options, remapping", ["settings.py"], r"ALL OK"),
    ("console regions and 50 Hz", ["regions.py"], r"regions ALL OK"),
    ("tuning menu and effect", ["tuning.py"], r"values(.|\n)*ALL OK(.|\n)*gears work.: True"),
    ("grand prix and saving", ["grandprix.py"], r"champion True(.|\n)*changed frames \[1000, 1001\]"),
    ("two players", ["duel.py", "0"], r"done True(.|\n)*back to menu True"),
    ("power-ups", ["items.py"], r"ZAP .*rivals hit 5"),
    ("no memory card", ["nocard.py"], r"menu 1"),
] + [("image " + f[8:-4], ["cardboot.py", HERE + "/../release/" + f], r"ALL OK") for f in sorted(os.listdir(HERE + "/../release")) if f.endswith(".mcd")
] + [("fixed: " + b, ["bugs.py", b], r"FIXED") for b in ("camera", "record", "order", "controls2", "reverse", "ghost", "liveries", "brake", "picture", "demo")] + [("road seams %d" % t, ["seams.py", str(t)], r"ALL OK") for t in (0, 4, 8)] + [("kart %d" % k, ["kartrace.py", str(k)], r"kart \d place [1-6]") for k in range(6)] + [("track %d" % t, ["tour.py", str(t), "1", "1"], r"done True") for t in range(9)]

failed = 0
for name, args, want in CHECKS:
    r = subprocess.run([sys.executable, HERE + "/" + args[0]] + args[1:], cwd=OUT, capture_output=True, text=True, timeout=600)
    text = r.stdout + r.stderr
    ok = re.search(want, text) is not None and "Traceback" not in text
    failed += not ok
    slow = re.search(r"(?:slow frames|late) ([\d.]+)", text)
    print("ok  " if ok else "FAIL", name, "(late frames %s)" % slow[1] if slow else "")
    if not ok:
        print(text[-1200:])
sys.exit(failed > 0)
