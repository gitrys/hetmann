#!/bin/bash
# Schnürt das Paket zum Weitergeben: Hetmann, Custom-Fassung, Anleitung, Lizenzen und der Quelltext zu allem.
#   cmake/paket.sh <Hetmann.exe> <Custom-Ordner> <Ausgabeordner>
# Custom-Ordner: das Ergebnis von Nativ/tools/bauen_custom.sh. Mitgenommen wird nur, was unten aufgezählt ist,
# also nie SoundFonts, MT-32-ROMs oder eigene Dateien, die dort liegen.
set -euo pipefail
exe=$(realpath "$1"); custom=$(realpath "$2"); mkdir -p "$3"; aus=$(realpath "$3")
cd "$(dirname "$0")/.."
[ -z "$(git status --porcelain)" ] || { echo "Erst alles committen, sonst passt der Quelltext nicht."; exit 1; }
fassung=$(sed -n 's/^project(Hetmann VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
bau=$(mktemp -d); trap 'rm -rf "$bau"' EXIT
o="$bau/Hetmann_$fassung"; mkdir -p "$o/lizenzen" "$o/custom/mods" "$o/custom/Probenlog" "$o/Quelltext"

cp "$exe" "$o/Hetmann.exe"
sed 's/$/\r/' paket/LIESMICH.txt > "$o/LIESMICH.txt"
cp LICENSE "$o/LICENSE.txt"
cp QUELLEN.md "$o/"
cp lizenzen/* ui/schriften/OFL-*.txt drittes/json-LICENSE.MIT drittes/miniz-LICENSE.MIT "$o/lizenzen/"
git archive --format=zip --prefix="hetmann-$fassung/" -o "$o/Quelltext/Hetmann_$fassung.zip" HEAD
cmake/custom_quellen.sh "$custom" "$o/Quelltext"

cp "$custom"/SCHICK_PORT_{ORIG,WICHTIG,ALLES}.EXE "$custom/extras.json" "$custom/STAND.txt" "$o/custom/"
cp -r "$custom/Lizenzen" "$o/custom/"
# Beispiel-Mods und Probenlog-Fenster genau so, wie sie im Quelltext stehen
unzip -q "$o"/Quelltext/Schicksalsklinge_custom_*.zip 'schicksalsklinge-custom/Nativ/custom/mods/*' schicksalsklinge-custom/Nativ/Probenlog/probenlog_fenster.ps1 -d "$bau/spiel"
cp -r "$bau/spiel/schicksalsklinge-custom/Nativ/custom/mods/." "$o/custom/mods/"
cp "$bau/spiel/schicksalsklinge-custom/Nativ/Probenlog/probenlog_fenster.ps1" "$o/custom/Probenlog/"

# Daran erkennt Hetmann beim nächsten Update, welche Mods aus dem Paket sind und welche jemand selbst dazugelegt hat
(cd "$o/custom" && python3 -c 'import json, pathlib; print(json.dumps({"mods": sorted(p.as_posix() for p in pathlib.Path("mods").iterdir() if p.is_dir())}, indent=2))' > paket.json)

if find "$o" | grep -iE '\.(rom|sf2|sf3|dat|gam|chr|cue|wav|ogg)$'; then echo "Das gehört nicht ins Paket."; exit 1; fi
(cd "$o" && sha256sum Hetmann.exe custom/*.EXE | sed 's/$/\r/' > PRUEFSUMME.txt)

rm -f "$aus/Hetmann_$fassung.zip"
(cd "$bau" && zip -qr -X "$aus/Hetmann_$fassung.zip" "Hetmann_$fassung")
ls -la "$aus/Hetmann_$fassung.zip"
