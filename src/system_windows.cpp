#include "system.h"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <winhttp.h>
#include <algorithm>
#include <atomic>

namespace {

std::wstring breit(const std::string &s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

std::string schmal(const std::wstring &w, UINT tabelle = CP_UTF8) {
    int n = WideCharToMultiByte(tabelle, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(tabelle, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

// Regeln von CommandLineToArgvW: Rückstriche zählen nur vor einem Anführungszeichen
std::wstring in_anfuehrung(const std::wstring &a) {
    if (!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos) return a;
    std::wstring r = L"\"";
    size_t striche = 0;
    for (wchar_t c : a) {
        if (c == L'\\') { ++striche; continue; }
        r.append(c == L'"' ? striche * 2 + 1 : striche, L'\\');
        striche = 0;
        r += c;
    }
    r.append(striche * 2, L'\\');
    return r + L"\"";
}

struct Gleich {
    bool operator()(const std::wstring &a, const std::wstring &b) const { return _wcsicmp(a.c_str(), b.c_str()) < 0; }
};

std::wstring umgebungsblock(const system_::Umgebung &dazu) {
    std::map<std::wstring, std::wstring, Gleich> alle;
    if (wchar_t *block = GetEnvironmentStringsW()) {
        for (wchar_t *p = block; *p; p += wcslen(p) + 1) {
            std::wstring z = p;
            size_t gleich = z.find(L'=', 1);    // Einträge wie "=C:=C:\" fangen mit = an
            if (gleich != std::wstring::npos) alle[z.substr(0, gleich)] = z.substr(gleich + 1);
        }
        FreeEnvironmentStringsW(block);
    }
    for (auto &[k, v] : dazu) alle[breit(k)] = breit(v);
    std::wstring r;
    for (auto &[k, v] : alle) { r += k + L"=" + v; r += L'\0'; }
    r += L'\0';
    return r;
}

class WinProzess : public system_::Prozess {
public:
    explicit WinProzess(HANDLE h) : h(h) {}
    ~WinProzess() override { CloseHandle(h); }
    std::optional<int> beendet(int warte_ms) override {
        if (WaitForSingleObject(h, warte_ms) != WAIT_OBJECT_0) return {};
        DWORD code = 0;
        GetExitCodeProcess(h, &code);
        return (int)code;
    }
private:
    HANDLE h;
};

std::optional<fs::path> dialog(const std::string &titel, const fs::path &beginn, bool ordner, const std::string &art, const std::vector<std::string> &endungen) {
    std::optional<fs::path> ergebnis;
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IFileOpenDialog *d = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) {
        FILEOPENDIALOGOPTIONS o = 0;
        d->GetOptions(&o);
        d->SetOptions(o | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | (ordner ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
        d->SetTitle(breit(titel).c_str());
        std::wstring wart = breit(art), wmuster;
        for (auto &e : endungen) wmuster += (wmuster.empty() ? L"*." : L";*.") + breit(e);
        if (!ordner) {
            COMDLG_FILTERSPEC f{wart.c_str(), wmuster.c_str()};
            d->SetFileTypes(1, &f);
        }
        std::error_code ec;
        fs::path start = fs::is_directory(beginn, ec) ? beginn : beginn.parent_path();
        IShellItem *si = nullptr;
        if (!start.empty() && SUCCEEDED(SHCreateItemFromParsingName(start.c_str(), nullptr, IID_PPV_ARGS(&si)))) {
            d->SetFolder(si);
            si->Release();
        }
        if (SUCCEEDED(d->Show(GetActiveWindow())) && SUCCEEDED(d->GetResult(&si))) {
            PWSTR p = nullptr;
            if (SUCCEEDED(si->GetDisplayName(SIGDN_FILESYSPATH, &p))) {
                ergebnis = fs::path(p);
                CoTaskMemFree(p);
            }
            si->Release();
        }
        d->Release();
    }
    if (SUCCEEDED(com)) CoUninitialize();
    return ergebnis;
}

// Slint meldet nur Texte und Bilder, die auf das Fenster gezogen werden. Dateien nimmt deshalb dieses Ziel an.
class Ablage : public IDropTarget {
public:
    Ablage(const std::string &endung, std::function<void(bool)> ueber, std::function<void(std::vector<fs::path>)> da)
        : endung(L"." + breit(endung)), ueber(ueber), da(da) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **r) override {
        const bool ja = id == IID_IUnknown || id == IID_IDropTarget;
        *r = ja ? this : nullptr;
        if (ja) AddRef();
        return ja ? S_OK : E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++zahl; }
    ULONG STDMETHODCALLTYPE Release() override { const ULONG n = --zahl; if (!n) delete this; return n; }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject *d, DWORD, POINTL, DWORD *wirkung) override {
        passt = !dateien(d).empty();
        *wirkung = passt ? *wirkung & DROPEFFECT_COPY : DROPEFFECT_NONE;
        if (passt) ueber(true);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD *wirkung) override {
        *wirkung = passt ? *wirkung & DROPEFFECT_COPY : DROPEFFECT_NONE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override { if (passt) ueber(false); return S_OK; }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject *d, DWORD, POINTL, DWORD *wirkung) override {
        *wirkung = passt ? *wirkung & DROPEFFECT_COPY : DROPEFFECT_NONE;
        if (!passt) return S_OK;
        ueber(false);
        da(dateien(d));
        return S_OK;
    }
private:
    std::atomic<ULONG> zahl{1};
    std::wstring endung;
    std::function<void(bool)> ueber;
    std::function<void(std::vector<fs::path>)> da;
    bool passt = false;

    std::vector<fs::path> dateien(IDataObject *d) const {
        std::vector<fs::path> r;
        FORMATETC f{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
        STGMEDIUM m{};
        if (!d || FAILED(d->GetData(&f, &m))) return r;
        HDROP h = (HDROP)m.hGlobal;
        for (UINT i = 0, n = DragQueryFileW(h, 0xFFFFFFFF, nullptr, 0); i < n; ++i) {
            std::wstring p(DragQueryFileW(h, i, nullptr, 0) + 1, L'\0');
            p.resize(DragQueryFileW(h, i, p.data(), (UINT)p.size()));
            if (p.size() > endung.size() && _wcsicmp(p.c_str() + p.size() - endung.size(), endung.c_str()) == 0) r.emplace_back(p);
        }
        ReleaseStgMedium(&m);
        return r;
    }
};

}

namespace system_ {

fs::path programmdatei() {
    std::wstring w(32768, L'\0');
    w.resize(GetModuleFileNameW(nullptr, w.data(), (DWORD)w.size()));
    return fs::path(w);
}

fs::path programmordner() { return programmdatei().parent_path(); }

bool hole(const std::string &adresse, std::string &inhalt, size_t hoechstens, const std::function<bool(size_t)> &weiter) {
    struct Griff {
        HINTERNET h;
        ~Griff() { if (h) WinHttpCloseHandle(h); }
        operator HINTERNET() const { return h; }
    };
    inhalt.clear();
    const std::wstring a = breit(adresse);
    wchar_t rechner[256], weg[4096];
    URL_COMPONENTS t{};
    t.dwStructSize = sizeof t;
    t.lpszHostName = rechner; t.dwHostNameLength = 256;
    t.lpszUrlPath = weg; t.dwUrlPathLength = 4096;
    if (!WinHttpCrackUrl(a.c_str(), 0, 0, &t)) return false;
    // AUTOMATIC_PROXY gibt es erst ab Windows 8.1
    Griff sitzung{WinHttpOpen(L"" STARTER_NAME, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0)};
    if (!sitzung) sitzung.h = WinHttpOpen(L"" STARTER_NAME, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
    if (!sitzung) return false;
    WinHttpSetTimeouts(sitzung, 10000, 10000, 15000, 30000);
    Griff verbindung{WinHttpConnect(sitzung, rechner, t.nPort, 0)};
    if (!verbindung) return false;
    Griff anfrage{WinHttpOpenRequest(verbindung, L"GET", weg, nullptr, nullptr, nullptr, t.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)};
    if (!anfrage || !WinHttpSendRequest(anfrage, nullptr, 0, nullptr, 0, 0, 0) || !WinHttpReceiveResponse(anfrage, nullptr)) return false;
    DWORD code = 0, n = sizeof code;
    if (!WinHttpQueryHeaders(anfrage, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n, nullptr) || code != 200) return false;
    std::string stueck(1 << 16, '\0');
    for (;;) {
        n = 0;
        if (!WinHttpReadData(anfrage, stueck.data(), (DWORD)stueck.size(), &n)) return false;
        if (!n) return true;
        if (inhalt.size() + n > hoechstens) return false;
        inhalt.append(stueck, 0, n);
        if (weiter && !weiter(inhalt.size())) return false;
    }
}

fs::path einstellungsordner() {
    PWSTR p = nullptr;
    fs::path r = programmordner();
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) r = fs::path(p) / STARTER_NAME;
    CoTaskMemFree(p);
    return r;
}

std::string umgebung(const char *name) {
    const wchar_t *v = _wgetenv(breit(name).c_str());
    return v ? schmal(v) : "";
}

std::unique_ptr<Prozess> starten(const Auftrag &a) {
    std::wstring zeile = in_anfuehrung(a.programm.wstring());
    for (auto &x : a.argumente) zeile += L" " + in_anfuehrung(breit(x));
    std::wstring block = umgebungsblock(a.umgebung);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    DWORD schalter = CREATE_UNICODE_ENVIRONMENT;
    if (a.fenster == Auftrag::Unsichtbar) schalter |= CREATE_NO_WINDOW;
    if (a.fenster == Auftrag::EigeneKonsole) {
        schalter |= CREATE_NEW_CONSOLE;
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_SHOWNOACTIVATE;
    }
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, zeile.data(), nullptr, nullptr, FALSE, schalter, block.data(),
                        a.arbeitsordner.empty() ? nullptr : a.arbeitsordner.c_str(), &si, &pi)) return nullptr;
    CloseHandle(pi.hThread);
    return std::make_unique<WinProzess>(pi.hProcess);
}

bool oeffnen(const std::string &ziel) {
    return (INT_PTR)ShellExecuteW(nullptr, L"open", breit(ziel).c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32;
}

std::optional<fs::path> verknuepfe(const std::string &name, const std::string &argumente, const std::string &beschreibung) {
    PWSTR w = nullptr;
    fs::path desktop;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, KF_FLAG_CREATE, nullptr, &w))) desktop = w;
    CoTaskMemFree(w);
    if (desktop.empty()) return {};
    std::optional<fs::path> ergebnis;
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    // Öffnet die Datei an dieser Stelle, wenn es sie schon gibt: true = frei oder von uns
    auto unsere = [&](const fs::path &p) {
        std::error_code ec;
        if (!fs::exists(p, ec)) return true;
        IShellLinkW *l = nullptr;
        IPersistFile *d = nullptr;
        wchar_t alt[1024] = L"";
        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)))) {
            if (SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&d)))) {
                if (SUCCEEDED(d->Load(p.c_str(), STGM_READ))) l->GetArguments(alt, 1024);
                d->Release();
            }
            l->Release();
        }
        return breit(argumente) == alt;
    };
    fs::path ziel = desktop / breit(name + ".lnk");
    if (!unsere(ziel)) ziel = desktop / breit(name + " (" STARTER_NAME ").lnk");
    std::wstring exe(32768, L'\0');
    exe.resize(GetModuleFileNameW(nullptr, exe.data(), (DWORD)exe.size()));
    IShellLinkW *l = nullptr;
    if (unsere(ziel) && SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)))) {
        l->SetPath(exe.c_str());
        l->SetArguments(breit(argumente).c_str());
        l->SetWorkingDirectory(programmordner().c_str());
        l->SetIconLocation(exe.c_str(), 0);
        l->SetDescription(breit(beschreibung).c_str());
        IPersistFile *d = nullptr;
        if (SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&d)))) {
            if (SUCCEEDED(d->Save(ziel.c_str(), TRUE))) {
                ergebnis = ziel;
                SHChangeNotify(SHCNE_CREATE, SHCNF_PATHW, ziel.c_str(), nullptr);
            }
            d->Release();
        }
        l->Release();
    }
    if (SUCCEEDED(com)) CoUninitialize();
    return ergebnis;
}

std::optional<fs::path> ordner_waehlen(const std::string &titel, const fs::path &beginn) { return dialog(titel, beginn, true, "", {}); }
std::optional<fs::path> datei_waehlen(const std::string &titel, const std::string &art, const std::vector<std::string> &endungen, const fs::path &beginn) {
    return dialog(titel, beginn, false, art, endungen);
}

bool in_papierkorb(const fs::path &p) {
    std::wstring von = p.wstring();
    std::replace(von.begin(), von.end(), L'/', L'\\');
    von += L'\0';                          // die Liste endet mit zwei Nullen
    SHFILEOPSTRUCTW o{};
    o.hwnd = GetActiveWindow();
    o.wFunc = FO_DELETE;
    o.pFrom = von.c_str();
    // Ohne Papierkorb, etwa auf manchen USB-Sticks, fragt Windows vor dem endgültigen Löschen
    o.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_SILENT | FOF_NOERRORUI;
    std::error_code ec;
    return SHFileOperationW(&o) == 0 && !o.fAnyOperationsAborted && !fs::exists(p, ec);
}

void nimm_dateien(void *fenster, const std::string &endung, std::function<void(bool)> ueber, std::function<void(std::vector<fs::path>)> da) {
    auto *ablage = new Ablage(endung, ueber, da);
    RevokeDragDrop((HWND)fenster);          // das Ziel von winit, das Dateien nur verschluckt
    RegisterDragDrop((HWND)fenster, ablage);
    ablage->Release();
}

std::vector<fs::path> gog_ordner() {
    std::vector<fs::path> r;
    HKEY spiele;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\GOG.com\\Games", 0, KEY_READ | KEY_WOW64_32KEY, &spiele) != ERROR_SUCCESS) return r;
    wchar_t name[256];
    for (DWORD i = 0;; ++i) {
        DWORD n = 256;
        if (RegEnumKeyExW(spiele, i, name, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        wchar_t wert[1024];
        DWORD groesse = sizeof(wert);
        if (RegGetValueW(spiele, name, L"path", RRF_RT_REG_SZ, nullptr, wert, &groesse) == ERROR_SUCCESS) r.emplace_back(wert);
    }
    RegCloseKey(spiele);
    return r;
}

bool ist_programmordner(const fs::path &p) {
    for (REFKNOWNFOLDERID id : {FOLDERID_ProgramFiles, FOLDERID_ProgramFilesX86}) {
        PWSTR w = nullptr;
        bool drin = false;
        if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &w))) {
            std::wstring o = std::wstring(w) + L"\\";
            drin = _wcsnicmp(p.c_str(), o.c_str(), o.size()) == 0;
        }
        CoTaskMemFree(w);
        if (drin) return true;
    }
    return false;
}

std::string dos_pfad(const fs::path &p) {
    std::wstring w(1024, L'\0');
    DWORD n = GetShortPathNameW(p.c_str(), w.data(), (DWORD)w.size());
    w.resize(n < w.size() ? n : 0);
    return schmal(w.empty() ? p.wstring() : w, CP_ACP);
}

int bildschirm_breite() { return GetSystemMetrics(SM_CXSCREEN); }
int bildschirm_hoehe() { return GetSystemMetrics(SM_CYSCREEN); }

Flaeche arbeitsflaeche(int x, int y) {
    MONITORINFO m{};
    m.cbSize = sizeof m;
    if (!GetMonitorInfoW(MonitorFromPoint(POINT{x, y}, MONITOR_DEFAULTTONEAREST), &m)) return {};
    return {(int)m.rcWork.left, (int)m.rcWork.top, (int)(m.rcWork.right - m.rcWork.left), (int)(m.rcWork.bottom - m.rcWork.top)};
}

}
