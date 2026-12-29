// Addresses for TangoPC.exe, PE timestamp 0x6707C8EF (October 2024). All are RVAs.
#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>

namespace rva {
constexpr uint32_t TIMESTAMP = 0x6707C8EF, IMAGESIZE = 0x06B01000;
// functions, and the one-instruction jump stub each is called through (the stub is what gets redirected)
struct Hook { uint32_t stub, fn; };
constexpr Hook CameraApply{0x14AC4, 0x11BFC0};   // (CCamera*, mat4 world) view + frustum + start room
constexpr Hook BeginCamera{0xA42F, 0x453A80};    // (RenderCam*)
constexpr Hook BoneWorld{0x99BC, 0x10DF70};      // (Character*, u16 node) -> mat4*
constexpr Hook AimRedirect{0x3EC7, 0x1870F0};    // (Weapon*, mat4*, target*, float speed, float cos)
constexpr Hook DrawMesh{0x1460A, 0x452B30};      // (Mesh*)
constexpr Hook DrawMeshPass{0xFE5C, 0x57B70};    // (int pass, Mesh*)
// the game's gamepad code asks SDL these seven things
constexpr Hook PadId{0x71C6, 0x212480}, PadOpen{0x15B9F, 0x2114D0}, PadType{0xD58A, 0x211560}, PadAxis{0x12CBF, 0x211210},
    PadButton{0x16D01, 0x2112B0}, PadRumble{0x4782, 0x211500}, PadClose{0xA411, 0x2111A0};
constexpr uint32_t PadAdded = 0x874E0;           // bool (int sdlIndex): the game's own "controller connected" routine
constexpr uint32_t PadReady = 0xCAD548, PadCount = 0xCAD54C, PadHandles = 0xCAD558, PadIds = 0xCAD5D8, PadTypes = 0xCAD618;
constexpr Hook DrawGeo{0x5D8A, 0x3EE570};         // (mode, count, type, u16* indices, cache**) one part of a mesh
// visual effects: (effect, seconds), (effect, renderer), (shape, renderer)
constexpr Hook FxUpdate{0xDBB6, 0x1B6E60}, FxDraw{0x13840, 0x1B6630}, FxShape{0xF425, 0x1ACA30};
constexpr Hook LampPoint{0x3698, 0x450C80};       // where the flashlight sits on the body mesh
constexpr Hook Draw{0x3774, 0xA5C30};            // (int w, int h) record + submit + present + flip slot
// call sites
constexpr uint32_t RET_MAIN_BEGINCAM = 0x5F741, RET_EXIT = 0x56A2F0;      // the second: inside exit(), after main has returned
// globals
constexpr uint32_t MainCam = 0xCAB688, CCameraPtr = 0x46D76D0, FlipMat = 0x6915F90;
constexpr uint32_t Player0 = 0x46DED00;          // +0x10 bit0 = valid, +0x18 = CJango*
constexpr uint32_t Cutscene = 0x46DDFC4;         // byte
constexpr uint32_t Slot = 0x4735408, Queue = 0x504FCF0;
constexpr uint32_t gProj = 0x504F660, gProjPrev = 0x504F6A0, gView = 0x504F6E0;
constexpr uint32_t gUiProj = 0x504F720;          // projection of the 2D layer (HUD, menus)
constexpr uint32_t gFov = 0x504F768, gDrawDt = 0x4EB55EC;
constexpr uint32_t Settings = 0x4EB55F8;         // 24 bytes: MotionBlur,AO,Bloom,Brightness, TAA,FXAA,..,DOF,..,DOF2
constexpr uint32_t pfnPresent = 0x4715F60;       // Forge function pointer, filled in at start-up
constexpr uint32_t ForgeQueue = 0x47339C8, ForgeSwap = 0x47353E8;
// the game's OpenGL-style layer
constexpr uint32_t GenTextures = 0x3EB480, TexImage = 0x3EB740, DrawArrays = 0x3EC680, MeshPose = 0x454870;
constexpr uint32_t TexTable = 0x5043060, TexFree = 0x504C090;      // 32 bytes per texture; how many slots are free
constexpr uint32_t TexBound = 0x504FE38, TexFlags = 0x504FE32;     // current texture; bit 1 = texturing on
constexpr uint32_t MatState = 0x504FE30, MatLit = 0x3E0F60;        // state copied into every draw (0x144 bytes); (texture*, colour*) sets a plain lit one
constexpr uint32_t GeoState = 0x504FD20, GeoAgain = 0x504FF61;     // vertex array pointers; "same shape again" for a second pass
constexpr uint32_t CamSweep = 0x75880;           // int (Area*, {V3 from; pad to 0x20; V3 to}, 0x2188, 0x2000, hit*): the game camera's wall test; hit+0x10 = fraction
constexpr uint32_t MoveFlags = 0x6CB910;         // u32 per movement state (Jango +0x490): 0x400 = on a ledge, 0x800 = on a ladder
constexpr uint32_t AreaWalk = 0x78060;           // Area* (V3 *to, V3 *from, Area *start): follow a line through the room portals
constexpr uint32_t Lamp = 0x503BCE0, LampOn = 0x46DED08;           // flashlight: position + on, end point; and its on/off switch
constexpr uint32_t IatGetProcAddress = 0x69E94F8;
// vtables
constexpr uint32_t VtCamera = 0x6CB148, VtJango = 0x6D47B0, VtBlaster = 0x6CA708, VtDual = 0x6CFF78, VtDart = 0x6DB4C8, VtSnare = 0x6D9928;
// two-handed guns: big gun, blaster rifle, grenade launcher, heavy gun, ion blaster, shoulder gun, sniper rifle
constexpr uint32_t VtBig[] = {0x6C8F38, 0x6CAB18, 0x6D3148, 0x6D3628, 0x6D43A8, 0x6D9518, 0x6D9D48};
}

// ---- draw queue (one per slot) ----
namespace dq {
constexpr size_t SIZE = 0xA2800A0, VCOUNT = 0x780000, ICOUNT = 0x780004, LAYER0 = 0x780010, LSTRIDE = 0x1360010;
constexpr size_t LCOUNT = 0x1360000, REC = 0x1F0, MV = 0x150;   // +0x190 is the texture matrix
constexpr int LAYERS = 8, UI = 7, MAXREC = 40960, MAXV = 0x28000, MAXI = 0xF0000;
inline int &vcount(uint8_t *q) { return *(int *)(q + VCOUNT); }
inline int &icount(uint8_t *q) { return *(int *)(q + ICOUNT); }
inline uint8_t *layer(uint8_t *q, int l) { return q + LAYER0 + (size_t)l * LSTRIDE; }
inline int &count(uint8_t *q, int l) { return *(int *)(layer(q, l) + LCOUNT); }
inline float *mv(uint8_t *rec) { return (float *)(rec + MV); }
}

struct RenderCam {
    uint32_t flags; float view[16]; int32_t viewport[4], rect2[4];
    float left, right, bottom, top, znear, zfar, clear[4], pad[8], fovy;
};
static_assert(offsetof(RenderCam, left) == 0x64 && offsetof(RenderCam, fovy) == 0xAC, "RenderCam");

// ---- maths. Row vectors, row-major. Game matrices: rows = right, forward, up, position. ----
struct V3 { float x, y, z; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return sqrtf(dot(a, a)); }
inline V3 norm(V3 a) { float l = len(a); return l > 1e-9f ? a * (1 / l) : V3{0, 0, 0}; }

struct alignas(16) M4 {
    float m[16];
    V3 row(int r) const { return {m[r * 4], m[r * 4 + 1], m[r * 4 + 2]}; }
    void set(int r, V3 v) { m[r * 4] = v.x; m[r * 4 + 1] = v.y; m[r * 4 + 2] = v.z; }
};
inline M4 ident() { M4 a{}; a.m[0] = a.m[5] = a.m[10] = a.m[15] = 1; return a; }
inline void mul(const float *a, const float *b, float *o) {     // o = a*b, o may alias
    float t[16];
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++)
        t[r * 4 + c] = a[r * 4] * b[c] + a[r * 4 + 1] * b[4 + c] + a[r * 4 + 2] * b[8 + c] + a[r * 4 + 3] * b[12 + c];
    memcpy(o, t, sizeof t);
}
inline M4 operator*(const M4 &a, const M4 &b) { M4 o; mul(a.m, b.m, o.m); return o; }
inline M4 rigidInv(const M4 &a) {                               // rotation (unit rows) + translation
    M4 o = ident();
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) o.m[r * 4 + c] = a.m[c * 4 + r];
    V3 p = a.row(3);
    o.set(3, {-dot(p, a.row(0)), -dot(p, a.row(1)), -dot(p, a.row(2))});
    return o;
}
inline V3 xformDir(V3 v, const M4 &m) { return m.row(0) * v.x + m.row(1) * v.y + m.row(2) * v.z; }
inline V3 xformPt(V3 v, const M4 &m) { return xformDir(v, m) + m.row(3); }
constexpr float PI = 3.14159265f, D2R = PI / 180;

struct Q4 { float x, y, z, w; };
inline V3 rot(Q4 q, V3 v) {
    V3 u{q.x, q.y, q.z}, t = cross(u, v) * 2;
    return v + t * q.w + cross(u, t);
}
inline V3 xr2g(V3 v) { return {v.x, -v.z, v.y}; }               // OpenXR (right,up,back) -> game (right,fwd,up)
inline M4 poseToGame(Q4 q, V3 p, float scale) {                 // OpenXR pose -> game-style matrix
    M4 o = ident();
    o.set(0, xr2g(rot(q, {1, 0, 0}))); o.set(1, xr2g(rot(q, {0, 0, -1}))); o.set(2, xr2g(rot(q, {0, 1, 0})));
    o.set(3, xr2g(p) * scale);
    return o;
}
inline float yawOf(V3 f) { return atan2f(-f.x, f.y); }          // fwd = (-sin, cos)
inline M4 yawMat(float a, V3 pos) {
    M4 o = ident(); float s = sinf(a), c = cosf(a);
    o.set(0, {c, s, 0}); o.set(1, {-s, c, 0}); o.set(3, pos); return o;
}
// user gun offset: roll about forward, then pitch about right, then yaw about up. Degrees.
inline M4 eulerMat(float pitch, float yaw, float roll) {
    float cp = cosf(pitch * D2R), sp = sinf(pitch * D2R), cr = cosf(roll * D2R), sr = sinf(roll * D2R);
    M4 R = ident(), P = ident();
    R.set(0, {cr, 0, -sr}); R.set(2, {sr, 0, cr});
    P.set(1, {0, cp, sp}); P.set(2, {0, -sp, cp});
    return R * P * yawMat(yaw * D2R, {0, 0, 0});
}
inline void eulerOf(const M4 &u, float &pitch, float &yaw, float &roll) {
    V3 f = u.row(1); float z = f.z > 1 ? 1 : f.z < -1 ? -1 : f.z;
    pitch = asinf(z) / D2R; yaw = yawOf(f) / D2R;
    M4 py = eulerMat(pitch, yaw, 0), r = u * rigidInv(py);
    roll = atan2f(-r.m[2], r.m[0]) / D2R;
}
// Eye-space (GL: x right, y up, z back) helpers for the draw records
struct Fov { float l, r, d, u; };                               // tangents
inline void projXY(float *p, const Fov &f) {                    // replace x/y terms only, keep depth terms
    p[0] = 2 / (f.r - f.l); p[5] = 2 / (f.u - f.d); p[8] = (f.r + f.l) / (f.r - f.l); p[9] = (f.u + f.d) / (f.u - f.d);
    p[1] = p[2] = p[4] = p[6] = 0;
}
// The game's lighting works out where a pixel is from the diagonal of the projection only, so it is wrong for an off-centre view.
// Left/right: draw a view that is even on both sides (the headset is told so). Up/down: move the tilt into the eye matrix instead,
// which costs no sharpness. Picture = exactly the same, lighting maths = right.
inline Fov evenFov(const Fov &f) { float x = -f.l > f.r ? -f.l : f.r; return {-x, x, f.d, f.u}; }
inline Fov centredY(const Fov &f) { float h = (f.u - f.d) * 0.5f; return {f.l, f.r, -h, h}; }
inline M4 tiltY(const M4 &k, const Fov &f) { M4 s = ident(); s.m[9] = (f.u + f.d) * 0.5f; return k * s; }
// Post-projection matrix that puts a flat 2D picture on a screen floating in front of this eye.
inline void hudMat(float *h, const Fov &f, float dist, float halfW, float halfH, float ox, float oy) {
    float p[16]{}; projXY(p, f); memset(h, 0, 64);
    h[0] = halfW * p[0]; h[5] = halfH * p[5]; h[10] = dist; h[15] = dist;
    h[12] = ox * p[0] - dist * p[8]; h[13] = oy * p[5] - dist * p[9];
}
