#include "kern.h"
#include "md5.h"
#include "json.hpp"
#include "spiele_json.h"
#include <algorithm>
#include <fstream>
#include <regex>
#include <sstream>

using json = nlohmann::ordered_json;

fs::path pfad(const std::string &s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string text(const fs::path &p) {
    auto u = p.u8string();
    return std::string(u.begin(), u.end());
}

// ---------------------------------------------------------------- Dateien

bool ist_datei(const fs::path &p) { std::error_code ec; return !p.empty() && fs::is_regular_file(p, ec); }
bool ist_ordner(const fs::path &p) { std::error_code ec; return !p.empty() && fs::is_directory(p, ec); }

std::string gross(std::string s) {
    for (char &c : s) if (c >= 'a' && c <= 'z') c -= 32;
    return s;
}

static std::vector<fs::path> inhalt(const fs::path &ordner) {
    std::vector<fs::path> r;
    std::error_code ec;
    for (fs::directory_iterator i(ordner, fs::directory_options::skip_permission_denied, ec), ende; !ec && i != ende; i.increment(ec)) r.push_back(i->path());
    std::sort(r.begin(), r.end());
    return r;
}

fs::path finde(const fs::path &ordner, const std::string &name) {
    if (ordner.empty() || name.empty()) return {};
    fs::path direkt = ordner / pfad(name);
    std::error_code ec;
    if (fs::exists(direkt, ec)) return direkt;
#ifndef _WIN32
    fs::path hier = ordner;
    for (auto &teil : pfad(name)) {
        fs::path treffer;
        for (auto &p : inhalt(hier)) if (gross(text(p.filename())) == gross(text(teil))) { treffer = p; break; }
        if (treffer.empty()) return {};
        hier = treffer;
    }
    return hier;
#endif
    return {};
}

bool beschreibbar(const fs::path &ordner) {
    fs::path probe = ordner / ".starter_schreibtest";
    bool ok = schreibe(probe, "x");
    std::error_code ec;
    fs::remove(probe, ec);
    return ok;
}

std::string lies(const fs::path &p, size_t hoechstens) {
    std::ifstream f(p, std::ios::binary);
    std::string r;
    char buf[65536];
    while (f && r.size() < hoechstens) {
        f.read(buf, std::min(sizeof buf, hoechstens - r.size()));
        r.append(buf, (size_t)f.gcount());
    }
    return r;
}

bool schreibe(const fs::path &p, const std::string &inhalt) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f << inhalt;
    f.close();
    return !f.fail();
}

static long groesse(const fs::path &p) {
    std::error_code ec;
    auto n = fs::file_size(p, ec);
    return ec ? -1 : (long)n;
}

static json lies_json(const fs::path &p) {
    std::string t = lies(p);
    if (t.compare(0, 3, "\xEF\xBB\xBF") == 0) t.erase(0, 3);
    return json::parse(t, nullptr, false);      // Fehler ergeben is_discarded()
}

static std::string wort(const json &j, const char *k, const std::string &sonst = "") {
    auto i = j.find(k);
    if (i == j.end()) return sonst;
    if (i->is_string()) return i->get<std::string>();
    return i->is_number_integer() ? std::to_string(i->get<long>()) : sonst;
}
static bool haken(const json &j, const char *k, bool sonst = false) {
    auto i = j.find(k);
    return i != j.end() && i->is_boolean() ? i->get<bool>() : sonst;
}
static long zahl(const json &j, const char *k) {
    auto i = j.find(k);
    return i != j.end() && i->is_number_integer() ? i->get<long>() : 0;
}
static std::vector<std::string> liste(const json &j, const char *k) {
    std::vector<std::string> r;
    if (auto i = j.find(k); i != j.end() && i->is_array()) for (auto &x : *i) if (x.is_string()) r.push_back(x.get<std::string>());
    return r;
}

// Relative Pfade gelten ab dem Ordner des Starters
static fs::path voll(const std::string &p) {
    if (p.empty()) return {};
    std::string t = p;
#ifndef _WIN32
    std::replace(t.begin(), t.end(), '\\', '/');
#endif
    std::error_code ec;
    fs::path r = fs::weakly_canonical(system_::programmordner() / pfad(t), ec);
    return ec ? pfad(t) : r;
}

// ---------------------------------------------------------------- Extras lesen

static bool lies_extra(const json &j, bool fest, Extra &x) {
    if (!j.is_object()) return false;
    x.id = wort(j, "id"); x.spiel = wort(j, "spiel"); x.name = wort(j, "name"); x.beschreibung = wort(j, "beschreibung");
    x.sektion = wort(j, "sektion");
    x.schalter = wort(j, "schalter"); x.standardpfad = wort(j, "standardpfad");
    if (auto a = j.find("arten"); a != j.end() && a->is_array()) {
        for (auto &o : *a) if (o.is_object() && !wort(o, "endung").empty()) x.arten.push_back({wort(o, "endung"), wort(o, "enthaelt")});
    } else if (!wort(j, "endung").empty()) x.arten.push_back({wort(j, "endung"), wort(j, "enthaelt")});
    x.hinweis = wort(j, "hinweis"); x.falsch = wort(j, "falsch");
    x.nicht_bei_original = haken(j, "nicht_bei_original");
    x.auch_dosbox = haken(j, "auch_dosbox");
    x.aendert_spielverlauf = haken(j, "aendert_spielverlauf");
    x.fest = fest;
    std::string art = wort(j, "art", "haken");
    if (art == "haken") x.art = Extra::Haken;
    else if (art == "auswahl") x.art = Extra::Auswahl;
    else if (art == "pfad") x.art = Extra::Pfad;
    else return false;
    if (auto w = j.find("werte"); w != j.end() && w->is_array())
        for (auto &e : *w) if (e.is_object()) x.werte.push_back({wort(e, "wert"), wort(e, "name"), wort(e, "braucht")});
    if (auto d = j.find("dateien"); d != j.end() && d->is_array())
        for (auto &e : *d) if (e.is_object()) x.dateien.push_back({wort(e, "name"), zahl(e, "groesse")});
    if (x.art == Extra::Auswahl && x.werte.empty()) return false;
    x.standard = wort(j, "standard", x.art == Extra::Haken ? "0" : x.art == Extra::Auswahl ? x.werte[0].wert : "");
    if (x.id.empty() || x.name.empty()) return false;
    for (unsigned char c : x.id) if (!isalnum(c) && c != '_') return false;
    for (unsigned char c : x.schalter) if (!isupper(c) && !isdigit(c) && c != '_') return false;
    // Der feste Anfang verhindert, dass eine extras.json andere Einstellungen überschreibt
    return x.schalter.size() > 4 && (fest || (x.schalter.size() > 10 && x.schalter.compare(0, 10, "DSA_EXTRA_") == 0));
}

static void lies_extras(Spiel &s) {
    s.extras.clear();
    fs::path datei = s.custom / "extras.json";
    if (s.custom.empty() || !ist_datei(datei)) datei.clear();
    if (!datei.empty()) {
        json j = lies_json(datei);
        if (j.is_object()) if (auto e = j.find("extras"); e != j.end() && e->is_array())
            for (auto &o : *e) {
                Extra x, d;
                if (!lies_extra(o, false, x) || x.spiel != s.id) continue;
                if (auto i = o.find("datei"); x.art == Extra::Haken && i != o.end() && i->is_object()) {
                    json w = *i;
                    w["id"] = x.datei = x.id + "_datei"; w["spiel"] = x.spiel; w["art"] = "pfad";
                    if (!lies_extra(w, false, d)) continue;
                    d.nicht_bei_original = x.nicht_bei_original;
                    d.gehoert_zu_haken = true;
                    s.extras.push_back(d);
                }
                s.extras.push_back(x);
            }
    }
    s.extras.insert(s.extras.end(), s.feste_extras.begin(), s.feste_extras.end());
}

const Extra *Spiel::extra(const std::string &id) const {
    for (auto &x : extras) if (x.id == id) return &x;
    return nullptr;
}

std::string extra_wert(const Spiel &s, const Extra &x) {
    auto i = s.wahl.extras.find(x.id);
    if (i == s.wahl.extras.end()) return x.standard;
    if (x.art == Extra::Haken) return i->second == "1" ? "1" : "0";
    if (x.art == Extra::Auswahl && std::none_of(x.werte.begin(), x.werte.end(), [&](auto &w) { return w.wert == i->second; })) {
        // Der Schieberegler darf bei Prozentwerten auch Zwischenstufen wählen
        bool prozent = x.id == "effekte_lautstaerke" && atoi(i->second.c_str()) >= 1 && atoi(i->second.c_str()) <= 100;
        return prozent ? i->second : x.standard;
    }
    return i->second;
}

void setze_extra(Spiel &s, const Extra &x, const std::string &wert) {
    if (wert == x.standard) s.wahl.extras.erase(x.id);
    else s.wahl.extras[x.id] = wert;
}

fs::path extra_pfad(const Spiel &s, const Extra &x) {
    std::string w = extra_wert(s, x);
    if (!w.empty()) return voll(w);
    return x.standardpfad.empty() || s.custom.empty() ? fs::path() : s.custom / pfad(x.standardpfad);
}

bool extra_gilt(const Spiel &s, const Extra &x) {
    if (x.nicht_bei_original && s.wahl.stufe == Original) return false;
    if (!x.fest) return s.custom_gilt() && s.koennen.extras.count(x.schalter);
    return s.wahl.art != Browser && (s.wahl.art != DOSBox || x.auch_dosbox);
}

// Steht der Text irgendwo in der Datei? Gemerkt, bis sie sich ändert.
static bool datei_enthaelt(const fs::path &p, const std::string &was) {
    struct Eintrag { fs::file_time_type zeit; bool ja; };
    static std::map<std::pair<fs::path, std::string>, Eintrag> gemerkt;
    std::error_code ec;
    auto zeit = fs::last_write_time(p, ec);
    auto i = gemerkt.find({p, was});
    if (i != gemerkt.end() && i->second.zeit == zeit) return i->second.ja;
    bool ja = lies(p, 64 << 20).find(was) != std::string::npos;
    gemerkt[{p, was}] = {zeit, ja};
    return ja;
}

bool extra_bereit(const Spiel &s, const Extra &x) {
    if (x.datei.empty()) return true;
    const Extra *d = s.extra(x.datei);
    return d && extra_pfad_ok(s, *d);
}

bool extra_an(const Spiel &s, const Extra &x) { return x.art == Extra::Haken && extra_wert(s, x) == "1" && extra_gilt(s, x) && extra_bereit(s, x); }

bool extra_pfad_ok(const Spiel &s, const Extra &x) {
    fs::path p = extra_pfad(s, x);
    if (!x.arten.empty()) {
        if (!ist_datei(p)) return false;
        const std::string e = gross(text(p.extension()));
        for (auto &a : x.arten) if (e == "." + gross(a.endung) && (a.enthaelt.empty() || datei_enthaelt(p, a.enthaelt))) return true;
        return false;
    }
    if (!ist_ordner(p)) return false;
    for (auto &d : x.dateien) {
        fs::path f = finde(p, d.name);
        if (!ist_datei(f) || (d.groesse > 0 && groesse(f) != d.groesse)) return false;
    }
    return true;
}

bool wert_verfuegbar(const Spiel &s, const Extra::Wert &w) {
    if (w.braucht.empty()) return true;
    const Extra *x = s.extra(w.braucht);
    return x && x->art == Extra::Pfad && extra_pfad_ok(s, *x);
}

// ---------------------------------------------------------------- Klang

bool hat_cd_musik(const Spiel &s) { return ist_datei(finde(s.daten, "MUSIC/Track02.OGG")); }

static const Extra::Wert *klang_eintrag(const Spiel &s, const std::string &musik) {
    if (const Extra *x = s.extra("klang")) for (auto &w : x->werte) if (w.wert == musik) return &w;
    return nullptr;
}

bool klang_vorhanden(const Spiel &s, const std::string &musik) {
    if (musik != "soundfont" && musik != "mt32") return true;
    return s.wahl.art != Nativ && s.koennen.klang.count(musik) && klang_eintrag(s, musik);
}

bool klang_bereit(const Spiel &s, const std::string &musik) {
    if (musik == "cd") return ist_datei(voll(s.wahl.cue)) || hat_cd_musik(s);
    if (musik == "soundfont" || musik == "mt32") {
        const Extra::Wert *w = klang_eintrag(s, musik);
        return w && klang_vorhanden(s, musik) && wert_verfuegbar(s, *w);
    }
    return true;
}

std::string klang(const Spiel &s) {
    if (!s.wahl.musik.empty() && klang_bereit(s, s.wahl.musik)) return s.wahl.musik;
    return s.wahl.musik.empty() && klang_bereit(s, "cd") ? "cd" : "windows";
}

// ---------------------------------------------------------------- Mods

fs::path mods_ordner(const Spiel &s) { return s.custom.empty() ? fs::path() : s.custom / "mods"; }

bool mod_id_ok(const std::string &id) {
    if (id.empty() || id.size() > 40) return false;
    return std::all_of(id.begin(), id.end(), [](unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; });
}

// Welche Regeln ein Skript ändert, steht in Aufrufen wie bei("abenteuerpunkte", ...)
static std::set<std::string> lua_regeln(const std::string &skript) {
    static const std::map<std::string, std::string> namen{
        {"abenteuerpunkte", "Abenteuerpunkte"}, {"held_schaden", "Schaden an Helden"}, {"gegner_schaden", "Schaden an Gegnern"},
        {"talentprobe", "Talentproben"}, {"eigenschaftsprobe", "Eigenschaftsproben"}, {"zauberprobe", "Zauberproben"}};
    static const std::regex aufruf(R"re((^|[^\w])bei\s*\(?\s*["'](\w+)["'])re");
    std::set<std::string> r;
    std::istringstream zeilen(skript);
    for (std::string z; std::getline(zeilen, z);) {
        z = z.substr(0, z.find("--"));
        for (std::sregex_iterator i(z.begin(), z.end(), aufruf), ende; i != ende; ++i)
            if (auto n = namen.find((*i)[2]); n != namen.end()) r.insert(n->second);
    }
    return r;
}

bool lies_mod(const fs::path &ordner, Mod &m) {
    json j = lies_json(ordner / "mod.json");
    if (!j.is_object()) return false;
    m.name = wort(j, "name"); m.version = wort(j, "version"); m.autor = wort(j, "autor"); m.beschreibung = wort(j, "beschreibung");
    m.braucht = liste(j, "braucht"); m.passt_nicht_zu = liste(j, "passt_nicht_zu"); m.braucht_extra = liste(j, "braucht_extra");
    if (auto s = j.find("schalter"); s != j.end() && s->is_object())
        for (auto &[k, v] : s->items()) {
            // Wie bei den Extras: eine Mod darf keine anderen Einstellungen überschreiben
            if (k.compare(0, 10, "DSA_EXTRA_") != 0 || k.find('=') != std::string::npos) continue;
            m.schalter[k] = v.is_string() ? v.get<std::string>() : v.dump();
            m.einzeln.insert(k);
        }
    if (m.name.empty()) return false;
    if (fs::path lua = ordner / "skript.lua"; ist_datei(lua)) { m.skript = true; m.regeln = lua_regeln(lies(lua)); }
    if (fs::path t = ordner / "aenderungen.txt"; ist_datei(t)) m.liste = t;
    for (auto &p : inhalt(ordner / "dateien")) if (ist_datei(p)) m.dateien.insert(gross(text(p.filename())));
    for (auto &p : inhalt(ordner / "texte")) {
        std::string name = gross(text(p.filename()));
        if (name.size() <= 4 || name.compare(name.size() - 4, 4, ".TXT") != 0) continue;
        name.erase(name.size() - 4);
        std::istringstream zeilen(lies(p));
        for (std::string z; std::getline(zeilen, z);) {
            char *rest = nullptr;
            long nr = strtol(z.c_str(), &rest, 10);
            if (rest == z.c_str()) continue;
            while (*rest == ' ') ++rest;
            if (*rest == '=') m.einzeln.insert(name + " Nr. " + std::to_string(nr));
        }
    }
    return true;
}

std::vector<Modliste> mods_je_sektion(const Wahl_ &w) {
    std::vector<Modliste> r;
    size_t i = 0;
    for (auto &x : w.sektionen) {
        const size_t n = std::min(x.anzahl, w.mods.size() - i);
        r.emplace_back(w.mods.begin() + i, w.mods.begin() + i + n);
        i += n;
    }
    r.emplace_back(w.mods.begin() + i, w.mods.end());
    return r;
}

void setze_mods(Wahl_ &w, const std::vector<Modliste> &je_sektion) {
    w.mods.clear();
    for (size_t i = 0; i < je_sektion.size(); ++i) {
        if (i < w.sektionen.size()) w.sektionen[i].anzahl = je_sektion[i].size();
        w.mods.insert(w.mods.end(), je_sektion[i].begin(), je_sektion[i].end());
    }
}

void nimm_profil(Wahl_ &w, size_t i) {
    w.profil = std::min(i, w.profile.size() - 1);
    for (auto &m : w.mods) m.second = w.profile[w.profil].an.count(m.first);
}

void schalte_mod(Wahl_ &w, const std::string &id, bool an) {
    auto &p = w.profile[w.profil].an;
    if (an) p.insert(id); else p.erase(id);
    nimm_profil(w, w.profil);
}

void neues_profil(Wahl_ &w) {
    Profil p = w.profile[w.profil];
    auto vergeben = [&] { return std::any_of(w.profile.begin(), w.profile.end(), [&](auto &x) { return x.name == p.name; }); };
    p.name = "Neues Profil";
    for (int i = 2; vergeben(); ++i) p.name = "Neues Profil " + std::to_string(i);
    w.profile.push_back(p);
    nimm_profil(w, w.profile.size() - 1);
}

void loesche_profil(Wahl_ &w, size_t i) {
    if (w.profile.size() < 2 || i >= w.profile.size()) return;
    w.profile.erase(w.profile.begin() + i);
    nimm_profil(w, w.profil > i ? w.profil - 1 : w.profil == i ? 0 : w.profil);
}

// Reihenfolge, Sektionen und Haken bleiben, neue Mods kommen ausgeschaltet ans Ende
static void lies_mods(Spiel &s) {
    s.mods.clear();
    for (auto &p : inhalt(mods_ordner(s))) {
        Mod m;
        m.id = text(p.filename());
        if (ist_ordner(p) && mod_id_ok(m.id) && lies_mod(p, m)) s.mods[m.id] = m;
    }
    auto alle = mods_je_sektion(s.wahl);
    std::set<std::string> schon;
    for (auto &teil : alle) {
        Modliste neu;
        for (auto &m : teil) if (s.mods.count(m.first) && schon.insert(m.first).second) neu.push_back(m);
        teil = neu;
    }
    for (auto &[id, m] : s.mods) if (schon.insert(id).second) alle.back().push_back({id, false});
    setze_mods(s.wahl, alle);
    nimm_profil(s.wahl, s.wahl.profil);
}

bool mod_gilt(const Spiel &s, const Mod &m) {
    if (!s.custom_gilt() || !s.koennen.mods) return false;
    // Ein Skript läuft nicht in Original. Bringt die Mod noch etwas anderes mit, gilt wenigstens das
    return !m.skript || s.koennen.lua || !m.dateien.empty() || !m.einzeln.empty();
}

bool mod_aendert_verlauf(const Spiel &s, const Mod &m) {
    if (m.skript) return true;
    for (auto &x : s.extras) if (auto i = m.schalter.find(x.schalter); x.aendert_spielverlauf && i != m.schalter.end() && i->second == "1") return true;
    return false;
}

bool mod_an(const Spiel &s, const std::string &id) {
    for (auto &m : s.wahl.mods) if (m.first == id) return m.second;
    return false;
}

static std::string mod_name(const Spiel &s, const std::string &id) {
    auto i = s.mods.find(id);
    return "»" + (i == s.mods.end() ? id : i->second.name) + "«";
}

static bool enthaelt(const std::vector<std::string> &v, const std::string &x) { return std::find(v.begin(), v.end(), x) != v.end(); }

// Was sie von anderen Mods verlangt
static bool mods_passen(const Spiel &s, const std::string &id, std::string &grund) {
    const Mod &m = s.mods.at(id);
    for (auto &b : m.braucht) if (!mod_an(s, b)) {
        grund = "Braucht " + mod_name(s, b) + (s.mods.count(b) ? ", die Mod ist aus" : ", die Mod fehlt");
        return false;
    }
    for (auto &[anderer, an] : s.wahl.mods) if (an && anderer != id && s.mods.count(anderer))
        if (enthaelt(m.passt_nicht_zu, anderer) || enthaelt(s.mods.at(anderer).passt_nicht_zu, id)) {
            grund = "Passt nicht zu " + mod_name(s, anderer);
            return false;
        }
    return true;
}

// Was sie von den Extras verlangt. einschalten: es fehlen nur Haken, und zwar diese
static bool extras_passen(const Spiel &s, const std::string &id, std::string &grund, std::vector<const Extra *> &einschalten) {
    einschalten.clear();
    for (auto &b : s.mods.at(id).braucht_extra) {
        const Extra *x = s.extra(b);
        if (x && extra_an(s, *x)) continue;
        std::string warum;
        if (!x || x->art != Extra::Haken || (!x->fest && !s.koennen.extras.count(x->schalter))) grund = "Braucht ein Extra, das diese Custom-Fassung nicht hat";
        else {
            if (!extra_gilt(s, *x)) warum = ", das gibt es hier nicht";
            else if (!extra_bereit(s, *x)) warum = ", dem fehlt noch eine Datei";
            grund = "Braucht das Extra „" + x->name + "“" + warum;
            if (warum.empty()) { einschalten.push_back(x); continue; }
        }
        einschalten.clear();
        return false;
    }
    return einschalten.empty();
}

bool mod_erlaubt(const Spiel &s, const std::string &id, std::string &grund) {
    std::vector<const Extra *> x;
    return mods_passen(s, id, grund) && extras_passen(s, id, grund, x);
}

std::vector<const Extra *> mod_extras_aus(const Spiel &s, const std::string &id) {
    std::string grund;
    std::vector<const Extra *> x;
    if (mods_passen(s, id, grund)) extras_passen(s, id, grund, x);
    return x;
}

std::vector<std::string> mods_reihenfolge(const Spiel &s) {
    std::vector<std::string> r;
    std::string grund;
    for (size_t i = s.wahl.mods.size(); i-- > 0;) {
        auto &[id, an] = s.wahl.mods[i];
        if (an && s.mods.count(id) && mod_gilt(s, s.mods.at(id)) && mod_erlaubt(s, id, grund)) r.push_back(id);
    }
    return r;
}

// Was die spätere Mod von der früheren überschreibt
static std::vector<std::string> ueberschneidung(const Mod &frueher, const Mod &spaeter) {
    std::vector<std::string> r;
    for (auto &d : frueher.dateien) if (spaeter.dateien.count(d)) r.push_back(d);
    for (auto &e : frueher.einzeln) if (spaeter.einzeln.count(e) || spaeter.dateien.count(e.substr(0, e.find(" Nr. ")))) r.push_back(e);
    return r;
}

static std::string kurzfassung(const std::vector<std::string> &v) {
    return v[0] + (v.size() > 1 ? " und " + std::to_string(v.size() - 1) + " weitere" : "");
}

std::string mod_konflikte(const Spiel &s, const std::string &id) {
    const Mod &m = s.mods.at(id);
    std::string r;
    for (auto &[anderer, an] : s.wahl.mods) {
        if (anderer == id || !s.mods.count(anderer)) continue;
        const Mod &n = s.mods.at(anderer);
        std::string was;
        if (enthaelt(m.passt_nicht_zu, anderer) || enthaelt(n.passt_nicht_zu, id)) was = "geht nicht zusammen";
        else {
            auto u = ueberschneidung(m, n);
            if (u.empty()) u = ueberschneidung(n, m);
            // Skripte zur selben Regel überstimmen sich nicht, sie rechnen nacheinander
            for (auto &g : m.regeln) if (u.empty() && n.regeln.count(g)) { was = g + ", beide zählen"; break; }
            if (u.empty() && was.empty()) continue;
            if (!u.empty()) was = kurzfassung(u);
        }
        r += (r.empty() ? "" : ", ") + mod_name(s, anderer) + " (" + was + ")";
    }
    return r;
}

std::string mod_status(const Spiel &s, const std::string &id, ModStand &stand) {
    std::string grund, gewinnt;
    stand = mod_extras_aus(s, id).empty() ? ModStand::Gesperrt : ModStand::ExtraAus;
    if (!mod_erlaubt(s, id, grund)) return grund;
    stand = ModStand::Ruhig;
    if (!mod_an(s, id)) return "";
    auto ids = mods_reihenfolge(s);
    size_t ich = std::find(ids.begin(), ids.end(), id) - ids.begin();
    for (size_t i = ids.size(); i-- > 0;) {
        if (i == ich) continue;
        const Mod &m = s.mods.at(id), &n = s.mods.at(ids[i]);
        auto u = i > ich ? ueberschneidung(m, n) : ueberschneidung(n, m);
        if (u.empty()) continue;
        if (i > ich) {
            stand = ModStand::Ueberstimmt;
            return mod_name(s, ids[i]) + " gewinnt bei " + kurzfassung(u);
        }
        if (gewinnt.empty()) gewinnt = "Gewinnt gegen " + mod_name(s, ids[i]);
    }
    return gewinnt;
}

// ---------------------------------------------------------------- Spiele suchen

static fs::path spieldatei(const fs::path &ordner, const std::string &name) {
    fs::path p = finde(ordner, name);
    if (p.empty()) p = finde(ordner, name.compare(0, 5, "DATA/") == 0 ? name.substr(5) : "DATA/" + name);
    return p;
}

enum class Fund { Nichts, Unvollstaendig, Falsch, Gut };

static Fund pruefe_ordner(const Spiel &s, const fs::path &ordner) {
    if (!ist_ordner(ordner)) return Fund::Nichts;
    size_t da = 0;
    for (auto &p : s.pflichtdateien) da += ist_datei(spieldatei(ordner, p));
    if (da == 0) return Fund::Nichts;
    if (da < s.pflichtdateien.size()) return Fund::Unvollstaendig;
    for (auto &[name, n] : s.groessen) if (groesse(spieldatei(ordner, name)) != n) return Fund::Falsch;
    fs::path exe = spieldatei(ordner, s.original_exe);
    if (groesse(exe) != s.original_groesse || md5(lies(exe)) != s.original_md5) return Fund::Falsch;
    return Fund::Gut;
}

static void sammle_ordner(const fs::path &p, int tiefe, std::vector<fs::path> &r) {
    r.push_back(p);
    if (tiefe > 0) for (auto &u : inhalt(p)) if (ist_ordner(u) && r.size() < 3000) sammle_ordner(u, tiefe - 1, r);
}

// "Fanpatch v1.5t" -> "1.5t"
static std::string nur_nummer(const std::string &v) {
    static const std::regex nummer(R"(\d+(\.\d+)+[a-z]?)");
    std::smatch m;
    return std::regex_search(v, m, nummer) ? m.str() : "";
}

// Die Produktversion aus der Versionsangabe einer Windows-EXE. Dort steht alles in UTF-16.
static std::string lies_produktversion(const std::string &exe) {
    auto breit = [](const char *t) { std::string r; for (; *t; ++t) { r += *t; r += '\0'; } return r + std::string(2, '\0'); };
    static const std::string anfang = breit("VS_VERSION_INFO"), feld = breit("ProductVersion");
    size_t a = exe.find(anfang);
    if (a == std::string::npos || (a = exe.find(feld, a)) == std::string::npos) return "";
    a += feld.size();
    std::string r;
    for (size_t i = a; i + 1 < exe.size() && i < a + 128; i += 2) {
        if (exe[i + 1] != 0) return "";
        if (exe[i]) r += exe[i];
        else if (!r.empty()) break;         // davor können Füllbytes stehen
    }
    return nur_nummer(r);
}

/* Sucht die Kennung in einer Spiel-EXE. Das Ergebnis bleibt gemerkt, bis sich die Datei ändert.
 * Unsere älteren EXEs haben noch keine Kennung, man erkennt sie an den Schaltern der Extras. */
static const Koennen &lies_exe(const fs::path &p) {
    struct Eintrag { fs::file_time_type zeit; Koennen k; };
    static std::map<fs::path, Eintrag> gemerkt;
    std::error_code ec;
    auto zeit = fs::last_write_time(p, ec);
    if (auto i = gemerkt.find(p); i != gemerkt.end() && i->second.zeit == zeit) return i->second.k;
    Koennen k;
    const std::string exe = lies(p, 64 << 20), marke = "DSA-KENNUNG:";
    k.eigene = exe.find("DSA_EXTRA_") != std::string::npos;
    k.produktversion = lies_produktversion(exe);
    if (size_t a = exe.find(marke + "{"); a != std::string::npos) {
        a += marke.size();
        json j = json::parse(exe.substr(a, std::min(exe.find('\0', a) - a, (size_t)4096)), nullptr, false);
        if (j.is_object()) {
            k.kennung = k.eigene = true;
            k.mods = (int)zahl(j, "mods");
            k.fassung = wort(j, "fanpatch");
            if (k.fassung.empty()) k.fassung = wort(j, "basis");
            k.lua = (int)zahl(j, "lua");
            for (auto &w : liste(j, "klang")) k.klang.insert(w);
            for (auto &w : liste(j, "extras")) k.extras.insert(w);
        }
    }
    return (gemerkt[p] = {zeit, k}).k;
}

// Der Ordner, falls dort MiauKuhs EXEs liegen oder, mit custom, unsere
static fs::path programm_in(const Spiel &s, const fs::path &ordner, bool custom, bool streng = false) {
    auto passt = [&](const fs::path &p) { return ist_datei(p) && (custom ? lies_exe(p).kennung : streng ? !lies_exe(p).eigene : !lies_exe(p).kennung); };
    for (auto &n : {s.exe[Alles], s.exe[Wichtig], s.exe[Original], s.exe_standard}) {
        if (passt(finde(ordner, n))) return ordner;
#ifndef _WIN32
        if (n.size() > 4 && passt(finde(ordner, n.substr(0, n.size() - 4)))) return ordner;
#endif
    }
    return {};
}

fs::path Spiel::exe_datei() const {
    std::vector<std::string> namen{exe[wahl.stufe]};
    if (wahl.stufe == Alles) namen.push_back(exe_standard);
    for (auto &n : namen) {
        fs::path p = finde(ordner(), n);
#ifndef _WIN32
        if (p.empty() && n.size() > 4) p = finde(ordner(), n.substr(0, n.size() - 4));
#endif
        if (ist_datei(p)) return p;
    }
    return {};
}

// Die Fassung des Pakets steht in der spiele.json von MiauKuhs Starter: "Fanpatch v1.5t"
static std::string lies_fassung(const Spiel &s, const fs::path &hier) {
    std::vector<fs::path> orte;
    fs::path p = s.programm;
    for (int i = 0; i < 3 && !p.empty(); ++i, p = p.parent_path()) orte.push_back(p);
    orte.push_back(hier);
    for (auto &o : orte) for (auto name : {"_starter/spiele.json", "spiele.json", "Starter/spiele.json"}) {
        json j = lies_json(o / name);
        if (!j.is_object() || !j.contains("spiele") || !j["spiele"].is_array()) continue;
        for (auto &e : j["spiele"]) if (e.is_object() && wort(e, "id") == s.id) {
            if (std::string v = nur_nummer(wort(e, "version")); !v.empty()) return v;
        }
    }
    return "";
}

void Kern::suchen(Spiel &s) {
    std::vector<fs::path> orte;
    if (!s.wahl.programmordner.empty()) orte.push_back(voll(s.wahl.programmordner));
    orte.push_back(paket() / s.paket / "Nativ");
    for (auto &o : s.programm_ordner) orte.push_back(voll(o));
    s.programm.clear();
    // Erst alles übergehen, was unsere Schalter enthält. Falls MiauKuh sie einmal übernimmt, zählt beim zweiten Mal nur noch die Kennung.
    for (bool streng : {true, false}) for (auto &o : orte) if (s.programm.empty()) s.programm = programm_in(s, o, false, streng);

    s.fassung = lies_fassung(s, voll("."));

    orte.clear();
    for (auto &o : {s.wahl.customordner, s.wahl.programmordner}) if (!o.empty()) orte.push_back(voll(o));
    for (auto &o : s.custom_ordner) orte.push_back(voll(o));
    s.custom.clear();
    if (s.hat_custom()) for (auto &o : orte) if (!(s.custom = programm_in(s, o, true)).empty()) break;

    s.daten.clear();
    s.falsche_fassung = false;
    auto probiere = [&](const fs::path &o) {
        for (auto &k : {o, o.parent_path()}) {
            Fund f = pruefe_ordner(s, k);
            if (f == Fund::Gut) { s.daten = k; return true; }
            if (f == Fund::Falsch) s.falsche_fassung = true;
        }
        return false;
    };
    // Ein von Hand gewählter Ordner gilt, auch wenn dort die falsche Fassung liegt
    bool fertig = !s.wahl.spielordner.empty() && (probiere(voll(s.wahl.spielordner)) || s.falsche_fassung);
    if (!fertig) {
        std::vector<fs::path> k{voll("Spieldaten/" + s.id), voll(".")};
        if (std::string u = system_::umgebung("SPIELPFAD"); !u.empty()) k.push_back(pfad(u));
        for (auto &o : system_::gog_ordner()) { k.push_back(o); k.push_back(o / "app"); }
        for (auto &o : s.spiel_ordner) k.push_back(pfad(o));
        for (auto &o : k) if (probiere(o)) break;
        if (!s.daten.empty()) s.falsche_fassung = false;
    }
    lies_extras(s);
    lies_mods(s);
    lies_koennen(s);
}

void Kern::nimm_paket() {
    for (Spiel &s : spiele) {
        // Custom wird auch im Ordner der Programme gesucht und soll dort nicht verloren gehen
        if (!s.wahl.programmordner.empty() && !s.custom.empty() && s.wahl.customordner.empty()) s.wahl.customordner = text(s.custom);
        s.wahl.programmordner.clear();
        suchen(s);
    }
    speichern();
}

void Kern::lies_koennen(Spiel &s) {
    s.koennen = {};
    s.fassung_nativ = s.fassung;
    const Startart art = s.wahl.art;
    if (!s.programm.empty()) {
        s.wahl.art = Nativ;
        fs::path exe = s.exe_datei();
        if (!exe.empty()) if (std::string v = lies_exe(exe).produktversion; !v.empty()) s.fassung_nativ = v;
    }
    if (!s.custom.empty()) {
        s.wahl.art = Custom;
        fs::path exe = s.exe_datei();
        if (!exe.empty()) s.koennen = lies_exe(exe);
    }
    s.wahl.art = art;
}

std::string Kern::spielordner_gewaehlt(const fs::path &ordner, int fuer) {
    std::vector<fs::path> orte;
    sammle_ordner(ordner, 3, orte);
    orte.push_back(ordner.parent_path());
    Fund bester = Fund::Nichts;
    bool gefunden = false;
    for (size_t i = 0; i < spiele.size(); ++i) {
        Spiel &s = spiele[i];
        // Andere Teile werden nur mitgenommen, wenn sie noch fehlen
        if ((int)i != fuer && !s.daten.empty()) continue;
        for (auto &o : orte) {
            Fund f = pruefe_ordner(s, o);
            if ((int)i == fuer) bester = std::max(bester, f);
            if (f != Fund::Gut) continue;
            s.wahl.spielordner = text(o);
            suchen(s);
            gefunden |= (int)i == fuer;
            break;
        }
    }
    if (gefunden) return "";
    const std::string &name = spiele[fuer].name;
    if (bester == Fund::Falsch) return "Das ist eine andere Fassung von „" + name + "“. Nötig ist die deutsche Fassung von GOG.";
    if (bester == Fund::Unvollstaendig) return "In diesem Ordner fehlen Dateien von „" + name + "“. Nötig ist der ganze Ordner der deutschen GOG-Fassung.";
    return "In diesem Ordner liegt „" + name + "“ nicht. Nötig ist der Ordner der deutschen GOG-Fassung.";
}

std::string Kern::programm_gewaehlt(const fs::path &ordner, Spiel &s) {
    std::vector<fs::path> orte;
    sammle_ordner(ordner, 3, orte);
    const bool custom = s.wahl.art == Custom;
    for (auto &o : orte) if (!programm_in(s, o, custom).empty()) {
        (custom ? s.wahl.customordner : s.wahl.programmordner) = text(o);
        suchen(s);
        return "";
    }
    for (auto &o : orte) if (ist_datei(finde(o, s.exe[Alles])))
        return custom ? "Dort liegt eine andere Fassung. Für „Custom“ braucht es die Custom-EXEs." : "Dort liegt eine Custom-Fassung. „Nativ“ startet nur die EXEs von MiauKuh.";
    return "In diesem Ordner liegt keine " + s.exe[Alles] + ".";
}

// ---------------------------------------------------------------- Einstellungen

static const char *STUFEN[] = {"original", "wichtig", "alles"};
static const char *ARTEN[] = {"nativ", "custom", "dosbox", "browser", "remaster"};
static const char *DESIGNS[] = {"gemaelde", "tafeln", "heldenbrief"};

template <size_t N> static int stelle(const char *(&namen)[N], const std::string &s, int sonst) {
    for (size_t i = 0; i < N; ++i) if (s == namen[i]) return (int)i;
    return sonst;
}

static const std::set<std::string> FENSTER{"vollbild", "2", "3", "4", "5"}, SKALIERUNG{"fuellend", "ganzzahlig"},
    MUSIK{"aus", "adlib", "windows", "cd", "soundfont", "mt32"};

static std::string aus(const std::set<std::string> &erlaubt, const std::string &w, const std::string &sonst) { return erlaubt.count(w) ? w : sonst; }

void Kern::laden() {
    json k = json::parse(SPIELE_JSON, nullptr, false);
    spiele.clear();
    for (auto &j : k["spiele"]) {
        Spiel s;
        s.id = wort(j, "id"); s.name = wort(j, "name"); s.kurz = wort(j, "kurz"); s.jahr = wort(j, "jahr"); s.teil = (int)zahl(j, "teil");
        for (int i = 0; i < 3; ++i) s.exe[i] = wort(j["exe"], STUFEN[i]);
        s.exe_standard = wort(j["exe"], "standard");
        s.programm_ordner = liste(j, "programm_ordner"); s.custom_ordner = liste(j, "custom_ordner"); s.spiel_ordner = liste(j, "spiel_ordner"); s.dos_ordner = liste(j, "dos_ordner");
        s.paket = wort(j, "paket");
        s.pflichtdateien = liste(j, "pflichtdateien");
        s.original_exe = wort(j, "original_exe"); s.original_md5 = wort(j, "original_md5"); s.original_groesse = zahl(j, "original_groesse");
        if (auto g = j.find("groessen"); g != j.end()) for (auto &[n, v] : g->items()) s.groessen[n] = v.get<long>();
        s.dos_name = wort(j, "dos_name"); s.browser = wort(j, "browser"); s.probenlog_skript = wort(j, "probenlog_skript");
        if (auto e = j.find("extras"); e != j.end()) for (auto &o : *e) { Extra x; if (lies_extra(o, true, x)) s.feste_extras.push_back(x); }
        spiele.push_back(s);
    }

    fs::path neben = system_::programmordner() / "starter.json", eigen = system_::einstellungsordner() / "starter.json";
    datei_ = ist_datei(neben) || beschreibbar(system_::programmordner()) ? neben : eigen;
    einst.ordner = datei_.parent_path();
    if (!ist_datei(datei_)) uebernehmen(system_::programmordner() / "einstellungen.ini");

    json j = lies_json(datei_);
    if (j.is_object()) {
        einst.design = stelle(DESIGNS, wort(j, "aussehen"), 2);
        einst.beim_oeffnen = wort(j, "beim_oeffnen", "zuletzt");
        einst.zuletzt = wort(j, "zuletzt");
        einst.schliessen = haken(j, "nach_dem_start_schliessen");
        einst.updates = haken(j, "nach_updates_suchen", true);
        einst.getrennt = wort(j, "spielstaende") == "getrennt";
        // Bis 0.2.3 war 0 der Standard und hieß Automatisch. Das hat kaum jemand bewusst gewählt, deshalb gelten jetzt 100 %.
        const int g = (int)zahl(j, "groesse");
        einst.groesse = wort(j, "groesse") == "automatisch" ? 0 : g ? std::clamp(g, 50, 200) : 100;
        einst.breite = (int)zahl(j, "breite"); einst.hoehe = (int)zahl(j, "hoehe");
        auto alle = j.find("spiele");
        for (Spiel &s : spiele) {
            if (alle == j.end() || !alle->is_object() || !alle->contains(s.id) || !(*alle)[s.id].is_object()) continue;
            const json &w = (*alle)[s.id];
            s.wahl.stufe = (Stufe)stelle(STUFEN, wort(w, "stufe"), Alles);
            s.wahl.art = (Startart)stelle(ARTEN, wort(w, "startart"), Nativ);
            s.wahl.fenster = aus(FENSTER, wort(w, "fenster"), "vollbild");
            s.wahl.skalierung = aus(SKALIERUNG, wort(w, "skalierung"), "fuellend");
            s.wahl.musik = aus(MUSIK, wort(w, "musik"), "");
            s.wahl.cue = wort(w, "cue");
            s.wahl.intro = haken(w, "intro", true);
            s.wahl.probenlog = haken(w, "probenlog");
            s.wahl.spielordner = wort(w, "spielordner");
            s.wahl.programmordner = wort(w, "programmordner");
            s.wahl.customordner = wort(w, "customordner");
            for (auto &m : liste(w, "gesichert")) s.wahl.gesichert.insert(m);
            if (s.wahl.art == Custom && !s.hat_custom()) s.wahl.art = Nativ;
            if (auto x = w.find("extras"); x != w.end() && x->is_object()) for (auto &[n, v] : x->items()) if (v.is_string()) s.wahl.extras[n] = v.get<std::string>();
            for (auto &n : liste(w, "extras_zu")) s.wahl.extras_zu.insert(n);
            if (auto m = w.find("mods"); m != w.end() && m->is_array())
                for (auto &e : *m) if (e.is_object() && mod_id_ok(wort(e, "id"))) s.wahl.mods.push_back({wort(e, "id"), haken(e, "an")});
            if (auto x = w.find("sektionen"); x != w.end() && x->is_array())
                for (auto &e : *x) if (e.is_object()) s.wahl.sektionen.push_back({wort(e, "name", "Sektion"), haken(e, "zu"), (size_t)std::max(0L, zahl(e, "anzahl"))});
            if (auto x = w.find("profile"); x != w.end() && x->is_array())
                for (auto &e : *x) if (e.is_object()) {
                    auto an = liste(e, "an");
                    s.wahl.profile.push_back({wort(e, "name", "Profil"), {an.begin(), an.end()}});
                }
            s.wahl.profil = (size_t)std::max(0L, zahl(w, "profil"));
        }
    }
    for (Spiel &s : spiele) {
        // Bis 0.2.4 gab es keine Profile, dann werden die Haken von damals zum ersten
        if (Wahl_ &w = s.wahl; w.profile.empty()) {
            w.profile.push_back({"Standard", {}});
            for (auto &[id, an] : w.mods) if (an) w.profile[0].an.insert(id);
        }
        suchen(s);
    }
}

void Kern::speichern() {
    json j;
    j["aussehen"] = DESIGNS[einst.design];
    j["beim_oeffnen"] = einst.beim_oeffnen;
    j["zuletzt"] = einst.zuletzt;
    j["nach_dem_start_schliessen"] = einst.schliessen;
    j["nach_updates_suchen"] = einst.updates;
    j["spielstaende"] = einst.getrennt ? "getrennt" : "gemeinsam";
    if (einst.groesse) j["groesse"] = einst.groesse; else j["groesse"] = "automatisch";
    j["breite"] = einst.breite; j["hoehe"] = einst.hoehe;
    for (const Spiel &s : spiele) {
        json w;
        w["stufe"] = STUFEN[s.wahl.stufe]; w["startart"] = ARTEN[s.wahl.art];
        w["fenster"] = s.wahl.fenster; w["skalierung"] = s.wahl.skalierung;
        w["musik"] = s.wahl.musik; w["cue"] = s.wahl.cue;
        w["intro"] = s.wahl.intro; w["probenlog"] = s.wahl.probenlog;
        w["spielordner"] = s.wahl.spielordner; w["programmordner"] = s.wahl.programmordner; w["customordner"] = s.wahl.customordner;
        w["gesichert"] = s.wahl.gesichert;
        w["extras"] = json::object();
        for (auto &[n, v] : s.wahl.extras) w["extras"][n] = v;
        w["extras_zu"] = s.wahl.extras_zu;
        w["mods"] = json::array();
        for (auto &[id, an] : s.wahl.mods) w["mods"].push_back({{"id", id}, {"an", an}});
        w["sektionen"] = json::array();
        for (auto &x : s.wahl.sektionen) w["sektionen"].push_back({{"name", x.name}, {"zu", x.zu}, {"anzahl", x.anzahl}});
        w["profile"] = json::array();
        for (auto &p : s.wahl.profile) w["profile"].push_back({{"name", p.name}, {"an", p.an}});
        w["profil"] = s.wahl.profil;
        j["spiele"][s.id] = w;
    }
    std::error_code ec;
    fs::create_directories(datei_.parent_path(), ec);
    // Erst daneben schreiben, dann tauschen: bei einem Absturz bleibt die alte Datei heil
    fs::path neu = datei_;
    neu += ".neu";
    if (schreibe(neu, j.dump(2, ' ', false, json::error_handler_t::replace) + "\n")) fs::rename(neu, datei_, ec);
}

void Kern::uebernehmen(const fs::path &ini) {
    std::istringstream zeilen(lies(ini));
    auto saeubern = [](std::string s) {
        size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    };
    Spiel *s = nullptr;
    std::string musik, synth;
    for (std::string z; std::getline(zeilen, z);) {
        z = saeubern(z);
        if (z.size() > 2 && z.front() == '[' && z.back() == ']') {
            s = nullptr;
            for (Spiel &x : spiele) if (x.id == z.substr(1, z.size() - 2)) s = &x;
            continue;
        }
        size_t g = z.find('=');
        if (g == std::string::npos || z[0] == ';' || z[0] == '#') continue;
        std::string k = saeubern(z.substr(0, g)), v = saeubern(z.substr(g + 1));
        if (!s) { if (k == "letztes_spiel") einst.zuletzt = v; continue; }
        Wahl_ &w = s->wahl;
        if (k == "stufe") w.stufe = (Stufe)stelle(STUFEN, v, Alles);
        else if (k == "fenster") w.fenster = aus(FENSTER, v, "vollbild");
        else if (k == "skalierung") w.skalierung = aus(SKALIERUNG, v, "fuellend");
        else if (k == "probenlog") w.probenlog = v == "1";
        else if (k == "intro") w.intro = v != "0";
        else if (k == "spielpfad" && v != "-") w.spielordner = v;
        else if (k == "port_ordner") w.programmordner = v;
        else if (s->teil == 1 && k == "cue") w.cue = v;
        else if (s->teil == 1 && k == "musik") musik = v;
        else if (s->teil == 1 && (k == "wsad" || k == "drehen") && v == "0") w.extras[k] = "0";
        else if (k == "extra_klang") synth = v;
        else if (k.compare(0, 6, "extra_") == 0 && !v.empty()) w.extras[k.substr(6)] = v;
        else if (s->teil == 1 && k == "mods") {
            std::istringstream teile(v);
            for (std::string t; std::getline(teile, t, ';');) if (t.size() > 1 && mod_id_ok(t.substr(1))) w.mods.push_back({t.substr(1), t[0] == '+'});
        }
    }
    if (!spiele.empty() && !musik.empty())
        spiele[0].wahl.musik = musik == "off" ? "aus" : musik == "cd" ? "cd" : synth == "soundfont" || synth == "mt32" ? synth : "windows";
}
