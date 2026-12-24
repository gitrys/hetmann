#!/usr/bin/env python3
"""Packt jede Mod aus mods/quellen als mods/<id>.zip und schreibt die Liste in mods/README.md neu.

Nach jeder Änderung an einer Mod aufrufen: python3 cmake/mods.py
Gleicher Inhalt ergibt immer dasselbe Zip. Mit --pruefen ändert es nichts und meldet nur, was nicht mehr passt.
"""
import io
import json
import re
import sys
import zipfile
from pathlib import Path

MODS = Path(__file__).resolve().parent.parent / 'mods'
LADEN = 'https://github.com/gitrys/hetmann/raw/main/mods/'
ANFANG, ENDE = '<!-- Liste, erzeugt von cmake/mods.py -->\n', '<!-- Ende der Liste -->'


def packe(ordner):
    puffer = io.BytesIO()
    with zipfile.ZipFile(puffer, 'w', zipfile.ZIP_DEFLATED) as z:
        for datei in sorted(p for p in ordner.rglob('*') if p.is_file()):
            eintrag = zipfile.ZipInfo(datei.relative_to(ordner.parent).as_posix(), (2026, 1, 1, 0, 0, 0))
            eintrag.compress_type = zipfile.ZIP_DEFLATED
            eintrag.external_attr = 0o644 << 16
            z.writestr(eintrag, datei.read_bytes())
    return puffer.getvalue()


def inhalt(zip_):
    with zipfile.ZipFile(io.BytesIO(zip_)) as z:
        return {n: z.read(n) for n in z.namelist()}


def main():
    pruefen = '--pruefen' in sys.argv
    mods = {o.name: json.loads((o / 'mod.json').read_text('utf-8')) for o in sorted((MODS / 'quellen').iterdir()) if o.is_dir()}
    falsch = []
    for id_ in mods:
        ziel, neu = MODS / f'{id_}.zip', packe(MODS / 'quellen' / id_)
        if ziel.exists() and inhalt(ziel.read_bytes()) == inhalt(neu):
            continue
        falsch.append(ziel.name)
        if not pruefen:
            ziel.write_bytes(neu)
    for ziel in MODS.glob('*.zip'):
        if ziel.stem not in mods:
            falsch.append(ziel.name)
            if not pruefen:
                ziel.unlink()

    zeilen = ['| Mod | Was sie macht | |', '| --- | --- | --- |']
    for id_, m in sorted(mods.items(), key=lambda x: x[1]['name'].lower()):
        text = m['beschreibung']
        if m.get('braucht'):
            text += ' Braucht die Mod ' + ' und '.join(f'„{mods[b]["name"]}“' for b in m['braucht']) + '.'
        if (MODS / 'quellen' / id_ / 'skript.lua').exists():
            text += ' Geht nicht mit der Grundversion „Original“.'
        zeilen.append(f'| **{m["name"]}** {m["version"]} | {text} | [Herunterladen]({LADEN}{id_}.zip) |')
    liste = MODS / 'README.md'
    alt = liste.read_text('utf-8')
    neu = re.sub(re.escape(ANFANG) + '.*' + re.escape(ENDE), lambda _: ANFANG + '\n'.join(zeilen) + '\n' + ENDE, alt, flags=re.S)
    if neu != alt:
        falsch.append(liste.name)
        if not pruefen:
            liste.write_text(neu, 'utf-8')
    print(('Passt nicht: ' if pruefen else 'Neu: ') + ', '.join(falsch) if falsch else 'Alles auf dem Stand.')
    return bool(pruefen and falsch)


if __name__ == '__main__':
    sys.exit(main())
