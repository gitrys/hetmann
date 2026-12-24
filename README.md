# Hetmann

Ein zusätzlicher Starter für die Nordlandtrilogie: *Die Schicksalsklinge*, *Sternenschweif* und *Schatten über Riva*.
Er startet die nativen Ports von MiauKuh, unverändert. Der bisherige Starter bleibt daneben, wie er ist.

![Hetmann im Design „Drei Tafeln“](paket/hetmann.jpg)

## Schnellstart mit der Fassung von MiauKuh

1. Das Zip von [Releases](https://github.com/gitrys/hetmann/releases) laden und entpacken.
2. `Hetmann.exe` und den Ordner `custom` zusammen in den Ordner legen, in dem `NORDLANDTRILOGIE.EXE` liegt.
3. `Hetmann.exe` starten und auf „Spielen“ klicken.

Mehr ist nicht nötig. Hetmann findet die Spielprogramme in `Schicksalsklinge/Nativ`, `Sternenschweif/Nativ` und `Riva/Nativ`
und liest die vorhandene `einstellungen.ini` beim ersten Start einmal ein, ohne sie zu ändern. Die Spielstände von Teil 2 und 3
bleiben, wo sie sind. Für Teil 1 kopiert er sie beim ersten Start in seinen eigenen Ordner `Spielstaende`. Fehlt ein Spielordner, fragt er danach.

Die Spiele selbst sind nicht dabei. Nötig ist die deutsche Fassung von GOG.
Die EXEs haben kein Windows-Zertifikat, Windows kann beim ersten Start deshalb warnen.

**Wieder loswerden:** `Hetmann.exe`, `starter.json` und den Ordner `custom` löschen. Im Ordner `Spielstaende` liegen deine Spielstände von Teil 1, den also erst wegsichern.

**Neue Fassung:** über die alte entpacken, dann bleiben Einstellungen und Spielstände erhalten.

**Stand:** Testfassung. Alle drei Teile starten nativ, Teil 1 auch als Custom, geprüft bisher vor allem unter Linux mit Wine.
DOSBox und Browser sind noch nicht getestet, „Remaster“ ist nur ein Platzhalter.

## Was er kann

- Drei Designs: Gemälde, Drei Tafeln und Heldenbrief, umschaltbar über das Zahnrad
- Grundversion (Original, Wichtige Fixes, Alle Fixes), Fenster, Skalierung, Intro und Probenlog
- Klang für Teil 1: AdLib, Windows, CD, SoundFont und Roland MT-32. Was noch Dateien braucht, ist grau, die Dateien wählt man direkt darunter aus
- Startart Custom für Teil 1: eine eigene Fassung des Ports mit Extras, Mods, SoundFont und MT-32. Nativ startet immer die unveränderten Programme von MiauKuh
- Extras aus der `extras.json`, die neben der Custom-Fassung liegt. Neue Extras brauchen keinen neuen Starter. Braucht ein Extra eine eigene Datei, sagt es das selbst und lässt sie auswählen.
  Das Feld `sektion` ordnet sie unter Überschriften, die sich zuklappen lassen.
- Mods aus dem Ordner `mods` mit Reihenfolge und Hinweis auf Konflikte. Die obere Mod gewinnt. Sortieren geht mit der Maus, auch in eigene Sektionen.
  Eine Mod installiert man aus ihrem Zip, über „Installieren …“ oder indem man das Zip auf das Fenster zieht. Entfernte Mods landen im Papierkorb.
  Mods können ein Extra voraussetzen (`braucht_extra` in der `mod.json`). Ist es aus, steht daneben „Extra anschalten“.
- Mod-Profile merken sich, welche Mods an sind, zum Beispiel eins für jeden Durchgang
- Mods, die den Spielverlauf ändern, sind gekennzeichnet, und vor dem ersten Start damit sichert er die Spielstände nach `Spielstand_Sicherungen`
- Nativ und Custom teilen sich die Spielstände von Teil 1, oder jede Fassung hat ihre eigenen (Zahnrad). Sie liegen neben `Hetmann.exe` in `Spielstaende/Gemeinsam`
  oder in `Spielstaende/Nativ` und `Spielstaende/Custom`. Ein neuer Ordner bekommt eine Kopie der bisherigen Spielstände. Umschalten löscht, überschreibt und mischt nichts
- Beim Öffnen sieht er auf GitHub nach, ob es eine neue Fassung von Hetmann oder Custom gibt, und spielt sie auf Wunsch ein. Er lädt nur aus diesem
  Projekt und prüft die Prüfsumme. Die bisherige Fassung bleibt liegen, Spielstände, Mods und SoundFonts fasst er nicht an. Abschalten geht über das Zahnrad.
  MiauKuhs Programme aktualisiert er nicht
- „Verknüpfung anlegen“ legt ein Symbol auf den Desktop, das ein Spiel sofort startet, immer mit den zuletzt gewählten Einstellungen. Dahinter steckt
  `Hetmann.exe --starten schicksalsklinge` (ebenso `sternenschweif` und `riva`). Geht etwas schief, öffnet sich das Fenster und sagt, was fehlt
- Die Oberfläche wächst mit dem Fenster oder hat eine feste Größe (Zahnrad oder Strg mit Plus, Minus und 0)

## Custom: Extras und Mods für Teil 1

Custom ist eine eigene Fassung der Schicksalsklinge auf Grundlage des Ports von MiauKuh. Sie liegt ab 0.2.1 im Zip, im Ordner `custom`,
als Original, Wichtige Fixes und Alle Fixes. Für Nativ braucht man sie nicht, dafür nimmt Hetmann immer die Programme von MiauKuh.
Der Quelltext steht im Branch [`custom` von gitrys/schicksalsklinge](https://github.com/gitrys/schicksalsklinge/tree/custom).

Hetmann findet den Ordner neben `Hetmann.exe` oder eine Ebene höher. Was die Programme können, liest er aus einem Kennzeichen in der EXE.
Alles andere ist grau.

**Mods** sind nicht dabei. Es gibt sie einzeln zum Herunterladen im Ordner [`mods`](mods), jede als Zip, das man auf das Fenster von Hetmann zieht.
Selbst gebaute Mods kommen nach `custom/mods`, die Anleitung liegt dort. Updates von Hetmann und Custom fassen Mods nicht an.

**SoundFont** (nicht dabei): eine `.sf2`-Datei besorgen, zum Beispiel [GeneralUser GS](https://www.schristiancollins.com/generaluser).
Unter „Alle Einstellungen“ bei „Klang“ auf „Datei fehlt“ und dann auf „Wählen …“ klicken, oder sie als `custom/GeneralUser-GS.sf2` ablegen.

**Roland MT-32** (nicht dabei): Dafür braucht es die ROMs des Geräts, `MT32_CONTROL.ROM` und `MT32_PCM.ROM`.
An derselben Stelle auf „ROMs fehlen“ klicken und ihren Ordner auswählen, oder beide nach `custom/mt32-roms` legen.

## Übernehmen und anpassen

Hetmann steht unter der GPL 3. Man darf ihn übernehmen, umbauen und umbenennen, auch als Teil eines anderen Pakets,
solange Quelltext und Lizenz dabei bleiben. An den Spielen muss dafür nichts geändert werden. Das erwartet er von ihnen:

| Was | Wie | Wo es steht |
| --- | --- | --- |
| Programme | `SCHICK_PORT_ORIG.EXE`, `_WICHTIG`, `_ALLES`, ebenso `SCHWEIF_PORT_…` und `RIVA_PORT_…` | `exe` in `daten/spiele.json` |
| Ordner | neben `Hetmann.exe`, in `<Spiel>/Nativ` oder eine Ebene höher | `programm_ordner` in `daten/spiele.json` |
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

[`.github/workflows/custom.yml`](.github/workflows/custom.yml) sieht alle sechs Stunden nach, ob MiauKuh oder der Branch `custom` etwas Neues hat. Wenn ja, führt
`cmake/custom_update.sh` beides zusammen, baut die drei EXEs und legt einen Entwurf unter Releases an, dazu ein Issue als Bescheid. Erst nach „Publish release“
bietet Hetmann das Update an. Passen die Änderungen nicht zusammen, kommt stattdessen ein Issue mit dem Protokoll.

Hetmann erkennt Updates am Namen: `custom-<Datum>-<Uhrzeit>` mit `Custom_….zip`, verglichen mit „Gebaut“ in der `STAND.txt`, und `v<Fassung>` mit `Hetmann_….zip`.
Zum Prüfen nimmt er über die Umgebungsvariable `HETMANN_UPDATES` eine andere Adresse mit derselben JSON-Antwort.

## Aufbau

| Ort | Inhalt |
| --- | --- |
| `daten/spiele.json` | Was der Starter über die drei Spiele weiß: Dateinamen, Ordner, Prüfsummen |
| `src/kern.*` | Spiele finden, Einstellungen, Extras, Mods, Klang. Kennt die Oberfläche nicht |
| `src/modzip.*` | Mods aus einem Zip prüfen, installieren und entfernen |
| `src/update.*` | Neue Fassungen auf GitHub suchen, prüfen und einspielen |
| `src/start.*` | Spiel nativ, in DOSBox oder im Browser starten |
| `src/system*` | Alles, was unter Windows und Linux anders geht |
| `src/main.cpp` | Verbindet Kern und Oberfläche |
| `ui/` | Oberfläche in Slint. Farben und Schriften in `stil.slint`, je Design eine Datei |

Unter Linux startet der Starter und zeigt alles an, geprüft wird aber vor allem unter Windows.
DOSBox und das Probenlog-Fenster gehen bisher nur dort.

## Lizenz

GPL 3, siehe [LICENSE](LICENSE). Verwendete Werke anderer stehen in [QUELLEN.md](QUELLEN.md).
