// Jango's forearms and hands. The model is in TangoVR_arms.dat next to the mod; without that file there are simply no arms.
#pragma once
struct ArmSide { uint32_t nv = 0, ni = 0; float fore = 0.27f; V3 wrist[4]; const float *v = nullptr; const uint16_t *ix = nullptr; std::vector<float> p, n, uv; };   // poses: grip, trigger pulled, fist, open
static struct { bool tried = false, ok = false; std::vector<uint8_t> file; M4 grip = ident(); ArmSide s[2]; std::vector<uint8_t> pix; UINT w = 0, h = 0; uint32_t tex = 0; void *res = nullptr; int fails = 0; float fist[2] = {0, 0}; int drawn = 0; } g_arm;
static char g_armFile[MAX_PATH + 40]; constexpr int ARMF = 30;
static bool armLoad() {
    if (g_arm.tried) return g_arm.ok; g_arm.tried = true; HANDLE f = CreateFileA(g_armFile, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) { logf_("No TangoVR_arms.dat, so no arms"); return false; }
    DWORD n = GetFileSize(f, nullptr), got = 0; if (n > 1000 && n < (64u << 20)) { g_arm.file.resize(n); ReadFile(f, g_arm.file.data(), n, &got, nullptr); } CloseHandle(f);
    const uint8_t *b = g_arm.file.data(); if (got != n || got < 1000 || memcmp(b, "ARM1", 4)) { logf_("TangoVR_arms.dat is damaged"); return false; }
    uint32_t png = *(uint32_t *)(b + 4); size_t o = 8; for (int r = 0; r < 3; r++, o += 12) g_arm.grip.set(r, *(V3 *)(b + o)); g_arm.grip.set(3, *(V3 *)(b + o)); o += 12;
    for (auto &s : g_arm.s) { s.nv = *(uint32_t *)(b + o); s.ni = *(uint32_t *)(b + o + 4); s.fore = *(float *)(b + o + 8); o += 12; memcpy(s.wrist, b + o, 48); o += 48; }
    for (auto &s : g_arm.s) { size_t need = (size_t)s.nv * ARMF * 4 + (((size_t)s.ni * 2 + 3) & ~(size_t)3); if (s.nv > 65535 || s.ni > 90000 || o + need > n) { logf_("TangoVR_arms.dat is damaged"); return false; }
        s.v = (const float *)(b + o); s.ix = (const uint16_t *)(b + o + (size_t)s.nv * ARMF * 4); o += need; for (uint32_t i = 0; i < s.ni; i++) if (s.ix[i] >= s.nv) { logf_("TangoVR_arms.dat is damaged"); return false; }
        s.p.resize(s.nv * 3); s.n.resize(s.nv * 3); s.uv.resize(s.nv * 2); for (uint32_t i = 0; i < s.nv; i++) memcpy(&s.uv[i * 2], s.v + i * ARMF + 28, 8); }
    if (o + png > n) return false; bool ok = decodePng(nullptr, b + o, png); g_arm.pix.swap(g_png); g_arm.w = g_pngW; g_arm.h = g_pngH;
    logf_(ok ? "Arms loaded: %u + %u triangles, texture %ux%u" : "Arms texture could not be read", g_arm.s[0].ni / 3, g_arm.s[1].ni / 3, g_arm.w, g_arm.h); return g_arm.ok = ok;
}
static bool armTexture() {
    if (g_arm.tex && g_arm.res && *texSlot(g_arm.tex) == g_arm.res) return true; if (g_arm.fails > 5 || g<int>(rva::TexFree) < 8) return false; g_arm.fails++;
    uint32_t &bound = g<uint32_t>(rva::TexBound), keep = bound, id = 0; ((void (*)(int, uint32_t *))(G + rva::GenTextures))(1, &id); if (!id || id >= 1024) return false;
    bound = id; ((void (*)(uint32_t, int, int, int, int, int, uint32_t, uint32_t, const void *))(G + rva::TexImage))(0xDE1, 0, 0x1908, (int)g_arm.w, (int)g_arm.h, 0, 0x1908, 0x1401, g_arm.pix.data()); bound = keep;
    g_arm.tex = id; g_arm.res = *texSlot(id); if (g_arm.res) g_arm.fails = 0; return g_arm.res != nullptr;
}
static M4 unitRows(M4 m) { for (int r = 0; r < 3; r++) m.set(r, norm(m.row(r))); return m; }
// Where hand h is: on the handle of what it holds, otherwise on the controller. straight = keep the wrist in line (darts, cable).
static M4 armHand(int h, bool &holds, bool &straight) {
    GunState &s = g_gun[h]; uint8_t *w = g_weapon; holds = straight = false; bool pistol = g_havePistols && s.cal && s.obj && isVt(s.obj, rva::VtBlaster) && (s.obj == w || (w && isVt(w, rva::VtDual))), rifle = g_two.h == h && s.cal;
    if (pistol || rifle) {
        holds = true; M4 mz = rigidInv(s.fix); V3 at = s.muzzle; if (rifle) at = {0, 0.268f, 0.047f};            // handles sit at the same place in the hand on every gun
        mz.set(3, at); M4 g = g_arm.grip; V3 c = g.row(3);
        g.set(3, c + V3{cfg.armX, cfg.armY, cfg.armZ} * 0.01f); return g * (mz * unitRows(s.hand));
    }
    straight = g_toolOn && h == g_toolHand; M4 m = ident(); m.set(3, V3{cfg.armX, cfg.armY, cfg.armZ} * 0.01f); return m * unitRows(ctrlWorld(h));
}
static void armPose(int h) {
    ArmSide &s = g_arm.s[h]; bool holds, straight; M4 H = armHand(h, holds, straight); Hand &c = xr.hand[h]; float t = std::min(1.f, std::max(0.f, c.trig));
    float want = straight || (g_two.latched && h != g_two.h) ? 1.f : std::min(1.f, std::max({0.f, c.grip, c.trig})); g_arm.fist[h] += (want - g_arm.fist[h]) * 0.3f; float k = g_arm.fist[h];
    V3 wr = holds ? s.wrist[0] : s.wrist[3] + (s.wrist[2] - s.wrist[3]) * k, W = xformPt(wr, H), M = H.row(1), I = H.row(2), y = M;
    if (!straight) {                                   // elbow: two-bone reach from a shoulder below and beside the head
        V3 f = g_f.head.row(1); f.z = 0; f = len(f) > 0.05f ? norm(f) : V3{-sinf(g_yaw), cosf(g_yaw), 0}; V3 r{f.y, -f.x, 0}; float sd = h ? 1.f : -1.f, ws = cfg.worldScale, a = 0.29f, b = s.fore;
        V3 S = g_f.head.row(3) + (r * (0.19f * sd) + f * -0.05f + V3{0, 0, -0.24f}) * ws, d = W - S; float D = std::max(0.08f, len(d)); d = d * (1 / D); float L = std::min(D, a + b - 0.005f), ca = (a * a + L * L - b * b) / (2 * a * L); ca = std::max(-1.f, std::min(1.f, ca));
        V3 pole = r * (0.45f * sd) + f * -0.35f + V3{0, 0, -1}; pole = norm(pole - d * dot(pole, d)); V3 E = S + d * (D - L) + (d * ca + pole * sqrtf(1 - ca * ca)) * a; y = norm(W - E);
        float cs = dot(y, M); const float lim = 0.45f; if (cs < lim) { V3 q = norm(y - M * cs); y = norm(M * lim + q * sqrtf(1 - lim * lim)); }     // a wrist only bends so far
    }
    V3 z = I - y * dot(I, y); z = len(z) > 0.05f ? norm(z) : norm(cross(cross(y, V3{0, 0, 1}), y)); M4 F = ident(); F.set(0, cross(y, z)); F.set(1, y); F.set(2, z); F.set(3, W);
    for (uint32_t i = 0; i < s.nv; i++) {
        const float *v = s.v + i * ARMF; const V3 *P = (const V3 *)v, *N = (const V3 *)(v + 12); float w = v[27]; V3 p, n;
        if (holds) { p = P[0] + (P[1] - P[0]) * t; n = N[0]; } else { p = P[3] + (P[2] - P[3]) * k; n = N[2] + (N[1] - N[2]) * k; }
        V3 a{}, b{}; if (w > 0) { a = xformPt(p, H) * w; b = xformDir(n, H) * w; } if (w < 1) { a = a + xformPt(P[7], F) * (1 - w); b = b + xformDir(P[8], F) * (1 - w); } b = norm(b); memcpy(&s.p[i * 3], &a, 12); memcpy(&s.n[i * 3], &b, 12);
    }
}
static void drawArms(uint8_t *q) {                       // last thing added to a 3D frame, in world space
    if (!cfg.arms || !g_f.on || !g_handsOn || !fp() || !armLoad()) return;
    for (int h = 0; h < 2; h++) {
        ArmSide &s = g_arm.s[h]; if (!xr.hand[h].ok) continue; if (std::min(dq::MAXV - dq::vcount(q), dq::MAXI - dq::icount(q)) < (int)s.ni + 3000) { static int n; if (n++ < 5) logf_("No room left in the frame for the arms"); return; }
        if (!armTexture()) return; armPose(h);
        uint8_t *st = G + rva::GeoState, *mt = G + rva::MatState, k1[0x70], k2[0x144]; memcpy(k1, st, sizeof k1); memcpy(k2, mt, sizeof k2);
        if (g_matSeen) memcpy(mt, g_matSave, sizeof g_matSave); else { uint32_t tx = g_arm.tex, white = 0; ((void (*)(void *, void *))(G + rva::MatLit))(&tx, &white); g<uint8_t>(rva::MatState + 0x130) = 0; }
        // the pistol's first pass is its mirror pass: 0x1800 = texture picked by reflection instead of by the model's own layout
        g<uint32_t>(rva::TexBound) = g_arm.tex; g<uint16_t>(rva::TexFlags) = (g<uint16_t>(rva::TexFlags) & ~0x1800) | 2; g<uint8_t>(rva::GeoAgain) = 0;
        *(int *)(st + 0x14) = 12; *(float **)(st + 0x18) = s.p.data(); st[0x20] = 1; *(int *)(st + 0x2C) = 12; *(float **)(st + 0x30) = s.n.data(); st[0x38] = 0; st[0x50] = 1; *(int *)(st + 0x5C) = 8; *(float **)(st + 0x60) = s.uv.data();
        int c0[dq::LAYERS]; for (int l = 0; l < dq::LAYERS; l++) c0[l] = dq::count(q, l);
        ((void (*)(uint32_t, int, uint32_t, const uint16_t *, void *))(G + rva::DrawArrays))(4, (int)s.ni, 0x1403, s.ix, nullptr);
        for (int l = 0; l < dq::LAYERS; l++) for (int i = c0[l]; i < dq::count(q, l); i++) { uint8_t *r = dq::layer(q, l) + (size_t)i * dq::REC; memcpy(dq::mv(r), g_V, 64); M4 id = ident(); memcpy(r + 0x190, id.m, 64); }
        memcpy(st, k1, sizeof k1); memcpy(mt, k2, sizeof k2); g_arm.drawn++; check(C_ARMS, true, "drawn with their own texture, %s", !g_matSeen ? "plain material" : (*(uint16_t *)(g_matSave + 2) & 0x1800) ? "mirror finish of the pistol removed" : "lit like the pistols (no mirror finish to remove)");
    }
}
