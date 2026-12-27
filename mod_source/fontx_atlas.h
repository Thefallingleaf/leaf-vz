// CN V2 stores a 24-byte header followed by {codepoint, w, h, x, y}
// (one WORD + four little-endian DWORDs). Each DXT3 texel has 4 bits
// of explicit alpha. The six original textures are white under the mask.
// Keep a single source of glyphs for native Font calls and the settings UI.
struct FontxAtlas {
    unsigned char bin[24 + 1543 * 18];
    unsigned short index[65536]; // record number + 1, zero for absent
    Bitmap* bitmap;
    bool tried;
};
static FontxAtlas g_fontx[7];

static FILE* FontxOpen(int n, const wchar_t* ext) {
    wchar_t path[MAX_PATH];
    DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!len || len >= MAX_PATH) return nullptr;
    wchar_t* leaf = wcsrchr(path, L'\\');
    if (!leaf || leaf - path > MAX_PATH - 24) return nullptr;
    swprintf(leaf + 1, 23, L"font\\font%d.%ls", n, ext);
    return _wfopen(path, L"rb");
}

static bool FontxLoad(int n, FontxAtlas& a) {
    FILE* f = FontxOpen(n, L"bin");
    if (!f) return false;
    bool ok = fread(a.bin, 1, sizeof a.bin, f) == sizeof a.bin && fgetc(f) == EOF;
    fclose(f);
    DWORD header[6];
    memcpy(header, a.bin, sizeof header);
    const unsigned w = header[0], h = header[1];
    if (!ok || header[2] != 1543 || !w || !h || w > 2048 || h > 2048 ||
        ((w | h) & 3) || (n == 6 && (w != 1024 || h != 896))) return false;
    for (int i = 0; i < 1543; i++) {
        auto r = (const unsigned short*)(a.bin + 24 + 18 * i);
        if (r[2] || r[4] || r[6] || r[8] || !r[1] || !r[3] ||
            r[5] + r[1] > w || r[7] + r[3] > h || a.index[r[0]] ||
            (n == 6 && r[3] != 22)) return false;
        a.index[r[0]] = (unsigned short)(i + 1);
    }
    f = FontxOpen(n, L"dds");
    if (!f) return false;
    DWORD dds[32];
    ok = fread(dds, 1, sizeof dds, f) == sizeof dds &&
        !memcmp(dds, "DDS ", 4) && dds[1] == 124 && dds[3] == h &&
        dds[4] == w && !memcmp(dds + 21, "DXT3", 4);
    Bitmap* bmp = ok ? new Bitmap(w, h, PixelFormat32bppARGB) : nullptr;
    BitmapData bits = {};
    Rect bounds(0, 0, w, h);
    if (!bmp || bmp->LockBits(&bounds, ImageLockModeWrite, PixelFormat32bppARGB, &bits) != Ok) {
        fclose(f);
        delete bmp;
        return false;
    }
    unsigned char blocks[2048 * 4];
    for (unsigned y = 0; y < h; y += 4) {
        if (fread(blocks, 1, w * 4, f) != w * 4) { ok = false; break; }
        for (int dy = 0; dy < 4; ++dy) {
            auto row = (DWORD*)((BYTE*)bits.Scan0 + (int)(y + dy) * bits.Stride);
            for (unsigned x = 0; x < w; ++x) {
                BYTE pair = blocks[(x / 4) * 16 + 2 * dy + (x % 4) / 2];
                DWORD alpha = ((pair >> (4 * (x & 1))) & 15) * 17;
                row[x] = (alpha << 24) | 0xffffff;
            }
        }
    }
    fclose(f);
    if (bmp->UnlockBits(&bits) != Ok || !ok) { delete bmp; return false; }
    a.bitmap = bmp;
    LOG("fontx: font%d.bin + .dds DXT3 %ux%u records=%lu", n, w, h, header[2]);
    return true;
}

static Bitmap* LangFontxAtlasBitmap(int n) {
    FontxAtlas& a = g_fontx[n];
    if (!a.tried) {
        a.tried = true;
        if (!FontxLoad(n, a)) LOG("fontx: missing or invalid font%d.bin/.dds", n);
    }
    return a.bitmap;
}
static const unsigned short* LangFontxAtlasRec(int n, wchar_t ch) {
    const FontxAtlas& a = g_fontx[n];
    int i = a.index[ch];
    return i ? (const unsigned short*)(a.bin + 24 + (i - 1) * 18) : nullptr;
}
