#include "modzip.h"
#include "miniz.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <regex>
#include <thread>

static const size_t GRENZE = 256 << 20;         // so groß wird keine Mod, eher ist das Zip eine Falle
static const size_t HOECHSTENS_DATEIEN = 10000;

static fs::path werkstatt(const Spiel &s) { return mods_ordner(s) / ".zip"; }

static std::vector<std::string> teile(const std::string &pfad) {
    std::vector<std::string> r(1);
    for (char c : pfad) if (c == '/') r.emplace_back(); else r.back() += c;
    return r;
}

static bool ist_utf8(const std::string &s) {
    int folgen = 0;
    for (unsigned char c : s) {
        if (folgen) { if ((c & 0xC0) != 0x80) return false; --folgen; }
        else if (c >= 0xF5 || (c >= 0x80 && c < 0xC2)) return false;
        else folgen = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : 0;
    }
    return !folgen;
}

// Nichts, was aus dem Mod-Ordner herausführt oder was Windows nicht als Dateinamen nimmt
static bool name_ok(const std::string &t) {
    static const std::regex geraet(R"((CON|PRN|AUX|NUL|COM\d|LPT\d)(\..*)?)");
    if (t.empty() || t.back() == '.' || t.back() == ' ' || std::regex_match(gross(t), geraet)) return false;
    return std::all_of(t.begin(), t.end(), [](unsigned char c) { return c >= 32 && !strchr("<>:\"|?*\\", c); });
}

static bool ist_beiwerk(const std::string &name) {      // was macOS und Windows von selbst dazulegen
    for (auto &t : teile(gross(name))) if (t == "__MACOSX" || t == ".DS_STORE" || t == "THUMBS.DB" || t == "DESKTOP.INI" || t.compare(0, 2, "._") == 0) return true;
    return false;
}

// Die id ist der Ordnername im Zip. Liegt mod.json ganz oben, muss der Name des Zips reichen: "tippfehler_1.1 (2).zip"
static std::string mache_id(std::string name, bool vom_zip) {
    static const std::regex anhang(R"( ?\(\d+\)$|[-_ ](main|master)$)", std::regex::icase), version(R"([-_ .]+(v\d+(\.\d+)*|\d+(\.\d+)+)$)", std::regex::icase);
    for (std::string vorher; vorher != name;) {
        vorher = name;
        name = std::regex_replace(name, anhang, "");
        if (vom_zip) name = std::regex_replace(name, version, "");
    }
    static const std::pair<const char *, const char *> umlaute[] = {{"ä", "ae"}, {"ö", "oe"}, {"ü", "ue"}, {"Ä", "ae"}, {"Ö", "oe"}, {"Ü", "ue"}, {"ß", "ss"}};
    for (auto &[von, nach] : umlaute) for (size_t i; (i = name.find(von)) != std::string::npos;) name.replace(i, strlen(von), nach);
    std::string id;
    for (unsigned char c : name) {
        if (c >= 'A' && c <= 'Z') c += 32;
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-') id += (char)c;
        else if (!id.empty() && id.back() != '_') id += '_';
    }
    id = id.substr(0, 40);
    while (!id.empty() && id.back() == '_') id.pop_back();
    return id.empty() ? "mod" : id;
}

static int vergleiche(const std::string &a, const std::string &b) {     // "1.10" ist neuer als "1.9"
    static const std::regex nummer(R"(\d+)");
    std::sregex_iterator i(a.begin(), a.end(), nummer), j(b.begin(), b.end(), nummer), ende;
    while (i != ende || j != ende) {
        const long x = i != ende ? strtol(i->str().c_str(), nullptr, 10) : 0, y = j != ende ? strtol(j->str().c_str(), nullptr, 10) : 0;
        if (x != y) return x < y ? -1 : 1;
        if (i != ende) ++i;
        if (j != ende) ++j;
    }
    return 0;
}

static std::map<std::string, std::string> lies_alles(const fs::path &ordner) {
    std::map<std::string, std::string> r;
    std::error_code ec;
    for (fs::recursive_directory_iterator i(ordner, ec), ende; !ec && i != ende; i.increment(ec))
        if (ist_datei(i->path())) {
            auto u = i->path().lexically_relative(ordner).generic_u8string();
            r[std::string(u.begin(), u.end())] = lies(i->path(), (size_t)-1);
        }
    return r;
}

static bool schreibe_unter(const fs::path &ordner, const std::string &name, const std::string &inhalt) {
    const fs::path ziel = ordner / pfad(name);
    std::error_code ec;
    fs::create_directories(ziel.parent_path(), ec);
    return schreibe(ziel, inhalt);
}

void schliesse_zip(const Spiel &s) {
    std::error_code ec;
    if (!s.custom.empty()) fs::remove_all(werkstatt(s), ec);
}

std::vector<ModImZip> oeffne_zip(const Spiel &s, const fs::path &zip, std::string &fehler) {
    schliesse_zip(s);
    std::error_code ec;
    const auto umfang = fs::file_size(zip, ec);
    if (ec) { fehler = "Die Datei lässt sich nicht öffnen."; return {}; }
    const std::string zu_gross = "Dieses Zip ist für eine Mod viel zu groß. Hetmann hat nichts entpackt.";
    if (umfang > GRENZE) { fehler = zu_gross; return {}; }
    const std::string roh = lies(zip, GRENZE);

    struct Archiv {
        mz_zip_archive a{};
        bool offen;
        Archiv(const std::string &r) : offen(mz_zip_reader_init_mem(&a, r.data(), r.size(), 0)) {}
        ~Archiv() { if (offen) mz_zip_reader_end(&a); }
    } z(roh);
    if (!z.offen) { fehler = "Das ist kein lesbares Zip. Vielleicht wurde es nicht vollständig heruntergeladen."; return {}; }

    struct Eintrag { mz_uint nr; std::string name; size_t groesse; };
    std::vector<Eintrag> alle;
    size_t zusammen = 0, tiefe = (size_t)-1;
    const mz_uint n = mz_zip_reader_get_num_files(&z.a);
    if (n > HOECHSTENS_DATEIEN) { fehler = zu_gross; return {}; }
    for (mz_uint i = 0; i < n; ++i) {
        mz_zip_archive_file_stat e;
        if (!mz_zip_reader_file_stat(&z.a, i, &e)) { fehler = "Das Zip ist beschädigt."; return {}; }
        std::string name = e.m_filename;
        std::replace(name.begin(), name.end(), '\\', '/');
        if (name.empty() || name.back() == '/' || ist_beiwerk(name)) continue;
        // Alte Packer schreiben Umlaute in der DOS-Zeichentabelle. Für eine Mod zählen nur Namen ohne sie.
        if (!ist_utf8(name)) for (char &c : name) if ((unsigned char)c >= 0x80) c = '_';
        if (e.m_is_encrypted) { fehler = "Das Zip ist mit einem Passwort geschützt."; return {}; }
        if (!e.m_is_supported) { fehler = "Das Zip ist auf eine Art gepackt, die Hetmann nicht kennt."; return {}; }
        if (e.m_uncomp_size > GRENZE || (zusammen += (size_t)e.m_uncomp_size) > GRENZE) { fehler = zu_gross; return {}; }
        const auto t = teile(name);
        if (gross(t.back()) == "MOD.JSON") tiefe = std::min(tiefe, t.size());
        alle.push_back({i, name, (size_t)e.m_uncomp_size});
    }
    if (tiefe == (size_t)-1) { fehler = "In diesem Zip fehlt die Datei mod.json. Hetmann hat nichts entpackt und nichts verändert."; return {}; }

    std::vector<ModImZip> r;
    std::set<std::string> ids;
    for (auto &kopf : alle) {
        auto t = teile(kopf.name);
        if (t.size() != tiefe || gross(t.back()) != "MOD.JSON") continue;
        const std::string davor = kopf.name.substr(0, kopf.name.size() - t.back().size());
        ModImZip m;
        m.mod.id = tiefe > 1 && mod_id_ok(t[tiefe - 2]) ? mache_id(t[tiefe - 2], false) : mache_id(tiefe > 1 ? t[tiefe - 2] : text(zip.stem()), tiefe == 1);
        for (const std::string id = m.mod.id; !ids.insert(m.mod.id).second;) m.mod.id = id.substr(0, 36) + "_" + std::to_string(ids.size());
        m.ordner = werkstatt(s) / pfad(m.mod.id);
        for (auto &e : alle) {
            if (e.name.compare(0, davor.size(), davor) != 0) continue;
            const std::string name = &e == &kopf ? "mod.json" : e.name.substr(davor.size());
            for (auto &x : teile(name)) if (!name_ok(x)) { fehler = "Das Zip enthält einen unzulässigen Dateinamen: " + e.name; schliesse_zip(s); return {}; }
            std::string inhalt(e.groesse, '\0');
            if (e.groesse && !mz_zip_reader_extract_to_mem(&z.a, e.nr, inhalt.data(), inhalt.size(), 0)) { fehler = "Das Zip ist beschädigt. Hetmann hat nichts installiert."; schliesse_zip(s); return {}; }
            if (!schreibe_unter(m.ordner, name, inhalt)) { fehler = "In den Mods-Ordner lässt sich nichts schreiben:\n" + text(mods_ordner(s)); schliesse_zip(s); return {}; }
        }
        if (!lies_mod(m.ordner, m.mod)) { fehler = "Die Datei mod.json lässt sich nicht lesen, oder der Name der Mod fehlt darin."; schliesse_zip(s); return {}; }

        // Dieselbe Mod kann im Zip in einem anders benannten Ordner stecken, etwa "tippfehler-1.1"
        if (!s.mods.count(m.mod.id))
            for (auto &[id, da] : s.mods) if (da.name == m.mod.name && da.autor == m.mod.autor && !ids.count(id)) { ids.insert(id); m.mod.id = id; break; }
        if (auto da = s.mods.find(m.mod.id); da != s.mods.end()) {
            const int v = vergleiche(m.mod.version, da->second.version);
            m.fall = v > 0 ? ModImZip::Neuer : v < 0 ? ModImZip::Aelter
                : lies_alles(m.ordner) == lies_alles(mods_ordner(s) / pfad(m.mod.id)) ? ModImZip::Gleich : ModImZip::Anders;
        }
        r.push_back(m);
    }
    return r;
}

bool tausche_mod(const Spiel &s, const std::string &id, const fs::path &neu, ModSicherung &alt, std::string &fehler) {
    const fs::path ziel = mods_ordner(s) / pfad(id);
    alt = {id, lies_alles(ziel)};
    std::error_code ec;
    if (fs::exists(ziel, ec) && !system_::in_papierkorb(ziel)) {
        fehler = "Der Ordner der Mod ließ sich nicht wegräumen. Vielleicht ist noch eine Datei daraus geöffnet.\n" + text(ziel);
        return false;
    }
    if (neu.empty()) return true;
    // Ein Virenscanner hält frisch entpackte Dateien manchmal kurz fest
    for (int versuch = 0; versuch < 20; ++versuch) {
        fs::rename(neu, ziel, ec);
        if (!ec) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    std::string egal;
    if (!alt.dateien.empty()) stelle_mod_her(s, alt, egal);
    fehler = "In den Mods-Ordner lässt sich nichts schreiben:\n" + text(mods_ordner(s));
    return false;
}

bool stelle_mod_her(const Spiel &s, const ModSicherung &alt, std::string &fehler) {
    ModSicherung egal;
    if (!tausche_mod(s, alt.id, {}, egal, fehler)) return false;
    for (auto &[name, inhalt] : alt.dateien)
        if (!schreibe_unter(mods_ordner(s) / pfad(alt.id), name, inhalt)) { fehler = "In den Mods-Ordner lässt sich nichts schreiben:\n" + text(mods_ordner(s)); return false; }
    return true;
}
