// In-headset settings menu: drawn with GDI, shown as a floating panel. Edits apply at once and are saved to TangoVR.ini.
#pragma once
constexpr int MW = 1024, MH = 768;
static uint32_t *g_mpx; static HDC g_mdc; static bool g_mdirty; static int g_page = -1, g_sel, g_top; static Q4 g_menuQ{0, 0, 0, 1}; static V3 g_menuP{0, 0, -1};
static float g_menuTap; static bool g_padBlock; static bool g_dotOk;
static bool dotReady() {
    if (g_dotOk) return true;
    static uint32_t px[32 * 32];
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { float d = sqrtf((x - 15.5f) * (x - 15.5f) + (y - 15.5f) * (y - 15.5f)), a = std::max(0.f, std::min(1.f, 13 - d)); px[y * 32 + x] = ((uint32_t)(a * 230) << 24) | (d < 6 ? 0xFFFFFF : 0xFF5030); }
    return g_dotOk = uploadTo(g_dot, px, 32, 32, "aim dot");
}
static int pageItems(int p, int *out) { int n = 0; for (int i = 0; i < NITEMS; i++) if (!strcmp(ITEMS[i].page, PAGES[p])) out[n++] = i; return n; }
static void text(int x, int y, COLORREF c, const char *s, UINT al = TA_LEFT) { SetTextColor(g_mdc, c); SetTextAlign(g_mdc, al); TextOutA(g_mdc, x, y, s, (int)strlen(s)); }
static void box(int x, int y, int w, int h, COLORREF c) { RECT r{x, y, x + w, y + h}; HBRUSH b = CreateSolidBrush(c); FillRect(g_mdc, &r, b); DeleteObject(b); }
EXPORT const uint32_t *menuDraw() {
    static HFONT fb, fs;
    if (!g_mdc) {
        g_mdc = CreateCompatibleDC(nullptr); BITMAPINFO bi{}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), MW, -MH, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        SelectObject(g_mdc, CreateDIBSection(g_mdc, &bi, DIB_RGB_COLORS, (void **)&g_mpx, nullptr, 0)); SetBkMode(g_mdc, TRANSPARENT);
        fb = CreateFontA(-46, 0, 0, 0, 700, 0, 0, 0, ANSI_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Segoe UI"); fs = CreateFontA(-34, 0, 0, 0, 400, 0, 0, 0, ANSI_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Segoe UI");
    }
    const COLORREF BG = RGB(16, 22, 30), HL = RGB(38, 84, 120), W = RGB(240, 244, 248), D = RGB(150, 165, 180), OK = RGB(110, 220, 130), BAD = RGB(255, 110, 90);
    box(0, 0, MW, MH, BG); box(0, 0, MW, 84, RGB(28, 40, 54)); SelectObject(g_mdc, fb); char b[260];
    text(32, 14, W, g_page < 0 ? "Bounty Hunter VR" : PAGES[g_page]); SelectObject(g_mdc, fs); text(MW - 32, 22, D, BUILD_NAME, TA_RIGHT);
    const int y0 = 104, rh = 54, rows = 10;
    if (g_page < 0) {
        for (int i = 0; i <= NPAGES; i++) { if (i == g_sel) box(16, y0 + i * rh, MW - 32, rh - 4, HL); text(40, y0 + i * rh + 6, W, i < NPAGES ? PAGES[i] : "Close menu"); if (i < NPAGES) text(MW - 48, y0 + i * rh + 6, D, ">", TA_RIGHT); }
        text(MW / 2, MH - 52, D, "Left stick: move     A: open     B: close", TA_CENTER);
    } else if (g_page == NPAGES - 1) {
        for (int i = 0; i < NCHECKS; i++) { int y = 90 + i * 39; text(32, y, W, CHECKNAME[i]); const char *s = g_check[i] ? g_checkMsg[i] : "waiting"; RECT rc{372, y, MW - 130, y + 40}; SetTextColor(g_mdc, D); SetTextAlign(g_mdc, TA_LEFT); ExtTextOutA(g_mdc, 372, y, ETO_CLIPPED, &rc, s, (UINT)strlen(s), nullptr); text(MW - 32, y, g_check[i] == 1 ? OK : g_check[i] == 2 ? BAD : D, g_check[i] == 1 ? "PASS" : g_check[i] == 2 ? "FAIL" : "-", TA_RIGHT); }
        snprintf(b, sizeof b, "%.0f fps     B: back", g_fps); text(MW / 2, MH - 46, D, b, TA_CENTER);
    } else {
        int it[64], n = pageItems(g_page, it); if (g_sel < g_top) g_top = g_sel; if (g_sel >= g_top + rows) g_top = g_sel - rows + 1;
        for (int k = 0; k < rows && g_top + k < n; k++) {
            const Item &i = ITEMS[it[g_top + k]]; int y = y0 + k * rh; bool s = g_top + k == g_sel; if (s) box(16, y, MW - 32, rh - 4, HL);
            text(40, y + 6, W, i.label);
            if (i.kind == K_BOOL) text(MW - 48, y + 6, *i.v ? OK : D, *i.v ? "On" : "Off", TA_RIGHT);
            else if (i.kind == K_NUM) { snprintf(b, sizeof b, s ? "<  %.*f %s  >" : "%.*f %s", i.step < 0.1f || i.step == 0.25f ? 2 : i.step < 1 ? 1 : 0, *i.v, i.unit); text(MW - 48, y + 6, W, b, TA_RIGHT); }
        }
        text(MW / 2, MH - 52, D, "Stick left / right: change     A: select     B: back", TA_CENTER);
    }
    GdiFlush(); for (int i = 0; i < MW * MH; i++) g_mpx[i] = (g_mpx[i] & 0xFFFFFF) | 0xEC000000u; return g_mpx;
}
static bool menuUpload() { if (g_mdirty || !g_menu.filled) { g_mdirty = false; if (!uploadTo(g_menu, menuDraw(), MW, MH, "menu")) g_mdirty = true; } return g_menu.filled; }
static void openMenu(bool on) {
    if (on == g_menuOpen) return; g_menuOpen = on; g_mdirty = true; g_grab = -1; logf_("Menu %s", on ? "opened" : "closed, settings saved");
    if (on) { g_page = -1; g_sel = 0; float y = xrYaw(xr.headQ); g_menuQ = yq(y); g_menuP = xr.headP + rot(g_menuQ, {0, -0.05f, -1.1f}); } else { cfgSave(); g_padBlock = true; }
}
static void mirror(int from) { auto a = cfg.gun[from]; a.x = -a.x; a.yaw = -a.yaw; a.roll = -a.roll; cfg.gun[1 - from] = a; }
EXPORT void menuInput(int dy, int dx, bool a, bool b) {
    if (!dy && !dx && !a && !b) return; g_mdirty = true;
    if (g_page < 0) {
        g_sel = (g_sel + dy + NPAGES + 1) % (NPAGES + 1); if (b) return openMenu(false);
        if (a) { if (g_sel == NPAGES) return openMenu(false); g_page = g_sel; g_sel = g_top = 0; } return;
    }
    if (b) { g_sel = g_page; g_page = -1; return; }
    if (g_page == NPAGES - 1) return;
    int it[64], n = pageItems(g_page, it); g_sel = (g_sel + dy + n) % n; const Item &i = ITEMS[it[g_sel]];
    if (i.kind == K_BOOL && (a || dx)) { *i.v = *i.v ? 0 : 1; logf_("Setting %s = %g", i.key, *i.v); }
    else if (i.kind == K_NUM && dx) { float v = *i.v + dx * i.step; v = roundf(v / i.step) * i.step; *i.v = std::min(i.mx, std::max(i.mn, v)); }
    else if (i.kind == K_ACT && a) switch (i.act) {
        case ACT_RECENTER: g_wantRecenter = true; openMenu(false); break;
        case ACT_GRAB_R: case ACT_GRAB_L: { int h = i.act == ACT_GRAB_R; if (g_gun[h].cal || !cfg.autoCal) { M4 m = g_gun[h].hand; for (int r = 0; r < 3; r++) m.set(r, norm(m.row(r))); g_gun[h].grabbed = m; g_grab = h; } break; }
        case ACT_MIRROR_RL: mirror(1); break; case ACT_MIRROR_LR: mirror(0); break;
        case ACT_RESET_GUNS: { Cfg d; cfg.gun[0] = d.gun[0]; cfg.gun[1] = d.gun[1]; } break;
        case ACT_DEFAULTS: cfg = Cfg{}; break;
    }
}
static void menuTick() {
    static bool pa, pb, pm, pc; static ULONGLONG mAt, rep; static int hold, ld; static ULONGLONG tapTill; ULONGLONG t = GetTickCount64(); auto &l = xr.hand[0], &r = xr.hand[1];
    bool chord = l.stick && r.stick; if (chord && !pc) openMenu(!g_menuOpen); pc = chord;
    if (xr.bMenu && !pm) mAt = t; if (xr.bMenu && mAt && t - mAt > 600) { openMenu(!g_menuOpen); mAt = 0; }   // long press = this menu, tap = pause
    if (!xr.bMenu && pm && mAt) { if (g_menuOpen) openMenu(false); else tapTill = t + 120; } pm = xr.bMenu; g_menuTap = t < tapTill;
    bool a = xr.bA && !pa, b = xr.bB && !pb; pa = xr.bA; pb = xr.bB; if (!g_menuOpen) return;
    if (g_grab >= 0) { g_mdirty = true; if (!xr.bA) { auto &u = cfg.gun[g_grab]; logf_("%s gun placed by hand: %.1f %.1f %.1f cm, pitch %.1f yaw %.1f roll %.1f", g_grab ? "Right" : "Left", u.x, u.y, u.z, u.pitch, u.yaw, u.roll); g_grab = -1; } return; }
    float sx = l.sx, sy = l.sy; int d = fabsf(sy) > 0.6f && fabsf(sy) > fabsf(sx) ? (sy > 0 ? 1 : 2) : fabsf(sx) > 0.6f ? (sx < 0 ? 3 : 4) : 0; bool step = false;
    if (d != ld) { hold = 0; step = d != 0; rep = t + 400; } else if (d && t >= rep) { step = true; hold++; rep = t + (d < 3 ? 160 : hold > 12 ? 30 : 90); } ld = d;
    menuInput(step && d == 1 ? -1 : step && d == 2 ? 1 : 0, step && d == 3 ? -1 : step && d == 4 ? 1 : 0, a, b); if (g_page == NPAGES - 1) g_mdirty = true;
}
