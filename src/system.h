// Alles, was je nach Betriebssystem anders geht. Der Rest des Starters kennt nur diese Datei.
#pragma once
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// Im ganzen Programm sind Texte UTF-8
fs::path pfad(const std::string &utf8);
std::string text(const fs::path &p);

namespace system_ {

using Umgebung = std::map<std::string, std::string>;

struct Auftrag {
    fs::path programm;
    std::vector<std::string> argumente;
    fs::path arbeitsordner;
    Umgebung umgebung;              // kommt zur eigenen Umgebung dazu
    enum { Normal, Unsichtbar, EigeneKonsole } fenster = Normal;
};

class Prozess {
public:
    virtual ~Prozess() = default;
    // Wartet höchstens so lange, leer = läuft noch
    virtual std::optional<int> beendet(int warte_ms = 0) = 0;
};

fs::path programmdatei();           // die laufende EXE
fs::path programmordner();
fs::path einstellungsordner();      // falls neben dem Starter nicht geschrieben werden darf
std::string umgebung(const char *name);

std::unique_ptr<Prozess> starten(const Auftrag &a);
// Lädt eine Adresse in den Speicher, folgt Weiterleitungen und prüft das Zertifikat. "weiter" bekommt, wie viel da ist, und bricht mit
// false ab. Rückgabe false = ging nicht, abgebrochen oder größer als erlaubt
bool hole(const std::string &adresse, std::string &inhalt, size_t hoechstens, const std::function<bool(size_t)> &weiter);
bool oeffnen(const std::string &adresse_oder_ordner);
// Symbol auf dem Desktop, das den Starter mit diesen Argumenten aufruft. Ein fremdes gleichen Namens bleibt stehen. Leer = ging nicht.
std::optional<fs::path> verknuepfe(const std::string &name, const std::string &argumente, const std::string &beschreibung);

std::optional<fs::path> ordner_waehlen(const std::string &titel, const fs::path &beginn);
std::optional<fs::path> datei_waehlen(const std::string &titel, const std::string &art, const std::vector<std::string> &endungen, const fs::path &beginn);

bool in_papierkorb(const fs::path &p);      // false = ging nicht oder abgelehnt, dann ist noch alles da
// Dateien, die jemand auf das Fenster zieht: ob sie gerade darüber sind, und losgelassen welche. Nur Windows.
void nimm_dateien(void *fenster, const std::string &endung, std::function<void(bool)> ueber, std::function<void(std::vector<fs::path>)> da);

std::vector<fs::path> gog_ordner(); // Spiele, die GOG installiert hat
bool ist_programmordner(const fs::path &p);     // "Program Files"
std::string dos_pfad(const fs::path &p);        // für die dosbox.conf, in der Zeichentabelle des Systems
int bildschirm_breite();
int bildschirm_hoehe();
struct Flaeche { int x = 0, y = 0, breite = 0, hoehe = 0; };
Flaeche arbeitsflaeche(int x, int y);       // Bildschirm an dieser Stelle ohne Taskleiste, Breite 0 = unbekannt

}
