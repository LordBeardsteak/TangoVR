// Settings: one table drives the ini file and the in-headset menu.
#pragma once
struct Cfg {
    float stereo = 1, firstPerson = 1, eyeHeight = 1.68f, eyeForward = 0.10f, worldScale = 1, ipdScale = 1, hideBody = 1, followCrouch = 1, crouchDrop = 0.65f, climb3P = 1, climbDist = 2.6f, stickJump = 1, twoHands = 1, toolAim = 1, toolDot = 1;
    float arms = 1, armX = 0, armY = 0, armZ = 0, flash = 0.35f, flashLight = 0.3f;
    float motionGuns = 1, holdFire = 1, holdRate = 1, aimAssist = 0, aimDots = 1, dotDist = 8, swapHands = 0, autoCal = 1;
    struct Gun { float x = 0, y = 0, z = 0, pitch = 0, yaw = 0, roll = 0; } gun[2] = {{0, 11.25f, 2, 0, -1.5f, 0}, {0, 11.25f, 2, 0, 1.5f, 0}};        // 0 left, 1 right; cm, degrees. Tuned on Quest 3 controllers.
    float snapTurn = 1, snapDeg = 30, smoothSpeed = 120, moveBy = 0, deadzone = 0.15f, vibration = 1;
    float hudDist = 1.6f, hudWidth = 1.7f, hudY = 0, screenDist = 2.6f, screenWidth = 3.4f;
    float ao = 0, bloom = 1, fxaa = 1, dof = 0, imageCheck = 1, swapEyes = 0;
};
static Cfg cfg;
enum { K_NUM, K_BOOL, K_ACT };
enum { ACT_NONE, ACT_RECENTER, ACT_GRAB_R, ACT_GRAB_L, ACT_MIRROR_RL, ACT_MIRROR_LR, ACT_RESET_GUNS, ACT_CLOSE, ACT_DEFAULTS };
struct Item { const char *page, *sec, *key, *label, *unit; float *v; float mn, mx, step; int kind, act; };
#define N(p, s, k, l, u, f, a, b, st) {p, s, k, l, u, &cfg.f, a, b, st, K_NUM, 0}
#define B(p, s, k, l, f) {p, s, k, l, "", &cfg.f, 0, 1, 1, K_BOOL, 0}
#define A(p, l, a) {p, "", "", l, "", nullptr, 0, 0, 0, K_ACT, a}
static const Item ITEMS[] = {
    A("View", "Recenter view", ACT_RECENTER),
    B("View", "View", "FirstPerson", "First person", firstPerson),
    N("View", "View", "EyeHeight", "Eye height", "m", eyeHeight, 0.3f, 3, 0.02f),
    N("View", "View", "EyeForward", "Eyes forward of body", "m", eyeForward, -1, 1, 0.02f),
    N("View", "View", "WorldScale", "World scale", "x", worldScale, 0.2f, 5, 0.02f),
    N("View", "View", "DepthStrength", "3D depth strength", "x", ipdScale, 0, 2, 0.05f),
    B("View", "View", "CrouchLowersView", "Crouching lowers the view", followCrouch),
    N("View", "View", "CrouchDrop", "   by how much", "m", crouchDrop, 0.1f, 1.3f, 0.05f),
    B("View", "View", "ClimbThirdPerson", "Third person on ledges and ladders", climb3P),
    N("View", "View", "ClimbDistance", "   camera distance", "m", climbDist, 1, 6, 0.1f),
    B("View", "View", "HideBody", "Hide Jango's body", hideBody),
    B("View", "View", "Stereo", "3D view (off = flat screen)", stereo),
    A("Right gun", "HOLD A: gun freezes, move your hand to it", ACT_GRAB_R),
    N("Right gun", "RightGun", "X", "Right / left", "cm", gun[1].x, -50, 50, 0.25f),
    N("Right gun", "RightGun", "Y", "Forward / back", "cm", gun[1].y, -50, 50, 0.25f),
    N("Right gun", "RightGun", "Z", "Up / down", "cm", gun[1].z, -50, 50, 0.25f),
    N("Right gun", "RightGun", "Pitch", "Tilt up / down", "deg", gun[1].pitch, -180, 180, 0.5f),
    N("Right gun", "RightGun", "Yaw", "Turn left / right", "deg", gun[1].yaw, -180, 180, 0.5f),
    N("Right gun", "RightGun", "Roll", "Roll", "deg", gun[1].roll, -180, 180, 0.5f),
    A("Right gun", "Copy to left gun (mirrored)", ACT_MIRROR_RL),
    A("Left gun", "HOLD A: gun freezes, move your hand to it", ACT_GRAB_L),
    N("Left gun", "LeftGun", "X", "Right / left", "cm", gun[0].x, -50, 50, 0.25f),
    N("Left gun", "LeftGun", "Y", "Forward / back", "cm", gun[0].y, -50, 50, 0.25f),
    N("Left gun", "LeftGun", "Z", "Up / down", "cm", gun[0].z, -50, 50, 0.25f),
    N("Left gun", "LeftGun", "Pitch", "Tilt up / down", "deg", gun[0].pitch, -180, 180, 0.5f),
    N("Left gun", "LeftGun", "Yaw", "Turn left / right", "deg", gun[0].yaw, -180, 180, 0.5f),
    N("Left gun", "LeftGun", "Roll", "Roll", "deg", gun[0].roll, -180, 180, 0.5f),
    A("Left gun", "Copy to right gun (mirrored)", ACT_MIRROR_LR),
    B("Shooting", "Guns", "MotionGuns", "Guns follow controllers", motionGuns),
    B("Shooting", "Guns", "AimDots", "Aim dots", aimDots),
    B("Shooting", "Guns", "TwoHandedRifles", "Hold rifles with both hands (grip)", twoHands),
    B("Shooting", "Guns", "AimDartsByHand", "Darts and cable follow your hand", toolAim),
    B("Shooting", "Guns", "DartDot", "Aim dot for darts and cable", toolDot),
    N("Shooting", "Guns", "DotDistance", "Aim dot distance", "m", dotDist, 1, 50, 1),
    N("Shooting", "Guns", "AimAssist", "Aim assist cone (0 = off)", "deg", aimAssist, 0, 15, 1),
    B("Shooting", "Guns", "HoldToFire", "Hold trigger to keep firing", holdFire),
    N("Shooting", "Guns", "HeldFireRate", "Fire rate while holding", "x", holdRate, 0.5f, 5, 0.25f),
    B("Shooting", "Guns", "SwapHands", "Swap left and right gun", swapHands),
    B("Shooting", "Guns", "AutoAlign", "Line barrels up automatically", autoCal),
    B("Shooting", "Guns", "Vibration", "Vibration", vibration),
    B("Shooting", "Arms", "ShowArms", "Show Jango's arms", arms),
    N("Shooting", "Arms", "X", "Hands right / left", "cm", armX, -10, 10, 0.25f),
    N("Shooting", "Arms", "Y", "Hands forward / back", "cm", armY, -10, 10, 0.25f),
    N("Shooting", "Arms", "Z", "Hands up / down", "cm", armZ, -10, 10, 0.25f),
    N("Shooting", "MuzzleFlash", "Size", "Muzzle flash size (0 = off)", "x", flash, 0, 1, 0.05f),
    N("Shooting", "MuzzleFlash", "Light", "Muzzle flash light around you", "x", flashLight, 0, 1, 0.05f),
    A("Shooting", "Reset both gun offsets", ACT_RESET_GUNS),
    B("Movement", "Movement", "StickJumpCrouch", "Right stick up / down: jump, crouch", stickJump),
    B("Movement", "Movement", "SnapTurn", "Snap turning", snapTurn),
    N("Movement", "Movement", "SnapDegrees", "Snap angle", "deg", snapDeg, 10, 90, 5),
    N("Movement", "Movement", "SmoothSpeed", "Smooth turn speed", "deg/s", smoothSpeed, 30, 360, 10),
    B("Movement", "Movement", "MoveByLeftHand", "Walk where left hand points", moveBy),
    N("Movement", "Movement", "Deadzone", "Stick dead zone", "", deadzone, 0, 0.6f, 0.05f),
    N("HUD and screen", "Screen", "HudDistance", "HUD distance", "m", hudDist, 0.5f, 10, 0.1f),
    N("HUD and screen", "Screen", "HudWidth", "HUD width", "m", hudWidth, 0.3f, 10, 0.1f),
    N("HUD and screen", "Screen", "HudHeight", "HUD up / down", "m", hudY, -2, 2, 0.05f),
    N("HUD and screen", "Screen", "ScreenDistance", "Cinema screen distance", "m", screenDist, 1, 10, 0.1f),
    N("HUD and screen", "Screen", "ScreenWidth", "Cinema screen width", "m", screenWidth, 1, 10, 0.1f),
    N("Graphics", "Graphics", "AmbientOcclusion", "Ambient occlusion (may look wrong)", "", ao, 0, 3, 1),
    B("Graphics", "Graphics", "Bloom", "Bloom", bloom),
    B("Graphics", "Graphics", "FXAA", "FXAA smoothing", fxaa),
    B("Graphics", "Graphics", "DepthOfField", "Depth of field", dof),
    B("Graphics", "Debug", "ImageCheck", "Automatic image checks in log", imageCheck),
    B("Graphics", "Debug", "SwapEyes", "Swap eyes (only if 3D looks inside out)", swapEyes),
    A("Graphics", "Reset every setting", ACT_DEFAULTS),
};
#undef N
#undef B
#undef A
constexpr int NITEMS = sizeof ITEMS / sizeof ITEMS[0];
static const char *PAGES[] = {"View", "Right gun", "Left gun", "Shooting", "Movement", "HUD and screen", "Graphics", "Status"};
constexpr int NPAGES = 8;

// Button names on the virtual Xbox pad; the ini can point any Quest button at any of them.
struct Bind { const char *key, *def; uint16_t mask; int axis; };   // axis: 1 = LT, 2 = RT
// Right stick up / down = jump / crouch, same as A / B. In menus A and B always select and go back.
// The rest follows the game's Modern preset: X action, Y scanner, LB jetpack, RB weapons, RS lock-on.
static Bind BINDS[] = {
    {"A", "A"}, {"B", "B"}, {"X", "X"}, {"Y", "Y"}, {"LeftStickClick", "BACK"}, {"RightStickClick", "RS"},
    {"LeftGrip", "LB"}, {"RightGrip", "RB"}, {"LeftTrigger", "LT"}, {"RightTrigger", "RT"}, {"Menu", "START"},
    {"RightStickUp", "A"}, {"RightStickDown", "B"}, {"RightGrip+StickLeft", "LEFT"}, {"RightGrip+StickRight", "RIGHT"},
};
enum { B_A, B_B, B_X, B_Y, B_LS, B_RS, B_LG, B_RG, B_LT, B_RT, B_MENU, B_UP, B_DOWN, B_LEFT, B_RIGHT, NBINDS };
static bool parseBind(const char *n, Bind &b) {
    static const struct { const char *n; uint16_t m; int a; } T[] = {
        {"A", 0x1000, 0}, {"B", 0x2000, 0}, {"X", 0x4000, 0}, {"Y", 0x8000, 0}, {"LB", 0x100, 0}, {"RB", 0x200, 0},
        {"LS", 0x40, 0}, {"RS", 0x80, 0}, {"START", 0x10, 0}, {"BACK", 0x20, 0}, {"UP", 1, 0}, {"DOWN", 2, 0},
        {"LEFT", 4, 0}, {"RIGHT", 8, 0}, {"LT", 0, 1}, {"RT", 0, 2}, {"NONE", 0, 0}};
    for (auto &t : T) if (!_stricmp(n, t.n)) { b.mask = t.m; b.axis = t.a; return true; }
    return false;
}
static char g_ini[MAX_PATH + 40];
static void cfgLoad() {
    char b[64];
    for (auto &i : ITEMS) if (i.v) {
        GetPrivateProfileStringA(i.sec, i.key, "", b, sizeof b, g_ini);
        if (b[0]) { float f = (float)atof(b); if (f == f) *i.v = f < i.mn ? i.mn : f > i.mx ? i.mx : f; }
    }
    // Layouts up to Test4 are moved on once; anything the player changed by hand is kept.
    if (GetPrivateProfileIntA("Controls", "Layout", 0, g_ini) < 6) {
        static const struct { const char *key, *was, *was2, *now; } MV[] = {{"RightStickUp", "UP", "UP", "A"}, {"RightStickDown", "DOWN", "NONE", "B"}, {"B", "UP", "UP", "B"}};
        for (auto &m : MV) { GetPrivateProfileStringA("Controls", m.key, "", b, sizeof b, g_ini); if (!_stricmp(b, m.was) || !_stricmp(b, m.was2)) WritePrivateProfileStringA("Controls", m.key, m.now, g_ini); }
        WritePrivateProfileStringA("Controls", "Layout", "6", g_ini);
    }
    for (auto &k : BINDS) {
        GetPrivateProfileStringA("Controls", k.key, k.def, b, sizeof b, g_ini);
        if (!parseBind(b, k)) parseBind(k.def, k);
    }
}
static void cfgSave() {
    char b[64];
    for (auto &i : ITEMS) if (i.v) { snprintf(b, sizeof b, "%g", *i.v); WritePrivateProfileStringA(i.sec, i.key, b, g_ini); }
    for (auto &k : BINDS) {
        GetPrivateProfileStringA("Controls", k.key, "", b, sizeof b, g_ini);
        if (!b[0]) WritePrivateProfileStringA("Controls", k.key, k.def, g_ini);
    }
}
