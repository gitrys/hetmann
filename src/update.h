// Sucht auf GitHub nach neuen Fassungen von Custom, Hetmann und MiauKuhs Gesamtpaket und spielt sie ein
#pragma once
#include "kern.h"
#include <functional>

struct Update {
    enum Art { Custom, Starter, MiauKuh } art = Custom;
    std::string name;                   // "Custom 1.5u vom 24.12.2026", "Hetmann 0.2.6", "MiauKuhs Fassung vom 25.12.2026"
    std::string neues;                  // was der Veröffentlichung dazugeschrieben wurde
    std::string adresse, sha256;
    size_t groesse = 0;
    std::string stand;                  // nur MiauKuh: was in die STAND.txt kommt
};

struct Orte { fs::path custom, miaukuh; };      // wo die Fassungen liegen, custom kann leer sein

// Alles, was neuer ist als das, was da ist. Kann einige Sekunden dauern. false = GitHub war nicht ganz zu erreichen
bool suche_updates(const Orte &orte, std::vector<Update> &gefunden);
// Lädt, prüft und tauscht aus. Die bisherige Fassung bleibt daneben liegen. "weiter" bricht das Laden mit false ab. Rückgabe: leer oder Fehlertext
std::string spiele_ein(const Update &u, const Orte &orte, const std::function<bool(int prozent)> &weiter);

// Alles, was von Hetmann und Custom veröffentlicht ist. false = GitHub war nicht zu erreichen
struct Veroeffentlichung {
    bool custom;
    std::string fassung;                // "0.2.7", bei Custom "20261226-1653"
    std::string name, datum, text;      // datum: "26.12.2026"
};
bool veroeffentlichungen(std::vector<Veroeffentlichung> &alle);
bool neuer(const std::string &fassung, const std::string &als);     // "0.2.10" ist neuer als "0.2.9"
std::string custom_marke(const fs::path &custom);                   // der Custom-Fassung in diesem Ordner, leer = unbekannt

fs::path vorherige(const fs::path &ordner);      // wohin die bisherige Fassung kommt
