// Bass Prism Link for Windows.
// When the player picks a cabinet IR on tone3000.com, the browser opens a bassprismfree://callback?... address.
// Windows starts this little program with that address; it drops the address in a file in the TONE3000 folder,
// where the Bass Prism pedal face (inside the music program) picks it up. It has no window and stops at once.
//
// Started with no address (for example by double-clicking it), it sets itself up for this Windows user
// (the installer does this for everyone; the .zip downloads need this one double-click).
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>

static int isIdChar(wchar_t c)
{
    return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'-' || c == L'_';
}

// the state=... value of the address (letters, digits, - and _ only; it names the file)
static int findState(const wchar_t* url, wchar_t* out, int max)
{
    const wchar_t* q = wcschr(url, L'?');
    while (q) {
        if (wcsncmp(q + 1, L"state=", 6) == 0) {
            int n = 0;
            for (const wchar_t* p = q + 7; isIdChar(*p) && n < max - 1; ++p) out[n++] = *p;
            out[n] = 0;
            return n;
        }
        q = wcschr(q + 1, L'&');
    }
    return 0;
}

static void makeDirs(wchar_t* path)
{
    for (wchar_t* p = path + 3; *p; ++p) {
        if (*p != L'\\') continue;
        *p = 0;
        CreateDirectoryW(path, NULL);
        *p = L'\\';
    }
    CreateDirectoryW(path, NULL);
}

static int setUp(void)
{
    wchar_t exe[MAX_PATH], cmd[MAX_PATH + 16];
    if (!GetModuleFileNameW(NULL, exe, MAX_PATH)) return 1;
    swprintf(cmd, MAX_PATH + 16, L"\"%ls\" \"%%1\"", exe);
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Classes\\bassprismfree", 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) != ERROR_SUCCESS) return 1;
    const wchar_t* name = L"URL:Bass Prism Link";
    RegSetValueExW(k, NULL, 0, REG_SZ, (const BYTE*)name, (DWORD)((wcslen(name) + 1) * sizeof(wchar_t)));
    RegSetValueExW(k, L"URL Protocol", 0, REG_SZ, (const BYTE*)L"", sizeof(wchar_t));
    RegCloseKey(k);
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Classes\\bassprismfree\\shell\\open\\command", 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) != ERROR_SUCCESS) return 1;
    RegSetValueExW(k, NULL, 0, REG_SZ, (const BYTE*)cmd, (DWORD)((wcslen(cmd) + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
    MessageBoxW(NULL, L"Bass Prism Link is set up.\n\nThe TONE3000 button on Bass Prism can now bring cabinet IRs "
                      L"from your web browser into the pedal.\n\nKeep this file where it is (if you move it, double-click it again).",
                L"Bass Prism Link", MB_OK | MB_ICONINFORMATION);
    return 0;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmdLine, int show)
{
    (void)inst; (void)prev; (void)cmdLine; (void)show;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return 1;
    if (argc < 2) return setUp();
    const wchar_t* url = argv[1];
    if (_wcsnicmp(url, L"bassprismfree:", 14) != 0 || wcslen(url) > 8000) return 1;
    wchar_t state[130];
    if (!findState(url, state, 130)) return 1;

    wchar_t dir[MAX_PATH], part[MAX_PATH], done[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"APPDATA", dir, MAX_PATH);
    if (n == 0 || n >= MAX_PATH - 80) return 1;
    wcscat(dir, L"\\HLG Audio Labs\\Bass Prism\\TONE3000\\inbox");
    makeDirs(dir);
    swprintf(part, MAX_PATH, L"%ls\\%ls.part", dir, state);
    swprintf(done, MAX_PATH, L"%ls\\%ls.url", dir, state);

    char utf8[24000];
    const int len = WideCharToMultiByte(CP_UTF8, 0, url, -1, utf8, sizeof(utf8), NULL, NULL);
    if (len <= 1) return 1;
    HANDLE f = CreateFileW(part, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 1;
    DWORD w = 0;
    const BOOL ok = WriteFile(f, utf8, (DWORD)(len - 1), &w, NULL);
    CloseHandle(f);
    if (!ok || !MoveFileExW(part, done, MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(part); return 1; }
    LocalFree(argv);
    return 0;
}
