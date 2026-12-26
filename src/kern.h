// Der Kern des Starters: Spiele, Einstellungen, Extras und Mods. Weiß nichts von der Oberfläche.
#pragma once
#include "system.h"
#include <set>

enum Stufe { Original, Wichtig, Alles };
enum Startart { Nativ, Custom, DOSBox, Browser, Remaster };   // Nativ = MiauKuhs EXEs, Custom = unsere

/* Extras stehen in extras.json neben der Spiel-EXE. Der Starter übergibt jedem Start die Umgebungsvariable
 * "schalter", das Spiel fragt sie ab. Ein neues Extra braucht hier also keinen neuen Code. Arten:
 *   haken    Wert 1 oder 0
 *   auswahl  einer der "werte", der erste ist der Standard. "braucht" nennt die id eines Pfad-Extras
 *   pfad     Ordner mit allen "dateien" oder, mit "endung", eine einzelne Datei. "enthaelt" nennt einen Text,
 *            der darin stehen muss, "falsch" die Meldung, wenn das nicht stimmt. Sind mehrere Sorten erlaubt,
 *            stehen sie stattdessen als "arten": [{"endung": "dat", "enthaelt": "..."}, ...]
 * Ein haken kann mit "datei" etwas verlangen, das der Spieler selbst mitbringt: ein Objekt mit denselben Feldern wie
 * ein pfad-Extra und einem "hinweis", was gesucht ist. Bis es passt, bleibt der Haken grau, danach bekommt das Spiel beide Schalter.
 * "sektion" ist die Überschrift, unter der das Extra in der Liste steht. Die Reihenfolge ist die der Datei.
 * Einträge unter "extras" in spiele.json gehören fest zum Spiel und dürfen auch andere Schalter setzen. */
struct Extra {
    enum Art { Haken, Auswahl, Pfad } art = Haken;
    struct Wert { std::string wert, name, braucht; };
    struct Datei { std::string name; long groesse = 0; };   // 0 = beliebig
    std::string id, spiel, name, beschreibung, sektion, schalter, standardpfad;
    std::string standard;                                   // Wert ohne eigene Wahl
    struct Sorte { std::string endung, enthaelt; };
    std::vector<Sorte> arten;                                // erlaubte Dateien, leer: ein Ordner
    std::string hinweis, falsch;
    std::string datei;                                      // id des Pfads, den dieser Haken braucht
    bool gehoert_zu_haken = false;                          // so ein Pfad, steht nicht selbst in der Liste
    std::vector<Wert> werte;
    std::vector<Datei> dateien;
    bool nicht_bei_original = false;
    bool auch_dosbox = false;
    bool fest = false;                                      // aus spiele.json, kann auch MiauKuhs EXE
    bool aendert_spielverlauf = false;
};

struct Mod {
    std::string id, name, version, autor, beschreibung;
    std::vector<std::string> braucht, passt_nicht_zu;
    std::vector<std::string> braucht_extra;     // ids aus extras.json
    system_::Umgebung schalter;
    std::set<std::string> dateien;      // "COMPASS"
    std::set<std::string> einzeln;      // "TEXT.LTX Nr. 5", "DSA_EXTRA_..."
    bool skript = false;                // hat eine skript.lua
    fs::path liste;                     // aenderungen.txt zum Nachlesen, sonst leer
    std::set<std::string> regeln;       // die das Skript ändert, "Abenteuerpunkte"
};

/* Was eine Custom-EXE kann. Steht als "DSA-KENNUNG:{...}" und Nullbyte in der Datei, siehe lies_exe().
 * MiauKuhs EXEs haben keine Kennung, dort bleibt alles leer. */
struct Koennen {
    bool kennung = false;
    bool eigene = false;                // von uns, auch eine ältere ohne Kennung
    int mods = 0, lua = 0;              // Version der Schnittstelle, 0 = kann sie nicht
    std::set<std::string> klang, extras;
    std::string fassung;                // worauf sie beruht, "1.5t"
    std::string produktversion;         // aus den Eigenschaften der Windows-EXE, meistens leer
};

using Modliste = std::vector<std::pair<std::string, bool>>;     // id, an

// Überschrift in der Mods-Liste. Die Sektionen stehen oben und nehmen der Reihe nach je "anzahl" Mods, der Rest hat keine.
struct Sektion {
    std::string name;
    bool zu = false;
    size_t anzahl = 0;
};

// Merkt sich, welche Mods an sind. Reihenfolge, Sektionen und Extras gelten für alle Profile.
struct Profil {
    std::string name;
    std::set<std::string> an;           // auch Mods, die gerade fehlen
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
    std::set<std::string> extras_zu;                        // zugeklappte Sektionen der Extras
    Modliste mods;                                          // die obere gewinnt, über alle Sektionen hinweg
    std::vector<Sektion> sektionen;
    std::vector<Profil> profile;                            // immer mindestens eins
    size_t profil = 0;                                      // das gewählte, "an" in mods folgt ihm
    std::string spielordner, programmordner, customordner;  // von Hand gewählt, sonst leer
    std::set<std::string> gesichert;                        // Mods, vor deren erstem Start die Spielstände gesichert wurden
};

struct Spiel {
    // aus spiele.json
    std::string id, name, kurz, jahr;
    int teil = 0;
    std::string exe[3], exe_standard;
    std::vector<std::string> programm_ordner, custom_ordner, spiel_ordner, pflichtdateien, dos_ordner;
    std::string paket;                      // Ordner des Spiels in MiauKuhs Gesamtpaket
    std::string original_exe, original_md5, dos_name, browser;
    long original_groesse = 0;
    std::map<std::string, long> groessen;
    std::string probenlog_skript;
    std::vector<Extra> feste_extras;

    Wahl_ wahl;

    // gefunden
    fs::path programm, custom, daten;       // MiauKuhs EXEs, unsere EXEs, Spieldateien. Leer = nicht gefunden
    Koennen koennen;                        // der Custom-EXE zur gewählten Stufe
    bool falsche_fassung = false;
    std::string fassung;                    // von MiauKuhs Paket, "1.5t", leer = unbekannt
    std::string fassung_nativ;              // von MiauKuhs EXEs, sonst die des Pakets
    std::vector<Extra> extras;              // die aus extras.json, danach die festen
    std::map<std::string, Mod> mods;

    bool hat_klang() const { return teil == 1; }
    bool hat_custom() const { return !custom_ordner.empty(); }
    bool custom_gilt() const { return wahl.art == Custom || wahl.art == Remaster; }
    const fs::path &ordner() const { return wahl.art == Custom ? custom : programm; }
    fs::path exe_datei() const;             // zu Startart und Stufe, leer = fehlt
    const Extra *extra(const std::string &id) const;
};

struct Einstellungen {
    int design = 2;                         // 0 Gemälde, 1 Drei Tafeln, 2 Heldenbrief
    int groesse = 100;                      // Oberfläche in Prozent, 0 = passt sich dem Fenster an
    std::string beim_oeffnen = "zuletzt";   // zuletzt oder id eines Spiels
    std::string zuletzt;
    bool schliessen = false;                // nach dem Spielstart
    bool getrennt = false;                  // eigene Spielstände für Nativ und Custom statt gemeinsamer
    bool updates = true;                    // beim Öffnen auf GitHub nachsehen
    int breite = 0, hoehe = 0;
    fs::path ordner;                        // hier liegt die starter.json, daneben die Spielstände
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
    fs::path paket() const { return einst.ordner / "MiauKuh"; }      // hierhin lädt Hetmann MiauKuhs Gesamtpaket
    void nimm_paket();                      // ab jetzt gilt es statt der von Hand gewählten Ordner
    void speichern();
    void suchen(Spiel &s);                  // Programm, Spielordner, Extras und Mods neu lesen

    void lies_koennen(Spiel &s);            // nach jedem Wechsel der Stufe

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
bool extra_gilt(const Spiel &s, const Extra &x);            // bei dieser Startart, Stufe und EXE
bool extra_bereit(const Spiel &s, const Extra &x);          // braucht keine Datei oder hat die passende
bool extra_an(const Spiel &s, const Extra &x);              // Haken gesetzt und wirksam
fs::path extra_pfad(const Spiel &s, const Extra &x);        // gewählt oder Standard
bool wert_verfuegbar(const Spiel &s, const Extra::Wert &w);

// Klang
bool hat_cd_musik(const Spiel &s);          // Musikstücke als OGG im Spielordner
bool klang_bereit(const Spiel &s, const std::string &musik);
bool klang_vorhanden(const Spiel &s, const std::string &musik);     // kann diese Spielfassung das überhaupt?
std::string klang(const Spiel &s);          // der gewählte, sonst ein sinnvoller Standard

// Mods
fs::path mods_ordner(const Spiel &s);
bool mod_gilt(const Spiel &s, const Mod &m);                // bei dieser Startart, Stufe und EXE
bool mod_aendert_verlauf(const Spiel &s, const Mod &m);
bool mod_an(const Spiel &s, const std::string &id);
bool mod_erlaubt(const Spiel &s, const std::string &id, std::string &grund);
std::vector<std::string> mods_reihenfolge(const Spiel &s);  // unterste zuerst, im Spiel gewinnt die spätere
std::vector<Modliste> mods_je_sektion(const Wahl_ &w);      // zuletzt die ohne Sektion
void setze_mods(Wahl_ &w, const std::vector<Modliste> &je_sektion);
bool mod_id_ok(const std::string &id);
bool lies_mod(const fs::path &ordner, Mod &m);              // false = keine lesbare mod.json
void schalte_mod(Wahl_ &w, const std::string &id, bool an); // im gewählten Profil
void nimm_profil(Wahl_ &w, size_t i);
void neues_profil(Wahl_ &w);                                // Kopie des gewählten, ist danach gewählt
void loesche_profil(Wahl_ &w, size_t i);                    // das letzte bleibt
std::vector<const Extra *> mod_extras_aus(const Spiel &s, const std::string &id);   // braucht sie, ließen sich einschalten
std::string mod_konflikte(const Spiel &s, const std::string &id);
enum class ModStand { Ruhig, Ueberstimmt, Gesperrt, ExtraAus };   // ExtraAus: ein Klick auf das fehlende Extra genügt
std::string mod_status(const Spiel &s, const std::string &id, ModStand &stand);
