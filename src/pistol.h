// The game's pistols: which meshes they are, and the material they are drawn with (the arms borrow it).
#pragma once
#include <wincodec.h>
static std::vector<uint8_t> g_png; static UINT g_pngW, g_pngH;      // the last picture decoded
static bool decodePng(const char *file, const uint8_t *mem, size_t n) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); IWICImagingFactory *f = nullptr; IWICStream *s = nullptr; IWICBitmapDecoder *d = nullptr; IWICBitmapFrameDecode *fr = nullptr; IWICFormatConverter *c = nullptr; bool ok = false; UINT w = 0, h = 0;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) && SUCCEEDED(f->CreateStream(&s))) {
        wchar_t wf[MAX_PATH + 40]; if (file) MultiByteToWideChar(CP_ACP, 0, file, -1, wf, MAX_PATH + 40);
        if (SUCCEEDED(file ? s->InitializeFromFilename(wf, GENERIC_READ) : s->InitializeFromMemory((BYTE *)mem, (DWORD)n)) && SUCCEEDED(f->CreateDecoderFromStream(s, nullptr, WICDecodeMetadataCacheOnDemand, &d)) &&
            SUCCEEDED(d->GetFrame(0, &fr)) && SUCCEEDED(f->CreateFormatConverter(&c)) && SUCCEEDED(c->Initialize(fr, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
            SUCCEEDED(c->GetSize(&w, &h)) && w >= 4 && h >= 4 && w <= 4096 && h <= 4096) {
            std::vector<uint8_t> p((size_t)w * h * 4); if (SUCCEEDED(c->CopyPixels(nullptr, w * 4, (UINT)p.size(), p.data()))) { for (size_t i = 3; i < p.size(); i += 4) p[i] = 255; g_png.swap(p); g_pngW = w; g_pngH = h; ok = true; }
        }
    }
    if (c) c->Release(); if (fr) fr->Release(); if (d) d->Release(); if (s) s->Release(); if (f) f->Release(); return ok;
}
static void **texSlot(uint32_t id) { return (void **)(G + rva::TexTable + (size_t)id * 32); }
static uint8_t *g_pist[2], *g_pistMesh[2];
static void findPistols() {
    g_pist[0] = g_pist[1] = g_pistMesh[0] = g_pistMesh[1] = nullptr; uint8_t *j = jango(); uint8_t *w = j ? *(uint8_t **)(j + 0x5D8) : nullptr; if (!w) return;
    if (isVt(w, rva::VtDual)) { g_pist[0] = *(uint8_t **)(w + 0x90); g_pist[1] = *(uint8_t **)(w + 0x98); } else if (isVt(w, rva::VtBlaster)) g_pist[0] = w;
    for (int k = 0; k < 2; k++) { if (g_pist[k] && !isVt(g_pist[k], rva::VtBlaster)) g_pist[k] = nullptr; if (g_pist[k]) g_pistMesh[k] = *(uint8_t **)(g_pist[k] + 0x90); }
}
static uint8_t g_matSave[0x144]; static bool g_matSeen;
static bool pistolPart(void *cache) {                 // is this one part of a pistol?
    static struct { uint8_t *m, *els; uint8_t *buf[16]; int n; } part[2]; uint8_t *buf = (uint8_t *)cache - 0x28;
    for (int k = 0; k < 2; k++) {
        uint8_t *m = g_pistMesh[k]; auto &p = part[k]; if (!m) continue; uint8_t *els = *(uint8_t **)(m + 0x20); int ne = *(uint16_t *)(m + 8);
        if (p.m != m || p.els != els) { p.m = m; p.els = els; p.n = 0; for (int i = 0; els && i < ne && i < 64 && p.n < 16; i++) { uint8_t *sub = *(uint8_t **)(els + i * 0x14 + 8), *b = sub ? *(uint8_t **)(sub + 0x14) : nullptr; if (b) p.buf[p.n++] = b; } }
        for (int i = 0; i < p.n; i++) if (p.buf[i] == buf) return true;
    }
    return false;
}
static void (*oDrawGeo)(uint32_t, uint32_t, uint32_t, uint16_t *, void **);
static void hkDrawGeo(uint32_t mode, uint32_t n, uint32_t type, uint16_t *idx, void **cache) {
    if (cache && mode == 4 && !g<uint8_t>(rva::GeoAgain) && pistolPart(cache)) { memcpy(g_matSave, G + rva::MatState, sizeof g_matSave); g_matSeen = true; }
    oDrawGeo(mode, n, type, idx, cache);
}
