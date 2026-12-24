#!/bin/bash
# Legt den Quelltext zu den Custom-EXEs als Zips ab, so wie er in ihnen steckt (nötig wegen GPL und LGPL).
#   cmake/custom_quellen.sh <Custom-Ordner> <Ausgabeordner> [Klon von schicksalsklinge, sonst der auf GitHub]
# Der Stand des Spiels kommt aus STAND.txt im Custom-Ordner. Munt und FluidSynth in den Fassungen
# aus Nativ/tools/bauen_windows_mit_klang.sh, ohne deren Testdaten, Klangbeispiele und SoundFonts.
set -euo pipefail
stand=$(sed -n 's/^schicksalsklinge, custom: \([0-9a-f]*\) .*/\1/p' "$1/STAND.txt")
[ -n "$stand" ] || { echo "Kein Commit in $1/STAND.txt"; exit 1; }
if grep -q 'lokale Aenderungen' "$1/STAND.txt"; then echo "Die Custom-EXEs haben ungesicherte Änderungen."; exit 1; fi
mkdir -p "$2"; aus=$(realpath "$2")
klon=https://github.com/gitrys/schicksalsklinge; [ -z "${3:-}" ] || klon=$(realpath "$3")
b=$(mktemp -d); trap 'rm -rf "$b"' EXIT; cd "$b"

git clone -q -b custom "$klon" spiel
git -C spiel archive --format=zip --prefix=schicksalsklinge-custom/ -o "$aus/Schicksalsklinge_custom_$stand.zip" "$stand" Nativ LICENSE RECHTE.md

klang=$(git -C spiel show "$stand:Nativ/tools/bauen_windows_mit_klang.sh")
munt=$(sed -n 's/.*\/munt" checkout -q \([0-9a-f]*\).*/\1/p' <<<"$klang")
fluid=$(sed -n 's/.*clone -q -b v\([0-9.]*\) .*fluidsynth.*/\1/p' <<<"$klang")
[ -n "$munt" ] && [ -n "$fluid" ] || { echo "Fassung von Munt oder FluidSynth nicht gefunden"; exit 1; }

git clone -q https://github.com/munt/munt munt
git -C munt archive --format=zip --prefix="munt-$munt/" -o "$aus/Munt_mt32emu_$munt.zip" "$munt" mt32emu README.md

git clone -q -b "v$fluid" --depth 1 https://github.com/FluidSynth/fluidsynth "fluidsynth-$fluid"
git -C "fluidsynth-$fluid" submodule -q update --init --recursive --depth 1 gcem signalsmith-audio-basics
rm -f "$aus/FluidSynth_$fluid.zip"
zip -qrX "$aus/FluidSynth_$fluid.zip" "fluidsynth-$fluid" -x '*/.git/*' '*/.git' "fluidsynth-$fluid/sf2/*" "fluidsynth-$fluid/test/manual/*" '*.mid' '*.wav'
ls -la "$aus"
