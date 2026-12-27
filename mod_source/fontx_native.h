// CN V2 assigns a class to each game font using the width of byte 0xff.
// Resolve those classes by the resource slots in Extract*Resources instead.
// They remain stable across a live switch, even with English font data loaded.
struct FontxRole {
    DWORD slot;
    int face;
    float scale;
    int dy;
    DWORD tint;
};
static const FontxRole kFontxRoles[] = {
    // Brianne 12, 16, 32, 32 Black
    {0x6a77f8, 4, 1, 1, 0}, {0x6a7224, 3, .5f, 0, 0},
    {0x6a7ad8, 3, 32.f/36, -4, 0}, {0x6a7990, 3, 32.f/36, -4, 0},
    // Continuum 14, Outline
    {0x6a7384, 6, 14.f/19, 0, 0}, {0x6a7734, 1, 1, 0, 0},
    // Dwarven 12, 15, 18, and the three colored 18pt insets
    {0x6a7630, 4, 1, 0, 0}, {0x6a72ec, 5, 1, 0, 0},
    {0x6a7314, 6, 1, 0, 0}, {0x6a7248, 6, 1, 2, 0x0aff0a},
    {0x6a7ad4, 6, 1, 2, 0x00d800}, {0x6a79f4, 6, 1, 2, 0xd59f2b},
    // Dwarven 24, 36 bright green, 36 green
    {0x6a7a40, 3, 24.f/36, 3, 0}, {0x6a75d4, 3, 1, 0, 0x0aff0a},
    {0x6a77b8, 3, 1, 0, 0x00d800},
    // House of Terror 16, 20, 28, Pico129, TinyBold
    {0x6a74b0, 3, .5f, 0, 0}, {0x6a75c8, 3, 20.f/36, -2, 0},
    {0x6a7714, 3, 28.f/36, 4, 0}, {0x6a7498, 1, 1, 1, 0},
    {0x6a72d8, 2, 1, 1, 0}
};

// The footers share the raised, rounded CN V2 title face at button size.
// Use the same metrics for StringWidth and DrawStringEx, including duplicates
// of BrianneTod12 owned by the individual ButtonWidgets.
static const FontxRole kPauseButton = {0, 6, 1.f, 2, 0};
static const FontxRole kFooterFace = {0, 3, 16.f/36.f, 0, 0};
static const FontxRole kSeedButtonFace = {0, 3, 16.f/36.f, 1, 0};
static const FontxRole kChoiceFace = {0, 3, 20.f/36.f, 0, 0};
static const FontxRole kChoiceHeading = {0, 3, 28.f/36.f, 0, 0};
static const FontxRole kFlagRecord = {0, 6, .90f, -1, 0};
static const FontxRole kStreakRecord = {0, 6, .72f, 1, 0};

// Both Continuum passes must have identical advances. The stock white
// outline is a separate font, so drawing it as Chinese text leaves a ghost.
static const FontxRole* FontxRecord(void* font, wchar_t* s) {
    if (font != *(void**)0x6a7734 && font != *(void**)0x6a7384) return nullptr;
    size_t digits = wcsspn(s, L"0123456789");
    if (digits && !wcscmp(s + digits, L"轮")) return &kFlagRecord;
    if (wcsncmp(s, L"最长连胜：", 5)) return nullptr;
    auto number = s + 5 + wcsspn(s + 5, L" ");
    if (!*number || number[wcsspn(number, L"0123456789")]) return nullptr;
    memmove(s + 5, number, (wcslen(number) + 1) * sizeof(wchar_t));
    return &kStreakRecord;
}

static float FontxMeasureRole(const FontxRole& role, const wchar_t* text, float& scale) {
    scale = role.scale;
    float w = LangFontxAtlasMeasureN(text, role.face, scale);
    if ((&role == &kFlagRecord || &role == &kStreakRecord) && w > 88) {
        scale *= 88 / w;
        return 88;
    }
    return w;
}

static const FontxRole* FontxResolve(void* font, const ChallengeString* str, wchar_t* text) {
    if (!LangIsZh() || !g_langTextReady || !str || !str->size ||
        str->size > str->capacity || str->size > 2046 || !g_gdiReady) return nullptr;
    const char* bytes = str->capacity < 16 ? str->small : str->ptr;
    DWORD i = 0;
    while (i < str->size && (BYTE)bytes[i] < 128) ++i;
    if (i == str->size) {
        // This built-in page button is a literal in 1051, outside LawnStrings.
        if (i != 10 || memcmp(bytes, "Limbo Page", 10)) return nullptr;
        wcscpy(text, L"隐藏关卡");
    } else {
        int count = MultiByteToWideChar(936, MB_ERR_INVALID_CHARS, bytes, str->size, text, 1023);
        if (!count) return nullptr;
        // 5077's multiline labels may leave the CR on a split line.
        if (text[count-1] == L'\r') --count;
        text[count] = 0;
    }
    if (auto record = FontxRecord(font, text)) return record;
    if (!wcscmp(text, L"图鉴") || !wcscmp(text, L"商店")) {
        auto app = *(BYTE**)0x6a9ec0;
        if (app && *(void**)(app + 0x774)) return &kSeedButtonFace;
    }
    if (g_adv6xMenuOpen) {
        if (!wcscmp(text, L"选择你的冒险")) return &kChoiceHeading;
        if (!wcscmp(text, L"普通模式") || !wcscmp(text, L"高级模式")) return &kChoiceFace;
    }
    // The pause dialog's Main Menu is a full-size action, not a footer.
    if (g_uiVisible && g_dlgSelf && (!wcscmp(text, L"主菜单") ||
        !wcscmp(text, L"重新开始") || !wcscmp(text, L"查看图鉴"))) return &kPauseButton;
    if (!wcscmp(text, L"图鉴索引")) return &kFooterFace;
    if (text[0] == L'第' || !wcsncmp(text, L"返回菜单", 4) ||
        !wcsncmp(text, L"主菜单", 3) || !wcsncmp(text, L"关闭", 2) ||
        !wcscmp(text, L"隐藏关卡")) {
        auto end = text + wcslen(text);
        while (end > text && end[-1] == L' ') --end;
        if ((text[0] == L'第' && end > text && end[-1] == L'页' && end-text <= 6) ||
            (!wcsncmp(text, L"返回菜单", 4) && end-text == 4) ||
            (!wcsncmp(text, L"关闭", 2) && end-text == 2) ||
            (!wcsncmp(text, L"主菜单", 3) && end-text == 3) || !wcscmp(text, L"隐藏关卡")) {
            *end = 0;
            return &kFooterFace;
        }
    }
    // ButtonWidget::SetFont calls Duplicate(). The object changes but its
    // shared FontData is preserved. This also covers the loading-screen UI.
    for (const auto& role : kFontxRoles) {
        auto original = *(void***)role.slot;
        if (original && (original == font || original[5] == ((void**)font)[5])) return &role;
    }
    return &kFontxRoles[0];
}

using StockWidthFn = int (__thiscall *)(void*, const ChallengeString*);
using StockDrawFn = void (__thiscall *)(void*, void*, int, int, const ChallengeString*,
                                        const int*, const int*, void*, int*);
// Use the same advance for edit caret placement and the painted name.
static int SbMeasureOrDrawName(void* font, const ChallengeString* s, void* g = nullptr,
                              int x = 0, int y = 0, const int* rgba = nullptr, const int* clip = nullptr) {
    if (!g_sbDrawingName && !(g_sbNameEditor && (g_sbDialogMode==1 || g_sbDialogMode==4) &&
        *(void**)(g_sbNameEditor+0xc4)==font)) return -1;
    if (!s || !s->size || s->size > 63 || s->size > s->capacity) return -1;
    auto bytes = s->capacity<16 ? s->small : s->ptr;
    int pos = 0;
    while (pos < (int)s->size && (BYTE)bytes[pos] < 128) ++pos;
    if (pos == (int)s->size) return -1;
    wchar_t name[64];
    int n = MultiByteToWideChar(CP_ACP,0,bytes,s->size,name,64);
    if (!n) return -1;
    name[n] = 0;
    int px = g_sbDrawingName ? 23 : 18;
    int limit = g_sbDrawingName ? 203 : 640;
    int edge = g_sbDrawingName ? 2 : 0;
    if (!g) {
        while (px > 13 && YanKai::Width(name, px) + 2*edge + 2 > limit) --px;
        return YanKai::Width(name, px);
    }
    if (!rgba) return -1;
    auto run = YanKai::Run(name, px, limit, Color(rgba[3],rgba[0],rgba[1],rgba[2]), edge);
    if (!run) return -1;
    int left = x + (int)*(float*)((BYTE*)g+8) - edge - 1;
    int top = y + (int)*(float*)((BYTE*)g+12) - (g_sbDrawingName ? 10 : 7) - run->h/2;
    if (clip && (left >= clip[0]+clip[2] || top >= clip[1]+clip[3] ||
                 left+run->w <= clip[0] || top+run->h <= clip[1])) return run->w - 2*edge - 2;
    if (!FontxBlit(g, run, left, top)) return -1;
    return run->w - 2*edge - 2;
}
static int __thiscall FontxWidth(void* font, const ChallengeString* str) {
    int nameWidth = SbMeasureOrDrawName(font,str);
    if (nameWidth>=0) return nameWidth;
    wchar_t text[1024];
    const auto* role = FontxResolve(font, str, text);
    if (role) {
        float scale;
        float w = FontxMeasureRole(*role, text, scale);
        if (w >= 0) return (int)(w + .5f);
    }
    return ((StockWidthFn)0x58df70)(font, str);
}

static void __thiscall FontxDraw(void* font, void* g, int x, int y, const ChallengeString* str,
                                const int* rgba, const int* clip, void* areas, int* width) {
    int nameWidth = SbMeasureOrDrawName(font,str,g,x,y,rgba,clip);
    if (nameWidth>=0) {
        if (width) *width=nameWidth;
        return;
    }
    wchar_t text[1024];
    const auto* role = FontxResolve(font, str, text);
    void* surf = g_presentSrc;
    if (role && surf && !areas && g && rgba) {
        int n = role->face;
        float scale;
        float w = FontxMeasureRole(*role, text, scale);
        if (w >= 0) {
            {
                DWORD rgb = (rgba[0] << 16) | (rgba[1] << 8) | rgba[2];
                if (role == &kPauseButton) {
                    for (const auto& source : kFontxRoles) {
                        auto original = *(void***)source.slot;
                        if (original && (original == font || original[5] == ((void**)font)[5])) {
                            rgb &= source.tint ? source.tint : 0xffffff;
                            break;
                        }
                    }
                }
                if (role->tint) rgb &= role->tint;
                Color ink((DWORD(rgba[3]) << 24) | rgb);
                int baseline = ((DWORD*)g_fontx[n].bin)[3];
                int left = x + (int)*(float*)((char*)g + 8);
                int top = y + (int)*(float*)((char*)g + 12) + role->dy -
                          (int)(baseline * scale + .5f);
                if (role == &kFlagRecord || role == &kStreakRecord) {
                    if (width) *width = (int)(w + .5f);
                    if (font == *(void**)0x6a7734) return;
                    // Use the cached glyph mask for the keyline and the ink.
                    Color edge(rgba[3], 255, 249, 217);
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx)
                            if (dx || dy) FontxPaint(g, clip, n, text, left+dx, top+dy, scale, edge);
                    FontxPaint(g, clip, n, text, left, top, scale, Color(rgba[3], 190, 9, 9));
                    return;
                }
                if (role == &kFooterFace && top > 540 && top < 601) {
                    if (!wcscmp(text, L"关闭")) {
                        bool manager = g_sbScreen || g_cursorUiOpen || g_debugUiOpen;
                        left = (manager ? 731 : 710) - (int)(w * .5f);
                        top = manager ? 573 : 570;
                    } else if (!wcscmp(text, L"图鉴索引")) {
                        // Centre the label in the space to the right of the arrow.
                        left = 123 - (int)(w * .5f);
                        top = 570;
                    } else if (!wcscmp(text, L"主菜单") || !wcscmp(text, L"返回菜单")) {
                        left = 73 - (int)(w * .5f);
                        top = 571;
                    } else top = 571;
                }
                if (role == &kChoiceFace) {
                    bool amateur = left < 400;
                    if (rgb == 0xffffff)
                        ink = Color(rgba[3], amateur ? 220 : 15, amateur ? 169 : 202, amateur ? 60 : 15);
                    left = (amateur ? 207 : 588) - (int)(w * .5f);
                    top = 354;
                }
                if (role == &kChoiceHeading) top = 33;
                bool shadow = n != 1 && n != 2 && ink.GetR() + ink.GetG() + ink.GetB() > 280;
                if (shadow) FontxPaint(g, clip, n, text, left+1, top+1, role->scale, Color(190, 12, 10, 9));
                FontxPaint(g, clip, n, text, left, top, role->scale, ink);
                if (width) *width = (int)(w + .5f);
            }
            return;
        }
    }
    ((StockDrawFn)0x58e290)(font, g, x, y, str, rgba, clip, areas, width);
}

// The shipped almanac descriptions have explicit CJK line breaks. The English
// wrapper counts individual bytes and joins FLAVOR lines, which can split a
// GBK character. Decode once, then measure all coloured spans before drawing.
static int FontxAlmanacInfo(void* g, const ChallengeString* str, const int* rect, bool zombie) {
    if (!g || !g_presentSrc || !g_gdiReady || !rect || !str || !str->size ||
        str->size > str->capacity || str->size > 2046) return -1;
    wchar_t buffer[1024];
    const char* raw = str->capacity < 16 ? str->small : str->ptr;
    int length = MultiByteToWideChar(936, MB_ERR_INVALID_CHARS, raw, str->size, buffer, 1023);
    if (!length) return -1;
    buffer[length] = 0;
    const bool locked = zombie && !wcscmp(buffer, L"[NOT_ENCOUNTERED_YET]");
    if (locked) wcscpy(buffer, L"(还没有遇到)");
    // DrawZombies updates the alpha of both METAL formats just before the
    // description call. Keep its progression rule for inline and whole rows.
    const bool hideMetal = zombie && *(const int*)0x6a50e4 == 0;
    const bool footer = !zombie && rect[1] == 520;
    const bool right = footer && rect[0] == 600;
    struct Span { wchar_t* text; int x, y; ARGB ink; };
    Span spans[48];
    int count = 0, y = 0, widest = 0;
    ARGB ink = 0xff28325a;
    for (auto p = buffer; *p;) {
        if (*p == L'\r' || *p == L'\n') { ++p; continue; }
        auto line = p;
        while (*p && *p != L'\n' && *p != L'\r') ++p;
        if (*p) *p++ = 0;
        if (!wcscmp(line, L"{SHORTLINE}")) { y += 8; continue; }
        bool hidden = false;
        int x = 0;
        while (*line) {
            if (*line == L'{') {
                auto close = wcschr(++line, L'}');
                if (!close) return -1;
                *close = 0;
                // Numeric HP annotations in the bilingual PAK are metadata.
                if (zombie && *line && !line[wcsspn(line, L"0123456789")]) {
                    line = close+1;
                    continue;
                }
                bool keyMetal = zombie && !wcscmp(line, L"KEYMETAL");
                bool metal = zombie && !wcscmp(line, L"METAL");
                hidden = hideMetal && (keyMetal || metal);
                if (keyMetal || !wcscmp(line,L"KEYWORD") || !wcscmp(line,L"FLAVOR")) ink = 0xff8f431b;
                else if (metal) ink = 0xffcc241d;
                else if (!wcscmp(line,L"STAT")) ink = 0xffcc241d;
                else if (!wcscmp(line,L"AQUATIC")) ink = 0xff0ba1db;
                else if (!wcscmp(line,L"NOCTURNAL")) ink = 0xff8832aa;
                else return -1;
                line = close+1;
                continue;
            }
            auto end = wcschr(line, L'{');
            int n = end ? (int)(end-line) : (int)wcslen(line);
            if (hidden) { line += n; continue; }
            if (n > 96 || count >= (int)std::size(spans)) return -1;
            spans[count++] = {line, x, y, ink};
            for (int i = 0; i < n; ++i) {
                auto glyph = LangFontxAtlasRec(6, line[i]);
                if (!glyph) return -1;
                x += glyph[1];
            }
            line += n;
        }
        if (x > widest) widest = x;
        if (x) y += 17;
    }
    if (!widest || y > (zombie || footer ? rect[3] : 520 - rect[1])) return -1;
    // Terminate the spans only after all intervening style tags were parsed.
    float scale = footer ? .70f : .64f;
    if (widest * scale > rect[2]) scale = float(rect[2]) / widest;
    auto gfx = (BYTE*)g;
    int left = rect[0] + (int)*(float*)(gfx+8);
    int top = rect[1] + (int)*(float*)(gfx+12);
    if (right) left += rect[2] - (int)ceilf(widest * scale);
    if (locked) {
        left += (rect[2] - (int)ceilf(widest * scale)) / 2;
        top += (rect[3] - y) / 2;
    }
    for (int i = 0; i < count; ++i) {
        auto& span = spans[i];
        if (auto end = wcschr(span.text, L'{')) *end = 0;
        FontxPaint(g, (int*)(gfx+0x20), 6, span.text,
                   left + (int)(span.x * scale + .5f), top + span.y, scale, Color(span.ink));
    }
#ifdef LEAFVZ_QA
    if (!footer) {
        static char previous[1024];
        if (str->size < sizeof previous && (strlen(previous) != str->size ||
            memcmp(previous, raw, str->size))) {
            memcpy(previous, raw, str->size);
            previous[str->size] = 0;
            LOG("qa: %s font6 spans=%d width=%.1f height=%d hideMetal=%d %.12s",
                zombie ? "zombie" : "plant", count, widest*scale, y, hideMetal, previous);
        }
    }
#endif
    return y;
}

static bool InstallFontxMethods() {
    static bool installed = false;
    if (installed) return true;
    EnsureGdiplus();
    if (!g_gdiReady) return false;
    for (int n = 1; n <= 6; ++n) if (!LangFontxAtlasBitmap(n)) return false;
    void** vt = (void**)0x672614;
    if (vt[7] != (void*)0x58df70 || vt[13] != (void*)0x58e290) return false;
    DWORD oldp, unused;
    if (!VirtualProtect(vt, 14 * sizeof(void*), PAGE_READWRITE, &oldp)) return false;
    vt[7] = (void*)FontxWidth;
    vt[13] = (void*)FontxDraw;
    VirtualProtect(vt, 14 * sizeof(void*), oldp, &unused);
    installed = true;
    return true;
}
