// Mods aus Zip-Dateien installieren, aktualisieren und wieder entfernen
#pragma once
#include "kern.h"

struct ModImZip {
    enum Fall { Neu, Neuer, Aelter, Anders, Gleich } fall = Neu;    // verglichen mit der installierten, Anders = gleiche Version, anderer Inhalt
    Mod mod;
    fs::path ordner;                    // ausgepackt in mods/.zip
};

// Packt die Mods eines Zips zum Ansehen nach mods/.zip aus. Leer: "fehler" sagt, was nicht stimmt
std::vector<ModImZip> oeffne_zip(const Spiel &s, const fs::path &zip, std::string &fehler);
void schliesse_zip(const Spiel &s);     // räumt mods/.zip weg

// Inhalt eines Mod-Ordners, um eine Änderung zurückzunehmen
struct ModSicherung {
    std::string id;
    std::map<std::string, std::string> dateien;     // leer = die Mod gab es nicht
};
// Setzt den Ordner "neu" an die Stelle der Mod, leer = nur entfernen. Der alte kommt in den Papierkorb.
bool tausche_mod(const Spiel &s, const std::string &id, const fs::path &neu, ModSicherung &alt, std::string &fehler);
bool stelle_mod_her(const Spiel &s, const ModSicherung &alt, std::string &fehler);
