# Hetmann

Ein Starter für die Nordlandtrilogie: *Die Schicksalsklinge*, *Sternenschweif* und *Schatten über Riva*.
Er startet die nativen Windows-Ports von MiauKuh, unverändert. Für die Schicksalsklinge gibt es dazu **Custom**,
eine eigene Fassung mit Extras und Mods.

**[Herunterladen](https://github.com/gitrys/hetmann/releases)** · **[Mods](mods)** · **[Für Entwickler](ENTWICKELN.md)**

![Hetmann im Design „Heldenbrief“](paket/hetmann.jpg)

## Loslegen

Du brauchst die deutsche GOG-Fassung der Spiele. Dazu kommt:

- **Die Schicksalsklinge mit Custom:** nichts weiter, alles liegt im Zip.
- **Nativ, für alle drei Teile:** die Windows-Ports von MiauKuh. Hetmann bietet beim Öffnen an, sie aus dem [Gesamtpaket](https://github.com/MeowMuhMuhCow/nordlandtrilogie/releases) von MiauKuh zu laden. Eigene Ordner mit den Ports gehen auch.

So geht es:

1. Unter [Releases](https://github.com/gitrys/hetmann/releases) das neueste `Hetmann_….zip` laden und in einen eigenen Ordner entpacken. `Hetmann.exe` und der Ordner `custom` bleiben zusammen.
2. `Hetmann.exe` starten und „Nativ“ oder „Custom“ anklicken. Extras und Mods gibt es bei Custom.
3. Auf „Spielen“ klicken. Findet Hetmann ein Spiel oder einen Port nicht, fragt er nach dem Ordner und merkt ihn sich.

Ohne Nachfrage findet er die Ports, wenn `Hetmann.exe` und `custom` im Ordner des Gesamtpakets liegen, oder wenn die Ports neben `Hetmann.exe`
in `Schicksalsklinge/Nativ`, `Sternenschweif/Nativ` und `Riva/Nativ` stecken.

Die Programme haben kein Windows-Zertifikat, deshalb kann Windows beim ersten Start warnen.

Wer schon den Starter von MiauKuh benutzt: Er bleibt, wie er ist. Liegt Hetmann im selben Ordner, übernimmt er beim ersten Start dessen Einstellungen, ohne sie zu ändern.

> **Stand:** Testfassung, geprüft vor allem unter Linux mit Wine und auf echtem Windows erst wenig. DOSBox, Browser und MT-32 mit echten ROMs
> sind noch nicht getestet, „Remaster“ ist nur ein Platzhalter.

## Was er kann

- **Alle drei Teile in einem Fenster:** Original, Wichtige Fixes oder Alle Fixes, dazu Fenstergröße, Musik, Intro und Probenlog
- **Verknüpfung auf dem Desktop:** startet ein Spiel sofort, so wie es zuletzt eingestellt war
- **Updates:** Beim Öffnen sieht Hetmann nach neuen Fassungen von sich, Custom und MiauKuhs Programmen und spielt sie auf Klick ein. MiauKuhs Dateien kommen unverändert direkt von MiauKuh, für Nativ und DOSBox. Abschalten geht oben rechts unter „Starter“
- **Was ist neu?** Zeigt für jedes Spiel, für Custom und für Hetmann selbst, was sich von Fassung zu Fassung geändert hat, zurück bis zur ersten. Zu den Spielen ist es die Liste von MiauKuh
- **Drei Designs:** Heldenbrief, Gemälde und Drei Tafeln, ebenfalls unter „Starter“. Dort stellt man auch die Größe der Oberfläche ein

| Gemälde | Drei Tafeln |
| --- | --- |
| ![Design „Gemälde“](paket/gemaelde.jpg) | ![Design „Drei Tafeln“](paket/tafeln.jpg) |

## Nativ oder Custom?

| | Nativ | Custom |
| --- | --- | --- |
| Spiele | alle drei Teile | nur Die Schicksalsklinge |
| Programme | die von MiauKuh, unverändert | eigene Fassung auf Grundlage von MiauKuhs Port, liegt im Zip |
| Extras | nur WSAD und flüssiges Drehen in Teil 1 | alle |
| Mods | nein | ja |
| Musik in Teil 1 | AdLib, Windows, CD | zusätzlich SoundFont und Roland MT-32 |

### Extras

Extras kreuzt man einzeln an, bei jedem steht eine Erklärung dabei.

| Bereich | Extras |
| --- | --- |
| Bewegen (auch bei Nativ) | WSAD zum Bewegen, flüssig drehen |
| Maus und Menüs | Nach Mausklick nicht warten, Heldenbilder mit einem Klick, Rechtsklick-Menü auf Porträts, Rechtsklick wählt den Gegenstand, unpassende Menüpunkte ausblenden, Auswahl beginnt beim Mauszeiger |
| Klang und Musik | Klickton ausschalten, Lautstärke der Soundeffekte |
| Speichern | Speichern ohne AP-Verlust, 50 statt 5 Spielstände |
| Eigene Fenster | Minimap (F9) und Journal für Aufträge, Hinweise und Notizen (F8) |

### Mods

Mods sind nicht dabei. Es gibt sie einzeln im Ordner **[`mods`](mods)**, zum Beispiel verbesserte Spieltexte, ein Journal für die Hauptstory oder einen Würfelspieler in Thorwal.

1. Dort bei einer Mod auf „Herunterladen“ klicken. Das Zip nicht entpacken.
2. Das Zip auf das Fenster von Hetmann ziehen.
3. Die Mod ankreuzen.

Mods lassen sich mit der Maus sortieren, bei Konflikten gewinnt die obere. Profile merken sich, welche Mods an sind, zum Beispiel eins für jeden Durchgang.
Ändert eine Mod den Spielverlauf, ist sie gekennzeichnet, und Hetmann sichert vor dem ersten Start damit die Spielstände.

Wie man eigene Mods baut, steht in `custom/mods/LIESMICH.txt`.

### SoundFont und Roland MT-32

Die Dateien dafür sind nicht dabei. „Custom“ anklicken und bei der Musik die Datei oder den Ordner auswählen:

- **SoundFont:** eine `.sf2`-Datei, zum Beispiel [GeneralUser GS](https://www.schristiancollins.com/generaluser)
- **Roland MT-32:** die ROMs des Geräts, `MT32_CONTROL.ROM` und `MT32_PCM.ROM`

## Häufige Fragen

**Wo sind meine Spielstände?**\
Für die Schicksalsklinge kopiert Hetmann sie beim ersten Start in den Ordner `Spielstaende` neben `Hetmann.exe`, die alten bleiben liegen. Nativ und Custom teilen sie sich.
Unter „Starter“ kann man sie auch trennen, dabei wird nichts gelöscht oder überschrieben. Bei Teil 2 und 3 bleiben sie, wo sie sind.

**Was fasst ein Update an?**\
Nur die Dateien aus dem Paket. Spielstände, Mods und SoundFonts bleiben, und die bisherige Fassung wird aufgehoben. Hetmann lädt nur aus diesem Projekt und aus MiauKuhs und prüft die Prüfsumme.
MiauKuhs Dateien kommen in den Ordner `MiauKuh` neben `Hetmann.exe`. Selbst angelegte Ordner mit MiauKuhs Programmen bleiben, wie sie sind.

**Warum höre ich auf Schiffsreisen nur die Händlermusik?**\
MiauKuhs Fassung spielt ab „Wichtige Fixes“ ein eigenes Stück, wenn die CD-Musik läuft und `TRACK16.WAV` oder `dsa1mus_2021-04-26.zip` im Spielordner liegt. Die Musik ist nicht dabei. Für Custom gilt dasselbe.

**Wie aktualisiere ich von Hand?**\
Das neue Zip über die alte Fassung entpacken. Bis 0.2.3 geht es nur so, denn Updates zeigt Hetmann erst ab 0.2.6 an.

**Warum sind Extras und Mods grau?**\
Mods und die meisten Extras gibt es nur mit „Custom“. Braucht ein Extra oder eine Musikart noch eine Datei, ist es grau, bis sie ausgewählt ist.

**Wie werde ich ihn wieder los?**\
Zuerst den Ordner `Spielstaende` wegsichern, darin liegen die Spielstände der Schicksalsklinge. Dann `Hetmann.exe`, `starter.json` und die Ordner `custom` und `MiauKuh` löschen.

## Mitmachen und Lizenz

Fehler und Wünsche gern als [Issue](https://github.com/gitrys/hetmann/issues). Wie man Hetmann baut, anpasst oder in ein eigenes Paket übernimmt, steht in [ENTWICKELN.md](ENTWICKELN.md).
Der Quelltext von Custom liegt im [Branch `custom` von gitrys/schicksalsklinge](https://github.com/gitrys/schicksalsklinge/tree/custom).

Hetmann steht unter der GPL 3, siehe [LICENSE](LICENSE). Die Spiele startet er dank der Ports von MiauKuh. Bilder, Schriften und Programme anderer stehen in [QUELLEN.md](QUELLEN.md).
