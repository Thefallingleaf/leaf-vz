// Rasterize only the pinned, embedded font. No user-provided font data.
// The same alpha mask goes to native MemoryImage (save UI) and the options DC.
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "third_party/stb_truetype.h"
#undef STBTT_STATIC
#undef STB_TRUETYPE_IMPLEMENTATION
extern "C" const unsigned char g_yanKaiTTF[];
namespace YanKai {
static stbtt_fontinfo font;
static bool Init() {
    static const bool ready = stbtt_InitFont(&font, g_yanKaiTTF, 0) != 0;
    return ready;
}

static int Glyph(wchar_t c) {
    int id = stbtt_FindGlyphIndex(&font, c);
    return id ? id : stbtt_FindGlyphIndex(&font, '?');
}

static int Advance(int glyph, float scale) {
    int units;
    stbtt_GetGlyphHMetrics(&font, glyph, &units, nullptr);
    return (int)roundf(units * scale);
}

static int Width(const wchar_t* s, int px) {
    if (!Init()) return 0;
    float scale = stbtt_ScaleForMappingEmToPixels(&font, (float)px);
    int w = 0;
    for (; *s; ++s) w += Advance(Glyph(*s), scale);
    return w;
}

// Keep a stable baseline for Latin, numbers and CJK on the same line.
// Shrink whole long names before ever clipping them at the next control.
static FontxRun* Run(const wchar_t* text, int px, int limit, Color ink, int edge) {
    if (!text || !*text || !Init() || limit < 12) return nullptr;
    wchar_t fit[97];
    wcsncpy(fit, text, 96);
    fit[96] = 0;
    static FontxRun cache[64] = {};
    static unsigned serial;
    ++serial;
    FontxRun* r = cache;
    for (auto& item : cache) {
        if (item.pixels && item.face == px && item.dx == limit && item.dy == edge &&
            item.argb == ink.GetValue() && !wcscmp(item.text, fit)) {
            item.used = serial;
            return &item;
        }
        if (item.used < r->used) r = &item;
    }
    int em = px;
    int pad = edge + 1;
    while (em > 13 && Width(fit, em) + pad*2 > limit) --em;
    for (size_t n = wcslen(fit); n > 1 && Width(fit, em) + pad*2 > limit; ) {
        fit[--n] = 0;
        fit[n-1] = L'…';
    }
    int w = Width(fit, em) + pad*2, h = em + pad*2 + 2;
    if (w <= pad*2 || w > 1024 || h > 48) return nullptr;
    auto bmp = new Bitmap(w, h, PixelFormat32bppARGB);
    BitmapData bits = {};
    Rect bounds(0, 0, w, h);
    if (!bmp || bmp->LockBits(&bounds, ImageLockModeWrite, PixelFormat32bppARGB, &bits) != Ok) {
        delete bmp;
        return nullptr;
    }
    BYTE* mask = new BYTE[w*h]();
    float scale = stbtt_ScaleForMappingEmToPixels(&font, (float)em);
    int asc, desc, gap;
    stbtt_GetFontVMetrics(&font, &asc, &desc, &gap);
    int base = (int)roundf((h + (asc + desc)*scale)*.5f);
    int pen = pad;
    for (auto p = fit; *p; ++p) {
        int glyph = Glyph(*p), x0, y0, x1, y1;
        stbtt_GetGlyphBitmapBox(&font, glyph, scale, scale, &x0, &y0, &x1, &y1);
        int gw = x1-x0, gh = y1-y0;
        if (gw > 0 && gh > 0 && gw <= 64 && gh <= 64) {
            BYTE glyphMask[64*64];
            stbtt_MakeGlyphBitmap(&font, glyphMask, gw, gh, gw, scale, scale, glyph);
            for (int y=0; y<gh; ++y) for (int x=0; x<gw; ++x) {
                int xx = pen+x0+x, yy = base+y0+y;
                if ((unsigned)xx >= (unsigned)w || (unsigned)yy >= (unsigned)h) continue;
                BYTE& a = mask[yy*w+xx];
                if (a < glyphMask[y*gw+x]) a = glyphMask[y*gw+x];
            }
        }
        pen += Advance(glyph, scale);
    }
    for (int y=0; y<h; ++y) {
        auto row = (DWORD*)((BYTE*)bits.Scan0 + y*bits.Stride);
        for (int x=0; x<w; ++x) {
            int a = mask[y*w+x], alpha = a;
            if (edge) {
                for (int dy=-edge; dy<=edge; ++dy) for (int dx=-edge; dx<=edge; ++dx) {
                    if (dx*dx+dy*dy > edge*edge+1 || (unsigned)(x+dx)>=(unsigned)w ||
                        (unsigned)(y+dy)>=(unsigned)h) continue;
                    int nearby = mask[(y+dy)*w+x+dx];
                    if (nearby > alpha) alpha = nearby;
                }
            }
            auto tint = [=](int c) { return alpha ? c*a/alpha : 0; };
            row[x] = (DWORD(alpha*ink.GetA()/255)<<24) | (tint(ink.GetR())<<16) |
                     (tint(ink.GetG())<<8) | tint(ink.GetB());
        }
    }
    delete[] mask;
    bmp->UnlockBits(&bits);
    if (r->native) ((SelectorArt::Destroy)SelectorArt::kDestroy)(r->native, 1);
    delete r->pixels;
    *r = {bmp, {}, px, ink.GetValue(), 1.f, (float)limit, (float)edge,
          InterpolationModeNearestNeighbor, serial, w, h, nullptr};
    wcscpy(r->text, fit);
    return r;
}

static bool Label(Graphics& g, const wchar_t* text, float x, float y, float w, float h,
                  int px, Color ink, int edge=0, bool center=true) {
    auto r = Run(text, px, (int)w, ink, edge);
    if (!r) return false;
    int left = (int)roundf(x + (center ? (w-r->w)*.5f : 0.f));
    return g.DrawImage(r->pixels, left, (int)roundf(y+(h-r->h)*.5f), r->w, r->h) == Ok;
}
}
