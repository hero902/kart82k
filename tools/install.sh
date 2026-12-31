#!/bin/sh
# usage: tools/install.sh /path/to/microSD [model, such as 9000] [BIOS, such as 4.5]
set -e
root="$(cd "$(dirname "$0")/.." && pwd)"
model="${2:-9000}"
[ -d "$1" ] || { echo "microSD not found: $1"; exit 1; }
new=""
count=0
for f in "$root"/release/Kart82K_*"BIOS-$3"*.mcd; do
    models="-$(basename "$f" .mcd | sed 's/.*SCPH-//')-"
    case "$models" in
        *"-$model-"*) new="$f"; count=$((count + 1)); echo "found $(basename "$f")" ;;
    esac
done
[ $count -gt 0 ] || { echo "no image for SCPH-$model"; exit 1; }
[ $count -eq 1 ] || { echo "several BIOS versions fit, add one, for example: tools/install.sh $1 $model 4.5"; exit 1; }

cards="$1/MemoryCards/PS1"
card="$cards/Kart82K/Kart82K-1.mcd"
saved=""
for f in "$card" "$cards/MartyKart/MartyKart-1.mcd" "$cards/KartRace/KartRace-1.mcd"; do
    if [ -f "$f" ] && [ "$(dd if="$f" bs=128 skip=1000 count=1 2>/dev/null | head -c 4)" = "KART" ]; then
        saved="$f"
        break
    fi
done
mkdir -p "$(dirname "$card")"
tmp="$(mktemp)"
cp "$new" "$tmp"
if [ -n "$saved" ]; then
    dd if="$saved" of="$tmp" bs=128 skip=1000 seek=1000 count=2 conv=notrunc 2>/dev/null
    echo "records kept from $saved"
fi
[ ! -f "$card" ] || cp "$card" "$card.bak"
cp "$tmp" "$card"
sync
echo "installed to $card"
