// Linux (und in Grundzügen macOS). Noch wenig erprobt, siehe README.
#include "system.h"
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

namespace {

class UnixProzess : public system_::Prozess {
public:
    explicit UnixProzess(pid_t p) : p(p) {}
    std::optional<int> beendet(int warte_ms) override {
        for (int t = 0; !code; t += 20) {
            int s = 0;
            if (waitpid(p, &s, WNOHANG) == p) code = WIFEXITED(s) ? WEXITSTATUS(s) : 128;
            else if (t >= warte_ms) break;
            else usleep(20000);
        }
        return code;
    }
private:
    pid_t p;
    std::optional<int> code;
};

std::optional<fs::path> frage(const std::vector<std::string> &argumente) {
    int rohr[2];
    if (pipe(rohr) != 0) return {};
    pid_t p = fork();
    if (p == 0) {
        dup2(rohr[1], 1);
        close(rohr[0]);
        std::vector<char *> a;
        for (auto &x : argumente) a.push_back(const_cast<char *>(x.c_str()));
        a.push_back(nullptr);
        execvp(a[0], a.data());
        _exit(127);
    }
    close(rohr[1]);
    std::string r;
    char buf[512];
    for (ssize_t n; (n = read(rohr[0], buf, sizeof buf)) > 0;) r.append(buf, n);
    close(rohr[0]);
    int s = 0;
    waitpid(p, &s, 0);
    while (!r.empty() && r.back() == '\n') r.pop_back();
    if (r.empty()) return {};
    return pfad(r);
}

}

namespace system_ {

fs::path programmdatei() {
    std::error_code ec;
    return fs::read_symlink("/proc/self/exe", ec);
}

fs::path programmordner() {
    std::error_code ec;
    fs::path p = programmdatei();
    return p.empty() ? fs::current_path(ec) : p.parent_path();
}

bool hole(const std::string &adresse, std::string &inhalt, size_t hoechstens, const std::function<bool(size_t)> &weiter) {
    inhalt.clear();
    char name[] = "/tmp/hetmann_XXXXXX";
    const int d = mkstemp(name);
    if (d < 0) return false;
    close(d);
    Auftrag a;
    a.programm = "curl";
    a.argumente = {"-fsSL", "--connect-timeout", "10", "--speed-limit", "1", "--speed-time", "30", "--max-filesize", std::to_string(hoechstens), "-o", name, "--", adresse};
    std::error_code ec;
    auto p = starten(a);
    std::optional<int> ende;
    while (p && !(ende = p->beendet(200))) if (weiter && !weiter(fs::file_size(name, ec))) break;     // curl endet dann von selbst
    const bool gut = ende == 0;
    if (gut) {
        std::ostringstream alles;
        alles << std::ifstream(name, std::ios::binary).rdbuf();
        inhalt = alles.str();
    }
    fs::remove(name, ec);
    return gut && inhalt.size() <= hoechstens;
}

fs::path einstellungsordner() {
    std::string x = umgebung("XDG_CONFIG_HOME");
    return (x.empty() ? pfad(umgebung("HOME")) / ".config" : pfad(x)) / STARTER_NAME;
}

std::string umgebung(const char *name) {
    const char *v = getenv(name);
    return v ? v : "";
}

std::unique_ptr<Prozess> starten(const Auftrag &a) {
    std::error_code ec;
    if (a.programm.has_parent_path() && !fs::exists(a.programm, ec)) return nullptr;
    pid_t p = fork();
    if (p < 0) return nullptr;
    if (p == 0) {
        for (auto &[k, v] : a.umgebung) setenv(k.c_str(), v.c_str(), 1);
        if (!a.arbeitsordner.empty() && chdir(a.arbeitsordner.c_str()) != 0) _exit(126);
        std::string programm = a.programm.string();
        std::vector<char *> z{programm.data()};
        for (auto &x : a.argumente) z.push_back(const_cast<char *>(x.c_str()));
        z.push_back(nullptr);
        execvp(z[0], z.data());
        _exit(127);
    }
    return std::make_unique<UnixProzess>(p);
}

bool oeffnen(const std::string &ziel) {
    Auftrag a;
    a.programm = "xdg-open";
    a.argumente = {ziel};
    return starten(a) != nullptr;
}

std::optional<fs::path> verknuepfe(const std::string &name, const std::string &argumente, const std::string &beschreibung) {
    std::error_code ec;
    auto gefragt = frage({"xdg-user-dir", "DESKTOP"});
    fs::path desktop = gefragt ? *gefragt : pfad(umgebung("HOME")) / "Desktop";
    if (!fs::is_directory(desktop, ec)) return {};
    const std::string aufruf = "\"" + text(fs::read_symlink("/proc/self/exe", ec)) + "\" " + argumente;
    auto unsere = [&](const fs::path &p) {
        if (!fs::exists(p, ec)) return true;
        std::ostringstream alt;
        alt << std::ifstream(p).rdbuf();
        return alt.str().find(argumente + "\n") != std::string::npos;
    };
    fs::path ziel = desktop / (name + ".desktop");
    if (!unsere(ziel)) ziel = desktop / (name + " (" STARTER_NAME ").desktop");
    if (!unsere(ziel)) return {};
    std::ofstream d(ziel);
    d << "[Desktop Entry]\nType=Application\nName=" << name << "\nComment=" << beschreibung << "\nExec=" << aufruf << "\n";
    d.close();
    if (!d) return {};
    fs::permissions(ziel, fs::perms::owner_exec, fs::perm_options::add, ec);
    return ziel;
}

std::optional<fs::path> ordner_waehlen(const std::string &titel, const fs::path &beginn) {
    return frage({"zenity", "--file-selection", "--directory", "--title=" + titel, "--filename=" + text(beginn) + "/"});
}
std::optional<fs::path> datei_waehlen(const std::string &titel, const std::string &art, const std::vector<std::string> &endungen, const fs::path &beginn) {
    std::string filter = art + " |";
    for (auto &e : endungen) filter += " *." + e;
    return frage({"zenity", "--file-selection", "--title=" + titel, "--file-filter=" + filter, "--filename=" + text(beginn) + "/"});
}

// Einen Papierkorb wie unter Windows gibt es nicht überall, deshalb nur zur Seite: .entfernt neben der Datei
bool in_papierkorb(const fs::path &p) {
    std::error_code ec;
    const fs::path ziel = p.parent_path() / ".entfernt" / p.filename();
    fs::create_directories(ziel.parent_path(), ec);
    fs::remove_all(ziel, ec);
    fs::rename(p, ziel, ec);
    return !ec;
}
void nimm_dateien(void *, const std::string &, std::function<void(bool)>, std::function<void(std::vector<fs::path>)>) {}

std::vector<fs::path> gog_ordner() { return {pfad(umgebung("HOME")) / "GOG Games"}; }
bool ist_programmordner(const fs::path &) { return false; }
std::string dos_pfad(const fs::path &p) { return text(p); }
int bildschirm_breite() { return 1920; }
Flaeche arbeitsflaeche(int, int) { return {}; }
int bildschirm_hoehe() { return 1080; }

}
