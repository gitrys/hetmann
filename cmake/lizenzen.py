#!/usr/bin/env python3
"""Sammelt die Lizenztexte aller Rust-Bibliotheken, die mit Slint in Hetmann.exe stecken.

    cmake/lizenzen.py <Slint-Quelle> <Ausgabedatei>
"""
import collections, json, pathlib, subprocess, sys

MIT = """Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit
persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE."""
ZIEL = "x86_64-pc-windows-gnu"
FEATURES = "backend-winit,renderer-femtovg,renderer-software,accessibility,system-tray,testing,std"

quelle, ausgabe = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
gemeinsam = ["--manifest-path", str(quelle / "api/cpp/Cargo.toml"), "--no-default-features", "--features", FEATURES]


def cargo(*args):
    return subprocess.run(["cargo", *args], check=True, capture_output=True, text=True).stdout


# cargo tree kennt nur, was wirklich eingebaut wird, die Metadaten kennen die Ordner dazu
zeilen = cargo("tree", *gemeinsam, "-p", "slint-cpp", "--target", ZIEL, "-e", "normal,no-proc-macro", "--prefix", "none", "--format", "{p}")
benutzt = {tuple(z.split()[:2]) for z in zeilen.splitlines() if z.strip()}
meta = json.loads(cargo("metadata", *gemeinsam, "--filter-platform", ZIEL, "--format-version", "1"))
pakete = sorted((p for p in meta["packages"] if (p["name"], "v" + p["version"]) in benutzt), key=lambda p: p["name"])

texte = collections.OrderedDict()   # Text -> Pakete, gleiche Texte nur einmal
liste, ohne = [], []
for p in pakete:
    slint = p["source"] is None
    lizenz = "GPL-3.0-only (gewählt aus: " + p["license"] + ")" if slint and "GPL" in (p["license"] or "") else p["license"] or "siehe Text"
    name = f'{p["name"]} {p["version"]}'
    liste.append(f"{name}: {lizenz}" + (f' ({p["repository"]})' if p["repository"] else ""))
    if slint:
        continue
    ordner = pathlib.Path(p["manifest_path"]).parent
    dateien = [d for d in sorted(ordner.iterdir()) if d.is_file() and d.name.upper().startswith(("LICENSE", "LICENCE", "COPYING", "NOTICE", "COPYRIGHT", "UNLICENSE"))]
    if not dateien:
        ohne.append(name + ": " + lizenz + (", von " + ", ".join(p["authors"]) if p["authors"] else ""))
    for d in dateien:
        t = "\n".join(z.rstrip() for z in d.read_text("utf-8", "replace").strip().splitlines())
        texte.setdefault(t, []).append(name)

strich = "=" * 78
with ausgabe.open("w", encoding="utf-8", newline="\r\n") as f:
    f.write("Bibliotheken in Hetmann.exe\n\nHetmann ist mit Slint gebaut. Slint bringt die folgenden Rust-Bibliotheken mit.\n"
            "Slint selbst wird hier unter der GPL 3 benutzt, ihr Text steht in LICENSE.\n\n")
    f.write("\n".join(liste) + "\n")
    if ohne:
        f.write("\nDiese Pakete nennen ihre Lizenz nur beim Namen, ohne eigene Textdatei. Es gilt der übliche Text,\n"
                "für Apache-2.0 und BSL-1.0 steht er unten bei anderen Paketen, für MIT hier:\n" + "\n".join(ohne) + "\n\n" + MIT + "\n")
    for t, namen in texte.items():
        f.write(f"\n{strich}\n{', '.join(namen)}\n{strich}\n\n{t}\n")
print(len(pakete), "Pakete,", len(texte), "Texte,", len(ohne), "ohne Textdatei:", *ohne, sep="\n")
