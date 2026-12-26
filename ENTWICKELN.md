# Hetmann für Entwickler

Alles zum Bauen, Anpassen und Übernehmen. Was Hetmann kann und wie man ihn benutzt, steht in der [README](README.md).

- [Übernehmen und anpassen](#übernehmen-und-anpassen)
- [Bauen](#bauen)
- [Aufbau](#aufbau)

## Übernehmen und anpassen

Hetmann steht unter der GPL 3. Man darf ihn übernehmen, umbauen und umbenennen, auch als Teil eines anderen Pakets,
solange Quelltext und Lizenz dabei bleiben. An den Spielen muss dafür nichts geändert werden. Das erwartet er von ihnen:

| Was | Wie | Wo es steht |
| --- | --- | --- |
| Programme | `SCHICK_PORT_ORIG.EXE`, `_WICHTIG`, `_ALLES`, ebenso `SCHWEIF_PORT_…` und `RIVA_PORT_…` | `exe` in `daten/spiele.json` |
| Ordner | in `MiauKuh/<Spiel>/Nativ`, neben `Hetmann.exe`, in `<Spiel>/Nativ` oder eine Ebene höher | `programm_ordner` in `daten/spiele.json` |
| Spieldaten | deutsche GOG-Fassung, geprüft an der MD5 der Original-EXE | `original_md5` in `daten/spiele.json` |
| Aufruf | `--gamedir`, `--savedir` (nicht bei Teil 2), `--intro` oder `--kein-intro`, `--fenster=`, `--skalierung=`, `--vollbild` | `starte_nativ` in `src/start.cpp` |
| Umgebung | `DSA_GAMEDIR`, `DSA_GAME_DIR`, `SPIELPFAD`, `DSA_SAVE_DIR`, `DSA_INTRO`, `RIVA_SKIP_INTRO`, `DSA_FENSTER`, `DSA_SKALIERUNG`, `DSA_FULLSCREEN`, `PROBENLOG` | ebenda |
| nur Teil 1 | `DSA_MUSIC`, `DSA_CUE`, `DSA_WSAD`, `DSA_DREHEN` | ebenda und `daten/spiele.json` |

Das ist derselbe Aufruf wie im Starter von MiauKuh. Ein neuer Dateiname oder Ordner braucht nur eine Zeile in `daten/spiele.json`
und einen neuen Bau, denn die Datei steckt in der EXE. Der Name des Starters lässt sich beim Bauen mit `-DSTARTER_NAME=…` ändern.

Seine eigenen Einstellungen stehen in `starter.json` neben der EXE oder, wenn dort nicht geschrieben werden darf, im Benutzerordner.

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

Die EXE hat 64 Bit und braucht keine weiteren DLLs.

Das Zip zum Weitergeben macht `cmake/paket.sh <Hetmann.exe> <Custom-Ordner> <Ausgabeordner>`. Den Custom-Ordner baut
`Nativ/tools/bauen_custom.sh` im Branch `custom`. Den Quelltext zu allem legt das Skript selbst dazu.

### Custom baut sich selbst

[`.github/workflows/custom.yml`](.github/workflows/custom.yml) sieht jede Stunde nach, ob MiauKuh oder der Branch `custom` etwas Neues hat. Wenn ja, führt
`cmake/custom_update.sh` beides zusammen, baut die drei EXEs und legt einen Entwurf unter Releases an, dazu ein Issue als Bescheid. Erst nach „Publish release“
bietet Hetmann das Update an. Passen die Änderungen nicht zusammen, kommt stattdessen ein Issue mit dem Protokoll.

Hetmann erkennt Updates am Namen: `custom-<Datum>-<Uhrzeit>` mit `Custom_….zip`, verglichen mit „Gebaut“ in der `STAND.txt`, und `v<Fassung>` mit `Hetmann_….zip`.
Zum Prüfen nimmt er über die Umgebungsvariable `HETMANN_UPDATES` eine andere Adresse mit derselben JSON-Antwort.

### MiauKuhs Programme

Hetmann lädt `Nordlandtrilogie_….zip` unverändert aus den Releases von MeowMuhMuhCow/nordlandtrilogie und legt den Inhalt ohne `NORDLANDTRILOGIE.EXE` in den Ordner `MiauKuh`.
MiauKuh ersetzt die Datei unter derselben Marke. Neu ist sie deshalb, wenn ihre SHA-256 nicht in `MiauKuh/STAND.txt` steht. Zum Prüfen gibt es die Umgebungsvariable `HETMANN_UPDATES_MIAUKUH`.

### Was ist neu?

Änderungen an Hetmann und Custom stehen in `daten/verlauf.json` und stecken in der EXE. Jede neue Fassung von Hetmann bekommt dort einen Eintrag.
Was erst danach veröffentlicht wird, liest Hetmann aus den Releases: Es zählt der Text bis zur ersten Trennlinie `---`.

Die Listen zu den Spielen kommen aus `Starter/fanpatch_….json` und `AENDERUNGEN.md` in MeowMuhMuhCow/nordlandtrilogie, ohne Netz aus MiauKuhs Gesamtpaket.
Zum Prüfen gibt es die Umgebungsvariable `HETMANN_VERLAUF` mit einer anderen Adresse für diesen Ordner.

## Aufbau

| Ort | Inhalt |
| --- | --- |
| `daten/spiele.json` | Was der Starter über die drei Spiele weiß: Dateinamen, Ordner, Prüfsummen |
| `daten/verlauf.json` | Änderungen an Hetmann und Custom, neuste zuerst |
| `src/kern.*` | Spiele finden, Einstellungen, Extras, Mods, Klang. Kennt die Oberfläche nicht |
| `src/modzip.*` | Mods aus einem Zip prüfen, installieren und entfernen |
| `src/update.*` | Neue Fassungen auf GitHub suchen, prüfen und einspielen |
| `src/verlauf.*` | Was sich von Fassung zu Fassung geändert hat |
| `src/start.*` | Spiel nativ, in DOSBox oder im Browser starten |
| `src/system*` | Alles, was unter Windows und Linux anders geht |
| `src/main.cpp` | Verbindet Kern und Oberfläche |
| `ui/` | Oberfläche in Slint. Farben und Schriften in `stil.slint`, je Design eine Datei |

Unter Linux startet der Starter und zeigt alles an, geprüft wird aber vor allem unter Windows.
DOSBox und das Probenlog-Fenster gehen bisher nur dort.
