// Verbindet den Kern mit der Oberfläche in ui/. Nach jeder Änderung rechnet zeige() die ganze Anzeige neu aus.
#include "hetmann.h"
#include "modzip.h"
#include "start.h"
#include "update.h"
#include "verlauf.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <deque>
#include <numeric>
#include <optional>
#include <thread>

using slint::SharedString;

static const std::vector<const char *> KLAENGE{"aus", "adlib", "windows", "cd", "soundfont", "mt32"};
static const std::vector<const char *> FENSTER{"vollbild", "2", "3", "4", "5"};
static const std::vector<const char *> SKALIERUNG{"fuellend", "ganzzahlig"};
// Diese Extras stehen beim Klang und nicht in der Liste
static const std::set<std::string> KLANG_EXTRAS{"klang", "mt32_roms", "soundfont", "effekte_lautstaerke"};

/* Eine Liste für die Oberfläche. Nur geänderte Zeilen werden ausgetauscht, damit offene Bereiche,
 * Tastaturfokus und Rollstand beim Umschalten bleiben. */
template <typename T> class Liste {
public:
    std::shared_ptr<slint::VectorModel<T>> modell = std::make_shared<slint::VectorModel<T>>();
    void setze(const std::vector<T> &neu) {
        while (modell->row_count() > neu.size()) modell->erase(modell->row_count() - 1);
        for (size_t i = 0; i < neu.size(); ++i) {
            if (i >= modell->row_count()) modell->push_back(neu[i]);
            else if (!(*modell->row_data(i) == neu[i])) modell->set_row_data(i, neu[i]);
        }
    }
};

static Wahl wahl(const std::string &text, bool an, bool aus = false, const std::string &kurz = "", const std::string &tipp = "") {
    Wahl w;
    w.text = SharedString(text);
    w.kurz = SharedString(kurz.empty() ? text : kurz);
    w.an = an;
    w.aus = aus;
    w.grau = false;
    w.tipp = SharedString(tipp);
    return w;
}

static std::string ohne_rand(std::string s) {
    s.erase(0, s.find_first_not_of(" \t"));
    s.erase(s.find_last_not_of(" \t") + 1);
    return s;
}

struct Meldung { std::string titel, text; };

// Wie ein gestartetes Spiel endete, nach so vielen Sekunden. Ohne Titel war alles in Ordnung.
static Meldung ende_meldung(const Startergebnis &e, int rueckgabe, int sekunden) {
    std::string bericht = absturz_bericht(e);
    if (!bericht.empty()) return {"Das Spiel ist abgestürzt", bericht};
    if (rueckgabe != 0 && sekunden < 3) return {"Das Spiel hat sich gleich wieder beendet", "Rückgabewert " + std::to_string(rueckgabe) + "."};
    return {};
}

class Fenster {
public:
    Fenster() : ui_(Hetmann::create()), app_(ui_->global<App>()) {
        kern_.laden();
        for (size_t i = 0; i < kern_.spiele.size(); ++i) {
            const std::string &id = kern_.spiele[i].id;
            if (kern_.einst.beim_oeffnen == id || (kern_.einst.beim_oeffnen == "zuletzt" && kern_.einst.zuletzt == id)) jetzt_ = (int)i;
        }
        verbinde();
        zeige();
        if (kern_.einst.breite > 0) ui_->window().set_size(slint::LogicalSize({(float)kern_.einst.breite, (float)kern_.einst.hoehe}));
    }

    // Nach einem missglückten Start über die Verknüpfung. Ohne Titel versucht es das Fenster selbst und sagt, was fehlt.
    void zeige_fehler(const std::string &id, const Meldung &m) {
        for (size_t i = 0; i < kern_.spiele.size(); ++i) if (kern_.spiele[i].id == id) jetzt_ = (int)i;
        zeige();
        if (!m.titel.empty()) melde(m.titel, m.text);
        else if (!spiel().daten.empty()) spielen();
    }

    void laufen() {
        slint::Timer::single_shot(std::chrono::milliseconds(0), [this] { passe_groesse_an(); nimm_zips_an(); });
        if (kern_.einst.updates) suche_nach_updates();
        ui_->run();
        abbruch_ = true;
        if (update_faden_.joinable()) update_faden_.join();     // nicht mitten im Austauschen aufhören
        auto g = ui_->window().size();
        float f = system_faktor_ > 0 ? system_faktor_ : ui_->window().scale_factor();
        if (g.width > 0 && !ui_->window().is_maximized() && !ui_->window().is_fullscreen()) {
            kern_.einst.breite = (int)(g.width / f);
            kern_.einst.hoehe = (int)(g.height / f);
        }
        kern_.speichern();
        for (const Spiel &s : kern_.spiele) schliesse_zip(s);
    }

private:
    Kern kern_;
    slint::ComponentHandle<Hetmann> ui_;
    const App &app_;
    int jetzt_ = 0;

    std::set<std::string> offen_;           // aufgeklappte Extras und Mods
    std::string klang_offen_;               // Klang, dessen Ordner aufgeklappt sind
    std::string klang_hinweis_;
    std::vector<std::string> extras_;       // Zeilen der Extras-Liste
    std::vector<std::vector<std::string>> wege_;    // je Klang: was hinter "Wählen" steht

    Startergebnis lauf_;
    slint::Timer waechter_, ordner_;
    std::pair<const Spiel *, std::vector<fs::file_time_type>> ordnerstand_;
    bool startet_ = false;
    const std::chrono::steady_clock::time_point geoeffnet_ = std::chrono::steady_clock::now();
    float system_faktor_ = 0, faktor_ = 0;  // Skalierung von Windows und die, die wir daraus gemacht haben
    std::function<void()> aktion_;          // Knopf in der Meldung

    const std::vector<int> GROESSEN{80, 90, 100, 125, 150};
    Liste<Wahl> groessen_, beim_oeffnen_, nach_start_, spielstaende_, stufen_, fenster_, skalierung_, arten_;
    Liste<SpielZeile> spiele_;
    Liste<Klang> klaenge_;
    Liste<ExtraZeile> extra_zeilen_;
    Liste<ModZeile> mod_zeilen_;
    std::vector<ModZeile> gezeigt_;         // was gerade in der Mods-Liste steht
    Liste<ProfilZeile> profile_;
    Liste<DatenZeile> paket_daten_;
    Liste<SharedString> paket_sektionen_;
    Liste<Wahl> verlauf_arten_;
    Liste<VerlaufZeile> verlauf_zeilen_;

    std::deque<fs::path> zips_;             // warten noch
    std::vector<ModImZip> paket_;           // das gerade gezeigte
    std::set<std::string> neu_;             // eben installierte Mods, hervorgehoben
    std::function<void()> zurueck_;         // „Rückgängig“ unter „Spielen“

    std::vector<Update> updates_;
    Verlauf verlauf_ = eigener_verlauf();
    int verlauf_art_ = 0;                   // 0 Hetmann, dann die Spiele, zuletzt Custom
    std::set<size_t> verlauf_offen_;        // aufgeklappte Fassungen
    bool verlauf_laedt_ = false, verlauf_da_ = false;       // da: alles kam frisch aus dem Netz
    std::thread update_faden_;
    std::atomic<bool> abbruch_ = false;
    bool sucht_ = false, update_laeuft_ = false, update_hinweis_ = false;   // Hinweis: unter „Spielen“ steht gerade, dass es eins gibt
    std::string updates_stand_;
    const fs::path programm_ = system_::programmdatei();    // vor einem Update gemerkt, danach heißt die laufende EXE anders

    Spiel &spiel() { return kern_.spiele[jetzt_]; }

    void geaendert() {
        neu_.clear();
        zurueck_ = {};
        if (!update_hinweis_ && !update_laeuft_) app_.set_nachricht("");
        kern_.speichern();
        zeige();
    }

    // Wie geaendert(), sagt aber unter „Spielen“, was passiert ist, und kann es zurücknehmen
    void merke(const std::string &was, std::function<void()> zurueck, std::set<std::string> neu = {}) {
        geaendert();
        neu_ = std::move(neu);
        zurueck_ = std::move(zurueck);
        update_hinweis_ = false;
        app_.set_nachricht(SharedString(was));
        app_.set_nachricht_knopf(zurueck_ ? "Rückgängig" : "");
        if (!neu_.empty()) zeige();
    }

    void melde(const std::string &titel, const std::string &text, const std::string &knopf = "", std::function<void()> aktion = {}) {
        aktion_ = aktion;
        app_.set_meldung_text(SharedString(text));
        app_.set_meldung_knopf(SharedString(knopf));
        app_.set_meldung_titel(SharedString(titel));
    }

    // ------------------------------------------------ Größe der Oberfläche

    // Die Windows-Skalierung stellt Slint selbst ein. Darauf kommt entweder der feste Wert aus den Optionen
    // oder, bei Automatisch, so viel, dass die Oberfläche mit dem Fenster wächst und schrumpft.
    void passe_groesse_an() {
        auto &fenster = ui_->window();
        const float MIN_B = 1180, MIN_H = 640;
        auto g = fenster.size();
        if (!g.width || !g.height || fenster.is_minimized()) return;
        const float jetzt = fenster.scale_factor();
        const bool wechsel = std::abs(jetzt - faktor_) > 0.001f;            // Start, anderer Bildschirm oder Windows-Skalierung geändert
        if (wechsel) system_faktor_ = jetzt;

        const bool frei = !fenster.is_maximized() && !fenster.is_fullscreen();
        const auto ort = fenster.position();
        const auto platz = system_::arbeitsflaeche(ort.x + (int)g.width / 2, ort.y + (int)g.height / 2);
        const float titel = 40 * system_faktor_;
        if (wechsel && frei && platz.breite && ((int)g.width > platz.breite || g.height + titel > platz.hoehe)) {
            g = slint::PhysicalSize({std::min<uint32_t>(g.width, platz.breite), std::min<uint32_t>(g.height, (uint32_t)(platz.hoehe - titel))});
            // Nur beim Start, sonst risse es der Maus das Fenster beim Ziehen auf einen anderen Bildschirm weg
            if (std::chrono::steady_clock::now() - geoeffnet_ < std::chrono::seconds(3)) fenster.set_position(slint::PhysicalPosition({platz.x, platz.y}));
        }

        float ziel;
        if (kern_.einst.groesse) {
            ziel = system_faktor_ * kern_.einst.groesse / 100;
            if (platz.breite) ziel = std::min({ziel, platz.breite / MIN_B, (platz.hoehe - titel) / MIN_H});
        } else {
            const float passt = std::min(g.width / 1280.f, g.height / 820.f) / system_faktor_;
            ziel = system_faktor_ * std::clamp(std::floor(passt * 20 + 0.01f) / 20, 0.7f, 2.f);
        }
        const bool anders = std::abs(ziel - jetzt) > 0.001f;
        faktor_ = ziel;
        if (anders) fenster.dispatch_scale_factor_change_event(ziel);
        auto neu = g;
        if (frei) neu = slint::PhysicalSize({std::max<uint32_t>(g.width, (uint32_t)std::ceil(MIN_B * ziel)), std::max<uint32_t>(g.height, (uint32_t)std::ceil(MIN_H * ziel))});
        if (neu != fenster.size()) fenster.set_size(neu);
        else if (anders) fenster.dispatch_resize_event(slint::LogicalSize({g.width / ziel, g.height / ziel}));
    }

    void waehle_groesse(int prozent) {
        kern_.einst.groesse = prozent;
        geaendert();
        passe_groesse_an();
    }

    // Strg und Plus oder Minus: von der jetzigen Größe zur nächsten Stufe
    void zoome(int richtung) {
        if (!richtung) return waehle_groesse(100);
        const int jetzt = system_faktor_ > 0 ? (int)std::lround(ui_->window().scale_factor() / system_faktor_ * 100) : 100;
        int neu = richtung > 0 ? GROESSEN.back() : GROESSEN.front();
        if (richtung > 0) { for (int g : GROESSEN) if (g > jetzt) { neu = g; break; } }
        else for (int g : GROESSEN) if (g < jetzt) neu = g;
        waehle_groesse(neu);
    }

    // ------------------------------------------------ Anzeige

    void zeige() {
        kern_.lies_koennen(spiel());
        const Spiel &s = spiel();
        const Wahl_ &w = s.wahl;
        const bool nativ = w.art == Nativ, custom = w.art == Custom, dosbox = w.art == DOSBox, browser = w.art == Browser;
        const bool eigene_dateien = !s.daten.empty();

        app_.set_design(kern_.einst.design);
        app_.set_fassung(SharedString(std::string(STARTER_NAME) + " " + STARTER_FASSUNG + ". Quelltext unter der GPL 3, gebaut mit Slint. Die Spiele-Ports sind von MiauKuh."));
        app_.set_spiel(jetzt_);

        std::vector<Wahl> v{wahl("Das zuletzt gespielte Spiel", kern_.einst.beim_oeffnen == "zuletzt")};
        for (auto &t : kern_.spiele) v.push_back(wahl("Immer „" + t.kurz + "“", kern_.einst.beim_oeffnen == t.id));
        beim_oeffnen_.setze(v);
        v.clear();
        for (int g : GROESSEN) v.push_back(wahl(std::to_string(g) + " %", kern_.einst.groesse == g, false, "", "Geht auch mit Strg und + oder -. Strg und 0 stellt auf 100 %."));
        v.push_back(wahl("Automatisch (experimentell)", !kern_.einst.groesse, false, "", "Schrift und Knöpfe wachsen und schrumpfen mit dem Fenster. Das ist noch nicht ausgereift."));
        groessen_.setze(v);
        nach_start_.setze({wahl("Starter offen lassen", !kern_.einst.schliessen), wahl("Starter schließen", kern_.einst.schliessen)});
        const std::string wo = "\nBeides liegt bei Hetmann im Ordner „Spielstaende“. Beim Umschalten wird nichts gelöscht, überschrieben oder zusammengeführt. DOSBox speichert weiter im Spielordner.";
        spielstaende_.setze({wahl("Ein gemeinsamer Ordner", !kern_.einst.getrennt, false, "", "Nativ und Custom sehen dieselben Spielstände. Was du mit dem einen speicherst, lädst du mit dem anderen." + wo),
            wahl("Getrennte Ordner", kern_.einst.getrennt, false, "", "Nativ und Custom haben jeweils eigene Spielstände. Beim ersten Mal bekommen beide eine Kopie der gemeinsamen." + wo)});

        app_.set_updates_suchen(wahl("Beim Öffnen nach Updates suchen", kern_.einst.updates, false, "",
            "Hetmann sieht auf GitHub nach, ob es eine neue Fassung von Hetmann oder Custom gibt, und bei MiauKuh nach dessen Programmen. Eingespielt wird sie erst, wenn du zustimmst."));
        app_.set_updates_stand(SharedString(updates_stand_));
        app_.set_updates_knopf(sucht_ || update_laeuft_ ? "" : updates_.empty() ? "Jetzt suchen" : "Ansehen …");

        static const char *ROEMISCH[] = {"I", "II", "III"};
        std::vector<SpielZeile> sz;
        for (auto &t : kern_.spiele) {
            SpielZeile z{};
            z.name = SharedString(t.name);
            z.kurz = SharedString(t.kurz);
            z.roemisch = SharedString(std::string(ROEMISCH[t.teil - 1]) + ". " + t.kurz);
            z.zeile = SharedString("Teil " + std::to_string(t.teil) + " der Nordlandtrilogie, " + t.jahr);
            z.bereit = !t.daten.empty();
            z.ordner = SharedString(z.bereit ? text(t.daten) : t.falsche_fassung ? "Andere Fassung, nötig ist die deutsche von GOG" : "Noch nicht gewählt");
            sz.push_back(z);
        }
        spiele_.setze(sz);
        app_.set_fehlt_text(SharedString(s.falsche_fassung
            ? "Im Spielordner liegt eine andere Fassung. Nötig ist die deutsche Fassung von GOG."
            : "Der Spielordner fehlt noch. Wähle den Ordner deiner deutschen GOG-Fassung. Danach erscheinen hier die Einstellungen."));

        stufen_.setze({wahl("Original", w.stufe == Original, false, "", "Das Spiel, wie es damals erschien, mit allen Fehlern."),
            wahl("Wichtige Fixes", w.stufe == Wichtig, false, "", "Behebt Abstürze und schwere Fehler. Sonst bleibt das Spiel wie im Original."),
            wahl("Alle Fixes", w.stufe == Alles, false, "", "Alle Fehlerkorrekturen von MiauKuh und ein paar Erleichterungen. Empfohlen.")});
        std::vector<Wahl> f;
        for (std::string k : FENSTER) f.push_back(wahl(k == "vollbild" ? "Vollbild" : k + "×", w.fenster == k, browser, "",
            browser ? "Im Browser stellst du das auf der Seite ein." : k == "vollbild" ? "Füllt den ganzen Bildschirm. Alt und Enter schaltet im Spiel um." : "Fenster in " + k + "-facher Originalgröße."));
        fenster_.setze(f);
        const bool fest = browser || dosbox;
        const std::string nur_port = "Gilt nur bei Nativ" + std::string(s.hat_custom() ? " und Custom." : ".");
        skalierung_.setze({wahl("Füllend", w.skalierung == "fuellend", fest, "", fest ? nur_port : "Das Bild nutzt den ganzen Platz im Verhältnis 4:3."),
            wahl("Ganzzahlig", w.skalierung == "ganzzahlig", fest, "", fest ? nur_port : "Vergrößert nur auf ganze Vielfache. Alle Bildpunkte sind gleich breit, dafür kann ein Rand bleiben.")});
        app_.set_intro(wahl("Intro abspielen", w.intro, false, "Intro", "Zeigt beim Start den Vorspann."));
        const bool log_fehlt = probenlog_skript(s).empty();
        const bool kein_log = browser || w.stufe == Original || log_fehlt;
        app_.set_probenlog(wahl("Probenlog anzeigen", w.probenlog && !kein_log, kein_log, "Probenlog",
            browser ? "Im Browser gibt es dafür einen Knopf auf der Seite." : w.stufe == Original ? "Gibt es nur mit Wichtige Fixes und Alle Fixes."
            : log_fehlt ? "Dafür fehlt die Datei „" + s.probenlog_skript + "“. Sie gehört in den Ordner mit den Spielprogrammen."
            : "Zeigt in einem zweiten Fenster jede Probe, die das Spiel würfelt."));

        zeige_klang(s, dosbox || browser);
        zeige_extras(s);
        zeige_mods(s);

        std::vector<Wahl> arten{wahl("Nativ", nativ), wahl("Custom", custom, !s.hat_custom()), wahl("DOSBox", dosbox), wahl("Browser", browser), wahl("Remaster", w.art == Remaster)};
        for (size_t i = 0; i < arten.size(); ++i) {
            arten[i].kurz = "";                 // steht klein darunter
            arten[i].tipp = SharedString(art_text(s, (Startart)i));
        }
        arten[Nativ].kurz = SharedString(s.fassung_nativ);
        arten[DOSBox].kurz = SharedString(s.fassung);
        arten[Custom].kurz = SharedString(s.hat_custom() ? s.koennen.fassung : "nur Teil 1");
        arten[Browser].kurz = "online";
        arten[Remaster].kurz = "geplant";
        arten_.setze(arten);
        app_.set_art_hinweis(arten[w.art].tipp);
        app_.set_spielen_aus(w.art == Remaster || startet_ || update_laeuft_ || (!eigene_dateien && !browser));
        app_.set_spielen_text(startet_ ? "Startet …" : "Spielen");
    }

    static std::string art_text(const Spiel &s, Startart art) {
        const std::string &f = art == Nativ ? s.fassung_nativ : s.fassung, nr = f.empty() ? "" : " " + f;
        switch (art) {
        case Nativ: return "Startet MiauKuhs Fassung" + nr + " unverändert." + (s.hat_custom() ? " Extras und Mods gibt es bei Custom." : "");
        case Custom: return !s.hat_custom() ? "Gibt es bisher nur für die Schicksalsklinge." : s.custom.empty() ? "Die Custom-Fassung wurde nicht gefunden. „Spielen“ fragt nach dem Ordner."
            : "Startet Custom mit Extras und Mods." + (s.koennen.fassung.empty() ? "" : " Beruht auf der Fassung " + s.koennen.fassung + " von MiauKuh.");
        case DOSBox: return s.hat_klang() ? "Startet die DOS-Fassung" + nr + ", ohne Mods, Skalierung und die meisten Extras." : "Startet die DOS-Fassung" + nr + ". Die Skalierung gilt hier nicht.";
        case Browser: return "Öffnet MiauKuhs Browser-Fassung. Vom Starter gelten nur Version und Intro.";
        default: return "Dasselbe Spiel mit neuer Grafik. Diese Fassung gibt es noch nicht.";
        }
    }

    void zeige_klang(const Spiel &s, bool aus) {
        app_.set_hat_klang(s.hat_klang());
        const Extra *laut = s.extra("effekte_lautstaerke");
        app_.set_hat_lautstaerke(laut != nullptr);
        app_.set_lautstaerke_aus(!laut || !extra_gilt(s, *laut));
        app_.set_lautstaerke_tipp(SharedString(laut && extra_gilt(s, *laut)
            ? "So laut sind die Soundeffekte im Vergleich zur Musik. F11 und F12 ändern im Spiel beides zusammen."
            : "Gibt es nur bei Custom. Bei Nativ ist die Lautstärke der Soundeffekte fest."));
        app_.set_lautstaerke(laut ? atoi(extra_wert(s, *laut).c_str()) : 100);

        struct Name { const char *lang, *kurz, *tipp; };
        static const Name NAMEN[] = {
            {"Aus", "Aus", "Keine Musik."},
            {"AdLib", "AdLib", "Die Musik, wie sie 1992 mit einer AdLib-Karte klang."},
            {"Windows-Synthesizer", "Windows", "Spielt die Musik mit dem Synthesizer, der in Windows steckt."},
            {"CD-Audio", "CD", "Die Musik der CD-Fassung. Dafür braucht es die CUE-Datei der CD oder die Musik im Spielordner."},
            {"SoundFont", "SoundFont", "Spielt die Musik mit den Instrumenten aus einer SoundFont-Datei (.sf2). Gibt es nur bei Custom."},
            {"Roland MT-32", "MT-32", "Bildet das Gerät nach, für das die Musik geschrieben wurde. Dafür braucht es dessen ROM-Dateien. Gibt es nur bei Custom."}};
        std::vector<Klang> zeilen;
        wege_.clear();
        const std::string gewaehlt = klang(s);
        for (size_t i = 0; i < KLAENGE.size(); ++i) {
            const std::string k = KLAENGE[i];
            Klang z{};
            z.name = SharedString(NAMEN[i].lang);
            z.kurz = SharedString(NAMEN[i].kurz);
            z.tipp = SharedString(NAMEN[i].tipp);
            if (k == "soundfont") z.link = "GeneralUser GS von S. Christian Collins holen";
            z.bereit = klang_bereit(s, k);
            z.an = gewaehlt == k;
            z.aus = aus || !klang_vorhanden(s, k);
            std::vector<Weg> wege;
            std::vector<std::string> ziele;
            auto weg = [&](const std::string &name, const std::string &wert, const std::string &knopf, const std::string &ziel) {
                Weg g{};
                g.name = SharedString(name);
                g.wert = SharedString(wert);
                g.knopf = SharedString(knopf);
                g.aus = aus;
                wege.push_back(g);
                ziele.push_back(ziel);
            };
            if (k == "cd") {
                bool ogg = hat_cd_musik(s);
                weg("CUE-Datei der CD", !s.wahl.cue.empty() ? s.wahl.cue : ogg ? "Nicht nötig, die Musik liegt im Spielordner" : "Noch nicht gewählt",
                    !s.wahl.cue.empty() ? "Entfernen" : "Wählen …", "cue");
                z.fehlt = z.bereit ? "" : "CUE fehlt";
            } else if (k == "soundfont" || k == "mt32") {
                std::string id = k == "mt32" ? "mt32_roms" : "soundfont";
                if (const Extra *x = s.extra(id)) {
                    bool eigener = s.wahl.extras.count(id), ok = extra_pfad_ok(s, *x);
                    weg(k == "mt32" ? "Munt" : "FluidSynth", "Mitgeliefert", "", "");
                    weg(k == "mt32" ? "Ordner mit den MT-32-ROMs" : "SoundFont-Datei (.sf2)", ok || eigener ? text(extra_pfad(s, *x)) : "Noch nicht gewählt",
                        ok && eigener ? "Entfernen" : ok ? "Ändern …" : "Wählen …", id);
                    for (Weg &g : wege) g.aus = z.aus;
                    z.fehlt = ok ? "" : k == "mt32" ? "ROMs fehlen" : "Datei fehlt";
                }
                if (!klang_vorhanden(s, k)) z.fehlt = s.wahl.art == Custom && !s.custom.empty() ? "nicht in dieser Fassung" : "nur bei Custom";
            }
            z.hat_wege = !wege.empty();
            z.offen = z.hat_wege && klang_offen_ == k;
            if (z.offen) z.hinweis = SharedString(klang_hinweis_);
            // Bleibt die Liste gleich, bleibt auch das Modell, sonst gälte die Zeile immer als geändert
            auto alt = klaenge_.modell->row_data(i);
            if (alt && alt->wege && gleich(*alt->wege, wege)) z.wege = alt->wege;
            else z.wege = std::make_shared<slint::VectorModel<Weg>>(wege);
            zeilen.push_back(z);
            wege_.push_back(ziele);
        }
        klaenge_.setze(zeilen);
    }

    template <typename T> static bool gleich(const slint::Model<T> &m, const std::vector<T> &v) {
        if (m.row_count() != v.size()) return false;
        for (size_t i = 0; i < v.size(); ++i) if (!(*m.row_data(i) == v[i])) return false;
        return true;
    }

    static std::string warum_aus(const Spiel &s, const Extra &x) {
        if (x.nicht_bei_original && s.wahl.stufe == Original) return "Gibt es nur mit Wichtige Fixes und Alle Fixes.";
        if (x.fest) return "Gilt bei dieser Startart nicht.";
        return s.custom_gilt() ? "Die gefundene Custom-Fassung kennt das nicht." : "Gibt es nur bei Custom.";
    }

    // Was in der Liste steht, geordnet nach dem Feld "sektion" in der Reihenfolge der extras.json. Ohne Sektion kommt zuletzt.
    static std::vector<std::pair<std::string, std::vector<const Extra *>>> extras_je_sektion(const Spiel &s) {
        std::vector<std::pair<std::string, std::vector<const Extra *>>> r;
        for (auto &x : s.extras) {
            if (x.gehoert_zu_haken || (s.hat_klang() && KLANG_EXTRAS.count(x.id))) continue;
            auto i = std::find_if(r.begin(), r.end(), [&](auto &t) { return t.first == x.sektion; });
            if (i == r.end()) i = r.insert(r.end(), {x.sektion, {}});
            i->second.push_back(&x);
        }
        std::stable_partition(r.begin(), r.end(), [](auto &t) { return !t.first.empty(); });
        return r;
    }

    void zeige_extras(const Spiel &s) {
        extras_.clear();
        std::vector<ExtraZeile> zeilen;
        int an = 0, haken = 0;
        bool alle_offen = true;
        const auto je_sektion = extras_je_sektion(s);
        for (auto &[sektion, extras] : je_sektion) {
            const bool zu = je_sektion.size() > 1 && s.wahl.extras_zu.count(sektion);
            const size_t kopf = zeilen.size();
            int sektion_an = 0, sektion_haken = 0;
            if (je_sektion.size() > 1) {
                ExtraZeile k{};
                k.kopf = true;
                k.name = SharedString(sektion.empty() ? "Weitere" : sektion);
                k.offen = !zu;
                extras_.push_back(sektion);
                zeilen.push_back(k);
                alle_offen = alle_offen && !zu;
            }
            for (auto *p : extras) {
                const Extra &x = *p;
                ExtraZeile z{};
                z.name = SharedString(x.name);
                z.info = SharedString(x.beschreibung + (x.aendert_spielverlauf ? "\nÄndert den Spielverlauf. Vor dem ersten Start damit legt der Starter eine Sicherung deiner Spielstände an." : ""));
                z.haken = x.art == Extra::Haken;
                z.auswahl = x.art == Extra::Auswahl;
                z.pfad = x.art == Extra::Pfad;
                z.aus = !extra_gilt(s, x);
                const std::string wert = extra_wert(s, x);
                z.an = extra_an(s, x);
                if (const Extra *d = x.datei.empty() ? nullptr : s.extra(x.datei)) {
                    bool ok = extra_pfad_ok(s, *d), eigener = s.wahl.extras.count(d->id);
                    z.hat_datei = true;
                    z.datei_fehlt = !ok;
                    z.datei.wert = SharedString(ok || eigener ? text(extra_pfad(s, *d)) : "Noch nicht gewählt");
                    z.datei.knopf = ok && eigener ? "Entfernen" : ok ? "Ändern …" : "Wählen …";
                    z.datei.aus = z.aus;
                    z.hinweis = SharedString(d->hinweis.empty() ? "Dafür brauchst du: " + d->name + "." : d->hinweis);
                }
                z.offen = offen_.count("x:" + x.id);
                // Aufgeklappt steht alles schon da
                if (!z.offen) z.tipp = SharedString(x.beschreibung + (z.aus ? "\n" + warum_aus(s, x) : z.datei_fehlt ? "\nDafür fehlt noch eine Datei. Klapp den Eintrag auf, um sie zu wählen." : ""));
                std::vector<Wahl> werte;
                for (auto &w : x.werte) werte.push_back(wahl(w.name, w.wert == wert, z.aus || !wert_verfuegbar(s, w)));
                auto alt = extra_zeilen_.modell->row_data(zeilen.size());
                if (alt && alt->werte && gleich(*alt->werte, werte)) z.werte = alt->werte;
                else z.werte = std::make_shared<slint::VectorModel<Wahl>>(werte);
                if (z.pfad) {
                    bool ok = extra_pfad_ok(s, x), eigener = s.wahl.extras.count(x.id);
                    z.wert = SharedString(ok || eigener ? text(extra_pfad(s, x)) : "Noch nicht gewählt");
                    z.knopf = eigener ? "Entfernen" : "Wählen …";
                }
                sektion_an += z.an;
                sektion_haken += z.haken;
                alle_offen = alle_offen && z.offen;
                if (zu) continue;
                extras_.push_back(x.id);
                zeilen.push_back(z);
            }
            if (je_sektion.size() > 1 && sektion_haken) zeilen[kopf].zahl = SharedString(std::to_string(sektion_an) + " von " + std::to_string(sektion_haken));
            an += sektion_an;
            haken += sektion_haken;
        }
        extra_zeilen_.setze(zeilen);
        app_.set_extras_an(an);
        app_.set_extras_haken(haken);
        app_.set_extras_alle_offen(!zeilen.empty() && alle_offen);
    }

    void zeige_mods(const Spiel &s) {
        const bool aus = !s.custom_gilt() || !s.koennen.mods;
        std::vector<ModZeile> zeilen;
        int an = 0;
        const auto je_sektion = mods_je_sektion(s.wahl);
        int nr = 0;
        for (size_t t = 0; t < je_sektion.size(); ++t) {
            const bool eigene = t < s.wahl.sektionen.size(), zu = eigene && s.wahl.sektionen[t].zu;
            if (!s.wahl.sektionen.empty()) {
                ModZeile k{};
                k.kopf = true;
                k.nr = eigene ? (int)t : -1;
                k.name = SharedString(eigene ? s.wahl.sektionen[t].name : "Ohne Sektion");
                const auto &teil = je_sektion[t];
                k.zahl = SharedString(teil.empty() ? "leer" : std::to_string(std::count_if(teil.begin(), teil.end(), [](auto &m) { return m.second; })) + " von " + std::to_string(teil.size()));
                k.offen = !zu;
                k.sektion = (int)t;
                zeilen.push_back(k);
            }
            for (auto &[id, gewaehlt] : je_sektion[t]) {
                const Mod &m = s.mods.at(id);
                ModStand stand;
                std::string status = mod_status(s, id, stand);
                ModZeile z{};
                z.name = SharedString(m.name);
                std::string info = m.beschreibung, von = m.autor.empty() ? "" : "Von " + m.autor;
                if (!m.version.empty()) von += (von.empty() ? "Version " : ", Version ") + m.version;
                z.info = SharedString(info + (info.empty() || von.empty() ? "" : "\n") + von);
                z.konflikte = SharedString(mod_konflikte(s, id));
                const bool gilt = mod_gilt(s, m);
                if (!aus && !gilt) status = "Skripte laufen nicht in der Grundversion Original";
                z.status = SharedString(aus ? "" : status);
                z.hat_status = m.skript || !z.konflikte.empty() || !m.braucht.empty() || !m.braucht_extra.empty();
                z.braucht_extra = !m.braucht_extra.empty();
                z.extra_aus = !aus && gewaehlt && gilt && stand == ModStand::ExtraAus;
                z.warnung = !aus && gewaehlt && (!gilt || stand != ModStand::Ruhig);
                z.verlauf = mod_aendert_verlauf(s, m);
                z.aus = !gilt || (stand == ModStand::Gesperrt && !gewaehlt);
                z.an = gewaehlt && gilt;
                z.offen = offen_.count("m:" + id);
                if (!z.offen) z.tipp = SharedString(m.beschreibung + (z.verlauf ? "\nÄndert den Spielverlauf." : "") + (aus ? "\nMods gibt es nur bei Custom." : stand == ModStand::ExtraAus ? "\n" + status + "." : ""));
                z.liste = !m.liste.empty();
                z.neu = neu_.count(id);
                z.nr = nr;
                z.sektion = (int)t;
                ++nr;
                an += gilt && gewaehlt && stand != ModStand::Gesperrt && stand != ModStand::ExtraAus;
                if (!zu) zeilen.push_back(z);
            }
        }
        mod_zeilen_.setze(zeilen);
        app_.set_hat_mods(!s.custom.empty());
        app_.set_mods_aus(aus);
        app_.set_mods_an(an);
        app_.set_mods_zahl((int)s.wahl.mods.size());
        app_.set_sektionen((int)s.wahl.sektionen.size());
        app_.set_mods_mit_verlauf(std::any_of(zeilen.begin(), zeilen.end(), [](const ModZeile &z) { return z.verlauf; }));
        gezeigt_ = zeilen;

        std::vector<ProfilZeile> profile;
        for (size_t i = 0; i < s.wahl.profile.size(); ++i) {
            const Profil &p = s.wahl.profile[i];
            const auto n = std::count_if(p.an.begin(), p.an.end(), [&](auto &id) { return s.mods.count(id); });
            ProfilZeile z{};
            z.name = SharedString(p.name);
            z.zahl = SharedString(n ? std::to_string(n) + " an" : "keine an");
            z.an = i == s.wahl.profil;
            profile.push_back(z);
        }
        profile_.setze(profile);
        app_.set_profil_name(profile[s.wahl.profil].name);
        app_.set_profil_zahl(profile[s.wahl.profil].zahl);
    }

    // ------------------------------------------------ Mods installieren und entfernen

    void nimm_zips_an() {
#ifdef _WIN32
        void *fenster = ui_->window().win32_hwnd();
        if (!fenster) return slint::Timer::single_shot(std::chrono::milliseconds(100), [this] { nimm_zips_an(); });
        system_::nimm_dateien(fenster, "zip", [this](bool darueber) { app_.set_zip_darueber(darueber); }, [this](std::vector<fs::path> dateien) {
            // Der Explorer wartet, bis das Loslassen erledigt ist, also erst danach nachsehen
            slint::Timer::single_shot(std::chrono::milliseconds(0), [this, dateien] {
                zips_.insert(zips_.end(), dateien.begin(), dateien.end());
                naechstes_zip();
            });
        });
#endif
    }

    static std::string anzahl(size_t n, const std::string &eins, const std::string &viele) { return n == 1 ? eins : std::to_string(n) + " " + viele; }
    static std::string version(const Mod &m) { return m.version.empty() ? "ohne Nummer" : m.version; }

    // Zeigt, was im nächsten Zip steckt. Installiert wird erst mit paket_ok()
    void naechstes_zip() {
        if (zips_.empty() || app_.get_paket_offen()) return;
        const fs::path zip = zips_.front();
        zips_.pop_front();
        if (spiel().custom.empty())
            for (size_t i = 0; i < kern_.spiele.size(); ++i) if (!kern_.spiele[i].custom.empty()) { app_.invoke_zu_spiel((int)i); break; }
        const Spiel &s = spiel();
        if (s.custom.empty()) {
            zips_.clear();
            return melde("Hier gehen keine Mods", "Mods gibt es bisher nur für die Schicksalsklinge, und dort nur mit der Custom-Fassung. Hetmann hat sie nicht gefunden.");
        }
        app_.set_rad(false);
        app_.set_profil_menue(false);
        std::string fehler;
        paket_ = oeffne_zip(s, zip, fehler);

        std::vector<DatenZeile> daten;
        auto zeile = [&](const std::string &name, const std::string &wert) { daten.push_back({SharedString(name), SharedString(wert)}); };
        std::string titel, was, knopf;
        const auto neue = std::count_if(paket_.begin(), paket_.end(), [](auto &p) { return p.fall == ModImZip::Neu; });
        const bool nichts = std::all_of(paket_.begin(), paket_.end(), [](auto &p) { return p.fall == ModImZip::Gleich; });
        if (paket_.empty()) {
            titel = "Das lässt sich nicht installieren";
            was = fehler;
        } else if (paket_.size() == 1) {
            const ModImZip &p = paket_[0];
            const Mod &m = p.mod;
            titel = m.name;
            was = m.beschreibung;
            if (p.fall == ModImZip::Neu) {
                knopf = "Installieren";
                zeile("Version", version(m) + (m.autor.empty() ? "" : ", von " + m.autor));
                std::string aendert = mod_aendert_verlauf(s, m) ? "Den Spielverlauf. Vor dem ersten Start damit sichert Hetmann deine Spielstände." : "";
                if (aendert.empty()) {
                    if (ist_ordner(p.ordner / "texte")) aendert = "Texte";
                    if (!m.dateien.empty()) aendert += aendert.empty() ? anzahl(m.dateien.size(), "Eine Datei des Spiels", "Dateien des Spiels")
                                                                       : " und " + anzahl(m.dateien.size(), "eine Datei des Spiels", "Dateien des Spiels");
                }
                if (!aendert.empty()) zeile("Ändert", aendert);
                std::string braucht;
                for (auto &b : m.braucht) if (!mod_an(s, b)) {
                    auto da = s.mods.find(b);
                    braucht += (braucht.empty() ? "" : ", ") + ("„" + (da == s.mods.end() ? b : da->second.name) + "“") + (da == s.mods.end() ? " (fehlt)" : " (ist aus)");
                }
                for (auto &b : m.braucht_extra) {
                    const Extra *x = s.extra(b);
                    if (x && extra_an(s, *x)) continue;
                    braucht += (braucht.empty() ? "das Extra „" : ", das Extra „") + (x ? x->name : b) + (x && extra_gilt(s, *x) ? "“ (ist aus)" : "“ (gibt es hier nicht)");
                }
                if (!braucht.empty()) zeile("Braucht", braucht);
                Spiel mit = s;
                mit.mods[m.id] = m;
                if (auto k = mod_konflikte(mit, m.id); !k.empty()) zeile("Mögliche Konflikte", k);
            } else if (p.fall == ModImZip::Gleich) {
                titel = "Schon installiert";
                was = "Genau diese Version von „" + m.name + "“ hast du schon. Es gibt nichts zu tun.";
            } else {
                const Mod &da = s.mods.at(m.id);
                knopf = p.fall == ModImZip::Neuer ? "Aktualisieren" : "Ersetzen";
                if (p.fall == ModImZip::Aelter) was = "Im Zip steckt eine ältere Version, als du sie hast.";
                if (p.fall == ModImZip::Anders) was = "Diese Version hast du schon, im Zip steckt aber etwas anderes. Vielleicht wurde sie nachträglich geändert.";
                was += (was.empty() ? "" : "\n") + std::string("Haken und Platz in der Liste bleiben.");
                zeile("Installiert", (da.name == m.name ? "" : "„" + da.name + "“, ") + "Version " + version(da));
                zeile("Im Zip", (da.name == m.name ? "" : "„" + m.name + "“, ") + "Version " + version(m));
            }
        } else {
            titel = std::to_string(paket_.size()) + " Mods in einem Zip";
            was = nichts ? "Du hast sie alle schon, genau in diesen Versionen." : "Hetmann installiert alle, die du noch nicht hast, und aktualisiert die anderen.";
            knopf = nichts ? "" : "Installieren";
            for (size_t i = 0; i < paket_.size() && i < 8; ++i) {
                const ModImZip &p = paket_[i];
                const std::string v = version(p.mod);
                zeile(p.fall == ModImZip::Neu ? "Neu" : p.fall == ModImZip::Gleich ? "Schon da" : p.fall == ModImZip::Neuer ? "Aktualisiert" : "Ersetzt",
                    p.mod.name + ", " + (p.fall == ModImZip::Neu || p.fall == ModImZip::Gleich ? v : version(s.mods.at(p.mod.id)) + " wird zu " + v));
            }
            if (paket_.size() > 8) zeile("", "und " + std::to_string(paket_.size() - 8) + " weitere");
        }
        std::vector<SharedString> sektionen;
        for (auto &x : s.wahl.sektionen) sektionen.push_back(SharedString(x.name));
        sektionen.push_back("Ohne Sektion");
        paket_sektionen_.setze(sektionen);
        paket_daten_.setze(daten);
        app_.set_paket_sektion((int)sektionen.size() - 1);
        app_.set_paket_ein(true);
        app_.set_paket_neu(neue > 0);
        app_.set_paket_datei(SharedString(text(zip.filename())));
        app_.set_paket_titel(SharedString(titel));
        app_.set_paket_text(SharedString(was));
        app_.set_paket_knopf(SharedString(knopf));
        app_.set_paket_offen(true);
        app_.set_fokus_weg(app_.get_fokus_weg() + 1);       // damit Enter und Escape hier ankommen
    }

    void schliesse_paket() {
        app_.set_paket_offen(false);
        paket_.clear();
        schliesse_zip(spiel());
        slint::Timer::single_shot(std::chrono::milliseconds(0), [this] { naechstes_zip(); });
    }

    void installiere() {
        Spiel &s = spiel();
        const Wahl_ vorher = s.wahl;
        std::vector<ModSicherung> alt;
        std::set<std::string> neue, alle;
        std::string fehler, was;
        for (auto &p : paket_) {
            if (p.fall == ModImZip::Gleich) continue;
            ModSicherung a;
            if (!tausche_mod(s, p.mod.id, p.ordner, a, fehler)) break;
            alt.push_back(a);
            alle.insert(p.mod.id);
            if (p.fall == ModImZip::Neu) neue.insert(p.mod.id);
            was = "„" + p.mod.name + "“ ist " + (p.fall == ModImZip::Neu ? "installiert." : "jetzt Version " + version(p.mod) + ".");
        }
        const size_t nach = app_.get_paket_sektion();
        const bool ein = app_.get_paket_ein();
        schliesse_paket();
        if (!fehler.empty()) {
            std::string egal;
            for (auto &a : alt) stelle_mod_her(s, a, egal);
            kern_.suchen(s);
            zeige();
            return melde("Die Installation hat nicht geklappt", fehler);
        }
        kern_.suchen(s);
        // Neue stehen jetzt ganz unten, von dort in die gewünschte Sektion
        auto teile = mods_je_sektion(s.wahl);
        Modliste dazu;
        for (auto &teil : teile) std::erase_if(teil, [&](auto &m) { if (!neue.count(m.first)) return false; dazu.push_back(m); return true; });
        auto &ziel = teile[std::min(nach, teile.size() - 1)];
        ziel.insert(ziel.end(), dazu.begin(), dazu.end());
        setze_mods(s.wahl, teile);
        for (auto &id : neue) schalte_mod(s.wahl, id, ein);
        if (!neue.empty() && nach < s.wahl.sektionen.size()) s.wahl.sektionen[nach].zu = false;
        if (alle.size() > 1) was = std::to_string(alle.size()) + " Mods sind installiert.";
        zeige_mod_seite();
        merke(was, [this, vorher, alt] { nimm_zurueck(vorher, alt); }, alle);
        // Die Zeile gibt es erst nach dem nächsten Zeichnen
        slint::Timer::single_shot(std::chrono::milliseconds(80), [this] { app_.set_hin(app_.get_hin() + 1); });
    }

    // Die neue Mod soll man sehen, auch wenn die Liste gerade nicht offen ist
    void zeige_mod_seite() {
        if (kern_.einst.design == 0) app_.set_seite(Seite::Mods);
        if (kern_.einst.design == 1) app_.set_alles(true);
    }

    void entferne_mod(int nr) {
        Spiel &s = spiel();
        const std::string id = s.wahl.mods[nr].first, name = s.mods.at(id).name;
        const Wahl_ vorher = s.wahl;
        ModSicherung alt;
        std::string fehler;
        const bool weg = tausche_mod(s, id, {}, alt, fehler);
        kern_.suchen(s);
        if (!weg) { zeige(); return melde("Die Mod ließ sich nicht entfernen", fehler); }
        offen_.erase("m:" + id);
        merke("„" + name + "“ ist entfernt.", [this, vorher, alt] { nimm_zurueck(vorher, {alt}); });
    }

    void nimm_zurueck(const Wahl_ &vorher, const std::vector<ModSicherung> &ordner) {
        Spiel &s = spiel();
        std::string fehler;
        for (auto &a : ordner) if (!stelle_mod_her(s, a, fehler)) break;
        s.wahl.mods = vorher.mods;
        s.wahl.sektionen = vorher.sektionen;
        s.wahl.profile = vorher.profile;
        s.wahl.profil = vorher.profil;
        kern_.suchen(s);
        merke("Rückgängig gemacht.", {});
        if (!fehler.empty()) melde("Das ließ sich nicht ganz zurücknehmen", fehler);
    }

    // Eine Mod woandershin: in welche Sektion (hinter der letzten: ohne Sektion) und dort an welche Stelle
    void verschiebe_mod(int nr, size_t nach, size_t stelle) {
        auto alle = mods_je_sektion(spiel().wahl);
        size_t von = 0, i = nr;
        while (i >= alle[von].size()) i -= alle[von++].size();
        const auto m = alle[von][i];
        alle[von].erase(alle[von].begin() + i);
        if (von == nach && i < stelle) --stelle;
        stelle = std::min(stelle, alle[nach].size());
        alle[nach].insert(alle[nach].begin() + stelle, m);
        setze_mods(spiel().wahl, alle);
        geaendert();
    }

    // ------------------------------------------------ Eingaben

    void klappe(const std::string &was) {
        if (!offen_.erase(was)) offen_.insert(was);
        zeige();
    }

    void verbinde() {
        app_.set_beim_oeffnen(beim_oeffnen_.modell);
        app_.set_groessen(groessen_.modell);
        app_.set_nach_start(nach_start_.modell);
        app_.set_spielstaende(spielstaende_.modell);
        app_.set_spiele(spiele_.modell);
        app_.set_stufen(stufen_.modell);
        app_.set_fenster(fenster_.modell);
        app_.set_skalierung(skalierung_.modell);
        app_.set_klaenge(klaenge_.modell);
        app_.set_extras(extra_zeilen_.modell);
        app_.set_mods(mod_zeilen_.modell);
        app_.set_arten(arten_.modell);
        app_.set_profile(profile_.modell);
        app_.set_verlauf_arten(verlauf_arten_.modell);
        app_.set_verlauf(verlauf_zeilen_.modell);
        app_.set_paket_daten(paket_daten_.modell);
        app_.set_paket_sektionen(paket_sektionen_.modell);

        app_.on_waehle_design([this](int i) { kern_.einst.design = i; geaendert(); });
        app_.on_waehle_beim_oeffnen([this](int i) { kern_.einst.beim_oeffnen = i == 0 ? "zuletzt" : kern_.spiele[i - 1].id; geaendert(); });
        app_.on_waehle_groesse([this](int i) { waehle_groesse(i < (int)GROESSEN.size() ? GROESSEN[i] : 0); });
        app_.on_zoome([this](int richtung) { zoome(richtung); });
        app_.on_fenster_geaendert([this] { slint::Timer::single_shot(std::chrono::milliseconds(0), [this] { passe_groesse_an(); }); });
        app_.on_waehle_nach_start([this](int i) { kern_.einst.schliessen = i == 1; geaendert(); });
        app_.on_waehle_spielstaende([this](int i) {
            if (kern_.einst.getrennt == (i == 1)) return;
            kern_.einst.getrennt = i == 1;
            // Im anderen Ordner gab es die Sicherung vor den Mods womöglich noch nicht
            for (auto &s : kern_.spiele) if (s.teil == 1) s.wahl.gesichert.clear();
            geaendert();
        });
        app_.on_waehle_spiel([this](int i) {
            if (i == jetzt_) return;
            jetzt_ = i;
            offen_.clear();
            klang_offen_ = klang_hinweis_ = "";
            geaendert();
        });
        app_.on_waehle_ordner([this](int i) {
            Spiel &s = kern_.spiele[i];
            auto p = system_::ordner_waehlen("Ordner von „" + s.name + "“", s.daten);
            if (!p) return;
            std::string fehler = kern_.spielordner_gewaehlt(*p, i);
            geaendert();
            if (!fehler.empty()) melde("Hier passt etwas nicht", fehler);
        });
        app_.on_waehle_stufe([this](int i) { spiel().wahl.stufe = (Stufe)i; geaendert(); });
        app_.on_waehle_fenster([this](int i) { spiel().wahl.fenster = FENSTER[i]; geaendert(); });
        app_.on_waehle_skalierung([this](int i) { spiel().wahl.skalierung = SKALIERUNG[i]; geaendert(); });
        app_.on_klick_intro([this] { spiel().wahl.intro ^= true; geaendert(); });
        app_.on_klick_probenlog([this] { spiel().wahl.probenlog ^= true; geaendert(); });
        app_.on_waehle_art([this](int i) { spiel().wahl.art = (Startart)i; geaendert(); });

        app_.on_waehle_klang([this](int i) {
            spiel().wahl.musik = KLAENGE[i];
            klang_hinweis_ = "";
            geaendert();
        });
        app_.on_klappe_klang([this](int i) {
            klang_offen_ = klang_offen_ == KLAENGE[i] ? "" : KLAENGE[i];
            klang_hinweis_ = "";
            zeige();
        });
        app_.on_klick_weg([this](int i, int j) { klick_weg(KLAENGE[i], wege_[i][j]); });
        app_.on_oeffne_link([](int) { system_::oeffnen("https://www.schristiancollins.com/generaluser"); });
        app_.on_setze_lautstaerke([this](int n) {
            if (const Extra *x = spiel().extra("effekte_lautstaerke")) setze_extra(spiel(), *x, std::to_string(n));
            geaendert();
        });

        app_.on_klick_extra([this](int i) {
            Spiel &s = spiel();
            const Extra &x = *s.extra(extras_[i]);
            if (x.art == Extra::Haken) setze_extra(s, x, extra_wert(s, x) == "1" ? "0" : "1");
            else if (x.art == Extra::Pfad && !waehle_pfad(s, x)) return;
            geaendert();
        });
        app_.on_klick_extra_datei([this](int i) {
            Spiel &s = spiel();
            if (waehle_pfad(s, *s.extra(s.extra(extras_[i])->datei))) geaendert();
        });
        app_.on_klappe_extra([this](int i) { klappe("x:" + extras_[i]); });
        app_.on_klappe_extra_sektion([this](int i) {
            auto &zu = spiel().wahl.extras_zu;
            if (!zu.erase(extras_[i])) zu.insert(extras_[i]);
            geaendert();
        });
        app_.on_waehle_extra_wert([this](int i, int j) {
            const Extra &x = *spiel().extra(extras_[i]);
            setze_extra(spiel(), x, x.werte[j].wert);
            geaendert();
        });
        app_.on_klappe_alle_extras([this] {
            bool zu = app_.get_extras_alle_offen();
            for (auto &[sektion, extras] : extras_je_sektion(spiel()))
                for (auto *x : extras) { if (zu) offen_.erase("x:" + x->id); else offen_.insert("x:" + x->id); }
            // Beim Zuklappen bleiben die Sektionen offen, die Übersicht soll nicht mit verschwinden
            if (!zu) spiel().wahl.extras_zu.clear();
            geaendert();
        });

        app_.on_klick_mod([this](int i) {
            const auto m = spiel().wahl.mods[i];
            schalte_mod(spiel().wahl, m.first, !m.second);
            geaendert();
        });
        app_.on_waehle_profil([this](int i) { nimm_profil(spiel().wahl, i); geaendert(); });
        app_.on_neues_profil([this] {
            neues_profil(spiel().wahl);
            geaendert();
            app_.set_benennt_profil((int)spiel().wahl.profil);
        });
        app_.on_benenne_profil([this](int i, SharedString name) {
            const std::string n = ohne_rand(std::string(name));
            auto &x = spiel().wahl.profile;
            if (n.empty() || i < 0 || i >= (int)x.size() || x[i].name == n) return;
            x[i].name = n;
            geaendert();
        });
        app_.on_loesche_profil([this](int i) {
            Wahl_ &w = spiel().wahl;
            if (w.profile.size() < 2) return;
            const Wahl_ vorher = w;
            loesche_profil(w, i);
            merke("Profil „" + vorher.profile[i].name + "“ ist gelöscht. Die Mods sind noch da.", [this, vorher] { nimm_zurueck(vorher, {}); });
        });
        app_.on_waehle_zip([this] {
            if (auto p = system_::datei_waehlen("Mod installieren", "Zip-Dateien", {"zip"}, {})) { zips_.push_back(*p); naechstes_zip(); }
        });
        app_.on_paket_ok([this] { installiere(); });
        app_.on_paket_zu([this] { schliesse_paket(); });
        app_.on_entferne_mod([this](int i) { entferne_mod(i); });
        app_.on_klick_updates_suchen([this] { kern_.einst.updates ^= true; geaendert(); });
        app_.on_updates_aktion([this] { if (updates_.empty()) suche_nach_updates(); else zeige_update(); });
        app_.on_oeffne_verlauf([this](bool starter) {
            oeffne_verlauf(starter ? 0 : spiel().wahl.art == Custom && spiel().hat_custom() ? (int)kern_.spiele.size() + 1 : jetzt_ + 1);
        });
        app_.on_waehle_verlauf([this](int i) { waehle_verlauf(i); });
        app_.on_klappe_verlauf([this](int i) {
            if (!verlauf_offen_.erase(i)) verlauf_offen_.insert(i);
            zeige_verlauf();
        });
        app_.on_oeffne_verlauf_seite([this] {
            const bool miaukuh = verlauf_art_ > 0 && verlauf_art_ <= (int)kern_.spiele.size();
            system_::oeffnen(miaukuh ? "https://github.com/MeowMuhMuhCow/" + kern_.spiele[verlauf_art_ - 1].id + "/blob/main/BUGFIXES.md" : "https://github.com/gitrys/hetmann/releases");
        });
        app_.on_nachricht_aktion([this] {
            if (update_hinweis_) { zeige_update(); return; }
            if (auto z = std::move(zurueck_)) z();
        });
        app_.on_mod_extra_an([this](int i) {
            Spiel &s = spiel();
            for (auto *x : mod_extras_aus(s, s.wahl.mods[i].first)) setze_extra(s, *x, "1");
            geaendert();
        });
        app_.on_klappe_mod([this](int i) { klappe("m:" + spiel().wahl.mods[i].first); });
        app_.on_schiebe_mod([this](int i, int um) {
            // Am Rand einer Sektion geht es in die nächste
            const auto alle = mods_je_sektion(spiel().wahl);
            size_t t = 0;
            while (i >= (int)alle[t].size()) i -= (int)alle[t++].size();
            const int nr = (int)std::accumulate(alle.begin(), alle.begin() + t, (size_t)0, [](size_t n, auto &x) { return n + x.size(); }) + i;
            if (um < 0) { if (i > 0) verschiebe_mod(nr, t, i - 1); else if (t > 0) verschiebe_mod(nr, t - 1, alle[t - 1].size()); }
            else if (i + 1 < (int)alle[t].size()) verschiebe_mod(nr, t, i + 2);
            else if (t + 1 < alle.size()) verschiebe_mod(nr, t + 1, 0);
        });
        app_.on_lege_mod([this](int nr, int zeile, bool darunter) {
            if (zeile < 0 || zeile >= (int)gezeigt_.size() || nr < 0 || nr >= (int)spiel().wahl.mods.size()) return;
            const ModZeile &z = gezeigt_[zeile];
            const auto alle = mods_je_sektion(spiel().wahl);
            if (z.kopf) return verschiebe_mod(nr, z.nr < 0 ? alle.size() - 1 : z.nr, 0);
            size_t t = 0, i = z.nr;
            while (i >= alle[t].size()) i -= alle[t++].size();
            verschiebe_mod(nr, t, i + darunter);
        });
        app_.on_neue_sektion([this] {
            auto &x = spiel().wahl.sektionen;
            x.insert(x.begin(), {"Neue Sektion"});
            geaendert();
            app_.set_benennt(0);
        });
        app_.on_klappe_sektion([this](int i) { spiel().wahl.sektionen[i].zu ^= true; geaendert(); });
        app_.on_lege_sektion([this](int i, int vor) {
            auto &x = spiel().wahl.sektionen;
            const int n = (int)x.size();
            if (i < 0 || i >= n || vor < 0 || vor > n || vor == i || vor == i + 1) return;
            auto alle = mods_je_sektion(spiel().wahl);
            auto ruecke = [&](auto v) { if (vor > i) std::rotate(v + i, v + i + 1, v + vor); else std::rotate(v + vor, v + i, v + i + 1); };
            ruecke(x.begin());
            ruecke(alle.begin());
            setze_mods(spiel().wahl, alle);
            geaendert();
        });
        app_.on_benenne_sektion([this](int i, SharedString name) {
            app_.set_benennt(-1);
            const std::string n = ohne_rand(std::string(name));
            auto &x = spiel().wahl.sektionen;
            if (n.empty() || i < 0 || i >= (int)x.size()) return;
            x[i].name = n;
            geaendert();
        });
        app_.on_loesche_sektion([this](int i) {
            auto alle = mods_je_sektion(spiel().wahl);
            alle.back().insert(alle.back().begin(), alle[i].begin(), alle[i].end());
            alle.erase(alle.begin() + i);
            auto &x = spiel().wahl.sektionen;
            x.erase(x.begin() + i);
            setze_mods(spiel().wahl, alle);
            geaendert();
        });
        app_.on_oeffne_mod_liste([this](int i) {
            const Spiel &s = spiel();
            const std::string p = text(s.mods.at(s.wahl.mods[i].first).liste);
            if (!system_::oeffnen(p)) melde("Die Liste ließ sich nicht öffnen", p);
        });
        app_.on_oeffne_mods_seite([] { system_::oeffnen("https://github.com/gitrys/hetmann/tree/main/mods"); });
        app_.on_oeffne_mods_ordner([this] {
            std::error_code ec;
            fs::path p = mods_ordner(spiel());
            fs::create_directories(p, ec);
            if (!system_::oeffnen(text(p))) melde("Der Mods-Ordner ließ sich nicht öffnen", text(p));
        });

        app_.on_spielen([this] { spielen(); });
        app_.on_verknuepfen([this] { verknuepfen(); });
        app_.on_meldung_aktion([this] {
            app_.set_meldung_titel("");
            if (auto a = std::move(aktion_)) a();
        });
        // Neue Mods oder ein neu dazugelegtes Spiel zeigen, ohne dass man den Starter neu öffnen muss
        ordner_.start(slint::TimerMode::Repeated, std::chrono::seconds(2), [this] {
            if (auto z = ordnerstand(); z != ordnerstand_) {
                ordnerstand_ = z;
                kern_.suchen(spiel());
                zeige();
            }
        });
    }

    std::pair<const Spiel *, std::vector<fs::file_time_type>> ordnerstand() {
        std::vector<fs::file_time_type> r;
        for (auto &p : {spiel().programm, spiel().custom, mods_ordner(spiel())}) { std::error_code ec; r.push_back(fs::last_write_time(p, ec)); }
        return {&spiel(), r};
    }

    // Fragt nach Datei oder Ordner, ein schon gewählter wird entfernt. false = abgebrochen
    bool waehle_pfad(Spiel &s, const Extra &x) {
        if (s.wahl.extras.count(x.id) && extra_pfad_ok(s, x)) { s.wahl.extras.erase(x.id); return true; }
        std::vector<std::string> endungen;
        for (auto &a : x.arten) endungen.push_back(a.endung);
        auto p = endungen.empty() ? system_::ordner_waehlen(x.name, extra_pfad(s, x)) : system_::datei_waehlen(x.name, x.name, endungen, extra_pfad(s, x).parent_path());
        if (!p) return false;
        s.wahl.extras[x.id] = text(*p);
        if (extra_pfad_ok(s, x)) return true;
        s.wahl.extras.erase(x.id);
        std::string namen;
        for (auto &d : x.dateien) namen += (namen.empty() ? "" : " und ") + d.name;
        if (!x.falsch.empty()) melde("Das passt nicht", x.falsch);
        else melde("Dort fehlt etwas", namen.empty() ? "Die Datei lässt sich nicht lesen." : "In diesem Ordner liegen " + namen + " nicht oder haben die falsche Größe.");
        return false;
    }

    void klick_weg(const std::string &k, const std::string &ziel) {
        Spiel &s = spiel();
        const std::string vorher = klang(s);
        klang_hinweis_ = "";
        if (ziel == "cue") {
            if (!s.wahl.cue.empty()) s.wahl.cue.clear();
            else {
                auto p = system_::datei_waehlen("CUE-Datei der CD", "CUE-Datei", {"cue"}, s.daten);
                if (!p) return;
                s.wahl.cue = text(*p);
            }
        } else {
            const Extra *x = s.extra(ziel);
            if (!x || !waehle_pfad(s, *x)) return;
        }
        // Wer die Dateien gerade ausgesucht hat, will den Klang auch hören
        if (klang_bereit(s, k)) s.wahl.musik = k;
        else if (vorher == k) {
            s.wahl.musik = "windows";
            klang_hinweis_ = "Die Musik steht jetzt auf Windows-Synthesizer.";
        }
        klang_offen_ = k;
        geaendert();
    }

    // ------------------------------------------------ Starten

    void spielen() {
        Spiel &s = spiel();
        if (startet_ || update_laeuft_) return;
        if ((s.wahl.art == Nativ || s.wahl.art == Custom) && s.exe_datei().empty()) {
            int i = jetzt_;
            const bool custom = s.wahl.art == Custom;
            if (!custom) for (const Update &u : updates_) if (u.art == Update::MiauKuh) return zeige_update(u);
            melde("Das Spielprogramm fehlt",
                  "Die Datei „" + s.exe[s.wahl.stufe] + (custom ? "“ von Custom" : "“ von MiauKuh") + " wurde nicht gefunden. Wähle den Ordner, in dem sie liegt.",
                  "Ordner wählen …", [this, i, custom] {
                      auto p = system_::ordner_waehlen(custom ? "Ordner mit der Custom-Fassung" : "Ordner mit den Programmen von MiauKuh", system_::programmordner());
                      if (!p) return;
                      std::string fehler = kern_.programm_gewaehlt(*p, kern_.spiele[i]);
                      geaendert();
                      if (!fehler.empty()) melde("Hier passt etwas nicht", fehler);
                  });
            return;
        }
        kern_.einst.zuletzt = s.id;
        startet_ = true;
        geaendert();
        // DOSBox braucht beim ersten Mal einige Sekunden, solange soll das Fenster weiter antworten
        std::thread([this, i = jetzt_, kopie = s, einst = kern_.einst] {
            Startergebnis e = starte(kopie, einst);
            slint::invoke_from_event_loop([this, i, e] { gestartet(kern_.spiele[i], e); });
        }).detach();
    }

    // ------------------------------------------------ Updates

    Orte orte() const {
        Orte o{{}, kern_.paket()};
        for (auto &s : kern_.spiele) if (s.hat_custom()) o.custom = s.custom;
        return o;
    }

    void suche_nach_updates() {
        if (sucht_ || update_laeuft_) return;
        sucht_ = true;
        updates_stand_ = "Sucht …";
        zeige();
        std::thread([this, o = orte()] {
            std::vector<Update> da;
            const bool gut = suche_updates(o, da);
            slint::invoke_from_event_loop([this, da, gut] {
                sucht_ = false;
                updates_ = da;
                updates_stand_ = !da.empty() ? da[0].name + " ist da" : gut ? "Alles ist aktuell" : "GitHub ist nicht zu erreichen";
                // Nichts verdrängen, was gerade unter „Spielen“ steht
                if (!da.empty() && !zurueck_) {
                    update_hinweis_ = true;
                    app_.set_nachricht(SharedString(updates_stand_ + "."));
                    app_.set_nachricht_knopf("Ansehen");
                }
                zeige();
            });
        }).detach();
    }

    void zeige_update() {
        if (!updates_.empty()) zeige_update(updates_[0]);
    }

    void zeige_update(const Update u) {
        if (update_laeuft_) return;
        app_.set_rad(false);
        update_hinweis_ = false;
        app_.set_nachricht("");
        const std::string bleibt = u.art == Update::Custom
            ? "Deine Spielstände, Mods, SoundFonts und Einstellungen bleiben, wie sie sind. Die bisherige Fassung liegt danach im Ordner von Custom unter „Vorherige_Fassung“."
            : u.art == Update::MiauKuh
            ? "Sie kommt in den Ordner „MiauKuh“ neben Hetmann. Nativ und DOSBox starten dann diese Fassung. Deine Spielstände und Einstellungen bleiben, und Ordner, die du selbst angelegt hast, fasst Hetmann nicht an."
            : "Deine Einstellungen und Spielstände bleiben, wie sie sind. Die bisherige Fassung bleibt als „Hetmann_vorher.exe“ liegen.";
        char mb[32];
        snprintf(mb, sizeof mb, "%.0f MB", std::max(1.0, u.groesse / 1048576.0));
        melde(u.name, (u.neues.empty() ? "" : u.neues + "\n\n") + bleibt, std::string("Installieren (") + mb + ")", [this, u] { hole_update(u); });
    }

    void hole_update(const Update &u) {
        if (startet_ || update_laeuft_) return;
        if (u.art != Update::Starter && lauf_.prozess && !lauf_.prozess->beendet()) {
            melde("Das Spiel läuft noch", "Beende es erst, danach lässt sich die Fassung austauschen. Das Update bleibt unter „Starter“ stehen.");
            return;
        }
        update_laeuft_ = true;
        auto sage = [this](const std::string &t) {
            updates_stand_ = t;
            app_.set_nachricht(SharedString(t));
            app_.set_nachricht_knopf("");
        };
        sage("Lädt " + u.name + " …");
        zeige();
        if (update_faden_.joinable()) update_faden_.join();
        update_faden_ = std::thread([this, u, sage, o = orte()] {
            const std::string fehler = spiele_ein(u, o, [&](int p) {
                slint::invoke_from_event_loop([this, sage, u, p] {
                    sage("Lädt " + u.name + ", " + std::to_string(p) + " %");
                    app_.set_updates_stand(SharedString(updates_stand_));
                });
                return !abbruch_;
            });
            slint::invoke_from_event_loop([this, u, fehler] {
                update_laeuft_ = false;
                app_.set_nachricht("");
                if (!fehler.empty()) {
                    updates_stand_ = u.name + " ist da";
                    zeige();
                    melde("Das Update hat nicht geklappt", fehler);
                    return;
                }
                std::erase_if(updates_, [&](const Update &x) { return x.art == u.art; });
                updates_stand_ = updates_.empty() ? "Alles ist aktuell" : updates_[0].name + " ist da";
                if (u.art == Update::MiauKuh) kern_.nimm_paket();
                else for (auto &s : kern_.spiele) kern_.suchen(s);
                zeige();
                if (u.art == Update::MiauKuh) melde("MiauKuhs Fassung ist da", u.name + " ist eingespielt. Nativ und DOSBox starten sie ab jetzt bei allen drei Teilen.");
                else if (u.art == Update::Custom) melde("Custom ist aktualisiert", u.name + " ist eingespielt. Du kannst gleich losspielen.");
                else melde("Hetmann ist aktualisiert", "Die neue Fassung gilt ab dem nächsten Öffnen.", "Neu öffnen", [this] {
                    kern_.speichern();
                    system_::Auftrag a;
                    a.programm = programm_;
                    a.arbeitsordner = programm_.parent_path();
                    if (system_::starten(a)) slint::quit_event_loop();
                });
            });
        });
    }

    // ------------------------------------------------ Was ist neu?

    void oeffne_verlauf(int art) {
        app_.set_rad(false);
        waehle_verlauf(art);
        app_.set_verlauf_offen(true);
        if (verlauf_laedt_ || verlauf_da_) return;
        verlauf_laedt_ = true;
        zeige_verlauf();
        std::vector<std::string> ids;
        std::vector<fs::path> ordner{kern_.paket(), kern_.einst.ordner, system_::programmordner()};
        for (auto &s : kern_.spiele) {
            ids.push_back(s.id);
            for (fs::path p = s.programm; !p.empty() && p != s.programm.root_path() && ordner.size() < 16; p = p.parent_path()) ordner.push_back(p);
        }
        std::thread([this, ids, ordner] {
            Verlauf v = eigener_verlauf();
            const bool gut = lies_verlauf(ids, ordner, v);
            slint::invoke_from_event_loop([this, v, gut] {
                verlauf_ = v;
                verlauf_laedt_ = false;
                verlauf_da_ = gut;
                zeige_verlauf();
            });
        }).detach();
    }

    void waehle_verlauf(int art) {
        verlauf_art_ = art;
        verlauf_offen_ = {0};
        app_.set_verlauf_wechsel(app_.get_verlauf_wechsel() + 1);
        zeige_verlauf();
    }

    void zeige_verlauf() {
        const int custom = (int)kern_.spiele.size() + 1;
        std::vector<Wahl> arten{wahl(STARTER_NAME, verlauf_art_ == 0)};
        for (int i = 1; i < custom; ++i) arten.push_back(wahl(kern_.spiele[i - 1].kurz, verlauf_art_ == i));
        arten.push_back(wahl("Custom", verlauf_art_ == custom));
        verlauf_arten_.setze(arten);

        const Spiel *s = verlauf_art_ > 0 && verlauf_art_ < custom ? &kern_.spiele[verlauf_art_ - 1] : nullptr;
        const auto &liste = s ? verlauf_.spiele[s->id] : verlauf_art_ ? verlauf_.custom : verlauf_.hetmann;
        std::string da = s ? s->fassung : verlauf_art_ ? custom_marke(orte().custom) : STARTER_FASSUNG;
        auto ist_da = [&](const Aenderung &a) { return !da.empty() && (verlauf_art_ == custom ? a.marke : a.fassung) == da; };
        const size_t meine = std::find_if(liste.begin(), liste.end(), ist_da) - liste.begin();

        std::vector<VerlaufZeile> zeilen;
        for (size_t i = 0; i < liste.size(); ++i) {
            const Aenderung &a = liste[i];
            VerlaufZeile z{};
            z.titel = SharedString(a.fassung + (a.fassung.empty() || a.titel.empty() ? "" : "  ·  ") + (a.fassung.empty() && a.titel.empty() ? "Ohne neue Nummer" : a.titel));
            z.datum = SharedString(a.datum);
            z.da = i == meine;
            if (meine < liste.size()) z.stand = z.da ? "installiert" : i < meine && !a.fassung.empty() ? "noch nicht installiert" : "";
            z.offen = verlauf_offen_.count(i) > 0;
            auto punkte = std::make_shared<slint::VectorModel<VerlaufPunkt>>();
            if (z.offen) for (const std::string &t : a.zeilen) {
                const bool punkt = t.rfind("- ", 0) == 0;
                VerlaufPunkt p{};
                p.text = SharedString(punkt ? t.substr(2) : t);
                p.punkt = punkt;
                punkte->push_back(p);
            }
            z.punkte = punkte;
            zeilen.push_back(z);
        }
        verlauf_zeilen_.setze(zeilen);

        app_.set_verlauf_text(SharedString(verlauf_laedt_ ? "Lädt …"
            : liste.empty() ? "MiauKuhs Liste kommt von GitHub, und das ist gerade nicht zu erreichen."
            : !verlauf_da_ ? "GitHub ist gerade nicht zu erreichen, Neueres kann fehlen."
            : s ? "Von MiauKuh. Gilt für Nativ, DOSBox und Browser, Ausnahmen stehen dabei."
            : verlauf_art_ ? "Nur für die Schicksalsklinge. Die Nummer ist die von MiauKuh, auf der Custom beruht." : "Der Starter selbst."));
    }

    // In der Verknüpfung steht nur das Spiel. Alles andere liest der Start jedes Mal neu aus der starter.json.
    void verknuepfen() {
        const Spiel &s = spiel();
        auto p = system_::verknuepfe(s.kurz, "--starten " + s.id, "Startet " + s.name + " über " STARTER_NAME " mit den zuletzt gewählten Einstellungen");
        if (!p) { melde("Die Verknüpfung ließ sich nicht anlegen", "Auf den Desktop kann nicht geschrieben werden, oder dort liegt schon etwas mit diesem Namen."); return; }
        merke("„" + text(p->stem()) + "“ liegt jetzt auf dem Desktop.", {});
    }

    void gestartet(Spiel &s, const Startergebnis &e) {
        startet_ = false;
        if (!e.gesichert.empty()) {
            s.wahl.gesichert.insert(e.gesichert.begin(), e.gesichert.end());
            kern_.speichern();
        }
        zeige();
        if (!e.fehler.empty()) { melde("Das Spiel startet nicht", e.fehler); return; }
        lauf_ = e;
        if (!e.prozess) {
            if (kern_.einst.schliessen) slint::quit_event_loop();
            return;
        }
        // Stürzt das Spiel gleich ab, soll man das auch sehen, wenn sich der Starter schließen soll
        auto sekunden = std::make_shared<int>(0);
        waechter_.start(slint::TimerMode::Repeated, std::chrono::seconds(1), [this, sekunden] {
            auto ende = lauf_.prozess->beendet();
            if (!ende) {
                if (++*sekunden >= 3 && kern_.einst.schliessen) slint::quit_event_loop();
                return;
            }
            waechter_.stop();
            const Meldung m = ende_meldung(lauf_, *ende, *sekunden);
            lauf_ = {};
            if (!m.titel.empty()) melde(m.titel, m.text);
            else if (kern_.einst.schliessen) slint::quit_event_loop();
        });
    }
};

/* Start über die Verknüpfung: dasselbe wie „Spielen“, aber ohne Fenster. Bleibt bis zum Ende des Spiels da,
 * um einen Absturz melden zu können. Leer = alles gut, sonst soll sich das Fenster öffnen. */
static std::optional<Meldung> starte_ohne_fenster(const std::string &id) {
    Startergebnis e;
    {
        Kern kern;
        kern.laden();
        auto s = std::find_if(kern.spiele.begin(), kern.spiele.end(), [&](const Spiel &x) { return x.id == id; });
        if (s == kern.spiele.end()) return Meldung{"Dieses Spiel gibt es hier nicht", "Die Verknüpfung meint „" + id + "“. Lege sie am besten neu an."};
        const Startart art = s->wahl.art;
        if (art == Remaster) return Meldung{"Das Spiel startet nicht", "Den Remaster gibt es noch nicht. Wähle eine andere Startart."};
        if (art != Browser && s->daten.empty()) return Meldung{};
        if ((art == Nativ || art == Custom) && s->exe_datei().empty()) return Meldung{};
        e = starte(*s, kern.einst);
        if (!e.gesichert.empty() || kern.einst.zuletzt != id) {
            s->wahl.gesichert.insert(e.gesichert.begin(), e.gesichert.end());
            kern.einst.zuletzt = id;
            kern.speichern();
        }
    }
    if (!e.fehler.empty()) return Meldung{"Das Spiel startet nicht", e.fehler};
    if (!e.prozess) return {};
    for (int sekunden = 0;; ++sekunden) if (auto ende = e.prozess->beendet(1000)) {
        Meldung m = ende_meldung(e, *ende, sekunden);
        if (m.titel.empty()) return {};
        return m;
    }
}

int main(int argc, char **argv) {
    const std::string id = argc == 3 && std::string(argv[1]) == "--starten" ? argv[2] : "";
    std::optional<Meldung> fehler;
    if (!id.empty() && !(fehler = starte_ohne_fenster(id))) return 0;
    Fenster fenster;
    if (fehler) fenster.zeige_fehler(id, *fehler);
    fenster.laufen();
}
