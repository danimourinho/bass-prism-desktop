// TONE3000 link for the pedal face (see T3KLink.hpp for the big picture).
// This file holds everything that talks to the system: folders and files, the browser, the curl program.
// windows.h is only included here, away from the drawing code (its names clash with it).
#if defined(_WIN32) && !defined(_CRT_RAND_S)
# define _CRT_RAND_S   // for rand_s (good random numbers); must come before any system header
#endif
#include "T3KLink.hpp"
#include "T3KCore.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#ifdef _WIN32
# include <stdlib.h>
# include <windows.h>
# include <shellapi.h>
# include <direct.h>
# include <cwchar>
# include "../../build/T3KHelper.hpp"   // bass-prism-link.exe itself (made by tools/bass-prism-link/Makefile)
#else
# include <cerrno>
# include <dirent.h>
# include <fcntl.h>
# include <signal.h>
# include <spawn.h>
# include <sys/stat.h>
# include <sys/types.h>
# include <sys/wait.h>
# include <unistd.h>
# ifdef __APPLE__
#  include <crt_externs.h>
#  include <dlfcn.h>
#  define T3K_ENVIRON (*_NSGetEnviron())
# else
extern char** environ;
#  define T3K_ENVIRON environ
# endif
#endif

namespace T3K {

static const char* const kStatusMark = "__T3K_STATUS__";
static const size_t kMaxDownload = 64u << 20;
#ifdef T3K_TESTING
static const char* const kSecure = "http";      // the pretend server in the tests has no https
#else
static const char* const kSecure = "https://";  // downloads only over https
#endif
static bool secureUrl(const std::string& u) { return u.compare(0, std::strlen(kSecure), kSecure) == 0; }

#ifdef _WIN32
static const char kSep = '\\';
static std::wstring wide(const std::string& s)
{
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
static std::string narrow(const wchar_t* w)
{
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return std::string();
    std::string s((size_t)n - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
    return s;
}
#else
static const char kSep = '/';
#endif

static double now()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// ---------------------------------------------------------------- folders and files

static void makeDirs(const std::string& path)
{
    for (size_t i = 1; i <= path.size(); ++i) {
        if (i != path.size() && path[i] != '/' && path[i] != '\\') continue;
        const std::string part = path.substr(0, i);
#ifdef _WIN32
        if (part.size() <= 2 && part.back() == ':') continue;   // "C:"
        _wmkdir(wide(part).c_str());
#else
        mkdir(part.c_str(), 0755);
#endif
    }
}

std::string dataDir()
{
    std::string d;
#ifdef _WIN32
    const wchar_t* app = _wgetenv(L"APPDATA");
    d = app ? narrow(app) : std::string("C:");
    d += "\\HLG Audio Labs\\Bass Prism\\TONE3000";
#elif defined(__APPLE__)
    const char* home = std::getenv("HOME");
    d = std::string(home ? home : "/tmp") + "/Library/Application Support/HLG Audio Labs/Bass Prism/TONE3000";
#else
    const char* xdg = std::getenv("XDG_DATA_HOME");
    const char* home = std::getenv("HOME");
    d = (xdg && *xdg) ? std::string(xdg) : std::string(home ? home : "/tmp") + "/.local/share";
    d += "/hlg-audio-labs/bass-prism/TONE3000";
#endif
    makeDirs(d);
    return d;
}

std::string toneDir(const std::string& toneId)
{
    return dataDir() + kSep + "irs" + kSep + safeId(toneId);
}

static FILE* openFile(const std::string& path, const char* mode)
{
#ifdef _WIN32
    return _wfopen(wide(path).c_str(), wide(mode).c_str());
#else
    return std::fopen(path.c_str(), mode);
#endif
}

bool readFile(const std::string& path, std::string& out, size_t maxBytes)
{
    out.clear();
    FILE* f = openFile(path, "rb");
    if (!f) return false;
    char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
        out.append(buf, n);
        if (out.size() > maxBytes) { std::fclose(f); out.clear(); return false; }
    }
    std::fclose(f);
    return true;
}

bool fileExists(const std::string& path)
{
    FILE* f = openFile(path, "rb");
    if (!f) return false;
    std::fclose(f);
    return true;
}

static void removeFile(const std::string& path)
{
#ifdef _WIN32
    _wremove(wide(path).c_str());
#else
    std::remove(path.c_str());
#endif
}

// write to a side file first, then swap it in: a reader never sees half a file
static bool writeFile(const std::string& path, const std::string& data, bool privateFile = false)
{
    const std::string part = path + ".part";
    FILE* f = openFile(part, "wb");
    if (!f) return false;
#ifndef _WIN32
    if (privateFile) fchmod(fileno(f), 0600);
#else
    (void)privateFile;
#endif
    const bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
    if (std::fclose(f) != 0 || !ok) { removeFile(part); return false; }
#ifdef _WIN32
    if (!MoveFileExW(wide(part).c_str(), wide(path).c_str(), MOVEFILE_REPLACE_EXISTING)) { removeFile(part); return false; }
#else
    if (std::rename(part.c_str(), path.c_str()) != 0) { removeFile(part); return false; }
#endif
    return true;
}

static std::string randomText(size_t bytes)
{
    std::string r;
#ifdef _WIN32
    while (r.size() < bytes) {
        unsigned int v = 0;
        if (rand_s(&v) != 0) v = (unsigned int)std::rand() ^ (unsigned int)GetTickCount();
        for (int i = 0; i < 4 && r.size() < bytes; ++i) r += (char)((v >> (i * 8)) & 0xff);
    }
#else
    FILE* f = std::fopen("/dev/urandom", "rb");
    if (f) {
        r.resize(bytes);
        if (std::fread(&r[0], 1, bytes, f) != bytes) r.clear();
        std::fclose(f);
    }
    if (r.size() != bytes) {   // should never happen
        r.clear();
        unsigned int seed = (unsigned int)std::time(nullptr) ^ (unsigned int)getpid();
        for (size_t i = 0; i < bytes; ++i) r += (char)(rand_r(&seed) & 0xff);
    }
#endif
    return base64url(r);
}

// ---------------------------------------------------------------- the browser and the link helper

#ifndef _WIN32
// runs a program and waits for it (only used for programs that return at once)
static int runAndWait(const char* const* argv)
{
    pid_t pid;
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
    const int rc = posix_spawnp(&pid, argv[0], &fa, nullptr, (char* const*)argv, T3K_ENVIRON);
    posix_spawn_file_actions_destroy(&fa);
    if (rc != 0) return -1;
    int st = 0;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
#endif

void openInBrowser(const std::string& url)
{
#ifdef _WIN32
    ShellExecuteW(nullptr, L"open", wide(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#elif defined(__APPLE__)
    const char* argv[] = { "/usr/bin/open", url.c_str(), nullptr };
    runAndWait(argv);
#else
    // xdg-open can wait for the browser to close, so it runs in the background
    const char* argv[] = { "/bin/sh", "-c", "xdg-open \"$1\" >/dev/null 2>&1 &", "sh", url.c_str(), nullptr };
    runAndWait(argv);
#endif
}

#ifdef _WIN32
// Windows must send bassprism:// addresses to Bass Prism Link (bass-prism-link.exe). The installer does that.
// Without the installer (the zip downloads, or a plugin copied by hand) the pedal does it itself: the helper is built
// into the plugin, goes into the TONE3000 folder and is set up for this Windows user only.

// the helper that bassprism:// addresses open now, if it is really there
static bool linkInstalled()
{
    wchar_t cmd[1024] = {};
    DWORD size = sizeof(cmd) - sizeof(wchar_t);
    if (RegGetValueW(HKEY_CLASSES_ROOT, L"bassprism\\shell\\open\\command", nullptr, RRF_RT_REG_SZ, nullptr, cmd, &size) != ERROR_SUCCESS) return false;
    if (cmd[0] != L'"') return false;
    wchar_t* const end = std::wcschr(cmd + 1, L'"');
    if (!end) return false;
    *end = 0;
    const DWORD a = GetFileAttributesW(cmd + 1);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static bool setUserKey(const wchar_t* key, const wchar_t* name, const std::wstring& value)
{
    return RegSetKeyValueW(HKEY_CURRENT_USER, key, name, REG_SZ, value.c_str(), (DWORD)((value.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

static bool setUpWindowsLink()
{
    if (linkInstalled()) return true;
    const std::string exe = dataDir() + "\\bass-prism-link.exe";
    const std::string mine((const char*)T3KHelper::data, sizeof(T3KHelper::data));
    std::string there;
    if ((!readFile(exe, there) || there != mine) && !writeFile(exe, mine)) return false;
    return setUserKey(L"Software\\Classes\\bassprism", nullptr, L"URL:Bass Prism Link")
        && setUserKey(L"Software\\Classes\\bassprism", L"URL Protocol", L"")
        && setUserKey(L"Software\\Classes\\bassprism\\shell\\open\\command", nullptr, L"\"" + wide(exe) + L"\" \"%1\"")
        && linkInstalled();
}
#ifdef T3K_TESTING
bool setUpLinkForTest() { return setUpWindowsLink(); }
#endif
#elif defined(__APPLE__)
// The installer puts the helper app in /Library/Application Support/HLG Audio Labs/Bass Prism/ (the zip's
// steps can also put it in the same folder of the user's own Library). Every plugin also carries a copy inside itself,
// so a plugin that was copied by hand works too. Telling macOS about it once per session
// makes sure the browser finds it.
static bool macLinkReady()
{
    const char* home = std::getenv("HOME");
    const std::string tail = "/Library/Application Support/HLG Audio Labs/Bass Prism/Bass Prism Link.app";
    std::string inside;   // .../bass-prism.vst3/Contents/MacOS/bass-prism -> .../Contents/Resources/Bass Prism Link.app
    Dl_info me;
    if (dladdr((const void*)&kStatusMark, &me) != 0 && me.dli_fname != nullptr) {
        const std::string bin = me.dli_fname;
        const size_t cut = bin.rfind("/Contents/MacOS/");
        if (cut != std::string::npos) inside = bin.substr(0, cut) + "/Contents/Resources/Bass Prism Link.app";
    }
    const std::string places[3] = { std::string(home ? home : "/nonexistent") + tail, tail, inside };
    for (const std::string& app : places) {
        if (!fileExists(app + "/Contents/Info.plist")) continue;
        static bool registered = false;
        if (!registered) {
            registered = true;
            // some ways of unzipping lose the "this is a program" mark (only possible to fix on the user's own copy)
            const std::string prog = app + "/Contents/MacOS/bass-prism-link";
            if (access(prog.c_str(), X_OK) != 0) chmod(prog.c_str(), 0755);
            const char* argv[] = { "/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister",
                                   "-f", app.c_str(), nullptr };
            runAndWait(argv);
        }
        return true;
    }
    return false;
}
#ifdef T3K_TESTING
bool setUpLinkForTest() { return macLinkReady(); }
#endif
#else
// Linux has no installer: the pedal face sets up the link itself (a tiny script + a .desktop entry for this user)
static void setUpLinuxLink()
{
    const std::string dir = dataDir();
    const std::string script = dir + "/bass-prism-link.sh";
    writeFile(script,
        "#!/bin/sh\n"
        "# Bass Prism Link: catches bassprism:// addresses from the browser and hands them to Bass Prism.\n"
        "u=\"$1\"\n"
        "s=$(printf '%s' \"$u\" | sed -n 's/.*[?&]state=\\([A-Za-z0-9_-]*\\).*/\\1/p')\n"
        "[ -n \"$s\" ] || exit 0\n"
        "d=\"$(dirname \"$0\")/inbox\"\n"
        "mkdir -p \"$d\" && printf '%s' \"$u\" > \"$d/$s.part\" && mv -f \"$d/$s.part\" \"$d/$s.url\"\n");
    // Exec= quoting rules of .desktop files: inside "...", \ " ` $ need a backslash, and that backslash is doubled
    std::string q;
    for (char c : script) {
        if (c == '"' || c == '`' || c == '$' || c == '\\') q += "\\\\";
        q += c;
    }
    const char* xdg = std::getenv("XDG_DATA_HOME");
    const char* home = std::getenv("HOME");
    const std::string apps = ((xdg && *xdg) ? std::string(xdg) : std::string(home ? home : "/tmp") + "/.local/share") + "/applications";
    makeDirs(apps);
    writeFile(apps + "/bass-prism-link.desktop",
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Bass Prism Link\n"
        "Comment=Brings TONE3000 cabinet IRs into Bass Prism\n"
        "Exec=/bin/sh \"" + q + "\" %u\n"
        "NoDisplay=true\n"
        "Terminal=false\n"
        "MimeType=x-scheme-handler/bassprism;\n");
    const char* argv[] = { "/bin/sh", "-c",
        "xdg-mime default bass-prism-link.desktop x-scheme-handler/bassprism; "
        "update-desktop-database \"$1\" 2>/dev/null; true", "sh", apps.c_str(), nullptr };
    runAndWait(argv);
}
#endif

// ---------------------------------------------------------------- talking to TONE3000 (through curl)

struct Reply { int status = 0; std::string body; };

// a value in a curl settings file: in quotes, with \ and " escaped, no line breaks
static std::string cfgQuote(const std::string& v)
{
    std::string o = "\"";
    for (char c : v) {
        if (c == '\\' || c == '"') { o += '\\'; o += c; }
        else if (c != '\n' && c != '\r') o += c;
    }
    return o + "\"";
}

struct Worker {
    Link& link;

    // runs curl with its settings given on its input (so no secret shows in the program list,
    // and no file name with accents has to pass through the command line); returns curl's exit code
    int runCurl(const std::string& cfg, std::string& out)
    {
        out.clear();
#ifdef _WIN32
        wchar_t sys[MAX_PATH];
        const UINT n = GetSystemDirectoryW(sys, MAX_PATH);   // a 32-bit plugin gets SysWOW64: it has curl.exe too
        const std::wstring exe = std::wstring(sys, n) + L"\\curl.exe";
        SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
        HANDLE inR, inW, outR, outW;
        if (!CreatePipe(&inR, &inW, &sa, 0)) return -1;
        if (!CreatePipe(&outR, &outW, &sa, 0)) { CloseHandle(inR); CloseHandle(inW); return -1; }
        SetHandleInformation(inW, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(outR, HANDLE_FLAG_INHERIT, 0);
        HANDLE nul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
        STARTUPINFOW si;
        ZeroMemory(&si, sizeof(si));
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = inR; si.hStdOutput = outW; si.hStdError = nul;
        PROCESS_INFORMATION pi;
        ZeroMemory(&pi, sizeof(pi));
        std::wstring cmd = L"\"" + exe + L"\" -K -";
        std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
        cmdBuf.push_back(0);
        const BOOL ok = CreateProcessW(exe.c_str(), cmdBuf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                       nullptr, nullptr, &si, &pi);
        CloseHandle(inR); CloseHandle(outW);
        if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
        if (!ok) { CloseHandle(inW); CloseHandle(outR); return -2; }
        {
            std::lock_guard<std::mutex> g(link.fProcLock);
            link.fProc = (intptr_t)pi.hProcess;
            if (link.fCancel) TerminateProcess(pi.hProcess, 1);
        }
        DWORD w = 0;
        WriteFile(inW, cfg.data(), (DWORD)cfg.size(), &w, nullptr);
        CloseHandle(inW);
        char buf[65536];
        DWORD r = 0;
        while (ReadFile(outR, buf, sizeof(buf), &r, nullptr) && r > 0) {
            out.append(buf, r);
            if (out.size() > kMaxDownload) { TerminateProcess(pi.hProcess, 1); break; }
        }
        CloseHandle(outR);
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        {
            std::lock_guard<std::mutex> g(link.fProcLock);
            link.fProc = 0;
        }
        CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
        return (int)code;
#else
        int inP[2], outP[2];
        if (pipe(inP) != 0) return -1;
        if (pipe(outP) != 0) { close(inP[0]); close(inP[1]); return -1; }
        for (int fd : { inP[0], inP[1], outP[0], outP[1] }) fcntl(fd, F_SETFD, FD_CLOEXEC);
#ifdef F_SETNOSIGPIPE
        fcntl(inP[1], F_SETNOSIGPIPE, 1);
#endif
        posix_spawn_file_actions_t fa;
        posix_spawn_file_actions_init(&fa);
        posix_spawn_file_actions_adddup2(&fa, inP[0], 0);
        posix_spawn_file_actions_adddup2(&fa, outP[1], 1);
        posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
        const char* argv[] = { "curl", "-K", "-", nullptr };
        pid_t pid = 0;
        int rc = posix_spawn(&pid, "/usr/bin/curl", &fa, nullptr, (char* const*)argv, T3K_ENVIRON);
        if (rc != 0) rc = posix_spawnp(&pid, "curl", &fa, nullptr, (char* const*)argv, T3K_ENVIRON);
        posix_spawn_file_actions_destroy(&fa);
        close(inP[0]); close(outP[1]);
        if (rc != 0) { close(inP[1]); close(outP[0]); return -2; }
        {
            std::lock_guard<std::mutex> g(link.fProcLock);
            link.fProc = (intptr_t)pid;
            if (link.fCancel) kill(pid, SIGKILL);
        }
        // the settings are small: they fit in the pipe, so this never waits for curl
        size_t done = 0;
        while (done < cfg.size()) {
            const ssize_t w = write(inP[1], cfg.data() + done, cfg.size() - done);
            if (w < 0 && errno == EINTR) continue;
            if (w <= 0) break;
            done += (size_t)w;
        }
        close(inP[1]);
        char buf[65536];
        for (;;) {
            const ssize_t r = read(outP[0], buf, sizeof(buf));
            if (r < 0 && errno == EINTR) continue;
            if (r <= 0) break;
            out.append(buf, (size_t)r);
            if (out.size() > kMaxDownload) { kill(pid, SIGKILL); break; }
        }
        close(outP[0]);
        int st = 0;
        while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
        {
            std::lock_guard<std::mutex> g(link.fProcLock);
            link.fProc = 0;
        }
        return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
#endif
    }

    // one web request; form fields make it a POST
    Reply request(const std::string& url, const std::string& token,
                  const std::vector<std::pair<std::string, std::string>>& form = {}, bool json = true)
    {
        std::string cfg;
        cfg += "url = " + cfgQuote(url) + "\n";
#ifndef T3K_TESTING
        cfg += "proto = \"=https\"\nproto-redir = \"=https\"\n";   // only ever https, also when a link forwards elsewhere
#endif
        cfg += "silent\nlocation\nmax-redirs = 5\nconnect-timeout = 20\nmax-time = 180\n";
        cfg += "user-agent = \"BassPrism/1.3.1 (HLG Audio Labs)\"\n";
        cfg += std::string("write-out = \"\\n") + kStatusMark + "%{http_code}\"\n";
        if (json) cfg += "header = \"Accept: application/json\"\n";
        if (!token.empty()) cfg += "header = " + cfgQuote("Authorization: Bearer " + token) + "\n";
        for (const auto& f : form) cfg += "data-urlencode = " + cfgQuote(f.first + "=" + f.second) + "\n";
        Reply r;
        const int code = runCurl(cfg, r.body);
        if (code == -2) { r.status = -2; r.body.clear(); return r; }   // no curl on this computer
        const std::string mark = std::string("\n") + kStatusMark;
        const size_t at = r.body.rfind(mark);
        if (at == std::string::npos) { r.status = 0; r.body.clear(); return r; }
        r.status = std::atoi(r.body.c_str() + at + mark.size());
        r.body.resize(at);
        if (code != 0 && r.status == 0) r.body.clear();
        return r;
    }

    // ---- the sign-in (tokens are kept in session.txt in the TONE3000 folder, for this computer user only)
    static std::string sessionPath() { return dataDir() + kSep + "session.txt"; }

    static bool saveSession(const Json& j, const std::string& oldRefresh)
    {
        const std::string access = j["access_token"].str();
        if (access.empty()) return false;
        std::string refresh = j["refresh_token"].str();
        if (refresh.empty()) refresh = oldRefresh;
        const long expires = std::atol(j["expires_in"].str().c_str());
        const long long at = (long long)std::time(nullptr) + (expires > 0 ? expires : 3600);
        return writeFile(sessionPath(), access + "\n" + refresh + "\n" + std::to_string(at) + "\n", true);
    }

    static void readSession(std::string& access, std::string& refresh, long long& expiresAt)
    {
        std::string s;
        access.clear(); refresh.clear(); expiresAt = 0;
        if (!readFile(sessionPath(), s, 64 * 1024)) return;
        const size_t a = s.find('\n');
        const size_t b = a == std::string::npos ? a : s.find('\n', a + 1);
        if (b == std::string::npos) return;
        access = s.substr(0, a);
        refresh = s.substr(a + 1, b - a - 1);
        expiresAt = std::atoll(s.c_str() + b + 1);
    }

    bool exchange(const std::string& code, const std::string& verifier)
    {
        const Reply r = request(std::string(kSite) + "/api/v1/oauth/token", std::string(), {
            { "grant_type", "authorization_code" }, { "code", code }, { "code_verifier", verifier },
            { "redirect_uri", kRedirect }, { "client_id", kClientId } });
        return r.status == 200 && saveSession(Json::parse(r.body), std::string());
    }

    // a working access token, refreshed when it is about to run out; "" = the player must sign in again
    std::string accessToken(bool forceRefresh = false)
    {
        std::string access, refresh;
        long long expiresAt;
        readSession(access, refresh, expiresAt);
        if (!forceRefresh && !access.empty() && (long long)std::time(nullptr) < expiresAt - 60) return access;
        if (refresh.empty()) return std::string();
        const Reply r = request(std::string(kSite) + "/api/v1/oauth/token", std::string(), {
            { "grant_type", "refresh_token" }, { "refresh_token", refresh }, { "client_id", kClientId } });
        if (r.status == 200 && saveSession(Json::parse(r.body), refresh)) {
            readSession(access, refresh, expiresAt);
            return access;
        }
        if (r.status == 400 || r.status == 401) signOut();   // the sign-in ran out: start again
        return std::string();
    }

    // a TONE3000 request with the player's token (tries a fresh token once if the old one is refused)
    Reply api(const std::string& path, std::string& token)
    {
        Reply r = request(std::string(kSite) + path, token);
        if (r.status == 401) {
            token = accessToken(true);
            if (!token.empty()) r = request(std::string(kSite) + path, token);
        }
        return r;
    }

    enum Result { kOk, kSignIn, kError };

    static std::string httpProblem(const Reply& r)
    {
        if (r.status == -2) return "curl is missing on this computer";
        if (r.status == 0) return "Could not reach TONE3000. Check the internet connection";
        if (r.status == 429) return "TONE3000 is busy. Try again in a minute";
        return "TONE3000 answered with error " + std::to_string(r.status);
    }

    // fetch the tone, its IR list and the chosen IR (and the tone picture); path = the saved IR file
    Result getIr(const std::string& toneId, const std::string& wantModel, std::string& path, std::string& problem)
    {
        std::string token = accessToken();
        if (token.empty()) return kSignIn;
        const std::string id = safeId(toneId);
        if (id.empty()) { problem = "TONE3000 sent an unknown tone"; return kError; }

        Reply tone = api("/api/v1/tones/" + id, token);
        if (tone.status == 401 || tone.status == 403) return kSignIn;
        if (tone.status != 200) { problem = httpProblem(tone); return kError; }
        const Json toneJson = Json::parse(tone.body);
        if (toneJson.type != Json::Object) { problem = "TONE3000 sent something unexpected"; return kError; }

        Reply models = api("/api/v1/models?tone_id=" + id + "&page_size=100", token);
        if (models.status == 401 || models.status == 403) return kSignIn;
        if (models.status != 200) { problem = httpProblem(models); return kError; }
        const Json modelsJson = Json::parse(models.body);
        const Json& list = modelsJson.type == Json::Array ? modelsJson : modelsJson["data"];
        if (list.items.empty()) { problem = "This tone has no IR files"; return kError; }

        const Json* pick = &list.items[0];
        for (const Json& m : list.items)
            if (!wantModel.empty() && safeId(m["id"].str()) == safeId(wantModel)) { pick = &m; break; }
        const std::string modelId = safeId((*pick)["id"].str());
        const std::string modelUrl = (*pick)["model_url"].str();
        if (modelId.empty() || !secureUrl(modelUrl)) { problem = "TONE3000 sent an unknown IR"; return kError; }

        const std::string dir = toneDir(id);
        makeDirs(dir);
        writeFile(dir + kSep + "tone.json", tone.body);
        writeFile(dir + kSep + "models.json", models.body);

        const Reply ir = request(modelUrl, token, {}, false);
        if (ir.status == 401 || ir.status == 403) return kSignIn;
        if (ir.status != 200) { problem = httpProblem(ir); return kError; }
        if (ir.body.size() < 44 || ir.body.compare(0, 4, "RIFF") != 0 || ir.body.compare(8, 4, "WAVE") != 0) {
            problem = "This IR is not a WAV file, so the pedal cannot use it";
            return kError;
        }
        path = dir + kSep + modelId + ".wav";
        if (!writeFile(path, ir.body)) { problem = "Could not save the IR file"; return kError; }

        // the tone picture (shown on the pedal). Not sent with the sign-in token: it may live on another server.
        const std::string img = toneJson["images"].at(0).str();
        if (secureUrl(img)) {
            const Reply pic = request(img, std::string(), {}, false);
            if (pic.status == 200 && !pic.body.empty()) writeFile(dir + kSep + "image", pic.body);
        }
        return kOk;
    }
};

// ---------------------------------------------------------------- tones that were downloaded before

bool loadTone(const std::string& toneId, ToneInfo& out)
{
    out = ToneInfo();
    const std::string dir = toneDir(toneId);
    std::string s;
    if (!readFile(dir + kSep + "tone.json", s)) return false;
    const Json t = Json::parse(s);
    if (t.type != Json::Object) return false;
    out.id = safeId(toneId);
    out.title = t["title"].str();
    const Json& gear = t["gear"];
    if (gear.type == Json::Array) {
        for (const Json& g : gear.items) out.gear += (out.gear.empty() ? "" : ", ") + gearLabel(g.str());
    } else out.gear = gearLabel(gear.str());
    out.format = formatLabel(t["format"].str());
    const Json& user = t["user"];
    out.creator = user["display_name"].str();
    if (out.creator.empty()) out.creator = user["username"].str();
    out.license = t["license"].str();
    out.url = t["url"].str();
    out.description = t["description"].str();
    if (fileExists(dir + kSep + "image")) out.imagePath = dir + kSep + "image";
    if (readFile(dir + kSep + "models.json", s)) {
        const Json mj = Json::parse(s);
        const Json& list = mj.type == Json::Array ? mj : mj["data"];
        for (const Json& m : list.items) {
            const std::string id = safeId(m["id"].str());
            if (!id.empty()) out.models.emplace_back(id, m["name"].str());
        }
    }
    return true;
}

bool parseIrPath(const std::string& path, std::string& toneId, std::string& modelId)
{
    std::vector<std::string> parts;
    std::string cur;
    for (char c : path) {
        if (c == '/' || c == '\\') { if (!cur.empty()) parts.push_back(cur); cur.clear(); }
        else cur += c;
    }
    if (!cur.empty()) parts.push_back(cur);
    if (parts.size() < 4) return false;
    std::string top = parts[parts.size() - 4];
    for (char& c : top) if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    if (top != "TONE3000" || parts[parts.size() - 3] != "irs") return false;
    std::string file = parts.back();
    if (file.size() < 5 || file.compare(file.size() - 4, 4, ".wav") != 0) return false;
    toneId = safeId(parts[parts.size() - 2]);
    modelId = safeId(file.substr(0, file.size() - 4));
    return !toneId.empty() && !modelId.empty();
}

// ---------------------------------------------------------------- the IRs on this computer

std::string libraryDir()
{
    const std::string d = dataDir();   // .../Bass Prism/TONE3000 -> .../Bass Prism/IRs
    const std::string lib = d.substr(0, d.find_last_of("/\\") + 1) + "IRs";
    makeDirs(lib);
    return lib;
}

// the names in a folder (hidden ones left out)
static std::vector<std::string> namesIn(const std::string& dir)
{
    std::vector<std::string> out;
#ifdef _WIN32
    WIN32_FIND_DATAW fd;
    const HANDLE h = FindFirstFileW(wide(dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do { const std::string n = narrow(fd.cFileName); if (!n.empty() && n[0] != '.') out.push_back(n); } while (FindNextFileW(h, &fd));
    FindClose(h);
#else
    DIR* const d = opendir(dir.c_str());
    if (!d) return out;
    while (const dirent* e = readdir(d)) if (e->d_name[0] != '.') out.push_back(e->d_name);
    closedir(d);
#endif
    return out;
}

static std::string lower(std::string s)
{
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
    return s;
}

static bool isWavName(const std::string& n) { return n.size() > 4 && lower(n.substr(n.size() - 4)) == ".wav"; }

std::vector<IrItem> listIrs()
{
    std::vector<IrItem> own, tones;
    const std::string lib = libraryDir(), irs = dataDir() + kSep + "irs";
    for (const std::string& n : namesIn(lib))
        if (isWavName(n)) own.push_back({ lib + kSep + n, n.substr(0, n.size() - 4), std::string() });
    for (const std::string& id : namesIn(irs)) {
        ToneInfo t;
        loadTone(id, t);
        for (const std::string& n : namesIn(irs + kSep + id)) {
            if (!isWavName(n)) continue;
            IrItem it { irs + kSep + id + kSep + n, n.substr(0, n.size() - 4), t.title.empty() ? std::string("TONE3000") : t.title };
            for (const auto& m : t.models) if (m.first == it.name && !m.second.empty()) { it.name = m.second; break; }
            tones.push_back(it);
        }
    }
    auto byName = [](const IrItem& a, const IrItem& b) {
        const std::string ta = lower(a.tone), tb = lower(b.tone);
        return ta != tb ? ta < tb : lower(a.name) < lower(b.name);
    };
    std::sort(own.begin(), own.end(), byName);
    std::sort(tones.begin(), tones.end(), byName);
    own.insert(own.end(), tones.begin(), tones.end());
    return own;
}

std::string addToLibrary(const std::string& path)
{
    const size_t cut = path.find_last_of("/\\");
    const std::string dir = cut == std::string::npos ? std::string() : path.substr(0, cut), lib = libraryDir();
    std::string toneId, modelId;
    if (dir == lib || parseIrPath(path, toneId, modelId)) return path;   // already one of ours
    std::string data, there;
    if (!readFile(path, data) || data.size() < 44 || data.compare(0, 4, "RIFF") != 0 || data.compare(8, 4, "WAVE") != 0) return std::string();
    std::string stem = cut == std::string::npos ? path : path.substr(cut + 1);
    if (isWavName(stem)) stem.resize(stem.size() - 4);
    if (stem.empty() || stem[0] == '.') stem = "IR " + stem;
    for (int i = 1; i < 1000; ++i) {   // another file with this name: "name (2)", "name (3)"...
        const std::string to = lib + kSep + stem + (i > 1 ? " (" + std::to_string(i) + ")" : std::string()) + ".wav";
        if (!fileExists(to)) return writeFile(to, data) ? to : std::string();
        if (readFile(to, there) && there == data) return to;             // the very same IR is already there
    }
    return std::string();
}

bool signedIn()
{
    std::string access, refresh;
    long long expiresAt;
    Worker::readSession(access, refresh, expiresAt);
    return !refresh.empty() || (!access.empty() && (long long)std::time(nullptr) < expiresAt - 60);
}

void signOut()
{
    removeFile(Worker::sessionPath());
}

std::string gearLabel(const std::string& g)
{
    if (g == "cab") return "Cab";
    if (g == "amp") return "Amp";
    if (g == "amp-cab" || g == "full-rig") return "Amp + Cab";
    if (g == "pedal") return "Pedal";
    if (g == "outboard") return "Outboard";
    if (g == "space") return "Space";
    if (g == "experimental") return "Experimental";
    if (g == "ir") return "IR";
    std::string s = g;
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 32);
    return s;
}

std::string formatLabel(const std::string& f)
{
    if (f == "ir") return "IR";
    if (f == "nam") return "NAM";
    std::string s = f;
    for (char& c : s) {   // also licences: "cc-by-nc" -> "CC BY NC"
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        else if (c == '-' || c == '_') c = ' ';
    }
    return s;
}

// ---------------------------------------------------------------- Link

Link::Link()
{
    std::srand((unsigned int)std::time(nullptr));
}

Link::~Link()
{
    cancel();
    joinWorker();
}

Link::Phase Link::phase() const { std::lock_guard<std::mutex> g(fLock); return fPhase; }
std::string Link::message() const { std::lock_guard<std::mutex> g(fLock); return fMessage; }
std::string Link::resultPath() const { std::lock_guard<std::mutex> g(fLock); return fResult; }

void Link::clear()
{
    std::lock_guard<std::mutex> g(fLock);
    if (fPhase == kDone || fPhase == kFailed) { fPhase = kIdle; fMessage.clear(); fResult.clear(); }
}

void Link::finish(Phase ph, const std::string& msg, const std::string& path)
{
    std::lock_guard<std::mutex> g(fLock);
    if (fCancel) { fPhase = kIdle; fMessage.clear(); fResult.clear(); return; }
    fPhase = ph; fMessage = msg; fResult = path;
}

void Link::joinWorker()
{
    if (fWorker.joinable()) fWorker.join();
}

void Link::browse()
{
    const Phase p = phase();
    if (p == kBrowser || p == kWorking) return;
    startBrowser("select_tone", std::string(), std::string());
}

void Link::load(const std::string& toneId, const std::string& modelId)
{
    const Phase p = phase();
    if (p == kBrowser || p == kWorking) return;
    fWantTone = toneId; fWantModel = modelId;
    if (!signedIn()) startBrowser("load_tone", toneId, modelId);
    else startWorker(2, toneId, modelId, std::string());
}

void Link::cancel()
{
    {
        std::lock_guard<std::mutex> g(fLock);
        if (fPhase == kBrowser) { fPhase = kIdle; fMessage.clear(); }
    }
    if (!fWorkerDone) {
        fCancel = true;
        std::lock_guard<std::mutex> g(fProcLock);
        if (fProc != 0) {
#ifdef _WIN32
            TerminateProcess((HANDLE)fProc, 1);
#else
            kill((pid_t)fProc, SIGKILL);
#endif
        }
    }
}

void Link::startBrowser(const char* prompt, const std::string& toneId, const std::string& modelId)
{
#ifdef _WIN32
    if (!setUpWindowsLink()) {
        finish(kFailed, "Bass Prism Link could not be set up. Double-click bass-prism-link.exe from the download, then try again");
        return;
    }
#elif defined(__APPLE__)
    if (!macLinkReady()) {
        finish(kFailed, "Bass Prism Link is missing. Install Bass Prism with the .pkg installer, then try again");
        return;
    }
#else
    setUpLinuxLink();
#endif
    fState = randomText(18);
    fVerifier = randomText(48);
    fWantTone = toneId; fWantModel = modelId;
    std::string url = std::string(kSite) + "/api/v1/oauth/authorize"
        + "?client_id=" + urlEncode(kClientId)
        + "&redirect_uri=" + urlEncode(kRedirect)
        + "&response_type=code"
        + "&code_challenge=" + base64url(sha256(fVerifier))
        + "&code_challenge_method=S256"
        + "&state=" + fState
        + "&prompt=" + prompt;
    if (toneId.empty()) url += "&gears=cab&format=ir";   // cabinet IRs only
    else url += "&tone_id=" + urlEncode(safeId(toneId));
    makeDirs(dataDir() + kSep + "inbox");
    {
        std::lock_guard<std::mutex> g(fLock);
        fPhase = kBrowser;
        fMessage = "Finish in your web browser";
        fResult.clear();
    }
    fBrowserStart = now();
    openInBrowser(url);
}

void Link::startWorker(int job, const std::string& a, const std::string& b, const std::string& c)
{
    joinWorker();
    fCancel = false;
    fNeedSignIn = false;
    {
        std::lock_guard<std::mutex> g(fLock);
        fPhase = kWorking;
        fMessage = "Getting the IR from TONE3000";
        fResult.clear();
    }
    fWorkerDone = false;
    fWorker = std::thread(&Link::work, this, job, a, b, c);
}

// on the background thread. job 1: the browser answered (a = the bassprism:// address, b = PKCE verifier,
// c = the IR wanted); job 2: download IR b of tone a with the saved sign-in.
void Link::work(int job, std::string a, std::string b, std::string c)
{
#if !defined(_WIN32) && !defined(__APPLE__)
    // if curl stops early, writing to it must give an error here, never a signal that could close the music program
    sigset_t noPipe;
    sigemptyset(&noPipe);
    sigaddset(&noPipe, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &noPipe, nullptr);
#endif
    Worker w { *this };
    std::string toneId, model, path, problem;
    if (job == 1) {
        const std::string code = queryValue(a, "code");
        const std::string error = queryValue(a, "error");
        const bool canceled = queryValue(a, "canceled") == "true";
        toneId = queryValue(a, "tone_id");
        model = c;
        if (!code.empty() && !w.exchange(code, b)) {
            finish(kFailed, "Could not sign in to TONE3000");
            fWorkerDone = true;
            return;
        }
        if (toneId.empty()) {
            if (canceled) finish(kIdle, std::string());
            else finish(kFailed, error.empty() ? "No IR was picked" : "TONE3000 sign-in did not finish");
            fWorkerDone = true;
            return;
        }
    } else {
        toneId = a;
        model = b;
    }
    const Worker::Result r = w.getIr(toneId, model, path, problem);
    if (r == Worker::kOk) finish(kDone, std::string(), path);
    else if (r == Worker::kSignIn) {
        if (job == 1) finish(kFailed, "TONE3000 did not allow this download");
        else fNeedSignIn = true;   // stays "working": idle() opens the browser to sign in again
    } else finish(kFailed, problem);
    fWorkerDone = true;
}

void Link::idle()
{
    if (fWorkerDone && fWorker.joinable()) {
        fWorker.join();
        if (fNeedSignIn) {   // the saved sign-in no longer works: sign in again for this tone
            fNeedSignIn = false;
            if (fCancel) finish(kIdle, std::string());   // ...unless the player pressed Cancel meanwhile
            else startBrowser("load_tone", fWantTone, fWantModel);
            return;
        }
    }
    if (phase() != kBrowser) return;
    const double t = now();
    if (t - fLastPoll < 0.3) return;
    fLastPoll = t;
    const std::string file = dataDir() + kSep + "inbox" + kSep + fState + ".url";
    std::string url;
    if (readFile(file, url, 16 * 1024)) {
        removeFile(file);
        if (queryValue(url, "state") == fState) startWorker(1, url, fVerifier, fWantModel);
        return;
    }
    if (t - fBrowserStart > 20 * 60) finish(kFailed, "Timed out waiting for the browser");
}

} // namespace T3K
