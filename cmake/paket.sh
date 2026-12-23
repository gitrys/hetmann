#!/bin/bash
# Schnürt das Paket zum Weitergeben: EXE, Anleitung, Lizenzen und der Quelltext des letzten Commits.
#   cmake/paket.sh <Hetmann.exe> <Ausgabeordner>
set -e
exe=$(realpath "$1"); mkdir -p "$2"; aus=$(realpath "$2")
cd "$(dirname "$0")/.."
[ -z "$(git status --porcelain)" ] || { echo "Erst alles committen, sonst passt der Quelltext nicht."; exit 1; }
fassung=$(sed -n 's/^project(Hetmann VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
bau=$(mktemp -d); trap 'rm -rf "$bau"' EXIT
o="$bau/Hetmann_$fassung"; mkdir -p "$o/lizenzen"

cp "$exe" "$o/Hetmann.exe"
sed 's/$/\r/' paket/LIESMICH.txt > "$o/LIESMICH.txt"
cp LICENSE "$o/LICENSE.txt"
cp QUELLEN.md "$o/"
cp lizenzen/* ui/schriften/OFL-*.txt drittes/json-LICENSE.MIT "$o/lizenzen/"
git archive --format=zip --prefix="hetmann-$fassung/" -o "$o/Hetmann_${fassung}_Quelltext.zip" HEAD
(cd "$o" && sha256sum Hetmann.exe | sed 's/$/\r/' > PRUEFSUMME.txt)

rm -f "$aus/Hetmann_$fassung.zip"
(cd "$bau" && zip -qr -X "$aus/Hetmann_$fassung.zip" "Hetmann_$fassung")
ls -la "$aus/Hetmann_$fassung.zip"
