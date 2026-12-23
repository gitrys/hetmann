// Startet ein Spiel nativ, in DOSBox oder im Browser
#pragma once
#include "kern.h"

struct Startergebnis {
    std::string fehler;                         // leer = gestartet
    std::shared_ptr<system_::Prozess> prozess;  // nur nativ und DOSBox
    std::vector<fs::path> absturz;              // hier legt das Spiel ein Fehlerprotokoll ab
    std::set<std::string> gesichert;            // Mods, für die jetzt eine Sicherung der Spielstände liegt
};

Startergebnis starte(const Spiel &s);           // kann einige Sekunden dauern, darf in einem eigenen Thread laufen
std::string absturz_bericht(const Startergebnis &e);
