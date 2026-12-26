#include "verlauf.h"
#include "json.hpp"
#include "update.h"
#include "verlauf_json.h"
#include <algorithm>
#include <future>
#include <regex>
#include <sstream>

using nlohmann::json;

static std::string wort(const json &j, const char *k) { auto i = j.find(k); return i != j.end() && i->is_string() ? i->get<std::string>() : ""; }

// "26.12.2026" als "20261226", damit es sich vergleichen lässt
static std::string sortierbar(const std::string &datum) {
    return datum.size() == 10 ? datum.substr(6) + datum.substr(3, 2) + datum.substr(0, 2) : "";
}

static std::vector<std::string> zeilen(const std::string &text) {
    std::vector<std::string> r;
    std::istringstream t(text);
    for (std::string z; std::getline(t, z);) {
        while (!z.empty() && isspace((unsigned char)z.back())) z.pop_back();
        if (z.rfind("• ", 0) == 0) z.replace(0, std::string("• ").size(), "- ");
        if (!z.empty()) r.push_back(z);
    }
    return r;
}

static std::vector<Aenderung> eigene(const json &liste) {
    std::vector<Aenderung> r;
    for (const json &e : liste) {
        Aenderung a{wort(e, "fassung"), wort(e, "marke"), wort(e, "datum"), wort(e, "titel"), {}};
        for (const json &z : e.at("neu")) a.zeilen.push_back("- " + z.get<std::string>());
        r.push_back(a);
    }
    return r;
}

// Veröffentlichungen, die es beim Bauen dieses Hetmann noch nicht gab
static void ergaenze(std::vector<Aenderung> &liste, const std::vector<Veroeffentlichung> &alle, bool custom) {
    std::vector<Aenderung> neu;
    for (const Veroeffentlichung &x : alle) {
        if (x.custom != custom || (custom ? x.fassung <= liste.front().marke : !neuer(x.fassung, liste.front().fassung))) continue;
        Aenderung a{x.fassung, "", x.datum, "", zeilen(x.text)};
        if (custom) {
            static const std::regex name(R"(Custom (\S+) vom .*)");
            std::smatch m;
            a.marke = x.fassung;
            a.fassung = std::regex_match(x.name, m, name) ? m.str(1) : "";
        }
        neu.push_back(a);
    }
    std::sort(neu.begin(), neu.end(), [&](auto &a, auto &b) { return custom ? a.marke > b.marke : neuer(a.fassung, b.fassung); });
    liste.insert(liste.begin(), neu.begin(), neu.end());
}

// MiauKuhs Liste zu einem Spiel, dieselbe wie hinter „Fanpatch“ im Starter von MiauKuh
static std::vector<Aenderung> lies_fanpatch(const std::string &roh) {
    std::vector<Aenderung> r;
    const json j = json::parse(roh, nullptr, false);
    if (!j.is_object() || !j.contains("versionen") || !j["versionen"].is_array()) return r;
    for (const json &e : j["versionen"]) {
        if (!e.is_object()) continue;
        std::string f = wort(e, "version");
        if (!f.empty() && f[0] == 'v') f.erase(0, 1);
        r.push_back({f, "", wort(e, "datum"), wort(e, "titel"), zeilen(wort(e, "text"))});
    }
    return r;
}

/* Was in keiner Fanpatch-Fassung steht, zum Beispiel neue Musikwege von Nativ, nennt MiauKuh nur in der AENDERUNGEN.md.
 * Von dort kommen die Punkte, die mit dem Namen des Spiels beginnen, und ganze Abschnitte, die nur dieses Spiel in der Überschrift haben.
 * Abschnitte zu einem Tag, den die Fanpatch-Liste schon kennt, zählen nicht. */
static void ergaenze_paket(std::vector<Aenderung> &liste, const std::string &spiel, const std::string &text) {
    static const std::map<std::string, std::string> NAMEN{{"schicksalsklinge", "Schicksalsklinge"}, {"sternenschweif", "Sternenschweif"}, {"riva", "Schatten über Riva"}};
    static const std::regex tag(R"(\d\d\.\d\d\.\d{4})"), stern(R"(\*\*|`)"), stand(R"(\d+ von \d+)"),
        anfang(R"(^- ((Die )?(Schicksalsklinge|Sternenschweif|Schatten über Riva)(, | und )?)+)"), nebenbei(R"(^- (Linux|Der Starter|Danke))");
    const auto n = NAMEN.find(spiel);
    if (n == NAMEN.end() || liste.empty()) return;
    std::set<std::string> bekannt;
    for (auto &a : liste) bekannt.insert(a.datum);

    Aenderung a;
    bool ganz = false;
    auto fertig = [&] { if (!a.zeilen.empty()) liste.push_back(a); a = {}; };
    for (std::string z : zeilen(text)) {
        std::smatch m;
        if (z.rfind("## ", 0) == 0) {
            fertig();
            const bool gut = std::regex_search(z, m, tag) && !bekannt.count(m.str());
            a.datum = gut ? m.str() : "";
            const bool fanpatch = z.find("Fanpatch v") != std::string::npos;
            ganz = !fanpatch && z.find(n->second) != std::string::npos;
            for (auto &[id, name] : NAMEN) if (id != spiel && z.find(name) != std::string::npos) ganz = false;
            const size_t p = z.find(" – ");
            if (ganz && p != std::string::npos) a.titel = z.substr(p + std::string(" – ").size());
            continue;
        }
        if (a.datum.empty() || z.rfind("- ", 0) != 0) continue;
        z = std::regex_replace(z, stern, "");
        if (std::regex_search(z, stand) || std::regex_search(z, nebenbei)) continue;
        if (ganz || (std::regex_search(z, m, anfang) && m.str().find(n->second) != std::string::npos)) a.zeilen.push_back(z);
    }
    fertig();
    std::stable_sort(liste.begin(), liste.end(), [](auto &x, auto &y) { return sortierbar(x.datum) > sortierbar(y.datum); });
}

Verlauf eigener_verlauf() {
    const json fest = json::parse(VERLAUF_JSON);
    return {eigene(fest.at("hetmann")), eigene(fest.at("custom")), {}};
}

bool lies_verlauf(const std::vector<std::string> &spiele, const std::vector<fs::path> &ordner, Verlauf &v) {
    // Nur zum Prüfen lässt sich eine andere Quelle angeben
    std::string netz = system_::umgebung("HETMANN_VERLAUF");
    if (netz.empty()) netz = "https://raw.githubusercontent.com/MeowMuhMuhCow/nordlandtrilogie/main/";
    auto hole = [&](const std::string &datei) {
        return std::async(std::launch::async, [adresse = netz + datei] {
            std::string roh;
            return system_::hole(adresse, roh, 8 << 20, {}) ? roh : "";
        });
    };
    std::vector<std::future<std::string>> listen;
    for (auto &s : spiele) listen.push_back(hole("Starter/fanpatch_" + s + ".json"));
    auto paket = hole("AENDERUNGEN.md");

    std::vector<Veroeffentlichung> alle;
    bool gut = veroeffentlichungen(alle);
    ergaenze(v.hetmann, alle, false);
    ergaenze(v.custom, alle, true);

    std::string aenderungen = paket.get();
    if (aenderungen.empty()) {
        gut = false;
        for (auto &o : ordner) if (aenderungen.empty()) aenderungen = lies(o / "AENDERUNGEN.md");
    }
    for (size_t i = 0; i < spiele.size(); ++i) {
        auto &liste = v.spiele[spiele[i]];
        liste = lies_fanpatch(listen[i].get());
        if (liste.empty()) {
            gut = false;
            for (auto &o : ordner) if (liste.empty()) liste = lies_fanpatch(lies(o / "_starter" / ("fanpatch_" + spiele[i] + ".json")));
        }
        ergaenze_paket(liste, spiele[i], aenderungen);
    }
    return gut;
}
