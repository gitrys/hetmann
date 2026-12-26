#include "update.h"
#include "json.hpp"
#include "miniz.h"
#include "sha256.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <regex>
#include <sstream>
#include <thread>

using nlohmann::json;

static const size_t HOECHSTENS = 200 << 20;

// Nur zum Prüfen lässt sich eine andere Quelle angeben
static std::string quelle() {
    const std::string u = system_::umgebung("HETMANN_UPDATES");
    return u.empty() ? "https://api.github.com/repos/gitrys/hetmann/releases?per_page=50" : u;
}
static bool adresse_ok(const std::string &a) {
    return a.rfind("https://github.com/gitrys/hetmann/", 0) == 0 || !system_::umgebung("HETMANN_UPDATES").empty();
}

// MiauKuhs Gesamtpaket kommt unverändert direkt von MiauKuh
static const std::string MIAUKUH = "https://github.com/MeowMuhMuhCow/nordlandtrilogie/";
static std::string quelle_miaukuh() {
    const std::string u = system_::umgebung("HETMANN_UPDATES_MIAUKUH");
    return u.empty() ? "https://api.github.com/repos/MeowMuhMuhCow/nordlandtrilogie/releases?per_page=10" : u;
}
static bool adresse_ok_miaukuh(const std::string &a) {
    return a.rfind(MIAUKUH, 0) == 0 || !system_::umgebung("HETMANN_UPDATES_MIAUKUH").empty();
}

static std::string wort(const json &j, const char *k) { auto i = j.find(k); return i != j.end() && i->is_string() ? i->get<std::string>() : ""; }

// "Gebaut: 2026-12-24 10:54 UTC" aus der STAND.txt wird zu "20261224-1054" wie im Namen der Veröffentlichung
static std::string custom_stand(const std::string &stand) {
    static const std::regex zeit(R"(Gebaut: (\d{4})-(\d\d)-(\d\d) (\d\d):(\d\d))");
    std::smatch m;
    return std::regex_search(stand, m, zeit) ? m.str(1) + m.str(2) + m.str(3) + "-" + m.str(4) + m.str(5) : "";
}

static std::vector<int> nummer(const std::string &s) {
    std::vector<int> r;
    std::istringstream t(s);
    for (std::string x; std::getline(t, x, '.');) r.push_back(atoi(x.c_str()));
    return r;
}

// Der Text der Veröffentlichung bis zur ersten Trennlinie, ohne Markdown
static std::string neues(const std::string &text, size_t hoechstens = 700) {
    std::istringstream zeilen(text);
    std::string r;
    for (std::string z; std::getline(zeilen, z);) {
        if (!z.empty() && z.back() == '\r') z.pop_back();
        if (z == "---") break;
        z = std::regex_replace(z, std::regex(R"(^#+ |\*\*|`)"), "");
        z = std::regex_replace(z, std::regex(R"(\[([^\]]*)\]\([^)]*\))"), "$1");
        z = std::regex_replace(z, std::regex(R"(^[-*] )"), "• ");
        r += z + "\n";
    }
    while (!r.empty() && isspace((unsigned char)r.back())) r.pop_back();
    if (r.size() > hoechstens) {
        size_t n = hoechstens;
        while (n && ((unsigned char)r[n] & 0xC0) == 0x80) --n;      // kein halber Umlaut
        r = r.substr(0, n) + " …";
    }
    return r;
}

// Prüfsumme und Größe müssen dabeistehen, sonst lässt sich das Geladene nicht prüfen
static bool lies_datei(const json &d, Update &u) {
    u.adresse = wort(d, "browser_download_url");
    const std::string p = wort(d, "digest");
    if (p.compare(0, 7, "sha256:") == 0) u.sha256 = p.substr(7);
    if (auto n = d.find("size"); n != d.end() && n->is_number_unsigned()) u.groesse = n->get<size_t>();
    return !u.sha256.empty() && u.groesse && u.groesse <= HOECHSTENS;
}

static bool suche_miaukuh(const fs::path &ordner, std::vector<Update> &gefunden) {
    std::string roh;
    if (!system_::hole(quelle_miaukuh(), roh, 8 << 20, {})) return false;
    const json alle = json::parse(roh, nullptr, false);
    if (!alle.is_array()) return false;

    // MiauKuh tauscht die Datei unter derselben Marke aus. Es zählt also, wann sie hochgeladen wurde, und nicht, wie sie heißt.
    static const std::regex paket(R"(Nordlandtrilogie_[\w.]*\.zip)"), zeit(R"((\d{4})-(\d\d)-(\d\d)T(\d\d:\d\d).*)");
    std::string neuste;
    Update u;
    for (const json &v : alle) {
        if (!v.is_object() || v.value("draft", false)) continue;
        const auto dateien = v.find("assets");
        if (dateien == v.end() || !dateien->is_array()) continue;
        for (const json &d : *dateien) {
            const std::string name = wort(d, "name"), wann = wort(d, "updated_at");
            std::smatch m;
            Update n;
            if (!std::regex_match(name, paket) || !std::regex_match(wann, m, zeit) || wann <= neuste || !lies_datei(d, n) || !adresse_ok_miaukuh(n.adresse)) continue;
            neuste = wann;
            n.art = Update::MiauKuh;
            n.name = "MiauKuhs Fassung vom " + m.str(3) + "." + m.str(2) + "." + m.str(1);
            n.neues = "Alle drei Teile für Nativ und DOSBox, unverändert und direkt von MiauKuh.";
            n.stand = "MiauKuhs Gesamtpaket, unverändert von Hetmann geladen\r\nHochgeladen: " + m.str(1) + "-" + m.str(2) + "-" + m.str(3) + " " + m.str(4)
                + " UTC\r\nDatei: " + n.adresse + "\r\nSHA-256: " + n.sha256 + "\r\n";
            u = n;
        }
    }
    if (!neuste.empty() && lies(ordner / "STAND.txt").find(u.sha256) == std::string::npos) gefunden.push_back(u);
    return true;
}

static const std::regex VON_CUSTOM(R"(custom-(\d{8}-\d{4}))"), VOM_STARTER(R"(v(\d+(\.\d+)*))");

bool neuer(const std::string &fassung, const std::string &als) { return nummer(fassung) > nummer(als); }
std::string custom_marke(const fs::path &custom) { return custom.empty() ? "" : custom_stand(lies(custom / "STAND.txt")); }

bool veroeffentlichungen(std::vector<Veroeffentlichung> &alle) {
    std::string roh;
    if (!system_::hole(quelle(), roh, 8 << 20, {})) return false;
    const json liste = json::parse(roh, nullptr, false);
    if (!liste.is_array()) return false;
    for (const json &v : liste) {
        if (!v.is_object() || v.value("draft", false)) continue;
        const std::string marke = wort(v, "tag_name"), wann = wort(v, "published_at");
        std::smatch m;
        const bool custom = std::regex_match(marke, m, VON_CUSTOM);
        if ((!custom && !std::regex_match(marke, m, VOM_STARTER)) || wann.size() < 10) continue;
        alle.push_back({custom, m.str(1), wort(v, "name"), wann.substr(8, 2) + "." + wann.substr(5, 2) + "." + wann.substr(0, 4), neues(wort(v, "body"), 6000)});
    }
    return true;
}

static bool suche_eigene(const fs::path &custom, std::vector<Update> &gefunden) {
    std::string roh;
    if (!system_::hole(quelle(), roh, 8 << 20, {})) return false;
    const json alle = json::parse(roh, nullptr, false);
    if (!alle.is_array()) return false;

    std::string custom_da = custom_marke(custom);
    std::vector<int> starter_da = nummer(STARTER_FASSUNG);
    std::optional<Update> c, h;
    for (const json &v : alle) {
        if (!v.is_object() || v.value("draft", false)) continue;
        const std::string marke = wort(v, "tag_name");
        std::smatch m;
        const bool ist_custom = std::regex_match(marke, m, VON_CUSTOM);
        if (!ist_custom && !std::regex_match(marke, m, VOM_STARTER)) continue;
        const std::string fassung = m.str(1);
        if (ist_custom ? custom.empty() || fassung <= custom_da : nummer(fassung) <= starter_da) continue;
        const auto dateien = v.find("assets");
        if (dateien == v.end() || !dateien->is_array()) continue;
        for (const json &d : *dateien) {
            const std::string name = wort(d, "name"), anfang = ist_custom ? "Custom_" : "Hetmann_";
            if (name.compare(0, anfang.size(), anfang) != 0 || name.size() < 4 || name.substr(name.size() - 4) != ".zip") continue;
            Update u;
            u.art = ist_custom ? Update::Custom : Update::Starter;
            u.name = wort(v, "name");
            if (u.name.empty()) u.name = name.substr(0, name.size() - 4);
            u.neues = neues(wort(v, "body"));
            if (!lies_datei(d, u) || !adresse_ok(u.adresse)) continue;
            (ist_custom ? c : h) = u;
            (ist_custom ? (void)(custom_da = fassung) : (void)(starter_da = nummer(fassung)));
            break;
        }
    }
    if (h) gefunden.push_back(*h);
    if (c) gefunden.push_back(*c);
    return true;
}

bool suche_updates(const Orte &orte, std::vector<Update> &gefunden) {
    gefunden.clear();
    const bool eigene = suche_eigene(orte.custom, gefunden);
    return suche_miaukuh(orte.miaukuh, gefunden) && eigene;
}

namespace {
struct Zip {
    mz_zip_archive a{};
    bool offen;
    std::map<std::string, std::pair<mz_uint, size_t>> dateien;
    explicit Zip(const std::string &roh) : offen(mz_zip_reader_init_mem(&a, roh.data(), roh.size(), 0)) {
        size_t zusammen = 0;
        for (mz_uint i = 0; offen && i < mz_zip_reader_get_num_files(&a); ++i) {
            mz_zip_archive_file_stat e;
            if (!mz_zip_reader_file_stat(&a, i, &e) || (zusammen += (size_t)e.m_uncomp_size) > 2 * HOECHSTENS) { mz_zip_reader_end(&a); offen = false; return; }
            if (!mz_zip_reader_is_file_a_directory(&a, i)) dateien[e.m_filename] = {i, (size_t)e.m_uncomp_size};
        }
    }
    ~Zip() { if (offen) mz_zip_reader_end(&a); }
    bool lies(const std::string &name, std::string &inhalt) {
        auto [nr, groesse] = dateien.at(name);
        inhalt.assign(groesse, '\0');
        return !groesse || mz_zip_reader_extract_to_mem(&a, nr, inhalt.data(), groesse, 0);
    }
};
}

// Nur, was zu Custom gehört. SoundFonts, ROMs, Spielstände und alles Eigene heißt anders und bleibt so unberührt.
// Mods gehören nie dazu, die installiert und entfernt jeder selbst. In mods liegt aus dem Paket nur die Anleitung.
static bool gehoert_zu_custom(const std::string &name) {
    static const std::regex oben(R"(SCHICK_PORT(_(ORIG|WICHTIG|ALLES))?\.EXE|SCHICK\.DAT\.ndp|extras\.json|STAND\.txt|mods/LIESMICH\.txt)"),
        darunter(R"((Lizenzen|Probenlog)(/[^/\\:*?"<>|\x00-\x1f]*[^/\\:*?"<>|\x00-\x1f. ])+)");
    return std::regex_match(name, oben) || std::regex_match(name, darunter);
}

static bool verschiebe(const fs::path &von, const fs::path &nach) {
    std::error_code ec;
    fs::create_directories(nach.parent_path(), ec);
    // Ein Virenscanner hält frisch geschriebene Dateien manchmal kurz fest
    for (int versuch = 0; versuch < 20; ++versuch) {
        fs::rename(von, nach, ec);
        if (!ec) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
}

fs::path vorherige(const fs::path &ordner) { return ordner / "Vorherige_Fassung"; }

static std::string schreibfehler(const fs::path &ordner) {
    return "In diesen Ordner lässt sich nichts schreiben. Es ist alles beim Alten.\n" + text(ordner);
}

// Setzt alles aus ordner/.update an seinen Platz. Was dort lag, kommt nach Vorherige_Fassung, alles andere bleibt unberührt.
static bool setze_ein(const fs::path &ordner, const std::vector<std::string> &tauschen) {
    std::error_code ec;
    const fs::path neu = ordner / ".update", alt = vorherige(ordner);
    const fs::path aelter = ordner / ".vorher";         // bis alles geklappt hat, bleibt auch die vorletzte
    fs::remove_all(aelter, ec);
    if (fs::exists(alt, ec) && !verschiebe(alt, aelter)) { fs::remove_all(neu, ec); return false; }
    std::vector<std::string> erledigt;
    bool gut = true;
    for (auto &n : tauschen) {
        const fs::path da = ordner / pfad(n);
        const bool gab_es = fs::exists(da, ec);
        if (gab_es && !verschiebe(da, alt / pfad(n))) { gut = false; break; }
        if (!verschiebe(neu / pfad(n), da)) { if (gab_es) verschiebe(alt / pfad(n), da); gut = false; break; }
        erledigt.push_back(n);
    }
    if (!gut) {
        for (auto i = erledigt.rbegin(); i != erledigt.rend(); ++i) {
            fs::remove_all(ordner / pfad(*i), ec);
            if (fs::exists(alt / pfad(*i), ec)) verschiebe(alt / pfad(*i), ordner / pfad(*i));
        }
        fs::remove_all(alt, ec);
        if (fs::exists(aelter, ec)) verschiebe(aelter, alt);
    }
    fs::remove_all(neu, ec);
    if (gut) fs::remove_all(aelter, ec);
    return gut;
}

static std::string tausche_custom(Zip &z, const fs::path &custom) {
    for (auto &[name, e] : z.dateien)
        if (!gehoert_zu_custom(name)) return "Das Paket enthält eine Datei, die dort nicht hingehört: " + name;
    for (auto n : {"SCHICK_PORT_ORIG.EXE", "SCHICK_PORT_WICHTIG.EXE", "SCHICK_PORT_ALLES.EXE", "extras.json", "STAND.txt"})
        if (!z.dateien.count(n)) return std::string("Im Paket fehlt „") + n + "“.";

    // Erst alles daneben auspacken, dann nur noch umbenennen
    std::error_code ec;
    const fs::path neu = custom / ".update";
    fs::remove_all(neu, ec);
    for (auto &[name, e] : z.dateien) {
        std::string inhalt;
        if (!z.lies(name, inhalt)) { fs::remove_all(neu, ec); return "Das Paket ist beschädigt."; }
        if (size_t p = name.size() - 4; name.size() > 4 && name.substr(p) == ".EXE" && inhalt.find("DSA-KENNUNG:{") == std::string::npos) { fs::remove_all(neu, ec); return "„" + name + "“ im Paket ist keine Custom-Fassung."; }
        fs::create_directories((neu / pfad(name)).parent_path(), ec);
        if (!schreibe(neu / pfad(name), inhalt)) { fs::remove_all(neu, ec); return schreibfehler(custom); }
    }

    std::vector<std::string> tauschen;
    for (auto &[name, e] : z.dateien) if (name.find('/') == std::string::npos || name.compare(0, 5, "mods/") == 0) tauschen.push_back(name);
    for (auto o : {"Lizenzen", "Probenlog"}) if (ist_ordner(neu / o)) tauschen.push_back(o);

    return setze_ein(custom, tauschen) ? "" : schreibfehler(custom);
}

/* Aus MiauKuhs Gesamtpaket kommen die drei Spiele, Lizenzen und die Angaben zur Fassung, aber nicht sein Starter.
 * Getauscht wird Datei für Datei, denn neben den Programmen kann auch Eigenes liegen, zum Beispiel eine TRACK16.WAV. */
static std::string tausche_miaukuh(Zip &z, const fs::path &ordner, const std::string &stand) {
    static const std::regex darin(R"(Nordlandtrilogie/((?:(?:Schicksalsklinge|Sternenschweif|Riva|_starter)(?:/[^/\\:*?"<>|\x00-\x1f]*[^/\\:*?"<>|\x00-\x1f. ])+)|\w+\.md))");
    std::map<std::string, std::string> dateien;     // Ziel, Name im Zip
    std::smatch m;
    for (auto &[name, e] : z.dateien) if (std::regex_match(name, m, darin)) dateien[m.str(1)] = name;
    for (auto n : {"Schicksalsklinge/Nativ/SCHICK_PORT_ALLES.EXE", "Sternenschweif/Nativ/SCHWEIF_PORT_ALLES.EXE", "Riva/Nativ/RIVA_PORT_ALLES.EXE"})
        if (!dateien.count(n)) return std::string("MiauKuhs Paket ist anders aufgebaut als bisher, darin fehlt „") + n + "“. Hetmann hat nichts verändert.";

    std::error_code ec;
    const fs::path neu = ordner / ".update";
    fs::remove_all(neu, ec);
    std::vector<std::string> tauschen;
    for (auto &[ziel, name] : dateien) {
        std::string inhalt;
        if (!z.lies(name, inhalt)) { fs::remove_all(neu, ec); return "Das Paket ist beschädigt. Hetmann hat nichts verändert."; }
        fs::create_directories((neu / pfad(ziel)).parent_path(), ec);
        if (!schreibe(neu / pfad(ziel), inhalt)) { fs::remove_all(neu, ec); return schreibfehler(ordner); }
        tauschen.push_back(ziel);
    }
    if (!schreibe(neu / "STAND.txt", stand)) { fs::remove_all(neu, ec); return schreibfehler(ordner); }
    tauschen.push_back("STAND.txt");
    return setze_ein(ordner, tauschen) ? "" : schreibfehler(ordner);
}

static std::string tausche_starter(Zip &z) {
    std::string exe;
    for (auto &[name, e] : z.dateien) {
        static const std::regex darin(R"(([^/]+/)?Hetmann\.exe)");
        if (std::regex_match(name, darin) && !z.lies(name, exe)) return "Das Paket ist beschädigt.";
    }
    if (exe.compare(0, 2, "MZ") != 0) return "Im Paket fehlt Hetmann.exe.";
    const fs::path da = system_::programmdatei(), ordner = da.parent_path(), neu = ordner / "Hetmann_neu.tmp", alt = ordner / "Hetmann_vorher.exe";
    const std::string schreibfehler = "Neben Hetmann lässt sich nichts schreiben. Es ist alles beim Alten.\n" + text(ordner);
    std::error_code ec;
    if (!schreibe(neu, exe)) { fs::remove(neu, ec); return schreibfehler; }
    // Eine laufende EXE lässt sich unter Windows nicht überschreiben, aber umbenennen
    fs::remove(alt, ec);
    if (!verschiebe(da, alt)) { fs::remove(neu, ec); return schreibfehler; }
    if (!verschiebe(neu, da)) { verschiebe(alt, da); fs::remove(neu, ec); return schreibfehler; }
    return "";
}

std::string spiele_ein(const Update &u, const Orte &orte, const std::function<bool(int)> &weiter) {
    std::string roh;
    int zuletzt = -1;
    if (!system_::hole(u.adresse, roh, u.groesse, [&](size_t n) {
            const int p = (int)(n * 100 / u.groesse);
            return p == zuletzt || weiter(zuletzt = p);
        })) return "Das Herunterladen hat nicht geklappt. Bitte später noch einmal versuchen.";
    if (roh.size() != u.groesse || sha256(roh) != u.sha256) return "Die heruntergeladene Datei ist beschädigt. Hetmann hat nichts verändert.";
    Zip z(roh);
    if (!z.offen) return "Das Paket ist kein lesbares Zip. Hetmann hat nichts verändert.";
    return u.art == Update::Custom ? tausche_custom(z, orte.custom) : u.art == Update::MiauKuh ? tausche_miaukuh(z, orte.miaukuh, u.stand) : tausche_starter(z);
}
