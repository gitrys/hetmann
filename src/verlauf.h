// Was sich von Fassung zu Fassung geändert hat: Hetmann, Custom und MiauKuhs drei Spiele
#pragma once
#include "kern.h"

struct Aenderung {
    std::string fassung;                // "1.5w", leer = MiauKuh nennt nur das Datum
    std::string marke;                  // nur Custom: "20261226-1653" wie im Namen der Veröffentlichung
    std::string datum;                  // "26.12.2026"
    std::string titel;
    std::vector<std::string> zeilen;    // "- " am Anfang = Aufzählung
};

struct Verlauf {
    std::vector<Aenderung> hetmann, custom;                 // neuste zuerst
    std::map<std::string, std::vector<Aenderung>> spiele;   // id des Spiels
};

Verlauf eigener_verlauf();              // nur, was in Hetmann steckt
// Ergänzt ihn. Neueres und MiauKuhs Listen kommen aus dem Netz, ohne Netz die Listen aus MiauKuhs
// Gesamtpaket, das in einem der Ordner liegt. Kann einige Sekunden dauern. false = etwas war im Netz nicht zu erreichen.
bool lies_verlauf(const std::vector<std::string> &spiele, const std::vector<fs::path> &ordner, Verlauf &v);
