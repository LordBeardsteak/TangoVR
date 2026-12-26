/* TangoVR loader. Ships as version.dll beside TangoPC.exe.
 * Passes every version.dll call on to Windows, then loads the mod from this folder:
 * the TangoVR_Test<N>.dll with the highest N if there is one, otherwise TangoVR.dll.
 * TangoVR_loader.ini can name the file to load, for example  use=TangoVR.dll . use=off runs the plain game.
 */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static wchar_t g_dir[MAX_PATH + 64];
static size_t  g_dirlen;

static void say(const char *m, const wchar_t *w) {
    wcscpy(g_dir + g_dirlen, L"TangoVR_loader.log");
    HANDLE h = CreateFileW(g_dir, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    g_dir[g_dirlen] = 0;
    if (h == INVALID_HANDLE_VALUE) return;
    char b[700]; SYSTEMTIME t; GetLocalTime(&t); DWORD n;
    int k = snprintf(b, sizeof b, "%04d-%02d-%02d %02d:%02d:%02d  %s %ls\r\n", t.wYear, t.wMonth, t.wDay,
                     t.wHour, t.wMinute, t.wSecond, m, w ? w : L"");
    if (k > (int)sizeof b - 1) k = sizeof b - 1;
    if (k > 0) WriteFile(h, b, (DWORD)k, &n, NULL);
    CloseHandle(h);
}
static int test_number(const wchar_t *n) {              /* TangoVR_Test<N>.dll -> N, else -1 */
    if (_wcsnicmp(n, L"TangoVR_Test", 12)) return -1;
    int v = 0, d = 0; n += 12;
    while (*n >= L'0' && *n <= L'9' && d < 6) { v = v * 10 + (*n++ - L'0'); d++; }
    return d && !_wcsicmp(n, L".dll") ? v : -1;
}
static void load_mod(void) {
    wchar_t pick[128] = L"";
    wcscpy(g_dir + g_dirlen, L"TangoVR_loader.ini");
    GetPrivateProfileStringW(L"loader", L"use", L"", pick, 100, g_dir);
    g_dir[g_dirlen] = 0;
    if (!_wcsicmp(pick, L"off")) { say("Mod switched off in TangoVR_loader.ini", NULL); return; }
    if (pick[0] && test_number(pick) < 0 && _wcsicmp(pick, L"TangoVR.dll")) { say("Ignoring use= in the ini, not a TangoVR file name:", pick); pick[0] = 0; }
    if (!pick[0]) {
        WIN32_FIND_DATAW f; int best = -1;
        wcscpy(g_dir + g_dirlen, L"TangoVR_Test*.dll");
        HANDLE h = FindFirstFileW(g_dir, &f);
        g_dir[g_dirlen] = 0;
        if (h != INVALID_HANDLE_VALUE) {
            do { int v = test_number(f.cFileName);
                 if (v > best && wcslen(f.cFileName) < 100) { best = v; wcscpy(pick, f.cFileName); }
            } while (FindNextFileW(h, &f));
            FindClose(h);
        }
    }
    if (!pick[0]) {
        wcscpy(g_dir + g_dirlen, L"TangoVR.dll");
        if (GetFileAttributesW(g_dir) != INVALID_FILE_ATTRIBUTES) wcscpy(pick, L"TangoVR.dll");
        g_dir[g_dirlen] = 0;
    }
    if (!pick[0]) { say("TangoVR.dll was not found next to the game", NULL); return; }
    wcscpy(g_dir + g_dirlen, pick);
    HMODULE m = LoadLibraryW(g_dir);
    DWORD e = GetLastError();
    g_dir[g_dirlen] = 0;
    if (m) say("Loaded", pick);
    else { char b[64]; snprintf(b, sizeof b, "FAILED (Windows error %lu) loading", e); say(b, pick); }
}
/* ---- the real version.dll ---- */
static FARPROC real(const char *name) {
    static HMODULE h;
    if (!h) {
        wchar_t p[MAX_PATH + 16]; UINT n = GetSystemDirectoryW(p, MAX_PATH);
        if (!n || n >= MAX_PATH) return NULL;
        wcscpy(p + n, L"\\version.dll"); h = LoadLibraryW(p);
        if (!h) return NULL;
    }
    return GetProcAddress(h, name);
}
#define FWD(ret, name, params, args) \
    ret WINAPI my_##name params { static ret (WINAPI *f) params; \
        if (!f) f = (void *)real(#name); \
        if (!f) { SetLastError(ERROR_PROC_NOT_FOUND); return 0; } return f args; }
FWD(BOOL, GetFileVersionInfoA, (LPCSTR a, DWORD b, DWORD c, LPVOID d), (a,b,c,d))
FWD(BOOL, GetFileVersionInfoW, (LPCWSTR a, DWORD b, DWORD c, LPVOID d), (a,b,c,d))
FWD(BOOL, GetFileVersionInfoExA, (DWORD f0, LPCSTR a, DWORD b, DWORD c, LPVOID d), (f0,a,b,c,d))
FWD(BOOL, GetFileVersionInfoExW, (DWORD f0, LPCWSTR a, DWORD b, DWORD c, LPVOID d), (f0,a,b,c,d))
FWD(DWORD, GetFileVersionInfoSizeA, (LPCSTR a, LPDWORD b), (a,b))
FWD(DWORD, GetFileVersionInfoSizeW, (LPCWSTR a, LPDWORD b), (a,b))
FWD(DWORD, GetFileVersionInfoSizeExA, (DWORD f0, LPCSTR a, LPDWORD b), (f0,a,b))
FWD(DWORD, GetFileVersionInfoSizeExW, (DWORD f0, LPCWSTR a, LPDWORD b), (f0,a,b))
FWD(uintptr_t, GetFileVersionInfoByHandle, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d), (a,b,c,d))
FWD(BOOL, VerQueryValueA, (LPCVOID a, LPCSTR b, LPVOID *c, PUINT d), (a,b,c,d))
FWD(BOOL, VerQueryValueW, (LPCVOID a, LPCWSTR b, LPVOID *c, PUINT d), (a,b,c,d))
FWD(DWORD, VerLanguageNameA, (DWORD a, LPSTR b, DWORD c), (a,b,c))
FWD(DWORD, VerLanguageNameW, (DWORD a, LPWSTR b, DWORD c), (a,b,c))
FWD(DWORD, VerFindFileA, (DWORD a, LPSTR b, LPSTR c, LPSTR d, LPSTR e, PUINT g, LPSTR h, PUINT i), (a,b,c,d,e,g,h,i))
FWD(DWORD, VerFindFileW, (DWORD a, LPWSTR b, LPWSTR c, LPWSTR d, LPWSTR e, PUINT g, LPWSTR h, PUINT i), (a,b,c,d,e,g,h,i))
FWD(DWORD, VerInstallFileA, (DWORD a, LPSTR b, LPSTR c, LPSTR d, LPSTR e, LPSTR g, LPSTR h, PUINT i), (a,b,c,d,e,g,h,i))
FWD(DWORD, VerInstallFileW, (DWORD a, LPWSTR b, LPWSTR c, LPWSTR d, LPWSTR e, LPWSTR g, LPWSTR h, PUINT i), (a,b,c,d,e,g,h,i))


BOOL WINAPI DllMain(HINSTANCE self, DWORD why, LPVOID r) {
    (void)r;
    if (why == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        wchar_t p[MAX_PATH]; DWORD n = GetModuleFileNameW(NULL, p, MAX_PATH);
        wchar_t *s = (n && n < MAX_PATH) ? wcsrchr(p, L'\\') : NULL;
        if (!s || _wcsicmp(s + 1, L"TangoPC.exe")) return TRUE;      /* some other program */
        n = GetModuleFileNameW(self, g_dir, MAX_PATH);
        s = (n && n < MAX_PATH) ? wcsrchr(g_dir, L'\\') : NULL;
        if (!s) return TRUE;
        s[1] = 0; g_dirlen = (size_t)(s + 1 - g_dir);
        load_mod();
    }
    return TRUE;
}
