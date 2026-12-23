# Hetmann

Ein Starter für die Nordlandtrilogie: *Die Schicksalsklinge*, *Sternenschweif* und *Schatten über Riva*.
Er startet die nativen Ports von MiauKuh, unsere Custom-Fassung davon, die DOS-Fassungen in DOSBox und die Browser-Fassungen.
Er läuft neben dem Starter von MiauKuh und ändert nichts an dessen Einstellungen.

Die Spiele selbst sind nicht dabei. Nötig ist die deutsche Fassung von GOG.

## Was er kann

- Drei Designs: Gemälde, Drei Tafeln und Heldenbrief, umschaltbar über das Zahnrad
- Grundversion (Original, Wichtige Fixes, Alle Fixes), Fenster, Skalierung, Intro und Probenlog
- Klang für Teil 1: AdLib, Windows, CD, SoundFont und Roland MT-32. Was noch Dateien braucht, ist grau, die Dateien wählt man direkt darunter aus
- Startart Custom für Teil 1: eine eigene Fassung des Ports mit Extras, Mods, SoundFont und MT-32. Nativ startet immer die unveränderten Programme von MiauKuh
- Extras aus der `extras.json`, die neben der Custom-Fassung liegt. Neue Extras brauchen keinen neuen Starter
- Mods aus dem Ordner `mods` mit Reihenfolge und Hinweis auf Konflikte. Die obere Mod gewinnt.
  Mods, die den Spielverlauf ändern, sind gekennzeichnet, und vor dem ersten Start damit sichert er die Spielstände nach `Spielstand_Sicherungen`
- Die Oberfläche wächst mit dem Fenster oder hat eine feste Größe (Zahnrad oder Strg mit Plus, Minus und 0)

## Ausprobieren

`Hetmann.exe` neben die Spielprogramme legen (`SCHICK_PORT_ALLES.EXE` und so weiter) und starten.
Die Custom-Fassung gehört in den Ordner `custom` daneben oder eine Ebene höher. Sie kommt aus dem Branch `custom`
von [gitrys/schicksalsklinge](https://github.com/gitrys/schicksalsklinge). Was sie kann, liest der Starter aus einem Kennzeichen in der EXE.
Liegen die Programme woanders, fragt der Starter beim ersten Spielen nach dem Ordner.
Beim ersten Start übernimmt er eine vorhandene `einstellungen.ini`. Seine eigenen Einstellungen stehen
in `starter.json` neben der EXE oder, wenn dort nicht geschrieben werden darf, im Benutzerordner.

## Bauen

Gebaut wird unter Linux, auch die Windows-Fassung. Einmalig Slint, danach der Starter:

    cmake/slint_bauen.sh ~/slint

    # Windows
    cmake -S . -B bau/win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw64.cmake \
        -DCMAKE_PREFIX_PATH=$HOME/slint/win -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=BOTH \
        -DSLINT_COMPILER=$HOME/slint/linux/bin/slint-compiler -DRust_CARGO_TARGET=x86_64-pc-windows-gnu
    ninja -C bau/win

    # Linux
    cmake -S . -B bau/linux -G Ninja -DCMAKE_PREFIX_PATH=$HOME/slint/linux
    ninja -C bau/linux

Die EXE hat 64 Bit und braucht keine weiteren DLLs. Der Name lässt sich mit `-DSTARTER_NAME=…` ändern.

## Aufbau

| Ort | Inhalt |
| --- | --- |
| `daten/spiele.json` | Was der Starter über die drei Spiele weiß: Dateinamen, Ordner, Prüfsummen |
| `src/kern.*` | Spiele finden, Einstellungen, Extras, Mods, Klang. Kennt die Oberfläche nicht |
| `src/start.*` | Spiel nativ, in DOSBox oder im Browser starten |
| `src/system*` | Alles, was unter Windows und Linux anders geht |
| `src/main.cpp` | Verbindet Kern und Oberfläche |
| `ui/` | Oberfläche in Slint. Farben und Schriften in `stil.slint`, je Design eine Datei |

Unter Linux startet der Starter und zeigt alles an, geprüft wird aber vor allem unter Windows.
DOSBox und das Probenlog-Fenster gehen bisher nur dort.

## Lizenz

GPL 3, siehe [LICENSE](LICENSE). Verwendete Werke anderer stehen in [QUELLEN.md](QUELLEN.md).
