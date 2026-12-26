// OpenXR session + D3D12 copies. Everything runs on the game's own device, queue and main thread.
#pragma once
struct XImg { XrSwapchain h = XR_NULL_HANDLE; std::vector<ID3D12Resource *> img; UINT w = 0, h2 = 0; DXGI_FORMAT fmt{}; bool filled = false; };
struct Hand { bool ok = false; Q4 aimQ{0,0,0,1}; V3 aimP{}, gripP{}; float trig = 0, grip = 0, sx = 0, sy = 0; bool stick = false; };
struct XR {
    XrInstance inst = XR_NULL_HANDLE; XrSystemId sys = 0; XrSession ses = XR_NULL_HANDLE; XrSpace local = XR_NULL_HANDLE, view = XR_NULL_HANDLE;
    XrSessionState state = XR_SESSION_STATE_UNKNOWN; bool running = false, begun = false, posed = false; ULONGLONG retryAt = 0; int tries = 0;
    XrFrameState fs{XR_TYPE_FRAME_STATE}; XrView views[2]{{XR_TYPE_VIEW}, {XR_TYPE_VIEW}};
    XrActionSet set = XR_NULL_HANDLE; XrAction aPose, gPose, trig, grip, stick, sclick, a, b, x, y, menu, buzz; XrPath hp[2]; XrSpace aimS[2]{}, gripS[2]{};
    bool bA = false, bB = false, bX = false, bY = false, bMenu = false; Hand hand[2]; std::vector<int64_t> fmts;
    // recentred head pose
    bool haveOrigin = false; float yaw0 = 0; V3 p0{}; Q4 headQ{0,0,0,1}; V3 headP{};
    bool focused() const { return running && state == XR_SESSION_STATE_FOCUSED; }
};
static XR xr;
static ID3D12Device *g_dev; static ID3D12CommandQueue *g_q;
static ID3D12Fence *g_fence; static HANDLE g_fev; static UINT64 g_fval;
constexpr int NCMD = 12;
static struct { ID3D12CommandAllocator *al; ID3D12GraphicsCommandList *cl; UINT64 f; ID3D12Resource *up; UINT64 upSize; } g_cmd[NCMD];
static int g_ci;
static XImg g_eye[2], g_flat, g_menu, g_dot;
static float g_buzz[2];

static const char *xrs(XrResult r) {
    static char b[XR_MAX_RESULT_STRING_SIZE];
    if (xr.inst && XR_SUCCEEDED(xrResultToString(xr.inst, r, b))) return b;
    snprintf(b, sizeof b, "%d", (int)r); return b;
}
#define XRC(e) ([&]{ XrResult r_ = (e); if (XR_FAILED(r_)) { static int n_; if (n_++ < 5) logf_("OpenXR: %s -> %s", #e, xrs(r_)); } return XR_SUCCEEDED(r_); }())

static Q4 qmul(Q4 a, Q4 b) {
    return {a.w*b.x + a.x*b.w + a.y*b.z - a.z*b.y, a.w*b.y - a.x*b.z + a.y*b.w + a.z*b.x,
            a.w*b.z + a.x*b.y - a.y*b.x + a.z*b.w, a.w*b.w - a.x*b.x - a.y*b.y - a.z*b.z};
}
static Q4 conj(Q4 q) { return {-q.x, -q.y, -q.z, q.w}; }
static Q4 yq(float a) { return {0, sinf(a / 2), 0, cosf(a / 2)}; }
static Q4 Qx(XrQuaternionf q) { return {q.x, q.y, q.z, q.w}; }
static V3 Vx(XrVector3f v) { return {v.x, v.y, v.z}; }
static float xrYaw(Q4 q) { V3 f = rot(q, {0, 0, -1}); return atan2f(-f.x, -f.z); }
static Q4 rcQ(Q4 q) { return qmul(yq(-xr.yaw0), q); }
static V3 rcP(V3 p) { return rot(yq(-xr.yaw0), p - xr.p0); }
static XrPosef unRc(Q4 q, V3 p) {               // recentred pose -> LOCAL space
    Q4 a = qmul(yq(xr.yaw0), q); V3 b = rot(yq(xr.yaw0), p) + xr.p0;
    return {{a.x, a.y, a.z, a.w}, {b.x, b.y, b.z}};
}

static void waitFence(UINT64 v) {
    if (g_fence->GetCompletedValue() >= v) return;
    g_fence->SetEventOnCompletion(v, g_fev); WaitForSingleObject(g_fev, 2000);
}
static void waitIdle() { if (g_fence) { g_q->Signal(g_fence, ++g_fval); waitFence(g_fval); } }
static ID3D12GraphicsCommandList *cmdBegin() {
    auto &c = g_cmd[g_ci]; waitFence(c.f);
    if (!c.al) {
        if (FAILED(g_dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&c.al))) ||
            FAILED(g_dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, c.al, nullptr, IID_PPV_ARGS(&c.cl)))) { logf_("D3D12: no command list"); return nullptr; }
        c.cl->SetName(L"TangoVR");
    } else { c.al->Reset(); c.cl->Reset(c.al, nullptr); }
    return c.cl;
}
static void cmdEnd() {
    auto &c = g_cmd[g_ci]; c.cl->Close();
    ID3D12CommandList *l = c.cl; g_q->ExecuteCommandLists(1, &l);
    g_q->Signal(g_fence, ++g_fval); c.f = g_fval; g_ci = (g_ci + 1) % NCMD;
}
static void barrier(ID3D12GraphicsCommandList *cl, ID3D12Resource *r, D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b) {
    if (a == b) return;
    D3D12_RESOURCE_BARRIER x{}; x.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    x.Transition.pResource = r; x.Transition.StateBefore = a; x.Transition.StateAfter = b;
    x.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES; cl->ResourceBarrier(1, &x);
}
static D3D12_RESOURCE_DESC descOf(ID3D12Resource *r) { D3D12_RESOURCE_DESC d; r->GetDesc(&d); return d; }

// The game's back buffer already holds display-encoded colour, so the headset image must be the sRGB twin of its format.
static DXGI_FORMAT srgbOf(DXGI_FORMAT f) {
    switch (f) {
    case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_TYPELESS: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_TYPELESS: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: return DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    default: return f;
    }
}
static bool fmtOk(DXGI_FORMAT f) { for (auto x : xr.fmts) if (x == (int64_t)f) return true; return false; }
static void ximgFree(XImg &s) { if (s.h) { waitIdle(); xrDestroySwapchain(s.h); } s = XImg{}; }
static bool ximgMake(XImg &s, UINT w, UINT h, DXGI_FORMAT f, const char *what) {
    if (s.h && s.w == w && s.h2 == h && s.fmt == f) return true;
    static ULONGLONG quiet; if (!s.h && GetTickCount64() < quiet) return false;
    ximgFree(s);
    XrSwapchainCreateInfo ci{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    ci.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT | XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
    ci.format = f; ci.sampleCount = 1; ci.width = w; ci.height = h; ci.faceCount = ci.arraySize = ci.mipCount = 1;
    if (!fmtOk(f)) logf_("Headset runtime does not list image format %d; trying anyway", (int)f);
    if (!XRC(xrCreateSwapchain(xr.ses, &ci, &s.h))) { s.h = XR_NULL_HANDLE; quiet = GetTickCount64() + 3000; check(C_FORMAT, false, "no %ux%u image in format %d for %s", w, h, (int)f, what); return false; }
    uint32_t n = 0; xrEnumerateSwapchainImages(s.h, 0, &n, nullptr);
    std::vector<XrSwapchainImageD3D12KHR> im(n, {XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
    if (!XRC(xrEnumerateSwapchainImages(s.h, n, &n, (XrSwapchainImageBaseHeader *)im.data()))) { ximgFree(s); return false; }
    for (auto &i : im) s.img.push_back(i.texture);
    s.w = w; s.h2 = h; s.fmt = f;
    logf_("Headset image for %s: %ux%u format %d, %u buffers", what, w, h, (int)f, n);
    if (&s <= &g_flat) check(C_FORMAT, true, "%ux%u, format %d", w, h, (int)f);
    return true;
}
template <class F> static bool ximgFill(XImg &s, F &&record) {
    uint32_t i; XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO}; wi.timeout = 500000000;
    if (!s.h || !XRC(xrAcquireSwapchainImage(s.h, nullptr, &i))) return false;
    bool ok = XRC(xrWaitSwapchainImage(s.h, &wi));
    if (ok) if (auto *cl = cmdBegin()) {
        barrier(cl, s.img[i], D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_DEST);
        record(cl, s.img[i]);
        barrier(cl, s.img[i], D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_RENDER_TARGET);
        cmdEnd(); s.filled = true;
    }
    XRC(xrReleaseSwapchainImage(s.h, nullptr)); return ok;
}
static bool captureTo(XImg &s, ID3D12Resource *bb, const char *what) {
    auto d = descOf(bb);
    if (!ximgMake(s, (UINT)d.Width, d.Height, srgbOf(d.Format), what)) return false;
    return ximgFill(s, [&](ID3D12GraphicsCommandList *cl, ID3D12Resource *dst) {
        barrier(cl, bb, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_SOURCE);
        cl->CopyResource(dst, bb);
        barrier(cl, bb, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PRESENT);
    });
}
static ID3D12Resource *makeBuf(UINT64 size, D3D12_HEAP_TYPE t) {
    D3D12_HEAP_PROPERTIES hp{}; hp.Type = t; D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; d.Width = size; d.Height = d.DepthOrArraySize = d.MipLevels = 1; d.SampleDesc.Count = 1; d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ID3D12Resource *r = nullptr;
    g_dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, t == D3D12_HEAP_TYPE_UPLOAD ? D3D12_RESOURCE_STATE_GENERIC_READ : D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&r));
    return r;
}
static DXGI_FORMAT uiFormat() { return fmtOk(DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) ? DXGI_FORMAT_B8G8R8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; }
static bool uploadTo(XImg &s, const uint32_t *px, UINT w, UINT h, const char *what) {     // px = BGRA
    if (!ximgMake(s, w, h, uiFormat(), what)) return false;
    return ximgFill(s, [&](ID3D12GraphicsCommandList *cl, ID3D12Resource *dst) {
        auto &c = g_cmd[g_ci]; UINT pitch = (w * 4 + 255) & ~255u; UINT64 need = (UINT64)pitch * h;
        if (c.upSize < need) { if (c.up) c.up->Release(); c.up = makeBuf(need, D3D12_HEAP_TYPE_UPLOAD); c.upSize = c.up ? need : 0; }
        uint8_t *m; if (!c.up || FAILED(c.up->Map(0, nullptr, (void **)&m))) return;
        bool swap = s.fmt == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        for (UINT y = 0; y < h; y++) {
            auto *o = (uint32_t *)(m + (size_t)y * pitch); const uint32_t *i = px + (size_t)y * w;
            if (!swap) memcpy(o, i, w * 4);
            else for (UINT x = 0; x < w; x++) o[x] = (i[x] & 0xFF00FF00u) | ((i[x] >> 16) & 255) | ((i[x] & 255) << 16);
        }
        c.up->Unmap(0, nullptr);
        D3D12_TEXTURE_COPY_LOCATION a{}, b{}; a.pResource = dst; a.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        b.pResource = c.up; b.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; b.PlacedFootprint.Footprint = {s.fmt, w, h, 1, pitch};
        cl->CopyTextureRegion(&a, 0, 0, 0, &b, nullptr);
    });
}

// ---- automatic image check: brightness and left/right difference, computed from a few hundred thousand samples ----
constexpr int IW = 240, IH = 135;
static struct { ID3D12Resource *rb = nullptr; UINT64 size = 0, fence = 0; UINT pitch = 0, w = 0, h = 0; bool pending = false; } g_ic[2];
static void imgCheckCopy(int e, ID3D12Resource *bb) {
    auto &c = g_ic[e]; auto d = descOf(bb); UINT pitch = ((UINT)d.Width * 4 + 255) & ~255u; UINT64 need = (UINT64)pitch * d.Height;
    if (c.size < need) { if (c.rb) { waitIdle(); c.rb->Release(); } c.rb = makeBuf(need, D3D12_HEAP_TYPE_READBACK); c.size = c.rb ? need : 0; }
    auto *cl = c.rb ? cmdBegin() : nullptr; if (!cl) return;
    D3D12_TEXTURE_COPY_LOCATION a{}, b{}; b.pResource = bb; b.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    a.pResource = c.rb; a.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; a.PlacedFootprint.Footprint = {d.Format, (UINT)d.Width, d.Height, 1, pitch};
    barrier(cl, bb, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_SOURCE);
    cl->CopyTextureRegion(&a, 0, 0, 0, &b, nullptr);
    barrier(cl, bb, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PRESENT);
    cmdEnd(); c.fence = g_fval; c.pitch = pitch; c.w = (UINT)d.Width; c.h = d.Height; c.pending = true;
}
struct ImgStat { float mean[2], diff, bestDiff; int shift; };
static ImgStat imgCompare(const uint8_t *a, const uint8_t *b) {
    ImgStat s{}; double sa = 0, sb = 0, d = 0;
    for (int i = 0; i < IW * IH; i++) { sa += a[i]; sb += b[i]; d += abs(a[i] - b[i]); }
    s.mean[0] = (float)(sa / (IW * IH)); s.mean[1] = (float)(sb / (IW * IH)); s.diff = (float)(d / (IW * IH)); s.bestDiff = 1e9f;
    for (int k = -60; k <= 60; k++) {                       // horizontal shift that lines the eyes up best
        double e = 0; int n = 0;
        for (int y = IH / 4; y < IH * 3 / 4; y++) for (int x = 60; x < IW - 60; x++) { e += abs(a[y * IW + x] - b[y * IW + x + k]); n++; }
        if (e / n < s.bestDiff) { s.bestDiff = (float)(e / n); s.shift = k; }
    }
    return s;
}
static bool imgCheckRead(ImgStat &out) {
    if (!g_ic[0].pending || !g_ic[1].pending) return false;
    if (g_fence->GetCompletedValue() < g_ic[0].fence || g_fence->GetCompletedValue() < g_ic[1].fence) return false;
    static uint8_t g[2][IW * IH];
    for (int e = 0; e < 2; e++) {
        auto &c = g_ic[e]; c.pending = false; uint8_t *m; if (FAILED(c.rb->Map(0, nullptr, (void **)&m))) return false;
        for (int y = 0; y < IH; y++) for (int x = 0; x < IW; x++) {
            uint32_t p = *(uint32_t *)(m + (size_t)(y * c.h / IH) * c.pitch + (size_t)(x * c.w / IW) * 4);
            g[e][y * IW + x] = (uint8_t)(((p & 255) + ((p >> 8) & 255) * 2 + ((p >> 16) & 255)) / 4);
        }
        D3D12_RANGE none{0, 0}; c.rb->Unmap(0, &none);
    }
    out = imgCompare(g[0], g[1]); return true;
}

// ---- session ----
static XrPath P(const char *s) { XrPath p = 0; xrStringToPath(xr.inst, s, &p); return p; }
static XrAction mkAct(const char *n, XrActionType t, bool both) {
    XrActionCreateInfo c{XR_TYPE_ACTION_CREATE_INFO}; snprintf(c.actionName, sizeof c.actionName, "%s", n); snprintf(c.localizedActionName, sizeof c.localizedActionName, "%s", n);
    c.actionType = t; if (both) { c.countSubactionPaths = 2; c.subactionPaths = xr.hp; }
    XrAction a = XR_NULL_HANDLE; XRC(xrCreateAction(xr.set, &c, &a)); return a;
}
static void xrShutdown(const char *why) {
    logf_("Headset session closed: %s", why);
    for (XImg *s : {&g_eye[0], &g_eye[1], &g_flat, &g_menu, &g_dot}) ximgFree(*s);
    if (xr.ses) xrDestroySession(xr.ses);
    if (xr.inst) xrDestroyInstance(xr.inst);
    int t = xr.tries; xr = XR{}; xr.tries = t; xr.retryAt = GetTickCount64() + 5000;
}
static XrInstanceCreateInfo instInfo(const char **ext) {
    XrInstanceCreateInfo ici{XR_TYPE_INSTANCE_CREATE_INFO}; strcpy(ici.applicationInfo.applicationName, BUILD_NAME); strcpy(ici.applicationInfo.engineName, "Tango");
    ext[0] = XR_KHR_D3D12_ENABLE_EXTENSION_NAME; ici.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 34); ici.enabledExtensionCount = 1; ici.enabledExtensionNames = ext; return ici;
}
// Which graphics card does the headset need? Asked before the game makes its renderer.
static bool xrAskCard(LUID &out) {
    const char *ext[1]; auto ici = instInfo(ext); XrInstance in = XR_NULL_HANDLE; XrResult r = xrCreateInstance(&ici, &in);
    if (XR_FAILED(r)) { logf_("OpenXR runtime not available yet (%d)", (int)r); return false; }
    XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO}; si.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY; XrSystemId sys = 0; bool ok = false;
    r = xrGetSystem(in, &si, &sys);
    if (XR_SUCCEEDED(r)) {
        PFN_xrGetD3D12GraphicsRequirementsKHR gr = nullptr; xrGetInstanceProcAddr(in, "xrGetD3D12GraphicsRequirementsKHR", (PFN_xrVoidFunction *)&gr);
        XrGraphicsRequirementsD3D12KHR rq{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D12_KHR}; if (gr && XR_SUCCEEDED(gr(in, sys, &rq))) { out = rq.adapterLuid; ok = true; }
    } else logf_("No headset connected at start-up (%d)", (int)r);
    xrDestroyInstance(in); return ok;
}
static void wrongCard(LUID l);
static bool xrStart(ID3D12CommandQueue *q) {
    xr.tries++; xr.retryAt = GetTickCount64() + 5000; bool loud = xr.tries <= 2;
    g_q = q;
    if (!g_dev) {
        if (FAILED(q->GetDevice(IID_PPV_ARGS(&g_dev)))) { logf_("D3D12: queue gave no device"); return false; }
        g_dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_fence)); g_fev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    }
    const char *ext[1]; auto ici = instInfo(ext);
    XrResult r = xrCreateInstance(&ici, &xr.inst);
    if (XR_FAILED(r)) { xr.inst = XR_NULL_HANDLE; check(C_XR, false, "xrCreateInstance error %d. Is Virtual Desktop (or SteamVR) running and set as the OpenXR runtime?", (int)r); return false; }
    XrInstanceProperties ip{XR_TYPE_INSTANCE_PROPERTIES}; xrGetInstanceProperties(xr.inst, &ip);
    check(C_XR, true, "%s %u.%u.%u", ip.runtimeName, XR_VERSION_MAJOR(ip.runtimeVersion), XR_VERSION_MINOR(ip.runtimeVersion), XR_VERSION_PATCH(ip.runtimeVersion));
    auto fail = [&](const char *m) { if (loud) logf_("%s", m); check(C_SESSION, false, "%s", m); xrDestroyInstance(xr.inst); int t = xr.tries; auto ra = xr.retryAt; xr = XR{}; xr.tries = t; xr.retryAt = ra; return false; };
    XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO}; si.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    if (XR_FAILED(xrGetSystem(xr.inst, &si, &xr.sys))) return fail("no headset connected yet; will keep trying");
    XrSystemProperties sp{XR_TYPE_SYSTEM_PROPERTIES}; xrGetSystemProperties(xr.inst, xr.sys, &sp); logf_("Headset: %s", sp.systemName);
    PFN_xrGetD3D12GraphicsRequirementsKHR gr = nullptr; xrGetInstanceProcAddr(xr.inst, "xrGetD3D12GraphicsRequirementsKHR", (PFN_xrVoidFunction *)&gr);
    XrGraphicsRequirementsD3D12KHR rq{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D12_KHR};
    if (!gr || !XRC(gr(xr.inst, xr.sys, &rq))) return fail("runtime has no D3D12 support");
    LUID l; g_dev->GetAdapterLuid(&l);
    logf_("Graphics card id: game %lx-%lx, headset %lx-%lx%s", l.HighPart, l.LowPart, rq.adapterLuid.HighPart, rq.adapterLuid.LowPart,
          memcmp(&l, &rq.adapterLuid, sizeof l) ? "  DIFFERENT CARDS" : "");
    if (memcmp(&l, &rq.adapterLuid, sizeof l)) {     // can only be fixed at start-up: note the right card and stop asking
        wrongCard(rq.adapterLuid); xr.retryAt = ~0ull; check(C_CARD, false, "game is on another card. Close the game and start it again with the headset connected.");
        return fail("game and headset are on different graphics cards");
    }
    XrGraphicsBindingD3D12KHR gb{XR_TYPE_GRAPHICS_BINDING_D3D12_KHR}; gb.device = g_dev; gb.queue = q;
    XrSessionCreateInfo sci{XR_TYPE_SESSION_CREATE_INFO}; sci.next = &gb; sci.systemId = xr.sys;
    if (!XRC(xrCreateSession(xr.inst, &sci, &xr.ses))) { xr.ses = XR_NULL_HANDLE; return fail("xrCreateSession failed"); }
    uint32_t n = 0; xrEnumerateSwapchainFormats(xr.ses, 0, &n, nullptr); xr.fmts.resize(n); xrEnumerateSwapchainFormats(xr.ses, n, &n, xr.fmts.data());
    char b[400]; int k = 0; for (auto f : xr.fmts) if (k < 380) k += snprintf(b + k, sizeof b - k, "%d ", (int)f); logf_("Headset image formats: %s", b);
    uint32_t vn = 0; XrViewConfigurationView vc[2]{{XR_TYPE_VIEW_CONFIGURATION_VIEW}, {XR_TYPE_VIEW_CONFIGURATION_VIEW}};
    xrEnumerateViewConfigurationViews(xr.inst, xr.sys, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &vn, vc);
    logf_("Headset asks for %ux%u per eye (the game's window size is what is used)", vc[0].recommendedImageRectWidth, vc[0].recommendedImageRectHeight);
    XrReferenceSpaceCreateInfo rs{XR_TYPE_REFERENCE_SPACE_CREATE_INFO}; rs.poseInReferenceSpace.orientation.w = 1;
    rs.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL; XRC(xrCreateReferenceSpace(xr.ses, &rs, &xr.local));
    rs.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW; XRC(xrCreateReferenceSpace(xr.ses, &rs, &xr.view));
    // controls
    XrActionSetCreateInfo as{XR_TYPE_ACTION_SET_CREATE_INFO}; strcpy(as.actionSetName, "tango"); strcpy(as.localizedActionSetName, "Bounty Hunter VR"); XRC(xrCreateActionSet(xr.inst, &as, &xr.set));
    xr.hp[0] = P("/user/hand/left"); xr.hp[1] = P("/user/hand/right");
    const auto F = XR_ACTION_TYPE_FLOAT_INPUT, Bn = XR_ACTION_TYPE_BOOLEAN_INPUT, Ps = XR_ACTION_TYPE_POSE_INPUT;
    xr.aPose = mkAct("aim", Ps, true); xr.gPose = mkAct("hand", Ps, true); xr.trig = mkAct("trigger", F, true); xr.grip = mkAct("grip", F, true);
    xr.stick = mkAct("stick", XR_ACTION_TYPE_VECTOR2F_INPUT, true); xr.sclick = mkAct("stick_click", Bn, true);
    xr.a = mkAct("button_a", Bn, false); xr.b = mkAct("button_b", Bn, false); xr.x = mkAct("button_x", Bn, false); xr.y = mkAct("button_y", Bn, false); xr.menu = mkAct("menu", Bn, false);
    xr.buzz = mkAct("buzz", XR_ACTION_TYPE_VIBRATION_OUTPUT, true);
    std::vector<XrActionSuggestedBinding> sb;
    auto both = [&](XrAction a, const char *p) { char s[96]; for (auto *h : {"/user/hand/left", "/user/hand/right"}) { snprintf(s, sizeof s, "%s%s", h, p); sb.push_back({a, P(s)}); } };
    auto suggest = [&](const char *prof) { XrInteractionProfileSuggestedBinding pb{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING}; pb.interactionProfile = P(prof); pb.countSuggestedBindings = (uint32_t)sb.size(); pb.suggestedBindings = sb.data(); XRC(xrSuggestInteractionProfileBindings(xr.inst, &pb)); sb.clear(); };
    both(xr.aPose, "/input/aim/pose"); both(xr.gPose, "/input/grip/pose"); both(xr.trig, "/input/trigger/value"); both(xr.grip, "/input/squeeze/value");
    both(xr.stick, "/input/thumbstick"); both(xr.sclick, "/input/thumbstick/click"); both(xr.buzz, "/output/haptic");
    sb.push_back({xr.a, P("/user/hand/right/input/a/click")}); sb.push_back({xr.b, P("/user/hand/right/input/b/click")});
    sb.push_back({xr.x, P("/user/hand/left/input/x/click")}); sb.push_back({xr.y, P("/user/hand/left/input/y/click")}); sb.push_back({xr.menu, P("/user/hand/left/input/menu/click")});
    suggest("/interaction_profiles/oculus/touch_controller");
    both(xr.aPose, "/input/aim/pose"); both(xr.gPose, "/input/grip/pose"); both(xr.trig, "/input/trigger/value"); both(xr.grip, "/input/squeeze/value");
    both(xr.stick, "/input/thumbstick"); both(xr.sclick, "/input/thumbstick/click"); both(xr.buzz, "/output/haptic");
    sb.push_back({xr.a, P("/user/hand/right/input/a/click")}); sb.push_back({xr.b, P("/user/hand/right/input/b/click")});
    sb.push_back({xr.x, P("/user/hand/left/input/a/click")}); sb.push_back({xr.y, P("/user/hand/left/input/b/click")});
    suggest("/interaction_profiles/valve/index_controller");
    for (int h = 0; h < 2; h++) {
        XrActionSpaceCreateInfo sc{XR_TYPE_ACTION_SPACE_CREATE_INFO}; sc.subactionPath = xr.hp[h]; sc.poseInActionSpace.orientation.w = 1;
        sc.action = xr.aPose; XRC(xrCreateActionSpace(xr.ses, &sc, &xr.aimS[h])); sc.action = xr.gPose; XRC(xrCreateActionSpace(xr.ses, &sc, &xr.gripS[h]));
    }
    XrSessionActionSetsAttachInfo at{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO}; at.countActionSets = 1; at.actionSets = &xr.set; XRC(xrAttachSessionActionSets(xr.ses, &at));
    check(C_SESSION, true, "created on %s", sp.systemName); return true;
}
static const char *STATES[] = {"unknown", "idle", "ready", "synchronized", "visible", "focused", "stopping", "loss pending", "exiting"};
static bool g_wantRecenter = true;
static void xrPoll() {
    XrEventDataBuffer e{XR_TYPE_EVENT_DATA_BUFFER};
    while (xr.inst && xrPollEvent(xr.inst, &e) == XR_SUCCESS) {
        if (e.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
            xr.state = ((XrEventDataSessionStateChanged *)&e)->state; logf_("Headset session: %s", xr.state <= 8 ? STATES[xr.state] : "?");
            if (xr.state == XR_SESSION_STATE_READY) {
                XrSessionBeginInfo bi{XR_TYPE_SESSION_BEGIN_INFO}; bi.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO; xr.running = XRC(xrBeginSession(xr.ses, &bi));
            } else if (xr.state == XR_SESSION_STATE_STOPPING) { xr.running = false; xr.posed = false; XRC(xrEndSession(xr.ses)); }
            else if (xr.state == XR_SESSION_STATE_EXITING || xr.state == XR_SESSION_STATE_LOSS_PENDING) { xrShutdown("runtime asked"); return; }
        } else if (e.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) { xrShutdown("runtime went away"); return; }
        else if (e.type == XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING) { logf_("Headset was recentred"); g_wantRecenter = true; }
        else if (e.type == XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED) {
            XrInteractionProfileState ps{XR_TYPE_INTERACTION_PROFILE_STATE}; char s[128]; uint32_t n;
            for (int h = 0; h < 2; h++) if (XR_SUCCEEDED(xrGetCurrentInteractionProfile(xr.ses, xr.hp[h], &ps)) && ps.interactionProfile && XR_SUCCEEDED(xrPathToString(xr.inst, ps.interactionProfile, sizeof s, &n, s))) logf_("%s controller: %s", h ? "Right" : "Left", s);
        }
        e = {XR_TYPE_EVENT_DATA_BUFFER};
    }
}
static bool gb(XrAction a) { XrActionStateGetInfo g{XR_TYPE_ACTION_STATE_GET_INFO}; g.action = a; XrActionStateBoolean s{XR_TYPE_ACTION_STATE_BOOLEAN}; return XR_SUCCEEDED(xrGetActionStateBoolean(xr.ses, &g, &s)) && s.isActive && s.currentState; }
static void readHands() {
    XrActiveActionSet aa{xr.set, XR_NULL_PATH}; XrActionsSyncInfo sy{XR_TYPE_ACTIONS_SYNC_INFO}; sy.countActiveActionSets = 1; sy.activeActionSets = &aa;
    bool live = xrSyncActions(xr.ses, &sy) == XR_SUCCESS;
    for (int h = 0; h < 2; h++) {
        Hand o; XrActionStateGetInfo g{XR_TYPE_ACTION_STATE_GET_INFO}; g.subactionPath = xr.hp[h];
        XrActionStateFloat f{XR_TYPE_ACTION_STATE_FLOAT}; XrActionStateVector2f v{XR_TYPE_ACTION_STATE_VECTOR2F}; XrActionStateBoolean b{XR_TYPE_ACTION_STATE_BOOLEAN};
        if (live) {
            g.action = xr.trig; if (XR_SUCCEEDED(xrGetActionStateFloat(xr.ses, &g, &f)) && f.isActive) o.trig = f.currentState;
            g.action = xr.grip; if (XR_SUCCEEDED(xrGetActionStateFloat(xr.ses, &g, &f)) && f.isActive) o.grip = f.currentState;
            g.action = xr.stick; if (XR_SUCCEEDED(xrGetActionStateVector2f(xr.ses, &g, &v)) && v.isActive) { o.sx = v.currentState.x; o.sy = v.currentState.y; }
            g.action = xr.sclick; if (XR_SUCCEEDED(xrGetActionStateBoolean(xr.ses, &g, &b)) && b.isActive) o.stick = b.currentState;
            XrSpaceLocation a{XR_TYPE_SPACE_LOCATION}, gr{XR_TYPE_SPACE_LOCATION}; const XrSpaceLocationFlags need = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
            if (XR_SUCCEEDED(xrLocateSpace(xr.aimS[h], xr.local, xr.fs.predictedDisplayTime, &a)) && XR_SUCCEEDED(xrLocateSpace(xr.gripS[h], xr.local, xr.fs.predictedDisplayTime, &gr)) && (a.locationFlags & need) == need && (gr.locationFlags & need) == need) {
                o.ok = true; o.aimQ = rcQ(Qx(a.pose.orientation)); o.aimP = rcP(Vx(a.pose.position)); o.gripP = rcP(Vx(gr.pose.position));
            }
            if (g_buzz[h] > 0) {
                XrHapticVibration hv{XR_TYPE_HAPTIC_VIBRATION}; hv.amplitude = g_buzz[h] > 1 ? 1 : g_buzz[h]; hv.duration = 60000000; hv.frequency = XR_FREQUENCY_UNSPECIFIED;
                XrHapticActionInfo hi{XR_TYPE_HAPTIC_ACTION_INFO}; hi.action = xr.buzz; hi.subactionPath = xr.hp[h]; xrApplyHapticFeedback(xr.ses, &hi, (XrHapticBaseHeader *)&hv);
            }
        }
        g_buzz[h] = 0; xr.hand[h] = o;
    }
    xr.bA = live && gb(xr.a); xr.bB = live && gb(xr.b); xr.bX = live && gb(xr.x); xr.bY = live && gb(xr.y); xr.bMenu = live && gb(xr.menu);
    if (xr.hand[0].ok && xr.hand[1].ok) check(C_HANDS, true, "both");
}
static double g_waitMs;
static void xrBegin() {                         // start the next headset frame and read fresh poses
    if (!xr.running || xr.begun) return;
    XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO}; xr.fs = {XR_TYPE_FRAME_STATE}; LARGE_INTEGER a, b, f; QueryPerformanceCounter(&a);
    if (!XRC(xrWaitFrame(xr.ses, &wi, &xr.fs))) return;
    QueryPerformanceCounter(&b); QueryPerformanceFrequency(&f); g_waitMs += (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
    XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO}; if (!XRC(xrBeginFrame(xr.ses, &bi))) return;
    xr.begun = true;
    XrViewLocateInfo li{XR_TYPE_VIEW_LOCATE_INFO}; li.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO; li.displayTime = xr.fs.predictedDisplayTime; li.space = xr.local;
    XrViewState vs{XR_TYPE_VIEW_STATE}; uint32_t n; XrSpaceLocation hl{XR_TYPE_SPACE_LOCATION};
    if (!XRC(xrLocateViews(xr.ses, &li, &vs, 2, &n, xr.views)) || !(vs.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT)) return;
    Q4 hq = Qx(xr.views[0].pose.orientation);
    if (XR_SUCCEEDED(xrLocateSpace(xr.view, xr.local, xr.fs.predictedDisplayTime, &hl)) && (hl.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)) hq = Qx(hl.pose.orientation);
    V3 hp = (Vx(xr.views[0].pose.position) + Vx(xr.views[1].pose.position)) * 0.5f;
    if (g_wantRecenter && (vs.viewStateFlags & XR_VIEW_STATE_POSITION_TRACKED_BIT || xr.haveOrigin)) {
        xr.yaw0 = xrYaw(hq); xr.p0 = hp; xr.haveOrigin = true; g_wantRecenter = false; logf_("View centred: yaw %.1f deg, height %.2f m", xr.yaw0 / D2R, hp.y);
    }
    xr.headQ = rcQ(hq); xr.headP = rcP(hp); xr.posed = true;
    readHands();
}
static void xrEnd(std::vector<XrCompositionLayerBaseHeader *> &layers) {
    if (!xr.begun) return;
    XrFrameEndInfo ei{XR_TYPE_FRAME_END_INFO}; ei.displayTime = xr.fs.predictedDisplayTime; ei.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    ei.layerCount = (uint32_t)layers.size(); ei.layers = (const XrCompositionLayerBaseHeader *const *)layers.data();
    if (!XRC(xrEndFrame(xr.ses, &ei))) { ei.layerCount = 0; }
    xr.begun = false;
}
