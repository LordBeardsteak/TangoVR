// TangoVR - Star Wars Bounty Hunter in VR. Loaded by the version.dll loader.
// Only redirects jump stubs of the one supported build; on any other build it does nothing.
#define WIDL_EXPLICIT_AGGREGATE_RETURNS
#define NOMINMAX
#define _USE_MATH_DEFINES
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <xinput.h>
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <vector>
#include <algorithm>
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D12
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#ifndef TESTNUM
#define TESTNUM 1
#endif
#define S2(x) #x
#define S1(x) S2(x)
#ifdef RELEASE
#define BUILD_NAME "TangoVR_" S1(RELEASE)
#else
#define BUILD_NAME "TangoVR_Test" S1(TESTNUM)
#endif
#include "game.h"
#include "config.h"
#include "log.h"
#include "xr.h"
#define EXPORT static

static uint8_t *G;                                   // game base
template <class T> static T &g(uint32_t r) { return *(T *)(G + r); }
static M4 loadM(const void *p) { M4 m; memcpy(m.m, p, 64); return m; }
static bool g_menuOpen;

// ===== original functions =====
static void (*oCameraApply)(uint8_t *, float *);
static void (*oBeginCamera)(RenderCam *);
static float *(*oBoneWorld)(uint8_t *, uint16_t);
static int (*oAimRedirect)(uint8_t *, float *, void *, float, float);
static void (*oDrawMesh)(void *);
static int (*oDrawMeshPass)(int, void *);
static void (*oDraw)(int, int);
static int (*oPresent)(void *, void **);

// ===== who and where =====
static uint8_t *jango() {
    uint8_t *p = G + rva::Player0; if (!(p[0x10] & 1)) return nullptr;
    uint8_t *j = *(uint8_t **)(p + 0x18); return j && *(uint8_t **)j == G + rva::VtJango ? j : nullptr;
}
static bool isVt(uint8_t *o, uint32_t vt) { return o && *(uint8_t **)o == G + vt; }
struct Frame { bool on = false; M4 head = ident(), base = ident(); uint8_t *j = nullptr; } g_f;
static float g_yaw, g_gameYaw; static bool g_yawSet; static ULONGLONG g_last3D; static uint32_t g_frameNo, g_applyFrame = ~0u;
static M4 g_gameCam = ident();

static bool want3D(uint8_t *cc) {
    return xr.running && xr.posed && xr.haveOrigin && cfg.stereo && cc == g<uint8_t *>(rva::CCameraPtr) && isVt(cc, rva::VtCamera) && !g<uint8_t>(rva::Cutscene) &&
           !*(void **)(cc + 0x650) && jango();
}
static ULONGLONG g_now;
// Crouching: the view drops by a fixed amount while the game says Jango is crouched (+0x494: 0 standing, 1 going down, 2 crouched,
// 3 getting up). Nothing is read from the skeleton, so the view never bobs and always comes back.
static struct { float amount = 0; ULONGLONG t = 0; bool down = false; } g_cr;
static void followCrouch(uint8_t *j) {
    float dt = g_cr.t ? std::min(0.1f, (g_now - g_cr.t) * 0.001f) : 0; g_cr.t = g_now; uint8_t s = j[0x494]; bool d = s == 1 || s == 2;
    if (d != g_cr.down) { g_cr.down = d; static int n; if (n++ < 60) logf_(d ? "Crouching (view %.2f m lower)" : "Standing (%.2f)", cfg.crouchDrop); if (d) check(C_CROUCH, true, "view lowered by %.2f m", cfg.crouchDrop); }
    float goal = d ? 1.f : 0.f; g_cr.amount += (goal - g_cr.amount) * (1 - expf(-dt / 0.07f)); if (fabsf(goal - g_cr.amount) < 0.004f) g_cr.amount = goal;
}
// Ledges and ladders in third person: the camera steps back along the way you were looking and keeps off the walls.
static struct { bool on = false; ULONGLONG since = 0; float yaw = 0, dist = 0; V3 at{}; ULONGLONG t = 0; } g_climb;
static bool climbing(uint8_t *j) { uint8_t s = j[0x490]; return s <= 0x38 && (g<uint32_t>(rva::MoveFlags + s * 4) & 0xC00); }
static bool fp() { return cfg.firstPerson && !g_climb.on; }
static void followClimb(uint8_t *j, float headYaw) {
    bool c = climbing(j) && cfg.firstPerson && cfg.climb3P; if (c == g_climb.on) g_climb.since = g_now;
    V3 p = *(V3 *)(j + 0x38);
    if (c != g_climb.on && g_now - g_climb.since >= (c ? 60u : 250u)) {
        g_climb.on = c; g_climb.since = g_now; if (c) { g_climb.yaw = headYaw; g_climb.dist = 0; g_climb.at = p; check(C_CLIMB, true, "third person on ledges and ladders"); }
        static int n; if (n++ < 60) logf_(c ? "Climbing (state %02X): third person" : "Climbing over (state %02X): first person", j[0x490]);
    }
    float dt = g_climb.t ? std::min(0.1f, (g_now - g_climb.t) * 0.001f) : 0; g_climb.t = g_now; if (g_climb.on) g_climb.at = g_climb.at + (p - g_climb.at) * (1 - expf(-dt / 0.10f));
}
static M4 climbBase(uint8_t *j) {
    float a = g_yaw + g_climb.yaw, want = cfg.climbDist * cfg.worldScale; V3 f{-sinf(a), cosf(a), 0}, from = g_climb.at + V3{0, 0, 1.45f}, to = from - f * want + V3{0, 0, 0.35f};
    void **link = *(void ***)(j + 0x138), *room = link ? *link : nullptr; float d = 1;
    if (room) { alignas(16) uint8_t seg[0x40]{}, hit[0x200]{}; memcpy(seg, &from, 12); *(float *)(seg + 0x10) = 0.2f; memcpy(seg + 0x20, &to, 12); if (((int (*)(void *, void *, uint32_t, uint32_t, void *))(G + rva::CamSweep))(room, seg, 0x2188, 0x2000, hit)) { float k = *(float *)(hit + 0x10); if (k >= 0 && k <= 1) d = std::max(0.05f, k - 0.1f / std::max(0.5f, want)); } }
    if (g_climb.dist == 0 || d < g_climb.dist) g_climb.dist = d; else g_climb.dist += (d - g_climb.dist) * 0.08f;      // in at once, out gently
    return yawMat(g_yaw, from + (to - from) * g_climb.dist);
}
static void placeHead(uint8_t *j) {
    M4 h = poseToGame(xr.headQ, xr.headP, cfg.worldScale); g_f.j = j;
    float hy = yawOf(h.row(1));
    if (!g_yawSet) { g_yaw = g_gameYaw - hy; g_yawSet = true; logf_("3D view on. Game camera yaw %.0f deg", g_gameYaw / D2R); }
    if (g_climb.on) g_f.base = climbBase(j);
    else if (cfg.firstPerson) {
        V3 p = *(V3 *)(j + 0x38); M4 b = yawMat(g_yaw, {0, 0, 0});
        float eye = std::max(0.25f, (cfg.eyeHeight - (cfg.followCrouch ? cfg.crouchDrop * g_cr.amount : 0)) * cfg.worldScale);
        g_f.base = yawMat(g_yaw, p + V3{0, 0, eye} + b.row(1) * (cfg.eyeForward * cfg.worldScale));
    } else { g_yaw = g_gameYaw; g_f.base = yawMat(g_yaw, g_gameCam.row(3)); }
    g_f.head = h * g_f.base;
}
static float g_tanX = 1.4f, g_tanY = 1.4f;             // one symmetric view that covers both eyes
static Fov fovOf(int e) { auto &f = xr.views[e].fov; return {tanf(f.angleLeft), tanf(f.angleRight), tanf(f.angleDown), tanf(f.angleUp)}; }
static Fov drawFov(int e) { return evenFov(fovOf(e)); }
static void wideFov() {
    float x = 0.1f, y = 0.1f;
    for (int e = 0; e < 2; e++) { Fov f = fovOf(e); x = std::max({x, -f.l, f.r}); y = std::max({y, -f.d, f.u}); }
    g_tanX = x * 1.08f; g_tanY = y * 1.04f;
}

// ===== hands and guns (index 0 left, 1 right) =====
struct GunState { bool cal = false; M4 fix = ident(); V3 muzzle{}; float scale = 1; uint8_t *obj = nullptr; float next = 0, last = -9; bool held = false, want = false; int shots = 0; M4 hand = ident(); M4 grabbed = ident(); };
static GunState g_gun[2];
static int g_vote, g_votes, g_calTries[2]; static ULONGLONG g_calAt[2]; static bool g_node400Right = true, g_handsOn, g_calibrating; static bool g_havePistols;
static uint8_t *g_weapon;
static int handOfNode400(bool is400) { bool right = is400 == g_node400Right; if (cfg.swapHands) right = !right; return right; }
static M4 ctrlWorld(int h) { auto &c = xr.hand[h]; return poseToGame(c.aimQ, c.gripP, cfg.worldScale) * g_f.base; }
static M4 offsetM(int h) { auto &u = cfg.gun[h]; M4 m = eulerMat(u.pitch, u.yaw, u.roll); m.set(3, V3{u.x, u.y, u.z} * (0.01f * cfg.worldScale)); return m; }
static int g_grab = -1;                              // hand being adjusted by "grab"
// ----- rifles: the other hand can take the foregrip -----
static bool isBig(uint8_t *o) { for (uint32_t v : rva::VtBig) if (isVt(o, v)) return true; return false; }
static struct { int h = -1; bool nearIt = false, owns = false, was = false; V3 rel{0, 1, 0}; bool latched = false; } g_two;   // h = hand on the trigger
static void offGrip() {                              // a grip press that starts at the foregrip belongs to the rifle until it is let go
    if (g_two.h < 0) { g_two.owns = g_two.nearIt = false; return; }
    float v = xr.hand[1 - g_two.h].grip; bool down = v > (g_two.was ? 0.4f : 0.6f);
    if (down && !g_two.was) g_two.owns = g_two.nearIt; if (!down) g_two.owns = false; g_two.was = down;
}
static V3 toLocal(V3 d, const M4 &m) { return norm(V3{dot(d, norm(m.row(0))), dot(d, norm(m.row(1))), dot(d, norm(m.row(2)))}); }
static M4 turnTo(const M4 &m, V3 a, V3 b) {          // smallest turn about the grip that brings direction a onto b
    V3 k = cross(a, b); float c = dot(a, b); if (c < -0.99f) return m; float q = 1 / (1 + c); M4 o = m;
    for (int r = 0; r < 3; r++) { V3 v = m.row(r); o.set(r, v * c + cross(k, v) + k * (dot(k, v) * q)); } return o;
}
static void twoHand(int h) {
    GunState &s = g_gun[h]; int o = 1 - h; if (!s.cal || !xr.hand[o].ok) { g_two.nearIt = g_two.latched = false; return; }
    V3 p = s.hand.row(3), l = ctrlWorld(o).row(3), d = l - p; float n = len(d); if (n < 0.02f) return; d = d * (1 / n);
    V3 bf = norm(rigidInv(s.fix).row(1)), lp = toLocal(d, s.hand) * n, off = lp - s.muzzle; float along = dot(lp, bf), side = len(off - bf * dot(off, bf));
    bool was = g_two.nearIt; g_two.nearIt = along > 0.08f && along < std::max(0.45f, dot(s.muzzle, bf) * 0.95f) && side < 0.17f; if (g_two.nearIt && !was && !g_two.latched && cfg.vibration) g_buzz[o] = std::max(g_buzz[o], 0.25f);
    offGrip();
    if (g_two.owns && !g_two.latched) { g_two.latched = true; g_two.rel = toLocal(d, s.hand); if (cfg.vibration) g_buzz[o] = 0.6f; check(C_TWO, true, "%s hand took the foregrip %.2f m ahead", o ? "right" : "left", along); }
    if (!g_two.owns) g_two.latched = false;
    if (g_two.latched && n > 0.10f * cfg.worldScale) { V3 a = norm(xformDir(g_two.rel, s.hand)); if (dot(a, d) > 0.1f) s.hand = turnTo(s.hand, a, d); }
}
// ----- darts and cable leave from the hand, along the controller -----
static bool isTool(uint8_t *o) { return isVt(o, rva::VtDart) || isVt(o, rva::VtSnare); }
static int g_toolHand = 1; static bool g_toolOn;
static M4 toolM() { return ctrlWorld(g_toolHand); }
static void updateHands() {
    for (int h = 0; h < 2; h++) if (xr.hand[h].ok) {
        GunState &s = g_gun[h]; M4 c = ctrlWorld(h);
        if (g_grab == h) {                           // gun stays put, solve offset from where the hand is now
            M4 rel = rigidInv(s.fix) * s.grabbed * rigidInv(c); auto &u = cfg.gun[h];
            eulerOf(rel, u.pitch, u.yaw, u.roll); V3 t = rel.row(3) * (100 / cfg.worldScale);
            auto cl = [](float v) { return std::min(50.f, std::max(-50.f, v)); }; u.x = cl(t.x); u.y = cl(t.y); u.z = cl(t.z);
        }
        s.hand = (cfg.autoCal ? s.fix : ident()) * offsetM(h) * c;
        if (h == g_two.h && cfg.twoHands && g_grab < 0) twoHand(h);
        for (int r = 0; r < 3; r++) s.hand.set(r, s.hand.row(r) * s.scale);
    }
}
static float *hkBoneWorld(uint8_t *ch, uint16_t node) {
    if (g_handsOn && ch == g_f.j) {
        if (g_toolOn && isVt(g_weapon, rva::VtSnare) && node == *(uint16_t *)(g_weapon + 0xA0)) { alignas(16) static M4 c; c = toolM(); return c.m; }
        bool a = node == *(uint16_t *)(ch + 0x400), b = node == *(uint16_t *)(ch + 0x460);
        if ((a || b) && !(a && b)) { int h = handOfNode400(a); if (xr.hand[h].ok || g_calibrating) return g_gun[h].hand.m; }
    }
    return oBoneWorld(ch, node);
}
template <class R, class... A> static R vcall(uint8_t *o, uint32_t off, A... a) { return ((R(*)(uint8_t *, A...))(*(void ***)o)[off / 8])(o, a...); }

// Work out which way this pistol's barrel points in the hand, from the game's own muzzle matrix.
static void calibrate(int h, uint8_t *w) {
    GunState &s = g_gun[h]; M4 keep = s.hand; s.hand = ident(); alignas(16) float mz[16]{};
    g_calibrating = true; int ok = vcall<int>(w, 0x228, (float *)mz, 0); g_calibrating = false; s.hand = keep; s.obj = w;
    M4 m = loadM(mz); V3 f = norm(m.row(1)), u = m.row(2), p = m.row(3);
    if (!ok || len(f) < 0.5f) { s.cal = false; if (++g_calTries[h] < 20) { s.obj = nullptr; g_calAt[h] = g_now + 500; return; } check(C_ALIGN, false, "%s gun gave no muzzle matrix (%d)", h ? "right" : "left", ok); return; }
    u = norm(u - f * dot(u, f)); V3 hint = p - f * dot(p, f);          // the barrel sits above the grip
    bool flip = len(hint) > 0.01f && dot(hint, u) < 0; if (flip) u = u * -1;
    V3 r = cross(f, u); M4 n = ident(); n.set(0, r); n.set(1, f); n.set(2, u);
    s.fix = rigidInv(n); s.muzzle = p; s.cal = true; g_calTries[h] = 0;
    logf_("%s gun: barrel in hand space (%.3f %.3f %.3f), up (%.3f %.3f %.3f)%s, muzzle (%.3f %.3f %.3f)", h ? "Right" : "Left", f.x, f.y, f.z, u.x, u.y, u.z, flip ? " flipped" : "", p.x, p.y, p.z);
    V3 a = xformDir(f, s.fix); check(C_ALIGN, a.y > 0.999f, "%s barrel lands on the aim line (%.4f)", h ? "right" : "left", a.y);
}
static void vote(uint8_t *j) {                       // is bone +0x400 the right hand? watch the real skeleton
    if (g_votes >= 90) return;
    uint16_t a = *(uint16_t *)(j + 0x400), b = *(uint16_t *)(j + 0x460); if (a == b || !*(void **)(j + 0x60)) return;
    float *A = oBoneWorld(j, a); if (!A) return; M4 ma = loadM(A); float *Bp = oBoneWorld(j, b); if (!Bp) return; M4 mb = loadM(Bp);
    float side = dot(ma.row(3) - mb.row(3), loadM(j + 8).row(0)); if (fabsf(side) < 0.02f) return;
    float sc = len(ma.row(0)); if (sc > 0.01f && sc < 100) g_gun[0].scale = g_gun[1].scale = sc;
    g_vote += side > 0 ? 1 : -1;
    if (++g_votes == 90) {
        g_node400Right = g_vote > 0; logf_("Hand bones: +400 is the %s hand (vote %d/90), hands %.2f apart, bone scale %.3f, hand height %.2f", g_node400Right ? "right" : "left", g_vote, len(ma.row(3) - mb.row(3)), sc, ma.m[14] - *(float *)(j + 0x40));
    }
}
static uint8_t *g_firing; static int g_fireSeen; static float g_aimErr[2];
static int hkAimRedirect(uint8_t *w, float *m, void *tgt, float speed, float c) {
    if (g_handsOn && g_f.on && w && *(uint8_t **)(w + 0x88) == g_f.j && (g_firing == w || isVt(w, rva::VtBlaster) || isBig(w) || (g_toolOn && isVt(w, rva::VtDart)))) {
        if (g_toolOn && isVt(w, rva::VtDart)) { M4 c = toolM(); memcpy(m, c.m, 64); static int n; if (n++ < 10) logf_("Dart from the %s hand", g_toolHand ? "right" : "left"); check(C_TOOL, true, "darts fly where the %s controller points", g_toolHand ? "right" : "left"); }
        if (g_firing == w) g_fireSeen++;
        if (cfg.aimAssist <= 0) return 0;            // the bolt goes exactly where the barrel points
        return oAimRedirect(w, m, tgt, speed, cosf(cfg.aimAssist * D2R));
    }
    return oAimRedirect(w, m, tgt, speed, c);
}
static void shoot(int h, uint8_t *w) {
    // Like the game: every fresh pull shoots at once; holding repeats at the weapon's own interval.
    GunState &s = g_gun[h]; float t = (float)(g_now % 86400000) * 0.001f; bool down = xr.hand[h].trig > (s.held ? 0.4f : 0.5f) && !g_menuOpen;
    if (t < s.last - 1) s.last = s.next = 0;
    if (down && !s.held) s.want = true;
    s.held = down;
    if (!(s.want && t >= s.last + 0.07f) && !(down && cfg.holdFire && t >= s.next)) return;
    float iv = vcall<float>(w, 0x270); if (!(iv > 0.03f && iv < 3)) iv = 0.2f;
    s.want = false; s.last = t; s.next = t + iv / cfg.holdRate;
    g_firing = w; g_fireSeen = 0; vcall<void>(w, 0x288, 0); g_firing = nullptr;
    if (g_fireSeen) {
        s.shots++; if (cfg.vibration) g_buzz[h] = 0.6f;
        alignas(16) float mz[16]; vcall<int>(w, 0x228, (float *)mz, 0); V3 f = norm(loadM(mz).row(1)), aim = ctrlWorld(h).row(1);
        float e = acosf(std::min(1.f, std::max(-1.f, dot(f, aim)))) / D2R; g_aimErr[h] = e;
        check(h ? C_SHOT_R : C_SHOT_L, true, "fired; bolt leaves %.1f deg from where the controller points, every %.2f s when held", e, iv);
        if (s.shots <= 10 || s.shots % 50 == 0) logf_("%s shot %d from (%.2f %.2f %.2f) towards (%.2f %.2f %.2f), %.1f deg off the controller", h ? "Right" : "Left", s.shots, mz[12], mz[13], mz[14], f.x, f.y, f.z, e);
    } else { static int n; if (n++ < 10) logf_("%s trigger: the game refused the shot (muzzle behind a wall, or gun not ready)", h ? "Right" : "Left"); }
}
static void tickGuns(uint8_t *j) {                   // once per game update, on the game's own thread
    g_havePistols = g_toolOn = false; g_two.h = -1; vote(j); uint8_t *w = *(uint8_t **)(j + 0x5D8);
    if (w != g_weapon) { g_weapon = w; for (auto &s : g_gun) { s.cal = false; s.obj = nullptr; }
        logf_("Weapon now %s", !w ? "none" : isVt(w, rva::VtDual) ? "twin pistols" : isVt(w, rva::VtBlaster) ? "one pistol" : "other"); if (w && !isVt(w, rva::VtDual) && !isVt(w, rva::VtBlaster)) logf_("  weapon class table +%llX", (unsigned long long)(*(uint8_t **)w - G)); }
    if (!cfg.motionGuns || !fp() || !w) return;
    uint8_t *k[2] = {w, nullptr}; if (isVt(w, rva::VtDual)) { k[0] = *(uint8_t **)(w + 0x90); k[1] = *(uint8_t **)(w + 0x98); }
    g_handsOn = true; int found = 0;
    if (isTool(w) && cfg.toolAim) {                  // use the arm the game keeps it on
        uint16_t nd = *(uint16_t *)(w + 0xA0), a = *(uint16_t *)(j + 0x400), b = *(uint16_t *)(j + 0x460); static uint8_t *seen;
        if (seen != w && nd != 0xFFFF && *(void **)(j + 0x60)) { V3 q = loadM(oBoneWorld(j, nd)).row(3), pa = loadM(oBoneWorld(j, a)).row(3), pb = loadM(oBoneWorld(j, b)).row(3); bool on400 = len(q - pa) < len(q - pb); g_toolHand = handOfNode400(on400); seen = w; logf_("%s sits on the %s arm, %.2f m from the hand", isVt(w, rva::VtDart) ? "Dart launcher" : "Cable", g_toolHand ? "right" : "left", std::min(len(q - pa), len(q - pb))); }
        g_toolOn = xr.hand[g_toolHand].ok;
    }
    if (isBig(w) && *(uint8_t **)(w + 0x88) == j) {
        int h = handOfNode400(vcall<int>(w, 0x130) != 0);
        if (xr.hand[h].ok) { if (*(void **)(w + 0x90) && g_gun[h].obj != w && g_now >= g_calAt[h]) { g_two.latched = false; calibrate(h, w); logf_("Rifle in the %s hand", h ? "right" : "left"); } g_two.h = h; updateHands(); }
    } else g_two.latched = false;
    for (uint8_t *b : k) if (b && *(uint8_t **)(b + 0x88) == j) {
        int h = handOfNode400(vcall<int>(b, 0x130) != 0); if (!xr.hand[h].ok) continue;
        if (*(void **)(b + 0x90) && g_gun[h].obj != b && g_now >= g_calAt[h] && isVt(b, rva::VtBlaster)) { calibrate(h, b); updateHands(); }
        if (isVt(b, rva::VtBlaster)) { found++; g_havePistols = true; shoot(h, b); }
    }
    if (found == 2) check(C_GUNS, true, "one per hand");
}

// ===== camera hooks =====
// Which room the view starts in. The game's own camera keeps this in cc+0x818, for a place that is not where the head is, so each
// frame the head's room is found by walking from Jango (whose room the game always knows) to the head. The game gets its own back.
static struct { uint8_t *cc = nullptr; void *game = nullptr, *head = nullptr; } g_room; static void *g_roomJ; static int g_roomFix;
static void roomBack() { if (g_room.cc) { void *&a = *(void **)(g_room.cc + 0x818); if (isVt(g_room.cc, rva::VtCamera) && a == g_room.head) a = g_room.game; g_room.cc = nullptr; } }
static struct { uint8_t *cc = nullptr; float m[16]; } g_swap;
static void viewBack() { if (g_swap.cc) { if (isVt(g_swap.cc, rva::VtCamera)) memcpy(g_swap.cc + 8, g_swap.m, 64); g_swap.cc = nullptr; } }
static void unswap() { roomBack(); viewBack(); }
static void hkCameraApply(uint8_t *cc, float *mat) {
    unswap(); g_now = GetTickCount64(); g_gameCam = loadM(mat); g_gameYaw = yawOf(g_gameCam.row(1)); g_handsOn = false; g_f.on = false;
    if (!want3D(cc)) { oCameraApply(cc, mat); return; }
    if (g_now - g_last3D > 1500) g_yawSet = false;
    g_last3D = g_now; uint8_t *j = jango(); wideFov(); followCrouch(j); followClimb(j, yawOf(poseToGame(xr.headQ, xr.headP, 1).row(1))); placeHead(j); g_f.on = true; g_applyFrame = g_frameNo;
    updateHands(); tickGuns(j);
    alignas(16) float keep[16]; memcpy(keep, cc + 8, 64); float kx = *(float *)(cc + 0x630), ky = *(float *)(cc + 0x634);
    M4 h = g_f.head; memcpy(cc + 8, h.m, 64); *(float *)(cc + 0x630) = g_tanX; *(float *)(cc + 0x634) = g_tanY;
    auto walk = (void *(*)(float *, float *, void *))(G + rva::AreaWalk); V3 &at = *(V3 *)(cc + 0x200); void *&room = *(void **)(cc + 0x818);
    void **link = *(void ***)(j + 0x138), *jr = link ? *link : nullptr; g_roomJ = jr;
    void *own = room && memcmp(&at, mat + 12, 12) ? walk(mat + 12, &at.x, room) : room;   // what the game's camera would have ended up with
    if (jr) { at = *(V3 *)(j + 0x38); at.z += *(float *)(j + 0x1F8); room = jr; }
    oCameraApply(cc, h.m);
    if (jr) {
        if (!room) room = jr;
        if (own != room) { static int n; if (!g_roomFix++ || (g_roomFix % 900 == 0 && n++ < 20)) logf_("Head and game camera are in different rooms (%d frames so far); drawing from the head's", g_roomFix); }
        check(C_ROOM, true, "found from Jango's own room every frame");
        g_room.cc = cc; g_room.game = own; g_room.head = room; at = {mat[12], mat[13], mat[14]};
    }
    memcpy(cc + 8, keep, 64); *(float *)(cc + 0x630) = kx; *(float *)(cc + 0x634) = ky;
}
static bool g_stereoFrame; static float g_P[16], g_V[16];
static __attribute__((noinline)) void hkBeginCamera(RenderCam *c) {
    uint32_t from = (uint32_t)((uint8_t *)__builtin_return_address(0) - G); uint8_t *cc = g<uint8_t *>(rva::CCameraPtr);
    bool main = c && c == g<RenderCam *>(rva::MainCam);
    if (!main || !g_f.on || g_frameNo - g_applyFrame > 1 || !want3D(cc) || jango() != g_f.j) { oBeginCamera(c); return; }
    placeHead(g_f.j); if (from == rva::RET_MAIN_BEGINCAM) updateHands();
    float view[16]; memcpy(view, c->view, 64); float ed[4] = {c->left, c->right, c->bottom, c->top}, fv = c->fovy;
    M4 v = rigidInv(g_f.head); memcpy(c->view, v.m, 64);
    c->left = -g_tanX * c->znear; c->right = g_tanX * c->znear; c->bottom = -g_tanY * c->znear; c->top = g_tanY * c->znear; c->fovy = 2 * atanf(g_tanY) / D2R;
    oBeginCamera(c);
    memcpy(c->view, view, 64); c->left = ed[0]; c->right = ed[1]; c->bottom = ed[2]; c->top = ed[3]; c->fovy = fv;
    if (from != rva::RET_MAIN_BEGINCAM) return;
    memcpy(g_P, &g<float>(rva::gProj), 64); memcpy(g_V, &g<float>(rva::gView), 64); g_stereoFrame = true;
    if (!g_check[C_FLIP]) {                          // does the engine's eye space match OpenXR's (x right, y up, z back)?
        float e = 0; for (int r = 0; r < 4; r++) { float w[4] = {v.m[r*4], v.m[r*4+2], -v.m[r*4+1], v.m[r*4+3]}; for (int k = 0; k < 4; k++) e = std::max(e, fabsf(w[k] - g_V[r*4+k])); }
        check(C_FLIP, e < 0.01f && g_P[11] < -0.5f, "largest difference %.4f, projection %.3f %.3f", e, g_P[0], g_P[5]);
        V3 p = *(V3 *)(g_f.j + 0x38), *bb = (V3 *)(g_f.j + 0x68);
        logf_("Jango at (%.2f %.2f %.2f), box z %.2f to %.2f, game camera at (%.2f %.2f %.2f)", p.x, p.y, p.z, bb[0].z, bb[1].z, g_gameCam.m[12], g_gameCam.m[13], g_gameCam.m[14]);
        check(C_CAM, true, "at (%.2f %.2f %.2f)", g_f.head.m[12], g_f.head.m[13], g_f.head.m[14]);
    }
    viewBack(); memcpy(g_swap.m, cc + 8, 64); g_swap.cc = cc; memcpy(cc + 8, g_f.head.m, 64);   // billboards and room walk use the head until the frame is drawn
}
static bool hideMesh(void *m) {
    if (!g_f.on || !g_stereoFrame || !fp() || !cfg.hideBody || !m || !g_f.j) return false;
    if (m == *(void **)(g_f.j + 0x60)) return true;
    uint8_t *pack = *(uint8_t **)(g_f.j + 0x578); return pack && (m == *(void **)(pack + 0x68) || m == *(void **)(pack + 0xB8));
}
#include "pistol.h"
#include "arms.h"
#include "flash.h"
// No flashlight. The game would read the lamp from Jango's body mesh, which may never have been drawn (that crashed Test5).
static bool (*oLampPoint)(void *, float *, float *);
static bool hkLampPoint(void *, float *, float *) { g<uint8_t>(rva::LampOn) = 0; return false; }
static void noLamp() { g<uint8_t>(rva::LampOn) = 0; memset(G + rva::Lamp, 0, 32); }
static void hkDrawMesh(void *m) { if (!hideMesh(m)) oDrawMesh(m); }
static int hkDrawMeshPass(int p, void *m) { return hideMesh(m) ? 1 : oDrawMeshPass(p, m); }

// ===== stereo: draw the recorded frame once per eye =====
static std::vector<float> g_orig; static int g_recN[dq::LAYERS], g_kind[2];
static void eyeMat(int e, M4 &k) {                   // centre eye space -> this eye's space
    Q4 hq = xr.headQ, q = rcQ(Qx(xr.views[e].pose.orientation)); V3 p = rcP(Vx(xr.views[e].pose.position));
    q = qmul(conj(hq), q); p = rot(conj(hq), p - xr.headP) * (cfg.worldScale * cfg.ipdScale);
    M4 m = ident(); m.set(0, rot(q, {1, 0, 0})); m.set(1, rot(q, {0, 1, 0})); m.set(2, rot(q, {0, 0, 1})); m.set(3, p); k = rigidInv(m);
}
EXPORT void saveRecords(uint8_t *q) {
    size_t n = 0; g_kind[0] = g_kind[1] = 0;
    for (int l = 0; l < dq::LAYERS; l++) { g_recN[l] = std::max(0, std::min(dq::count(q, l), dq::MAXREC)); if (l != dq::UI) n += g_recN[l]; g_kind[l == dq::UI] += g_recN[l]; }
    if (g_orig.size() < n * 16) g_orig.resize(n * 16 + 65536);
    float *o = g_orig.data();
    for (int l = 0; l < dq::UI; l++) { uint8_t *r = dq::layer(q, l); for (int i = 0; i < g_recN[l]; i++, r += dq::REC, o += 16) memcpy(o, r + dq::MV, 64); }
}
// World draws carry object->eye in the record; their projection is one global. The 2D layer keeps its matrices and has its own global.
EXPORT void patchRecords(uint8_t *q, const M4 &k) {
    const float *o = g_orig.data();
    for (int l = 0; l < dq::UI; l++) { uint8_t *r = dq::layer(q, l); for (int i = 0; i < g_recN[l]; i++, r += dq::REC, o += 16) mul(o, k.m, dq::mv(r)); }
}
EXPORT void copyQueue(uint8_t *d, uint8_t *s) {
    size_t v = std::max(0, std::min(dq::vcount(s), dq::MAXV)), n = std::max(0, std::min(dq::icount(s), dq::MAXI));
    memcpy(d, s, v * 12); memcpy(d + 0x1E0000, s + 0x1E0000, v * 8); memcpy(d + 0x320000, s + 0x320000, v * 12);
    memcpy(d + 0x500000, s + 0x500000, v * 4); memcpy(d + 0x5A0000, s + 0x5A0000, n * 2);
    dq::vcount(d) = dq::vcount(s); dq::icount(d) = dq::icount(s);
    for (int l = 0; l < dq::LAYERS; l++) { int c = std::max(0, std::min(dq::count(s, l), dq::MAXREC)); memcpy(dq::layer(d, l), dq::layer(s, l), (size_t)c * dq::REC); dq::count(d, l) = c; }
}
static void setGlobals(const float *P, const float *V, const float *ui, const M4 &k, const Fov &f, float aspect, float eyeX, float eyeY) {   // k already holds the up/down tilt
    float *p = &g<float>(rva::gProj); memcpy(p, P, 64); projXY(p, centredY(f)); mul(V, k.m, &g<float>(rva::gView));
    float t = std::max(g_tanY, g_tanX / aspect); g<float>(rva::gFov) = 2 * atanf(t) / D2R;
    if (ui[15] > 0.5f && ui[0] != 0) { float hud[16]; hudMat(hud, f, cfg.hudDist, cfg.hudWidth * 0.5f, cfg.hudWidth * 0.5f / aspect, -eyeX, cfg.hudY - eyeY); mul(ui, hud, &g<float>(rva::gUiProj)); }
}
struct Cap { XImg *to = nullptr; bool done = false, hold = false; int eye = -1; } g_cap;
static bool g_inDraw, g_icNow; static ULONGLONG g_icAt;
struct Stat { int frames = 0, stereo = 0, flat = 0; ULONGLONG t = 0; double draw = 0; } g_st; static float g_fps;

static ID3D12Resource *backBuffer(void *sc) {
    auto *dx = sc ? *(IDXGISwapChain3 **)((uint8_t *)sc + 8) : nullptr; ID3D12Resource *r = nullptr;
    return dx && SUCCEEDED(dx->GetBuffer(dx->GetCurrentBackBufferIndex(), IID_PPV_ARGS(&r))) ? r : nullptr;
}
static void finishXrFrame(bool stereo);
static int hkPresent(void *q, void **desc) {
    if (xr.running && xr.begun && desc) {
        if (ID3D12Resource *bb = backBuffer(desc[0])) {
            if (g_cap.to) { g_cap.done = captureTo(*g_cap.to, bb, g_cap.eye < 0 ? "flat screen" : g_cap.eye ? "right eye" : "left eye"); if (g_icNow && g_cap.eye >= 0) imgCheckCopy(g_cap.eye, bb); }
            else if (!g_inDraw) captureTo(g_flat, bb, "flat screen");
            bb->Release();
        }
        if (g_cap.to && g_cap.hold) return 0;        // first eye: nothing to show on the monitor yet
    }
    int r = oPresent(q, desc);
    if (!g_inDraw && xr.running) { finishXrFrame(false); xrPoll(); xrBegin(); }   // loading screens present on their own
    return r;
}
#include "menu.h"

static XrCompositionLayerProjectionView g_pv[2]; static XrCompositionLayerProjection g_pl; static XrCompositionLayerQuad g_ql[4];
static void quad(XrCompositionLayerQuad &q, XImg &s, Q4 o, V3 p, float w, float h, bool blend) {
    q = {XR_TYPE_COMPOSITION_LAYER_QUAD}; q.space = xr.local; q.eyeVisibility = XR_EYE_VISIBILITY_BOTH; q.pose = unRc(o, p); q.size = {w, h};
    if (blend) q.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT | XR_COMPOSITION_LAYER_UNPREMULTIPLIED_ALPHA_BIT;
    q.subImage = {s.h, {{0, 0}, {(int)s.w, (int)s.h2}}, 0};
}
static void finishXrFrame(bool stereo) {
    if (!xr.begun) return;
    std::vector<XrCompositionLayerBaseHeader *> L; int nq = 0;
    if (xr.fs.shouldRender && xr.posed) {
        if (stereo) {
            for (int e = 0; e < 2; e++) {
                int src = cfg.swapEyes ? 1 - e : e; g_pv[e] = {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}; g_pv[e].pose = xr.views[e].pose; { Fov f = drawFov(src); g_pv[e].fov = {atanf(f.l), atanf(f.r), atanf(f.u), atanf(f.d)}; }
                g_pv[e].subImage = {g_eye[src].h, {{0, 0}, {(int)g_eye[src].w, (int)g_eye[src].h2}}, 0};
            }
            g_pl = {XR_TYPE_COMPOSITION_LAYER_PROJECTION}; g_pl.space = xr.local; g_pl.viewCount = 2; g_pl.views = g_pv; L.push_back((XrCompositionLayerBaseHeader *)&g_pl);
            if (g_toolOn && cfg.toolDot && dotReady()) { M4 c = toolM(); V3 p = c.row(3) + norm(c.row(1)) * (cfg.dotDist * cfg.worldScale), l = xformPt(p, rigidInv(g_f.base)) * (1 / cfg.worldScale); float d = cfg.dotDist * 0.012f; quad(g_ql[nq], g_dot, xr.headQ, {l.x, l.z, -l.y}, d, d, true); L.push_back((XrCompositionLayerBaseHeader *)&g_ql[nq++]); }
            else if (cfg.aimDots && g_handsOn && dotReady()) for (int h = 0; h < 2; h++) if (xr.hand[h].ok && g_gun[h].cal) {
                V3 f = norm(xformDir(rigidInv(g_gun[h].fix).row(1), g_gun[h].hand)), p = xformPt(g_gun[h].muzzle, g_gun[h].hand) + f * (cfg.dotDist * cfg.worldScale);
                V3 l = xformPt(p, rigidInv(g_f.base)) * (1 / cfg.worldScale); float d = cfg.dotDist * 0.012f; quad(g_ql[nq], g_dot, xr.headQ, {l.x, l.z, -l.y}, d, d, true); L.push_back((XrCompositionLayerBaseHeader *)&g_ql[nq++]);
            }
        } else if (g_flat.filled) { quad(g_ql[nq], g_flat, {0, 0, 0, 1}, {0, 0, -cfg.screenDist}, cfg.screenWidth, cfg.screenWidth * g_flat.h2 / g_flat.w, false); L.push_back((XrCompositionLayerBaseHeader *)&g_ql[nq++]); }
        if (g_menuOpen && menuUpload()) { quad(g_ql[nq], g_menu, g_menuQ, g_menuP, 1.0f, 0.75f, true); L.push_back((XrCompositionLayerBaseHeader *)&g_ql[nq++]); }
    }
    xrEnd(L);
}
static int g_vpeak;
static void heartbeat(int w, int h) {
    g_st.frames++; ULONGLONG t = GetTickCount64(); if (!g_st.t) g_st.t = t;
    if (t - g_st.t < 5000) return;
    float s = (t - g_st.t) * 0.001f; g_fps = g_st.frames / s;
    logf_("%.0f fps | %d in 3D, %d flat | %dx%d per eye | draw %.1f ms, headset wait %.1f ms | draws: world %d, HUD %d | guns L%d R%d%s", g_fps, g_st.stereo, g_st.flat, w, h,
          g_st.frames ? g_st.draw / g_st.frames : 0, g_st.frames ? g_waitMs / g_st.frames : 0, g_kind[0], g_kind[1], g_gun[0].shots, g_gun[1].shots, g_menuOpen ? " | menu open" : "");
    if (g_f.on) logf_("   head (%.2f %.2f %.2f) hands %s%s, body yaw %.0f, game camera yaw %.0f, crouch %.2f, move state %02X, window %s", g_f.head.m[12], g_f.head.m[13], g_f.head.m[14], xr.hand[0].ok ? "L" : "-", xr.hand[1].ok ? "R" : "-", g_yaw / D2R, g_gameYaw / D2R, g_cr.amount, g_f.j ? g_f.j[0x490] : 0, GetForegroundWindow() && [] { DWORD p; GetWindowThreadProcessId(GetForegroundWindow(), &p); return p == GetCurrentProcessId(); }() ? "in front" : "NOT in front");
    logf_("   busiest frame used %d of %d vertices", g_vpeak, dq::MAXV); g_vpeak = 0;
    g_st = Stat{}; g_st.t = t; g_waitMs = 0;
}
static void hookPresent() {
    void *&p = g<void *>(rva::pfnPresent);
    if (p && p != (void *)hkPresent) { oPresent = (int (*)(void *, void **))p; p = (void *)hkPresent; logf_("Present hooked"); }
}
static void turnInput(); static void ensurePad();
static void watchWorld() {                           // notes in the log whenever most of the level goes missing
    static float avg; static bool low; static int n; float d = (float)g_kind[0]; bool l = avg > 60 && d < avg * 0.3f;
    if (l != low && n < 60) { n++; logf_(l ? "World nearly empty: %d draws, usually %.0f (head's room %p, Jango's %p, game camera's %p)" : "World is back: %d draws, usually %.0f", g_kind[0], avg, g_room.head, g_roomJ, g_room.game); }
    low = l; avg += (d - avg) * (l ? 0.002f : 0.02f); if (avg < 1) avg = d;
}
static void hkDraw(int w, int h) {
    noLamp();
    findPistols();
    if (uint8_t *q = g<uint8_t *>(rva::Queue)) if (g<uint32_t>(rva::Slot) < 2) g_vpeak = std::max(g_vpeak, dq::vcount(q + g<uint32_t>(rva::Slot) * dq::SIZE));
    g_frameNo++; bool st = g_stereoFrame; g_stereoFrame = false; unswap(); hookPresent(); ensurePad();
    void **fq = g<void **>(rva::ForgeQueue); uint8_t *sc = g<uint8_t *>(rva::ForgeSwap);
    if (!xr.ses && fq && fq[0] && sc && GetTickCount64() >= xr.retryAt) xrStart((ID3D12CommandQueue *)fq[0]);
    if (xr.inst && !xr.running) xrPoll();
    if (!xr.running) { oDraw(w, h); return; }
    if (sc) *(uint32_t *)(sc + 0x10) &= ~7u;         // monitor vsync off: the headset sets the pace
    if (!xr.begun) xrBegin();
    LARGE_INTEGER a, b, f; QueryPerformanceCounter(&a); g_inDraw = true; bool did3D = false;
    uint32_t slot = g<uint32_t>(rva::Slot); uint8_t *Q = g<uint8_t *>(rva::Queue);
    if (st && w > 0 && h > 0 && slot < 2 && Q && xr.begun && xr.fs.shouldRender) {
        uint8_t set[24], *S = G + rva::Settings; memcpy(set, S, 24);
        *(int *)S = 0; *(int *)(S + 4) = (int)cfg.ao; if (!cfg.bloom) *(int *)(S + 8) = 0;
        S[16] = 0; S[17] = cfg.fxaa != 0; if (!cfg.dof) S[19] = S[21] = 0;       // motion blur and TAA mix frames, so never in 3D
        float P0[16], V0[16], U0[16], fov0 = g<float>(rva::gFov), dt0 = g<float>(rva::gDrawDt); memcpy(P0, &g<float>(rva::gProj), 64); memcpy(V0, &g<float>(rva::gView), 64); memcpy(U0, &g<float>(rva::gUiProj), 64);
        uint8_t *q0 = Q + slot * dq::SIZE, *q1 = Q + (slot ^ 1) * dq::SIZE; float asp = (float)w / h;
        g_icNow = cfg.imageCheck && GetTickCount64() >= g_icAt && !g_ic[0].pending; if (g_icNow) g_icAt = GetTickCount64() + 10000;
        drawArms(q0);
        saveRecords(q0); bool ok[2]{}; watchWorld();
        for (int e = 0; e < 2; e++) {
            uint8_t *q = e ? q1 : q0; M4 k; eyeMat(e, k); Fov fv = drawFov(e); k = tiltY(k, fv); V3 ep = rot(conj(xr.headQ), rcP(Vx(xr.views[e].pose.position)) - xr.headP);
            if (e) { if (g<uint32_t>(rva::Slot) != (slot ^ 1)) break; copyQueue(q1, q0); g<float>(rva::gDrawDt) = 0; }
            patchRecords(q, k); setGlobals(g_P, g_V, U0, k, fv, asp, ep.x, ep.y);
            g_cap = {&g_eye[e], false, e == 0, e}; oDraw(w, h); ok[e] = g_cap.done; g_cap = Cap{};
        }
        g_icNow = false; memcpy(S, set, 24); g<float>(rva::gFov) = fov0; g<float>(rva::gDrawDt) = dt0; memcpy(&g<float>(rva::gProj), P0, 64); memcpy(&g<float>(rva::gView), V0, 64); memcpy(&g<float>(rva::gUiProj), U0, 64);
        did3D = ok[0] && ok[1]; g_st.stereo += did3D;
        if (did3D) check(C_STEREO, true, "%dx%d each, %d world draws", w, h, g_kind[0]); else { static int n; if (n++ < 5) logf_("3D frame incomplete: left %d right %d slot %u->%u", ok[0], ok[1], slot, g<uint32_t>(rva::Slot)); }
        ImgStat is;
        if (imgCheckRead(is)) {
            Fov l = drawFov(0), r = drawFov(1); float base = ((l.r + l.l) / (l.r - l.l) - (r.r + r.l) / (r.r - r.l)) * 0.5f * IW;
            logf_("Image check: brightness L %.0f R %.0f, difference %.1f, best line-up at %+d of %d columns (far objects expected near %+.0f), %.1f left over", is.mean[0], is.mean[1], is.diff, is.shift, IW, base, is.bestDiff);
            bool lit = is.mean[0] > 2 && is.mean[1] > 2; if (lit || g_check[C_IMAGES] != 1) check(C_IMAGES, lit, "brightness L %.0f R %.0f", is.mean[0], is.mean[1]);
            if (lit) check(C_DEPTH, is.diff > 0.3f && fabsf(is.mean[0] - is.mean[1]) < 25, "difference %.1f, shift %+d", is.diff, is.shift);
        }
    } else { g_cap = {&g_flat, false, false, -1}; oDraw(w, h); g_st.flat += g_cap.done; g_cap = Cap{}; }
    g_inDraw = false; QueryPerformanceCounter(&b); QueryPerformanceFrequency(&f); g_st.draw += (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
    static bool was; if (was != did3D) { was = did3D; logf_("Now showing: %s", did3D ? "3D view" : "flat cinema screen"); }
    finishXrFrame(did3D); xrPoll(); xrBegin(); if (xr.running) { menuTick(); turnInput(); } heartbeat(w, h); g_kind[0] = g_kind[1] = 0;
}

// ===== virtual gamepad =====
static bool g_in3D() { return g_applyFrame != ~0u && g_frameNo - g_applyFrame <= 3; }
static bool g_stickVert;                             // right stick is pushed up or down: jump / crouch, so no turning
static void turnInput() {
    static float last; static bool armed = true; LARGE_INTEGER t, f; QueryPerformanceCounter(&t); QueryPerformanceFrequency(&f);
    float now = (float)(t.QuadPart % (f.QuadPart * 3600)) / f.QuadPart, dt = std::min(0.1f, std::max(0.f, now - last)); last = now;
    if (g_menuOpen || !g_in3D() || !cfg.firstPerson) return;
    float x = xr.hand[1].grip > 0.6f || g_stickVert ? 0 : xr.hand[1].sx;
    if (cfg.snapTurn) { if (fabsf(x) < 0.4f) armed = true; else if (armed && fabsf(x) > 0.7f) { armed = false; g_yaw -= (x > 0 ? 1 : -1) * cfg.snapDeg * D2R; } }
    else if (fabsf(x) > cfg.deadzone) g_yaw -= x * cfg.smoothSpeed * D2R * dt;
}
static void padState(XINPUT_GAMEPAD &p) {
    memset(&p, 0, sizeof p); if (!xr.running || !xr.focused() || g_menuOpen) return;
    if (g_padBlock) {                                // the press that closed the VR menu must not reach the game
        auto &a = xr.hand[0], &b = xr.hand[1]; if (xr.bA || xr.bB || xr.bX || xr.bY || xr.bMenu || a.stick || b.stick || a.trig > 0.3f || b.trig > 0.3f || a.grip > 0.5f || b.grip > 0.5f || fabsf(a.sx) + fabsf(a.sy) > 0.4f) return;
        g_padBlock = false;
    }
    Hand l = xr.hand[0], r = xr.hand[1]; bool in3 = g_in3D(); float ax[3]{};
    auto put = [&](int i, float v) { auto &b = BINDS[i]; if (v > 0.5f) p.wButtons |= b.mask; if (b.axis) ax[b.axis] = std::max(ax[b.axis], v); };
    static bool vert; vert = cfg.stickJump && fabsf(r.sy) > (vert ? 0.45f : 0.6f) && fabsf(r.sy) > fabsf(r.sx) * (vert ? 0.8f : 1.2f); g_stickVert = vert && in3 && cfg.firstPerson;
    bool mod = r.grip > 0.6f && !(g_two.owns && g_two.h == 0), twin = in3 && cfg.motionGuns && fp() && g_havePistols;
    static bool bStale; if (!xr.bB) bStale = false; else if (!in3) bStale = true;      // the B that left a menu is not a flashlight press
    if (in3 && cfg.firstPerson) { put(B_A, xr.bA); if (!bStale) put(B_B, xr.bB); } else p.wButtons |= (xr.bA ? 0x1000 : 0) | (xr.bB ? 0x2000 : 0); put(B_X, xr.bX); put(B_Y, xr.bY); offGrip(); put(B_LG, g_two.owns && g_two.h == 1 ? 0 : l.grip); put(B_RG, g_two.owns && g_two.h == 0 ? 0 : r.grip); put(B_MENU, g_menuTap);
    if (!(l.stick && r.stick)) { put(B_LS, l.stick); put(B_RS, r.stick); }
    if (!twin) { bool tool = in3 && g_toolOn; put(B_LT, tool ? 0 : l.trig); put(B_RT, tool ? std::max(l.trig, r.trig) : r.trig); }                        // with twin pistols the triggers are the guns
    float lx = l.sx, ly = l.sy, rx = r.sx, ry = r.sy;
    if (in3) {
        if (cfg.firstPerson || mod) { if (!mod) { put(B_UP, vert && ry > 0); put(B_DOWN, vert && ry < 0); } if (mod) { put(B_LEFT, rx < -0.7f); put(B_RIGHT, rx > 0.7f); } rx = ry = 0; }
        if (cfg.firstPerson) {                                                   // stick is relative to where you look, not to the hidden game camera
            float want = cfg.moveBy && l.ok ? yawOf(ctrlWorld(0).row(1)) : yawOf(g_f.head.row(1)), a = want - g_gameYaw, c = cosf(a), s = sinf(a), x = lx * c - ly * s; ly = lx * s + ly * c; lx = x;
        }
    }
    if (!in3) p.wButtons |= (ry > 0.6f ? 1 : 0) | (ry < -0.6f ? 2 : 0) | (rx < -0.6f ? 4 : 0) | (rx > 0.6f ? 8 : 0);   // menus: right stick is also the D-pad
    auto ax16 = [](float x, float y, SHORT &ox, SHORT &oy) {
        float m = sqrtf(x * x + y * y), d = cfg.deadzone; if (m <= d) { ox = oy = 0; return; }
        float o = std::min(1.f, (m - d) / (0.95f - d)) * 0.76f + 0.24f; ox = (SHORT)(x / m * o * 32767); oy = (SHORT)(y / m * o * 32767); };
    ax16(lx, ly, p.sThumbLX, p.sThumbLY); ax16(rx, ry, p.sThumbRX, p.sThumbRY);
    p.bLeftTrigger = (BYTE)(std::min(1.f, ax[1]) * 255); p.bRightTrigger = (BYTE)(std::min(1.f, ax[2]) * 255);
}
// The game lists open pads and reads them through a few SDL calls. SDL only accepts pads Windows can see, so the mod adds its own
// entry through the game's "controller connected" routine and answers the calls for that entry itself.
constexpr int PADIDX = 0x5651; static int g_padObj; static void *const PAD = &g_padObj; static XINPUT_GAMEPAD g_pad;
static int (*oPadId)(int); static void *(*oPadOpen)(int); static int (*oPadType)(int); static short (*oPadAxis)(void *, int);
static uint8_t (*oPadButton)(void *, int); static int (*oPadRumble)(void *, uint16_t, uint16_t, uint32_t); static void (*oPadClose)(void *);
static int hkPadId(int i) { return i == PADIDX ? PADIDX : oPadId(i); }
static void *hkPadOpen(int i) { return i == PADIDX ? PAD : oPadOpen(i); }
static int hkPadType(int i) { return i == PADIDX ? 2 : oPadType(i); }                          // Xbox One
static void hkPadClose(void *p) { if (p != PAD) oPadClose(p); }
static void *realPad() { int n = g<int>(rva::PadCount); for (int i = 0; i < n && i < 16; i++) if ((&g<void *>(rva::PadHandles))[i] != PAD) return (&g<void *>(rva::PadHandles))[i]; return nullptr; }
static void logPad() {                                // which buttons were pressed, and in which kind of screen
    static uint32_t was; static int n; uint32_t b = g_pad.wButtons | (g_pad.bLeftTrigger > 60 ? 0x10000 : 0) | (g_pad.bRightTrigger > 60 ? 0x20000 : 0) | (abs(g_pad.sThumbLX) + abs(g_pad.sThumbLY) > 12000 ? 0x40000 : 0) | (abs(g_pad.sThumbRX) + abs(g_pad.sThumbRY) > 12000 ? 0x80000 : 0);
    static const char *N[] = {"UP", "DOWN", "LEFT", "RIGHT", "START", "BACK", "L-click", "R-click", "LB", "RB", "", "", "A", "B", "X", "Y", "LT", "RT", "left stick", "right stick"};
    uint32_t d = b & ~was; was = b; if (d && n++ < 400) for (int i = 0; i < 20; i++) if (d >> i & 1) logf_("Pad: %s (%s)", N[i], g_in3D() ? "3D" : "flat screen");
}
static short hkPadAxis(void *p, int a) {
    if (p != PAD) return oPadAxis(p, a);
    if (a == 0) { padState(g_pad); logPad(); check(C_PAD, true, "the game is reading it"); }
    int v = 0; switch (a) { case 0: v = g_pad.sThumbLX; break; case 1: v = -g_pad.sThumbLY; break; case 2: v = g_pad.sThumbRX; break; case 3: v = -g_pad.sThumbRY; break; case 4: v = g_pad.bLeftTrigger * 32767 / 255; break; case 5: v = g_pad.bRightTrigger * 32767 / 255; }
    if (!v) if (void *q = realPad()) v = oPadAxis(q, a);      // a real pad still works alongside
    return (short)v;
}
static uint8_t hkPadButton(void *p, int b) {
    if (p != PAD) return oPadButton(p, b);
    static const uint16_t M[15] = {0x1000, 0x2000, 0x4000, 0x8000, 0x20, 0, 0x10, 0x40, 0x80, 0x100, 0x200, 1, 2, 4, 8};
    if (b >= 0 && b < 15 && (g_pad.wButtons & M[b])) return 1;
    void *q = realPad(); return q ? oPadButton(q, b) : 0;
}
static int hkPadRumble(void *p, uint16_t lo, uint16_t hi, uint32_t ms) {
    if (p != PAD) return oPadRumble(p, lo, hi, ms);
    if (xr.running && cfg.vibration && !g_menuOpen) for (float &b : g_buzz) b = std::max(b, std::max(lo, hi) / 65535.f * 0.7f);
    if (void *q = realPad()) oPadRumble(q, lo, hi, ms); return 0;
}
static void ensurePad() {                             // put our pad first in the game's list; it only plays from the first
    if (!g<uint8_t>(rva::PadReady)) return;
    int &n = g<int>(rva::PadCount); void **h = &g<void *>(rva::PadHandles); int *id = &g<int>(rva::PadIds); uint8_t *ty = &g<uint8_t>(rva::PadTypes); int at = -1;
    for (int i = 0; i < n && i < 16; i++) if (h[i] == PAD) at = i;
    if (at == 0 || n < 0 || n > 15) return;
    if (at < 0) { static int tries; if (tries++ > 20 || !((bool (*)(int))(G + rva::PadAdded))(PADIDX)) return; at = n - 1; if (at < 0 || h[at] != PAD) return; logf_("Quest controllers added to the game as a gamepad%s", at ? ", ahead of the real one" : ""); }
    std::swap(h[0], h[at]); std::swap(id[0], id[at]); std::swap(ty[0], ty[at]);
}

// ===== graphics card choice =====
// Virtual displays make Windows list one card several times under different ids. The headset accepts only one of them, and the
// game may pick another. So ask the headset first, then show the game only that entry. Other programs' calls are left alone.
static HRESULT(STDMETHODCALLTYPE *oEnumPref)(IDXGIFactory6 *, UINT, DXGI_GPU_PREFERENCE, REFIID, void **);
static HRESULT(WINAPI *oFactory2)(UINT, REFIID, void **);
static LUID g_luid; static bool g_haveLuid;
static bool sameLuid(LUID a, LUID b) { return a.LowPart == b.LowPart && a.HighPart == b.HighPart; }
static HRESULT STDMETHODCALLTYPE hkEnumPref(IDXGIFactory6 *f, UINT i, DXGI_GPU_PREFERENCE p, REFIID iid, void **out) {
    auto *ra = (uint8_t *)__builtin_return_address(0);
    if (!g_haveLuid || ra < G || ra >= G + rva::IMAGESIZE) return oEnumPref(f, i, p, iid, out);
    int hit = -1, n = 0; static bool told;
    for (; n < 16; n++) {
        IDXGIAdapter *a = nullptr; if (FAILED(oEnumPref(f, n, p, __uuidof(IDXGIAdapter), (void **)&a)) || !a) break;
        DXGI_ADAPTER_DESC d{}; a->GetDesc(&d); a->Release(); bool m = sameLuid(d.AdapterLuid, g_luid); if (m && hit < 0) hit = n;
        if (!told) logf_("  card %d: %ls, id %lx-%lx%s", n, d.Description, d.AdapterLuid.HighPart, d.AdapterLuid.LowPart, m ? "  <- headset" : "");
    }
    if (!told) { told = true; if (hit >= 0) check(C_CARD, true, "game sent to card %d of %d, the headset's", hit, n); else check(C_CARD, false, "headset's card is not among the %d listed; game left to choose", n); }
    if (hit < 0) return oEnumPref(f, i, p, iid, out);
    if (i == 0) return oEnumPref(f, hit, p, iid, out);
    if (out) *out = nullptr; return DXGI_ERROR_NOT_FOUND;
}
EXPORT void hookFactory(void *f) {
    void **slot = *(void ***)f + 29; if (*slot == (void *)hkEnumPref) return;
    DWORD old; if (!VirtualProtect(slot, 8, PAGE_READWRITE, &old)) { logf_("Could not hook the card list"); return; }
    oEnumPref = (decltype(oEnumPref))*slot; *slot = (void *)hkEnumPref; VirtualProtect(slot, 8, old, &old);
}
EXPORT void setHeadsetCard(LONG hi, DWORD lo) { g_luid.HighPart = hi; g_luid.LowPart = lo; g_haveLuid = true; }
static void rememberCard() { char b[40]; snprintf(b, sizeof b, "%lx-%lx", g_luid.HighPart, g_luid.LowPart); WritePrivateProfileStringA("Headset", "Card", b, g_ini); }
static void wrongCard(LUID l) { g_luid = l; g_haveLuid = true; rememberCard(); }
static HRESULT WINAPI hkFactory2(UINT fl, REFIID iid, void **out) {
    if (!g_haveLuid) {                               // before the game's renderer exists
        LUID l; if (xrAskCard(l)) { g_luid = l; g_haveLuid = true; rememberCard(); logf_("Headset needs card id %lx-%lx", l.HighPart, l.LowPart); }
        else { char b[40]; GetPrivateProfileStringA("Headset", "Card", "", b, sizeof b, g_ini); unsigned long lo; long hi;
            if (sscanf(b, "%lx-%lx", (unsigned long *)&hi, &lo) == 2) { setHeadsetCard(hi, lo); logf_("Headset not answering yet; using the card id from last time, %lx-%lx", hi, lo); } else logf_("Headset not answering yet; game picks its own card"); }
    }
    HRESULT hr = oFactory2(fl, iid, out); IDXGIFactory6 *f6 = nullptr;
    if (SUCCEEDED(hr) && out && *out && SUCCEEDED(((IUnknown *)*out)->QueryInterface(IID_PPV_ARGS(&f6)))) { hookFactory(f6); f6->Release(); }
    return hr;
}
static FARPROC WINAPI hkGetProc(HMODULE m, LPCSTR n) {
    FARPROC r = GetProcAddress(m, n);
    if (r && ((uintptr_t)n >> 16) && !strcmp(n, "CreateDXGIFactory2")) { oFactory2 = (decltype(oFactory2))r; return (FARPROC)hkFactory2; }
    return r;
}

// ===== crash notes =====
static LONG CALLBACK onCrash(EXCEPTION_POINTERS *e) {
    static LONG n; DWORD c = e->ExceptionRecord->ExceptionCode;
    if (c != EXCEPTION_ACCESS_VIOLATION && c != EXCEPTION_ILLEGAL_INSTRUCTION && c != EXCEPTION_INT_DIVIDE_BY_ZERO && c != EXCEPTION_PRIV_INSTRUCTION && c != 0xC0000409) return EXCEPTION_CONTINUE_SEARCH;
    if (InterlockedIncrement(&n) > 4) return EXCEPTION_CONTINUE_SEARCH;
    auto name = [](void *p, char *o) { HMODULE m = nullptr; char f[MAX_PATH] = "?"; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)p, &m); if (m) GetModuleFileNameA(m, f, MAX_PATH); char *s = strrchr(f, '\\'); snprintf(o, 120, "%s+%llX", s ? s + 1 : f, (unsigned long long)((uint8_t *)p - (uint8_t *)m)); };
    char a[120]; name(e->ExceptionRecord->ExceptionAddress, a);
    // After the game's main code has returned, exit() can fault while tidying up. Nothing is left to save by then, so just close.
    if (G) { auto **s = (void **)e->ContextRecord->Rsp; MEMORY_BASIC_INFORMATION q; if (VirtualQuery(s, &q, sizeof q) && q.State == MEM_COMMIT) for (int i = 0; i < 4000 && (uint8_t *)(s + i + 1) <= (uint8_t *)q.BaseAddress + q.RegionSize; i++) if (s[i] == G + rva::RET_EXIT) { logf_("Game closed (%s faulted during exit, ignored)", a); TerminateProcess(GetCurrentProcess(), 0); } }
    logf_("CRASH %08lX at %s, touching %llX (in draw %d, eye %d, menu %d)", c, a, c == EXCEPTION_ACCESS_VIOLATION ? (unsigned long long)e->ExceptionRecord->ExceptionInformation[1] : 0ull, g_inDraw, g_cap.eye, g_menuOpen);
    auto **sp = (void **)e->ContextRecord->Rsp; MEMORY_BASIC_INFORMATION mi; int out = 0;
    if (VirtualQuery(sp, &mi, sizeof mi) && mi.State == MEM_COMMIT) for (int i = 0; i < 400 && out < 14 && (uint8_t *)(sp + i + 1) <= (uint8_t *)mi.BaseAddress + mi.RegionSize; i++) {
        uint8_t *v = (uint8_t *)sp[i]; if (v > G + 0x1000 && v < G + 0x6AB000 && v[-5] == 0xE8) { logf_("   called from TangoPC.exe+%llX", (unsigned long long)(v - G)); out++; }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

// ===== install =====
static uint8_t *allocNear(uint8_t *t) {
    SYSTEM_INFO si; GetSystemInfo(&si); uintptr_t gr = si.dwAllocationGranularity, b = (uintptr_t)t & ~(gr - 1);
    for (uintptr_t d = gr; d < 0x70000000; d += gr) {
        void *p; if (b > d && (p = VirtualAlloc((void *)(b - d), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE))) return (uint8_t *)p;
        if ((p = VirtualAlloc((void *)(b + d), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE))) return (uint8_t *)p;
    }
    return nullptr;
}
EXPORT int installHooks(uint8_t *base) {
    G = base; auto *nt = (IMAGE_NT_HEADERS64 *)(G + ((IMAGE_DOS_HEADER *)G)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != rva::TIMESTAMP || nt->OptionalHeader.SizeOfImage != rva::IMAGESIZE) { check(C_HOOKS, false, "different game version (%08lX). Mod left off.", nt->FileHeader.TimeDateStamp); return 0; }
    struct { rva::Hook h; void *to; void **orig; const char *n; } T[] = {
        {rva::CameraApply, (void *)hkCameraApply, (void **)&oCameraApply, "CameraApply"}, {rva::BeginCamera, (void *)hkBeginCamera, (void **)&oBeginCamera, "BeginCamera"},
        {rva::BoneWorld, (void *)hkBoneWorld, (void **)&oBoneWorld, "BoneWorld"}, {rva::AimRedirect, (void *)hkAimRedirect, (void **)&oAimRedirect, "AimRedirect"},
        {rva::DrawMesh, (void *)hkDrawMesh, (void **)&oDrawMesh, "DrawMesh"}, {rva::DrawMeshPass, (void *)hkDrawMeshPass, (void **)&oDrawMeshPass, "DrawMeshPass"}, 
        {rva::DrawGeo, (void *)hkDrawGeo, (void **)&oDrawGeo, "DrawGeo"},
        {rva::FxUpdate, (void *)hkFxUpdate, (void **)&oFxUpdate, "FxUpdate"}, {rva::FxDraw, (void *)hkFxDraw, (void **)&oFxDraw, "FxDraw"}, {rva::FxShape, (void *)hkFxShape, (void **)&oFxShape, "FxShape"},
        {rva::LampPoint, (void *)hkLampPoint, (void **)&oLampPoint, "LampPoint"},
        {rva::PadId, (void *)hkPadId, (void **)&oPadId, "PadId"}, {rva::PadOpen, (void *)hkPadOpen, (void **)&oPadOpen, "PadOpen"}, {rva::PadType, (void *)hkPadType, (void **)&oPadType, "PadType"},
        {rva::PadAxis, (void *)hkPadAxis, (void **)&oPadAxis, "PadAxis"}, {rva::PadButton, (void *)hkPadButton, (void **)&oPadButton, "PadButton"}, {rva::PadRumble, (void *)hkPadRumble, (void **)&oPadRumble, "PadRumble"}, {rva::PadClose, (void *)hkPadClose, (void **)&oPadClose, "PadClose"}, {rva::Draw, (void *)hkDraw, (void **)&oDraw, "Draw"}};
    for (auto &t : T) { uint8_t *s = G + t.h.stub; if (s[0] != 0xE9 || s + 5 + *(int32_t *)(s + 1) != G + t.h.fn) { check(C_HOOKS, false, "%s is not where expected. Mod left off.", t.n); return 0; } }
    uint8_t *m = allocNear(G); if (!m) { check(C_HOOKS, false, "no memory near the game code"); return 0; }
    int i = 0; for (auto &t : T) { uint8_t *r = m + 16 * i++; static const uint8_t j[6] = {0xFF, 0x25, 0, 0, 0, 0}; memcpy(r, j, 6); memcpy(r + 6, &t.to, 8); *t.orig = G + t.h.fn; }
    DWORD old; VirtualProtect(m, 4096, PAGE_EXECUTE_READ, &old); i = 0;
    for (auto &t : T) {
        uint8_t *s = G + t.h.stub; int32_t rel = (int32_t)(m + 16 * i++ - (s + 5));
        if (!VirtualProtect(s, 5, PAGE_EXECUTE_READWRITE, &old)) { check(C_HOOKS, false, "could not write %s", t.n); return 0; }
        memcpy(s + 1, &rel, 4); VirtualProtect(s, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), s, 5);
    }
    void **iat = (void **)(G + rva::IatGetProcAddress);
    if (*iat == (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetProcAddress") || *iat) { VirtualProtect(iat, 8, PAGE_READWRITE, &old); *iat = (void *)hkGetProc; VirtualProtect(iat, 8, old, &old); }
    check(C_HOOKS, true, "%d of %d in place", i, i); return 1;
}
static void openLog(HMODULE self) {
    char d[MAX_PATH + 80]; DWORD n = GetModuleFileNameA(self, d, MAX_PATH); char *s = n && n < MAX_PATH ? strrchr(d, '\\') : nullptr; if (!s) return;
    strcpy(s + 1, "TangoVR_arms.dat"); strcpy(g_armFile, d);
    strcpy(s + 1, "TangoVR.ini"); strcpy(g_ini, d); strcpy(s + 1, "TangoVR_logs"); CreateDirectoryA(d, nullptr);
    SYSTEMTIME t; GetLocalTime(&t); sprintf(s + 13, "\\%s_%04d%02d%02d_%02d%02d%02d.log", BUILD_NAME, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    g_log = CreateFileA(d, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
}
BOOL WINAPI DllMain(HINSTANCE self, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self); InitializeCriticalSection(&g_logcs); openLog(self); logf_("%s, built %s %s", BUILD_NAME, __DATE__, __TIME__); cfgLoad(); cfgSave(); { Cfg d; for (auto &i : ITEMS) if (i.v) { float v = *(float *)((char *)&d + ((char *)i.v - (char *)&cfg)); if (v != *i.v) logf_("  setting %s.%s = %g (default %g)", i.sec, i.key, *i.v, v); } }
        AddVectoredExceptionHandler(0, onCrash);
        installHooks((uint8_t *)GetModuleHandleW(nullptr));
    }
    return TRUE;
}
