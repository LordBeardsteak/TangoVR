#pragma once
static HANDLE g_log = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION g_logcs;
static void logf_(const char *fmt, ...) __attribute__((format(gnu_printf, 1, 2)));
static void logf_(const char *fmt, ...) {
    if (g_log == INVALID_HANDLE_VALUE) return;
    char b[1500]; SYSTEMTIME t; GetLocalTime(&t); DWORD w; va_list a;
    int n = snprintf(b, sizeof b, "%02d:%02d:%02d.%03d  ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_start(a, fmt); int m = vsnprintf(b + n, sizeof b - n - 3, fmt, a); va_end(a);
    if (m < 0) return;
    n += m; if (n > (int)sizeof b - 3) n = sizeof b - 3;
    b[n++] = '\r'; b[n++] = '\n';
    EnterCriticalSection(&g_logcs); WriteFile(g_log, b, (DWORD)n, &w, nullptr); LeaveCriticalSection(&g_logcs);
}
// Self-checks: each is logged once per change of state, and shown on the menu's Status page.
enum Check { C_HOOKS, C_PAD, C_CARD, C_XR, C_SESSION, C_FORMAT, C_FLIP, C_STEREO, C_IMAGES, C_DEPTH, C_CAM, C_HANDS, C_GUNS, C_ALIGN, C_SHOT_L, C_SHOT_R, C_ROOM, C_CROUCH, C_CLIMB, C_TWO, C_TOOL, C_ARMS, C_FLASH,
    NCHECKS };
static const char *CHECKNAME[NCHECKS] = {"Game hooks", "Virtual gamepad", "Graphics card", "OpenXR runtime", "Headset session", "Image format",
    "Camera axes", "Two eyes rendered", "Eye images not black", "Eyes differ (3D)", "Head camera", "Controllers tracked", "Pistols found",
    "Barrel alignment", "Left gun shot", "Right gun shot",
    "Room under the head", "Crouching", "Climbing camera", "Two-handed rifle", "Darts and cable", "Arms", "Muzzle flash",
};
static int g_check[NCHECKS];                       // 0 not yet, 1 pass, 2 fail
static char g_checkMsg[NCHECKS][160];
static void check(Check c, bool ok, const char *fmt, ...) __attribute__((format(gnu_printf, 3, 4)));
static void check(Check c, bool ok, const char *fmt, ...) {
    int s = ok ? 1 : 2; if (g_check[c] == s) return;
    g_check[c] = s; va_list a; va_start(a, fmt); vsnprintf(g_checkMsg[c], sizeof g_checkMsg[c], fmt, a); va_end(a);
    logf_("CHECK %s  %s: %s", ok ? "PASS" : "FAIL", CHECKNAME[c], g_checkMsg[c]);
}
