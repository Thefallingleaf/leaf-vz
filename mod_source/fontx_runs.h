// Rasterize at logical canvas resolution once per run. A repeated label
// should cost one small premultiplied blit, not one filtered atlas draw per
// glyph. Leave clipping, translation and compositing to the caller.
struct FontxRun {
    Bitmap* pixels;
    wchar_t text[97];
    int face;
    ARGB argb;
    float scale, dx, dy;
    InterpolationMode filter;
    unsigned used;
    int w, h;
    SelectorArt::Image* native;
};

static FontxRun* FontxGetRun(Bitmap* img, int n, const wchar_t* s,
                              float x, float y, float scale, Color color, InterpolationMode filter) {
    static FontxRun cache[192] = {};
    static unsigned serial;
    static const DWORD owner = GetCurrentThreadId();
    const float dx = x - floorf(x), dy = y - floorf(y);
    if (GetCurrentThreadId() != owner || wcslen(s) > 96) return nullptr;
    ++serial;
    FontxRun* entry = cache;
    for (auto& r : cache) {
        if (r.pixels && r.face == n && r.argb == color.GetValue() && r.scale == scale &&
            r.dx == dx && r.dy == dy && r.filter == filter && !wcscmp(r.text, s)) {
            r.used = serial;
            return &r;
        }
        if (r.used < entry->used) entry = &r;
    }
    {
        int w = 0, h = 0;
        for (auto p = s; *p; ++p) {
            auto rec = LangFontxAtlasRec(n, *p);
            if (!rec) return nullptr;
            w += rec[1];
            if (rec[3] > h) h = rec[3];
        }
        w = (int)ceilf(w * scale + dx);
        h = (int)ceilf(h * scale + dy);
        if (w <= 0 || h <= 0 || w > 1024 || h > 88) return nullptr;
        auto bmp = new Bitmap(w, h, PixelFormat32bppPARGB);
        if (!bmp || bmp->GetLastStatus() != Ok) {
            delete bmp;
            return nullptr;
        }
        {
            Graphics local(bmp);
            local.Clear(Color(0, 0, 0, 0));
            local.SetPixelOffsetMode(PixelOffsetModeHalf);
            local.SetInterpolationMode(filter);
            FontxRasterize(local, img, n, s, dx, dy, scale, color);
        }
        delete entry->pixels;
        if (entry->native) ((SelectorArt::Destroy)SelectorArt::kDestroy)(entry->native, 1);
        *entry = {bmp, {}, n, color.GetValue(), scale, dx, dy, filter, serial, w, h, nullptr};
        wcscpy(entry->text, s);
    }
    return entry;
}

static void LangFontxAtlasPass(Graphics& g, Bitmap* img, int n, const wchar_t* s,
                               float x, float y, float scale, Color color) {
    const auto filter = g.GetInterpolationMode();
    auto entry = FontxGetRun(img, n, s, x, y, scale, color, filter);
    if (!entry) {
        FontxRasterize(g, img, n, s, x, y, scale, color);
        return;
    }
    auto bmp = entry->pixels;
    g.SetInterpolationMode(InterpolationModeNearestNeighbor);
    g.DrawImage(bmp, (int)floorf(x), (int)floorf(y), 0, 0,
                (int)bmp->GetWidth(), (int)bmp->GetHeight(), UnitPixel);
    g.SetInterpolationMode(filter);
}

// Draw via the caller's native Graphics, including when 3D acceleration is
// enabled. Opening a DC on the backbuffer for each label stalls that path.
extern "C" void SbDrawImageAsm(void*, void*, int, int);
static bool FontxBlit(void* graphics, FontxRun* run, int left, int top) {
    if (run && !run->native && *(void**)0x6a9f38) {
        BitmapData bits = {};
        Rect bounds(0, 0, run->w, run->h);
        if (run->pixels->LockBits(&bounds, ImageLockModeRead, PixelFormat32bppARGB, &bits) == Ok) {
            if (bits.Stride == run->w*4) {
                using Allocate = void* (__cdecl*)(size_t);
                using Create = SelectorArt::Image* (__stdcall*)(void*);
                void* storage = ((Allocate)0x61c130)(0xec);
                if (storage) {
                    run->native = ((Create)0x56b910)(storage);
                    ((SelectorArt::SetBits)SelectorArt::kSetBits)(run->native, (DWORD*)bits.Scan0,
                                                                  run->w, run->h, 1);
                }
            }
            run->pixels->UnlockBits(&bits);
        }
    }
    if (run && run->native) {
        auto g = (BYTE*)graphics;
        BYTE tint = g[0x48];
        g[0x48] = 0;
        SbDrawImageAsm(g, run->native, left - (int)*(float*)(g+8), top - (int)*(float*)(g+12));
        g[0x48] = tint;
        return true;
    }
    return false;
}
static bool FontxPaint(void* graphics, const int* clip, int face, const wchar_t* text,
                       float x, float y, float scale, Color ink) {
    int left = (int)floorf(x), top = (int)floorf(y);
    if (clip && (left >= clip[0]+clip[2] || top >= clip[1]+clip[3] || top+88 <= clip[1]))
        return true;
    auto filter = scale == 1.f ? InterpolationModeNearestNeighbor : InterpolationModeHighQualityBicubic;
    auto img = g_fontx[face].bitmap;
    auto run = FontxGetRun(img, face, text, x, y, scale, ink, filter);
    if (run && clip && (left+run->w <= clip[0] || top+run->h <= clip[1])) return true;
    if (FontxBlit(graphics, run, left, top)) return true;
    HDC dc = nullptr;
    auto surface = g_presentSrc;
    if (!surface) return false;
    auto vt = *(void***)surface;
    if (FAILED(((SurfGetDCFn)vt[17])(surface, &dc)) || !dc) return false;
    {
        Graphics gr(dc);
        if (clip) gr.SetClip(Rect(clip[0],clip[1],clip[2],clip[3]));
        gr.SetPixelOffsetMode(PixelOffsetModeHalf);
        gr.SetInterpolationMode(filter);
        LangFontxAtlasPass(gr, img, face, text, x, y, scale, ink);
    }
    ((SurfReleaseDCFn)vt[26])(surface, dc);
    return true;
}
