// Der Kern des Starters: Spiele, Einstellungen, Extras und Mods. Weiß nichts von der Oberfläche.
#pragma once
#include "system.h"
#include <set>

enum Stufe { Original, Wichtig, Alles };
enum Startart { Nativ, DOSBox, Browser, Remaster };

/* Extras stehen in extras.json neben der Spiel-EXE. Der Starter übergibt jedem Start die Umgebungsvariable
 * "schalter", das Spiel fragt sie ab. Ein neues Extra braucht hier also keinen neuen Code. Arten:
 *   haken    Wert 1 oder 0
 *   auswahl  einer der "werte", der erste ist der Standard. "braucht" nennt die id eines Pfad-Extras
 *   pfad     Ordner mit allen "dateien" oder, mit "endung", eine einzelne Datei
 * Einträge unter "extras" in spiele.json gehören fest zum Spiel und dürfen auch andere Schalter setzen. */
struct Extra {
    enum Art { Haken, Auswahl, Pfad } art = Haken;
    struct Wert { std::string wert, name, braucht; };
    struct Datei { std::string name; long groesse = 0; };   // 0 = beliebig
    std::string id, spiel, name, beschreibung, schalter, endung, standardpfad;
    std::string standard;                                   // Wert ohne eigene Wahl
    std::vector<Wert> werte;
    std::vector<Datei> dateien;
    bool nicht_bei_original = false;
    bool auch_dosbox = false;
};

struct Mod {
    std::string id, name, version, autor, beschreibung;
    std::vector<std::string> braucht, passt_nicht_zu;
    system_::Umgebung schalter;
    std::set<std::string> dateien;      // "COMPASS"
    std::set<std::string> einzeln;      // "TEXT.LTX Nr. 5", "DSA_EXTRA_..."
};

// Was der Spieler je Spiel gewählt hat
struct Wahl_ {
    Stufe stufe = Alles;
    Startart art = Nativ;
    std::string fenster = "vollbild";       // vollbild, 2, 3, 4, 5
    std::string skalierung = "fuellend";    // fuellend, ganzzahlig
    std::string musik;                      // aus, adlib, windows, cd, soundfont, mt32; leer = noch nicht gewählt
    std::string cue;
    bool intro = true, probenlog = false;
    std::map<std::string, std::string> extras;              // nur Abweichungen vom Standard
    std::vector<std::pair<std::string, bool>> mods;         // die obere gewinnt
    std::string spielordner, programmordner;                // von Hand gewählt, sonst leer
};

struct Spiel {
    // aus spiele.json
    std::string id, name, kurz, jahr;
    int teil = 0;
    std::string exe[3], exe_standard;
    std::vector<std::string> programm_ordner, spiel_ordner, pflichtdateien, dos_ordner;
    std::string original_exe, original_md5, dos_name, browser;
    long original_groesse = 0;
    std::map<std::string, long> groessen;
    std::string probenlog_skript;
    std::vector<Extra> feste_extras;

    Wahl_ wahl;

    // gefunden
    fs::path programm, daten;               // leer = nicht gefunden
    bool falsche_fassung = false;
    std::vector<Extra> extras;              // die aus extras.json, danach die festen
    std::map<std::string, Mod> mods;

    bool hat_klang() const { return teil == 1; }
    bool hat_mods() const { return teil == 1; }
    fs::path exe_datei() const;             // zur gewählten Stufe, leer = fehlt
    const Extra *extra(const std::string &id) const;
};

struct Einstellungen {
    int design = 1;                         // 0 Gemälde, 1 Drei Tafeln, 2 Heldenbrief
    std::string beim_oeffnen = "zuletzt";   // zuletzt oder id eines Spiels
    std::string zuletzt;
    bool schliessen = false;                // nach dem Spielstart
    int breite = 0, hoehe = 0;
};

// Dateien
bool ist_datei(const fs::path &p);
bool ist_ordner(const fs::path &p);
bool beschreibbar(const fs::path &ordner);
fs::path finde(const fs::path &ordner, const std::string &name);    // ohne Groß/klein, leer = fehlt
std::string lies(const fs::path &p, size_t hoechstens = 4 << 20);
bool schreibe(const fs::path &p, const std::string &inhalt);
std::string gross(std::string s);

class Kern {
public:
    std::vector<Spiel> spiele;
    Einstellungen einst;

    void laden();
    void speichern();
    void suchen(Spiel &s);                  // Programm, Spielordner, Extras und Mods neu lesen

    // Von Hand gewählter Ordner. Rückgabe: leer oder Fehlertext
    std::string spielordner_gewaehlt(const fs::path &ordner, int fuer);
    std::string programm_gewaehlt(const fs::path &ordner, Spiel &s);

private:
    fs::path datei_;
    void uebernehmen(const fs::path &ini);  // Einstellungen aus dem Starter von MiauKuh
};

// Extras
std::string extra_wert(const Spiel &s, const Extra &x);
void setze_extra(Spiel &s, const Extra &x, const std::string &wert);
bool extra_pfad_ok(const Spiel &s, const Extra &x);
fs::path extra_pfad(const Spiel &s, const Extra &x);        // gewählt oder Standard
bool wert_verfuegbar(const Spiel &s, const Extra::Wert &w);

// Klang
bool hat_cd_musik(const Spiel &s);          // Musikstücke als OGG im Spielordner
bool klang_bereit(const Spiel &s, const std::string &musik);
bool klang_vorhanden(const Spiel &s, const std::string &musik);     // kann diese Spielfassung das überhaupt?
std::string klang(const Spiel &s);          // der gewählte, sonst ein sinnvoller Standard

// Mods
fs::path mods_ordner(const Spiel &s);
bool mod_an(const Spiel &s, const std::string &id);
bool mod_erlaubt(const Spiel &s, const std::string &id, std::string &grund);
std::vector<std::string> mods_reihenfolge(const Spiel &s);  // unterste zuerst, im Spiel gewinnt die spätere
std::string mod_konflikte(const Spiel &s, const std::string &id);
enum class ModStand { Ruhig, Ueberstimmt, Gesperrt };
std::string mod_status(const Spiel &s, const std::string &id, ModStand &stand);
