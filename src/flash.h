// Muzzle flash: the game's was made to be seen from behind Jango; in the headset it is half a metre from the eyes.
// Only flashes close to the head are touched, so other people's guns keep theirs. Everything is put back after each call.
#pragma once
static void (*oFxUpdate)(uint8_t *, float); static void (*oFxDraw)(uint8_t *, uint8_t *); static void (*oFxShape)(uint8_t *, uint8_t *);
static float g_shapeK = 1;
static const char *fxName(uint8_t *fx) { uint8_t *res = *(uint8_t **)(fx + 0x18); const char ***n = res ? *(const char ****)(res + 0x30) : nullptr; return n && *n && **n ? **n : ""; }
static bool nearHead(uint8_t *fx) { return g_f.on && len(*(V3 *)(fx + 0x50) - g_f.head.row(3)) < 1.6f * cfg.worldScale; }
static bool isFlash(const char *n) { return strstr(n, "MuzFlash") || strstr(n, "MuzzFlsh"); }
static void hkFxUpdate(uint8_t *fx, float dt) {        // sends the flash's light to the renderer
    if (!fx[0x70] || cfg.flashLight >= 1 || !nearHead(fx) || !isFlash(fxName(fx))) { oFxUpdate(fx, dt); return; }
    float *c = (float *)(fx + 0x74), keep[6]; memcpy(keep, c, sizeof keep); for (int i = 0; i < 6; i++) c[i] *= cfg.flashLight;    // start and end colour
    oFxUpdate(fx, dt); memcpy(c, keep, sizeof keep);
}
static void hkFxDraw(uint8_t *fx, uint8_t *r) {
    if (!nearHead(fx)) { oFxDraw(fx, r); return; }
    const char *n = fxName(fx); bool mine = isFlash(n);
    { static uint8_t *seen[24]; static int ns; uint8_t *res = *(uint8_t **)(fx + 0x18); int i = 0; while (i < ns && seen[i] != res) i++; if (i == ns && ns < 24) { seen[ns++] = res; logf_("Effect near your head: %.40s, %.2f m away%s", n, len(*(V3 *)(fx + 0x50) - g_f.head.row(3)), mine ? " (muzzle flash)" : ""); } }
    if (!mine || cfg.flash >= 1) { oFxDraw(fx, r); return; }
    check(C_FLASH, true, "%.40s drawn at %.0f%% size", n, cfg.flash * 100);
    if (cfg.flash < 0.01f) return;
    float &size = *(float *)(fx + 0x118), keep = size; size *= cfg.flash; g_shapeK = cfg.flash;      // sprites use this size, shapes the matrix below
    oFxDraw(fx, r); size = keep; g_shapeK = 1;
}
static void hkFxShape(uint8_t *s, uint8_t *r) {
    if (g_shapeK == 1) { oFxShape(s, r); return; }
    float *m = (float *)(r + 0x30 + (size_t)*(int *)(r + 0x230) * 64), keep[12]; memcpy(keep, m, sizeof keep); for (int i = 0; i < 12; i++) if (i % 4 < 3) m[i] *= g_shapeK;
    oFxShape(s, r); memcpy(m, keep, sizeof keep);
}
