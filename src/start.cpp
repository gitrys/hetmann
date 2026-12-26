#include "start.h"
#include <algorithm>
#include <cstring>
#include <ctime>
#include <sstream>

using system_::Auftrag;

static void ordner_anlegen(const fs::path &p) { std::error_code ec; fs::create_directories(p, ec); }

static bool kopiere(const fs::path &von, const fs::path &nach, bool ueberschreiben = true) {
    std::error_code ec;
    if (!ist_datei(von) || (!ueberschreiben && ist_datei(nach))) return false;
    ordner_anlegen(nach.parent_path());
    if (ist_datei(nach)) fs::permissions(nach, fs::perms::owner_write, fs::perm_options::add, ec);
    bool ok = fs::copy_file(von, nach, fs::copy_options::overwrite_existing, ec) && !ec;
    fs::permissions(nach, fs::perms::owner_write, fs::perm_options::add, ec);
    return ok;
}

static bool gleich(const fs::path &a, const fs::path &b) { std::error_code ec; return fs::equivalent(a, b, ec) && !ec; }
static std::string endung(const fs::path &p) { return gross(text(p.extension())); }

static const char *stufe_ordner(Stufe s) { return s == Original ? "Original" : s == Wichtig ? "Fix_Wichtig" : "Fix_Alles"; }

// Vorhandene Spielstände in einen neuen Speicherordner mitnehmen, dort liegende bleiben unberührt
static void spielstaende_mitnehmen(const Spiel &s, const fs::path &nach) {
    if (gleich(s.daten, nach)) return;
    static const std::set<std::string> namen{"GAMES.NAM", "HIMMEL.AN", "APFREI.AN", "SCHWEIF.CFG", "SONDS.CFG", "CHARS1.DAT", "EMPTY", "LASTGAME"};
    for (std::string unter : {"", "GAMES"}) {
        fs::path von = unter.empty() ? s.daten : finde(s.daten, unter);
        std::error_code ec;
        for (fs::directory_iterator i(von, ec), ende; !ec && i != ende; i.increment(ec)) {
            std::string e = endung(i->path());
            if (e == ".GAM" || e == ".CHR" || namen.count(gross(text(i->path().filename())))) kopiere(i->path(), nach / unter / i->path().filename(), false);
        }
    }
}

fs::path probenlog_skript(const Spiel &s) {
    // Liegt es nicht bei Custom, tut es auch das von MiauKuh
    for (auto &o : {s.ordner(), s.ordner().parent_path(), s.programm, s.programm.parent_path(), system_::programmordner()})
        if (fs::path p = finde(o, s.probenlog_skript); ist_datei(p)) return p;
    return {};
}

// Das letzte Probenlog aufheben, auf Wunsch ein neues beginnen und das Fenster dazu öffnen
static void probenlog(const Spiel &s, const fs::path &speicher) {
    fs::path csv = speicher / "PROBEN.CSV";
    std::error_code ec;
    if (ist_datei(csv)) {
        if (fs::file_size(csv, ec) > 0) {
            char zeit[32];
            time_t t = time(nullptr);
            strftime(zeit, sizeof zeit, "%Y-%m-%d_%H-%M-%S", localtime(&t));
            kopiere(csv, speicher / "Probenlogs" / (std::string("PROBEN_") + stufe_ordner(s.wahl.stufe) + "_" + zeit + ".CSV"));
        }
        fs::remove(csv, ec);
    }
    if (!s.wahl.probenlog || s.wahl.stufe == Original) return;
    schreibe(csv, "");
    const fs::path skript = probenlog_skript(s);
    if (skript.empty()) return;
    Auftrag a;
    a.programm = "powershell.exe";
    a.argumente = {"-NoProfile", "-ExecutionPolicy", "Bypass", "-File", text(skript), "-Datei", text(csv)};
    a.fenster = Auftrag::EigeneKonsole;
    system_::starten(a);
}

static bool ist_spielstand(const fs::path &p) {      // .MOD: was sich Lua-Skripte zu einem Spielstand merken, .JRN: das Journal
    const std::string e = endung(p);
    return e == ".GAM" || e == ".NAM" || e == ".CHR" || e == ".MOD" || e == ".JRN";
}

// Teil 1 speichert neben der starter.json, denn nativ 1.6 nimmt den Spielordner nicht mehr an
static fs::path eigener_ordner(const Spiel &s, const Einstellungen &e) {
    return e.ordner / "Spielstaende" / (!e.getrennt ? "Gemeinsam" : s.wahl.art == Custom ? "Custom" : "Nativ");
}

/* Einen neuen Ordner einmal mit den bisherigen Spielständen füllen. Die GAMES.NAM kommt zuletzt und heißt: fertig.
 * Danach geht jeder Ordner seinen eigenen Weg, beim Umschalten wird nichts zusammengeführt und nichts überschrieben. */
static bool erstmals_fuellen(const Spiel &s, const Einstellungen &e, const fs::path &nach) {
    if (!finde(nach, "GAMES.NAM").empty()) return true;
    const fs::path alle = e.ordner / "Spielstaende";
    fs::path von;
    if (e.getrennt && !finde(alle / "Gemeinsam", "GAMES.NAM").empty()) von = alle / "Gemeinsam";
    else {
        // Der Ordner, in dem zuletzt gespeichert wurde. Nativ 1.6 legt ohne Hetmann einen neben seiner EXE an.
        fs::file_time_type neuste = fs::file_time_type::min();
        std::vector<fs::path> orte{s.daten};
        for (auto &o : {s.programm, s.custom}) if (!o.empty()) orte.push_back(o / "Spielstaende");
        if (!e.getrennt) { orte.push_back(alle / "Nativ"); orte.push_back(alle / "Custom"); }
        for (auto &o : orte) {
            std::error_code ec;
            if (finde(o, "GAMES.NAM").empty()) continue;
            for (fs::directory_iterator i(o, ec), ende; !ec && i != ende; i.increment(ec)) {
                if (endung(i->path()) != ".GAM") continue;
                std::error_code ez;
                auto t = fs::last_write_time(i->path(), ez);
                if (!ez && (von.empty() || t > neuste)) { neuste = t; von = o; }
            }
        }
        if (von.empty()) von = s.daten;
    }
    fs::path zuletzt;
    for (std::string unter : {"Weitere_Spielstaende", ""}) {
        std::error_code ec;
        const fs::path o = unter.empty() ? von : von / unter;
        if (!ist_ordner(o)) continue;
        fs::directory_iterator i(o, ec), ende;
        for (; !ec && i != ende; i.increment(ec)) {
            const fs::path name = i->path().filename(), ziel = nach / unter / name;
            const std::string n = gross(text(name));
            if (!ist_spielstand(name) && n != "HIMMEL.AN" && n != "APFREI.AN") continue;
            if (unter.empty() && n == "GAMES.NAM") { zuletzt = i->path(); continue; }
            if (ist_datei(i->path()) && !ist_datei(ziel) && !kopiere(i->path(), ziel)) return false;
        }
        if (ec) return false;
    }
    return zuletzt.empty() || kopiere(zuletzt, nach / "GAMES.NAM");
}

static fs::path speicherordner(const Spiel &s, const Einstellungen &e) {
    fs::path p = s.daten;
    if (std::string v = system_::umgebung("DSA_SAVE_DIR"); !v.empty()) p = pfad(v);
    else if (s.teil == 1) p = eigener_ordner(s, e);
    else if (!beschreibbar(p)) p = (beschreibbar(s.ordner()) ? s.ordner() : system_::einstellungsordner() / s.id) / "Spielstaende";
    ordner_anlegen(p / "TEMP");
    if (s.teil >= 2) { ordner_anlegen(p / "GAMES"); ordner_anlegen(p / "CTEMP"); }
    return p;
}

/* Was eine Mod mit eigenen Regeln bewirkt, bleibt im Spielstand. Vor dem ersten Start mit einer solchen Mod
 * kommen deshalb alle Spielstände nach Spielstand_Sicherungen/<Zeit>. false = das hat nicht geklappt. */
static bool sichere_spielstaende(const Spiel &s, const fs::path &speicher, std::set<std::string> &gesichert) {
    for (auto &id : mods_reihenfolge(s)) if (mod_aendert_verlauf(s, s.mods.at(id)) && !s.wahl.gesichert.count(id)) gesichert.insert(id);
    for (const Extra &x : s.extras)
        if (x.aendert_spielverlauf && extra_an(s, x) && !s.wahl.gesichert.count("extra:" + x.id)) gesichert.insert("extra:" + x.id);
    if (gesichert.empty()) return true;
    char zeit[32];
    time_t t = time(nullptr);
    strftime(zeit, sizeof zeit, "%Y-%m-%d_%H-%M-%S", localtime(&t));
    const fs::path ziel = speicher / "Spielstand_Sicherungen" / zeit;
    for (std::string unter : {"", "Weitere_Spielstaende"}) {
        fs::path von = unter.empty() ? speicher : speicher / unter;
        std::error_code ec;
        if (!ist_ordner(von)) continue;
        fs::directory_iterator i(von, ec), ende;
        for (; !ec && i != ende; i.increment(ec)) {
            if (!ist_spielstand(i->path())) continue;
            if (!kopiere(i->path(), ziel / unter / i->path().filename())) return false;
        }
        if (ec) return false;
    }
    return true;
}

static Startergebnis starte_nativ(const Spiel &s, const Einstellungen &einst) {
    Startergebnis r;
    const Wahl_ &w = s.wahl;
    fs::path exe = s.exe_datei();
    if (exe.empty()) return {"„" + s.exe[w.stufe] + "“ fehlt.", {}, {}, {}};
    fs::path speicher = speicherordner(s, einst);
    if (gleich(speicher, eigener_ordner(s, einst)) && !erstmals_fuellen(s, einst, speicher))
        return {"Die Spielstände ließen sich nicht nach „" + text(speicher) + "“ kopieren. Ist dort noch Platz und darf Hetmann dort schreiben?", {}, {}, {}};
    spielstaende_mitnehmen(s, speicher);

    if (!sichere_spielstaende(s, speicher, r.gesichert))
        return {"Die Spielstände ließen sich nicht sichern. Das ist vor dem ersten Start mit Mods oder Extras nötig, die den Spielverlauf ändern.", {}, {}, {}};

    r.absturz = {s.ordner() / "absturz.log", speicher / "absturz.log"};
    std::error_code ec;
    for (auto &p : r.absturz) fs::remove(p, ec);
    probenlog(s, speicher);

    bool voll = w.fenster == "vollbild";
    Auftrag a;
    a.programm = exe;
    a.arbeitsordner = s.teil == 3 ? s.ordner() : speicher;
    a.umgebung = {
        {"DSA_GAMEDIR", text(s.daten)}, {"DSA_GAME_DIR", text(s.daten)}, {"SPIELPFAD", text(s.daten)}, {"DSA_SAVE_DIR", text(speicher)},
        {"DSA_INTRO", w.intro ? "1" : "0"}, {"RIVA_SKIP_INTRO", w.intro ? "0" : "1"},
        {"DSA_FENSTER", w.fenster}, {"DSA_SKALIERUNG", w.skalierung}, {"DSA_FULLSCREEN", voll ? "1" : "0"},
        {"PROBENLOG", w.probenlog && w.stufe != Original ? "1" : "0"}};
    for (const Extra &x : s.extras) {
        if (!x.fest && !extra_gilt(s, x)) continue;     // MiauKuhs EXEs bekommen nichts von unseren Extras zu sehen
        if (x.gehoert_zu_haken) continue;               // kommt mit seinem Haken
        if (!x.datei.empty()) {
            if (!extra_an(s, x)) continue;
            const Extra &d = *s.extra(x.datei);
            a.umgebung[d.schalter] = text(extra_pfad(s, d));
        }
        std::string v = extra_wert(s, x);
        if (x.art == Extra::Pfad && !v.empty()) v = text(extra_pfad(s, x));
        a.umgebung[x.schalter] = v;
    }
    if (s.hat_klang()) {
        std::string k = klang(s);
        a.umgebung["DSA_MUSIC"] = k == "aus" ? "off" : k == "adlib" ? "opl" : k == "cd" ? "cd" : "gm";
        a.umgebung["DSA_CUE"] = w.cue;
        if (s.koennen.klang.count(k) && s.wahl.art == Custom) a.umgebung["DSA_EXTRA_KLANG"] = k;
    }
    // Mods nach den Extras: schaltet eine Mod etwas ein, gilt das auch, wenn das Extra aus ist
    std::string ids;
    for (auto &id : mods_reihenfolge(s)) {
        ids += (ids.empty() ? "" : ";") + id;
        for (auto &[k, v] : s.mods.at(id).schalter) a.umgebung[k] = v;
    }
    if (!ids.empty()) { a.umgebung["DSA_MODS"] = ids; a.umgebung["DSA_MODS_DIR"] = text(mods_ordner(s)); }

    a.argumente = {"--gamedir", text(s.daten)};
    if (s.teil != 2) { a.argumente.push_back("--savedir"); a.argumente.push_back(text(speicher)); }
    a.argumente.push_back(w.intro ? "--intro" : "--kein-intro");
    a.argumente.push_back("--fenster=" + w.fenster);
    a.argumente.push_back("--skalierung=" + w.skalierung);
    if (voll) a.argumente.push_back("--vollbild");
    r.prozess = system_::starten(a);
    if (!r.prozess) r.fehler = "„" + text(exe.filename()) + "“ ließ sich nicht starten.";
    return r;
}

static bool dos_unwichtig(const fs::path &p, bool ordner) {
    static const std::set<std::string> ordner_weg{"DOSBOX", "MUSIC", "__SUPPORT", "CLOUD_SAVES", "DOCUMENTATION", "VIDEO CODEC", "BUILD", "PROBENLOGS", "NATIV", "DOS", "BROWSER", "SPIEL", "SPIELSTAENDE", "SCHICKSALSKLINGE_3D_BRUECKE"},
        endungen_weg{".GOG", ".INS", ".INST", ".PDF", ".JPG", ".ZIP", ".LNK", ".ICO", ".DLL", ".INI", ".INFO", ".HASHDB", ".SCRIPT", ".LOG", ".TMP", ".NDP", ".PS1", ".PY"};
    std::string n = gross(text(p.filename()));
    if (ordner) return ordner_weg.count(n);
    return endungen_weg.count(endung(p)) || n.compare(0, 8, "UNINS000") == 0 || n.compare(0, 6, "DOSBOX") == 0;
}

static void dos_kopie(const fs::path &von, const fs::path &nach, int tiefe) {
    std::error_code ec;
    for (fs::directory_iterator i(von, ec), ende; !ec && i != ende; i.increment(ec)) {
        fs::path ziel = nach / i->path().filename();
        if (ist_ordner(i->path())) { if (tiefe > 0 && !dos_unwichtig(i->path(), true)) dos_kopie(i->path(), ziel, tiefe - 1); }
        else if (!dos_unwichtig(i->path(), false)) kopiere(i->path(), ziel, false);
    }
}

static bool patche(const fs::path &skript, const fs::path &daten, const std::string &name, const fs::path &ziel, const std::string &muster) {
    Auftrag a;
    a.programm = "powershell.exe";
    a.argumente = {"-NoProfile", "-ExecutionPolicy", "Bypass", "-File", text(skript), "-Spiel", text(daten), "-Name", name, "-Ziel", text(ziel)};
    if (!muster.empty()) { a.argumente.push_back("-Muster"); a.argumente.push_back(muster); }
    a.arbeitsordner = skript.parent_path().parent_path();
    a.fenster = Auftrag::Unsichtbar;
    auto p = system_::starten(a);
    return p && p->beendet(60000).value_or(1) == 0;
}

/* Die Originaldateien werden nur gelesen. Alles Erzeugte liegt im Einstellungsordner unter DOS\<Spiel>:
 * die gepatchten EXEs, die dosbox.conf und, falls der Spielordner schreibgeschützt ist, eine Kopie zum Spielen. */
static Startergebnis starte_dosbox(const Spiel &s) {
    const Wahl_ &w = s.wahl;
#ifndef _WIN32
    return {"Der Start in DOSBox geht bisher nur unter Windows.", {}, {}, {}};
#endif
    fs::path gog;
    std::vector<fs::path> orte{s.daten, s.daten.parent_path()};
    for (auto &o : system_::gog_ordner()) orte.push_back(o);
    for (auto &o : s.spiel_ordner) orte.push_back(pfad(o));
    for (auto &o : orte) if (ist_datei(finde(o, "DOSBOX/DOSBox.exe"))) { gog = o; break; }
    if (gog.empty()) return {"DOSBox fehlt. Sie liegt normalerweise im Ordner der GOG-Fassung unter DOSBOX.", {}, {}, {}};

    fs::path bau = system_::einstellungsordner() / "DOS" / s.id, lauf = bau / stufe_ordner(w.stufe);
    ordner_anlegen(lauf);
    std::string programm = s.teil == 1 && w.stufe != Original ? "BLADEM.EXE" : s.original_exe;
    std::string fix = s.dos_name + (w.stufe == Wichtig ? "_FIX_WICHTIG.EXE" : "_FIX_ALLES.EXE");

    if (w.stufe != Original) {
        // Zuerst der Patch neben den Programmen, die auch „Nativ“ startet, denn dessen Fassung zeigt Hetmann an
        fs::path skript;
        if (fs::path p = s.programm.parent_path() / "DOS" / "Patch" / "patchen.ps1"; !s.programm.empty() && ist_datei(p)) skript = p;
        for (auto &o : s.dos_ordner) {
            if (!skript.empty()) break;
            std::error_code ec;
            fs::path p = fs::weakly_canonical(system_::programmordner() / pfad(o) / "Patch" / "patchen.ps1", ec);
            if (!ec && ist_datei(p)) { skript = p; break; }
        }
        if (skript.empty() && !s.programm.empty())
            for (auto &o : {s.programm / "Patch", s.programm.parent_path() / "Patch"})
                if (ist_datei(o / "patchen.ps1")) { skript = o / "patchen.ps1"; break; }
        if (skript.empty()) return {"Für Fixes in DOSBox fehlt der DOS-Patch von MiauKuh (Ordner „" + s.dos_ordner[0] + "“). Mit der Grundversion Original geht es ohne ihn.", {}, {}, {}};
        std::error_code ec;
        fs::path ziel = bau / fix;
        if (!ist_datei(ziel) || fs::last_write_time(ziel, ec) < fs::last_write_time(skript, ec)) {
            fs::remove(ziel, ec);
            bool ok = patche(skript, s.daten, s.original_exe, bau, s.teil == 1 ? "BLADEM_FIX_*.ndp" : "");
            if (ok && s.teil == 1) patche(skript, s.daten, "SCHICK.DAT", bau, "SCHICK.DAT.ndp");
            if (!ok || !ist_datei(ziel)) return {"Die DOS-Fassung mit Fixes ließ sich nicht erzeugen.", {}, {}, {}};
        }
    }

    fs::path spielen = s.daten;
    if (system_::ist_programmordner(s.daten) || !beschreibbar(s.daten)) {
        spielen = bau / "Spiel";
        dos_kopie(s.daten, spielen, 3);
    }
    ordner_anlegen(spielen / "TEMP");
    if (s.teil >= 2) { ordner_anlegen(spielen / "GAMES"); ordner_anlegen(spielen / "CTEMP"); }

    if (!kopiere(w.stufe == Original ? finde(s.daten, s.original_exe) : bau / fix, lauf / programm)) return {"Das DOS-Programm ließ sich nicht kopieren.", {}, {}, {}};
    if (s.teil == 1 && w.stufe != Original && ist_datei(bau / "SCHICK.DAT")) {
        // Die gepatchten Daten liegen unter eigenem Namen daneben, die EXE bekommt den gleich langen Namen eingetragen
        kopiere(bau / "SCHICK.DAT", spielen / "SCHICK.FIX");
        std::string exe = lies(lauf / programm), alt("SCHICK.DAT", 11), neu("SCHICK.FIX", 11);
        for (size_t i = 0; (i = exe.find(alt, i)) != std::string::npos; i += 11) exe.replace(i, 11, neu);
        schreibe(lauf / programm, exe);
    }
    probenlog(s, spielen);

    std::error_code ec;
    if (const Extra *x = s.extra("drehen")) {
        if (extra_wert(s, *x) == "1") fs::remove(spielen / "DREHEN.AUS", ec);
        else schreibe(spielen / "DREHEN.AUS", "");
    }

    std::string befehl = "E:\\" + programm;
    if (s.teil == 2) {
        if (w.intro) befehl += " -x";
        else if (finde(spielen, "GAMES/LASTGAME").empty() && !kopiere(finde(s.daten, "GAMES/LASTGAME"), spielen / "GAMES" / "LASTGAME"))
            schreibe(spielen / "GAMES" / "LASTGAME", "ROAMING.GAM\r\n");
    } else if (s.teil == 3 && !w.intro) {
        for (auto &q : {finde(spielen, "GAMES/LASTGAME"), finde(s.daten, "GAMES/LASTGAME"), finde(s.daten, "GAMES/START.GAM")})
            if (kopiere(q, spielen / "GAMES" / "LASTGAME.GAM")) break;
        befehl += " LASTGAME";
    }

    bool voll = w.fenster == "vollbild";
    int fach = voll ? 0 : atoi(w.fenster.c_str()), breite = fach * 320;
    if (voll) breite = std::min(system_::bildschirm_breite(), system_::bildschirm_hoehe() * 4 / 3);
    // DOSBox bewegt den Zeiger je Bildpunkt um einen Schritt, auf großen Bildern rast er sonst (Werte von MiauKuh)
    int maus = std::clamp((64000 + breite / 2) / std::max(breite, 1), 10, 100);
    if (s.teil == 2) maus = std::max((maus * 2 + 1) / 3, 5);

    std::ostringstream c;
    c << "[sdl]\nsensitivity=" << maus << "\noutput=openglnb\n";
    if (voll) c << "fullscreen=true\nfullresolution=desktop\n[render]\naspect=true\n";
    else c << "fullscreen=false\nwindowresolution=" << breite << "x" << fach * 240 << "\n[render]\naspect=true\nscaler=" << (fach == 2 ? "normal2x" : "normal3x") << "\n";
    c << "[autoexec]\n@echo off\nmount C \"" << system_::dos_pfad(spielen) << "\"\n";
    auto abbild = [&](const char *n) { return system_::dos_pfad(finde(gog, n)); };
    if (s.teil == 1 && ist_datei(finde(gog, "game.inst"))) c << "imgmount D \"" << abbild("game.inst") << "\" -t iso\n";
    if (s.teil == 2 && ist_datei(finde(gog, "gamea.ins"))) c << "imgmount D \"" << abbild("gamea.ins") << "\" \"" << abbild("gameb.ins") << "\" -t iso\n";
    if (s.teil == 3 && ist_datei(finde(gog, "game.ins"))) c << "imgmount D \"" << abbild("game.ins") << "\" -t iso -fs iso\n";
    c << "mount E \"" << system_::dos_pfad(lauf) << "\"\nC:\ncls\n";
    if (s.teil == 1 && w.intro) c << "if exist INTRO.EXE intro\n";
    c << befehl << "\nexit\n";
    fs::path conf = bau / "dosbox.conf";
    if (!schreibe(conf, c.str())) return {"Die Einstellungen für DOSBox ließen sich nicht schreiben.", {}, {}, {}};

    Auftrag a;
    a.programm = finde(gog, "DOSBOX/DOSBox.exe");
    a.arbeitsordner = a.programm.parent_path();
    std::string grund = "dosbox_realms" + std::to_string(s.teil) + ".conf";
    if (ist_datei(gog / grund)) { a.argumente.push_back("-conf"); a.argumente.push_back("..\\" + grund); }
    a.argumente.insert(a.argumente.end(), {"-conf", system_::dos_pfad(conf), "-noconsole"});
    Startergebnis r;
    r.prozess = system_::starten(a);
    if (!r.prozess) r.fehler = "DOSBox ließ sich nicht starten.";
    return r;
}

static Startergebnis starte_browser(const Spiel &s) {
    static const char *stufen[] = {"original", "wichtig", "alles"};
    std::string u = s.browser + "?stufe=" + stufen[s.wahl.stufe];
    if (!s.wahl.intro) u += s.teil == 1 ? "&intro=0" : "&kein_intro=1";
    Startergebnis r;
    if (!system_::oeffnen(u)) r.fehler = "Der Browser ließ sich nicht öffnen. Die Adresse lautet: " + u;
    return r;
}

Startergebnis starte(const Spiel &s, const Einstellungen &einst) {
    return s.wahl.art == DOSBox ? starte_dosbox(s) : s.wahl.art == Browser ? starte_browser(s) : starte_nativ(s, einst);
}

std::string absturz_bericht(const Startergebnis &e) {
    for (auto &p : e.absturz) {
        std::istringstream zeilen(lies(p));
        std::string r;
        for (std::string z; std::getline(zeilen, z);)
            for (const char *k : {"Ausnahme:", "Adresse:", "Letzte_Funktion:", "Spielort:"}) if (z.compare(0, strlen(k), k) == 0) r += z + "\n";
        if (ist_datei(p) && fs::file_size(p) > 0) return r + "Das ganze Protokoll liegt in " + text(p);
    }
    return "";
}
