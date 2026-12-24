// Sucht auf GitHub nach neuen Fassungen von Custom und Hetmann und spielt sie ein
#pragma once
#include "kern.h"
#include <functional>

struct Update {
    enum Art { Custom, Starter } art = Custom;
    std::string name;                   // "Custom 1.5u vom 24.12.2026", "Hetmann 0.2.6"
    std::string neues;                  // was der Veröffentlichung dazugeschrieben wurde
    std::string adresse, sha256;
    size_t groesse = 0;
};

// Alles, was neuer ist als das, was da ist. Kann einige Sekunden dauern. false = GitHub war nicht zu erreichen
bool suche_updates(const fs::path &custom, std::vector<Update> &gefunden);
// Lädt, prüft und tauscht aus. Die bisherige Fassung bleibt daneben liegen. "weiter" bricht das Laden mit false ab. Rückgabe: leer oder Fehlertext
std::string spiele_ein(const Update &u, const fs::path &custom, const std::function<bool(int prozent)> &weiter);
fs::path vorherige_custom(const fs::path &custom);      // wohin die bisherige Custom-Fassung kommt
