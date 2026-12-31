"""Builds one card image for every BIOS that FreePSXBoot supports."""
import glob, os, subprocess, sys

IMAGES = [
    ("1.0", "19940922", "I", "1000"), ("1.1", "19950122", "I", "3000"),
    ("2.0", "19950507", "A", "1001"), ("2.0", "19950510", "E", "1002"),
    ("2.1", "19950717", "A", "1001"), ("2.1", "19950717", "E", "1002"), ("2.1", "19950717", "I", "3500"),
    ("2.2", "19951204", "A", "1001 5003"), ("2.2", "19951204", "E", "1002"), ("2.2", "19951204", "I", "5000"),
    ("3.0", "19960909", "I", "5500"), ("3.0", "19961118", "A", "5001 5501 5503 7003"), ("3.0", "19970106", "E", "5502 5552"),
    ("4.0", "19970818", "I", "7000 7500 9000"),
    ("4.1", "19971114", "A", "7000W"), ("4.1", "19971216", "A", "7001 7501 7503 9001 9003 9903"), ("4.1", "19971216", "E", "7002 7502 9002"),
    ("4.3", "20000311", "I", "100"), ("4.4", "20000324", "A", "101"), ("4.4", "20000324", "E", "102"),
    ("4.5", "20000525", "A", "101 103"), ("4.5", "20000525", "E", "102"),
]
REGIONS = {"I": "Japan", "A": "America", "E": "Europe"}


def name(bios, date, region, models):
    return "Kart82K_%s_BIOS-%s_SCPH-%s.mcd" % (REGIONS[region], bios, "-".join(models.split()))


if __name__ == "__main__":
    builder, out = sys.argv[1:3]
    os.makedirs(out, exist_ok=True)
    for old in glob.glob(out + "/*.mcd"):
        os.remove(old)
    for image in IMAGES:
        path = out + "/" + name(*image)
        subprocess.run([builder, "-bios", "%s-%s-%s" % image[:3], "-fastload", "-slot", "1", "-in", "kart-packed.exe", "-out", path],
                       check=True, stdout=subprocess.DEVNULL)
        subprocess.run([sys.executable, "card.py", path, "kart-packed.exe"], check=True)
