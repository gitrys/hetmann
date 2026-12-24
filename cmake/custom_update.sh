#!/bin/bash
# Holt MiauKuhs neuste Schicksalsklinge, führt sie mit Custom zusammen und baut daraus das Paket für das Update in Hetmann.
#   cmake/custom_update.sh <Ausgabeordner> [Ordner für Munt und FluidSynth]
# Voraussetzungen wie bei Nativ/tools/bauen_custom.sh, dazu zip. Läuft auf GitHub (.github/workflows/custom.yml) und von Hand.
# Im Ausgabeordner liegen danach dateien/ (kommt in die Veröffentlichung), marke, titel und text.md.
# CUSTOM_ZWEIG und MIAUKUH nehmen zum Prüfen einen anderen Stand.
set -euo pipefail
hier=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1/dateien"; aus=$(realpath "$1"); klang=${2:-/tmp/schick_klang}
b=$(mktemp -d); trap 'rm -rf "$b"' EXIT
g() { git -C "$b/spiel" "$@"; }

git clone -q -b "${CUSTOM_ZWEIG:-custom}" https://github.com/gitrys/schicksalsklinge "$b/spiel"
g checkout -q -B custom
g config user.name "Hetmann"; g config user.email "hetmann@users.noreply.github.com"
custom=$(g rev-parse HEAD)
g fetch -q https://github.com/MeowMuhMuhCow/schicksalsklinge "${MIAUKUH:-main}"
miau=$(g rev-parse FETCH_HEAD)
if ! g merge -q --no-edit -m "MiauKuhs Stand ${miau:0:7}" "$miau"; then
    echo "Diese Dateien haben beide geändert:"; g diff --name-only --diff-filter=U
    exit 3
fi

# In START_HIER.md steht "Nativ 1.6 · Fanpatch 1.5u"
kopf=$(g show "$miau:Nativ/START_HIER.md")
nativ=$(grep -oP 'Nativ \K[0-9][0-9.]*[a-z]?(?= · Fanpatch)' <<<"$kopf" | head -1 || true)
fanpatch=$(grep -oP 'Fanpatch \K[0-9]+(\.[0-9]+)+[a-z]?' <<<"$kopf" | head -1 || true)
[ -n "$nativ" ] && [ -n "$fanpatch" ] || { echo "In Nativ/START_HIER.md steht die Fassung nicht mehr wie bisher."; exit 4; }
k=$b/spiel/Nativ/src/seg_kennung.c
sed -i -E "s/^(#define BASIS +)\".*\"/\1\"$nativ\"/; s/^(#define BASIS_FANPATCH +)\".*\"/\1\"$fanpatch\"/; s/^(#define BASIS_COMMIT +)\".*\"/\1\"${miau:0:7}\"/" "$k"
g diff --quiet || g commit -qam "Kennung: nativ $nativ, Fanpatch $fanpatch"

bash "$b/spiel/Nativ/tools/bauen_custom.sh" "$b/paket" "$klang"
grep -q "\"fanpatch\":\"$fanpatch\"" "$b/paket/SCHICK_PORT_ALLES.EXE" || { echo "Die Kennung stimmt nicht."; exit 1; }
printf 'Aus Custom %s und MiauKuhs %s (Fanpatch %s, nativ %s)\n' "${custom:0:7}" "${miau:0:7}" "$fanpatch" "$nativ" >> "$b/paket/STAND.txt"
stand=$(sed -nE 's/^Gebaut: (....)-(..)-(..) (..):(..) UTC$/\1\2\3-\4\5/p' "$b/paket/STAND.txt")
if find "$b/paket" -type f | grep -iE '\.(rom|sf2|sf3|dat|gam|chr|cue|wav|ogg)$'; then echo "Das gehört nicht ins Paket."; exit 1; fi
if [ -n "$(find "$b/paket" -name mod.json)" ]; then echo "Mods gehören nicht ins Paket."; exit 1; fi

rm -f "$aus"/dateien/*
(cd "$b/paket" && zip -qrX "$aus/dateien/Custom_${fanpatch}_$stand.zip" .)
"$hier/custom_quellen.sh" "$b/paket" "$aus/dateien" "$b/spiel"

echo "custom-$stand" > "$aus/marke"
echo "Custom $fanpatch vom $(date -u -d "${stand:0:8}" +%d.%m.%Y)" > "$aus/titel"
{
    echo "Custom für Teil 1, auf dem Stand von MiauKuhs Fanpatch $fanpatch (nativ $nativ)."
    echo
    echo "---"
    echo
    echo "Hetmann bietet diese Fassung von selbst an. Von Hand: \`Custom_${fanpatch}_$stand.zip\` in den Ordner \`custom\` neben Hetmann entpacken."
    echo "Spieldaten, SoundFonts und ROMs sind nicht dabei. Die übrigen Zips sind der Quelltext."
    echo
    echo "<!-- stand: $custom $miau -->"
} > "$aus/text.md"
# Ändern sich MiauKuhs Texte, sollte jemand die Text-Mods dagegen prüfen. Dafür braucht es die Spieldaten, das geht hier nicht.
if [ -n "$(g diff --name-only "$(g merge-base "$custom" "$miau")" "$miau" -- Nativ/SCHICK.DAT.ndp)" ]; then echo ja; else echo nein; fi > "$aus/daten_neu"
