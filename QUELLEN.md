# Verwendete Werke

**Programm**

- [Slint](https://slint.dev) 1.19.1, hier unter der GPL 3. Die Rust-Bibliotheken darin und ihre Lizenztexte stehen in
  `lizenzen/Slint_Bibliotheken.txt` (erzeugt mit `cmake/lizenzen.py`)
- [JSON for Modern C++](https://github.com/nlohmann/json) 3.12.0 von Niels Lohmann, MIT-Lizenz (`drittes/json-LICENSE.MIT`, im Paket unter `lizenzen/`)
- [miniz](https://github.com/richgel999/miniz) 3.1.1 von Rich Geldreich und anderen, MIT-Lizenz (`drittes/miniz-LICENSE.MIT`, im Paket unter `lizenzen/`)
- Laufzeit von GCC (GPL 3 mit GCC Runtime Library Exception) und [mingw-w64](https://www.mingw-w64.org) (ZPL 2.1, winpthreads unter MIT),
  beides fest in der Windows-Fassung, Texte in `lizenzen/`
- Wie die Ports gestartet werden, stammt aus dem Starter von MiauKuh

**Custom-Fassung**, im Paket im Ordner `custom`

- Der Port der Schicksalsklinge von MiauKuh auf Grundlage von Bright-Eyes, GPL 3, mit den Extras, Mods und Lua von Custom
- Darin Munt, FluidSynth, Lua, DBOPL und stb_vorbis. Fassungen und Lizenztexte stehen in `custom/Lizenzen`, der Quelltext liegt im Paket unter `Quelltext`

**Bilder**, bis auf `teil1.jpg` gemeinfrei, zugeschnitten und verkleinert

- `teil1.jpg`: von gitrys mit Midjourney erzeugt, nachbearbeitet
- `teil2.jpg`: Frederic Edwin Church, Smithsonian American Art Museum, 1911.4.1
- `teil3.jpg`: Aert van der Neer, Metropolitan Museum of Art, Objekt 437192
- `ritter.jpg`: Albrecht Dürer, Ritter, Tod und Teufel, Metropolitan Museum of Art, Objekt 336223, eingefärbt

**Schriften**, alle unter der SIL Open Font License (Texte in `ui/schriften/`, im Paket unter `lizenzen/`)

- Spectral, Libre Franklin, Marcellus, Old Standard TT, IM FELL DW Pica SC
- Old Standard TT ist geändert: mehr Zeilenhöhe, damit die Punkte auf Ä, Ö und Ü nicht abgeschnitten werden
