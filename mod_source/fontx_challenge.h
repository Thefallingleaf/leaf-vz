// Local Font ABI for the four ChallengeScreen call sites in English 1051.
// Only StringWidth (+1c) and DrawString (+28) escape to game code. Neither
// object is registered in the resource manager or written to a Font* global.
struct ChallengeFace {
    void** methods;
    bool title;
    int page;
};
struct ChallengeString {
    DWORD proxy;
    union { char small[16]; const char* ptr; };
    DWORD size, capacity;
};
static_assert(sizeof(ChallengeString) == 28);

struct ChallengeLayout {
    wchar_t text[97];
    int split, width[2];
    float scale;
    int pixels;
};

static bool ChallengeMeasure(const ChallengeFace& face, const ChallengeString* str, ChallengeLayout& out) {
    const bool title = face.title;
    if (!str || !str->size || str->size > str->capacity || str->size > 190) return false;
    const char* bytes = str->capacity < 16 ? str->small : str->ptr;
    int count = MultiByteToWideChar(936, MB_ERR_INVALID_CHARS, bytes, str->size, out.text, 95);
    if (!count) return false;
    out.text[count] = 0;
    // The original Limbo screen shares the minigame title branch.
    if (title && face.page == 2) {
        wcscpy(out.text, L"隐藏关卡");
        count = 4;
    }
    if (!title && face.page == 0 && !wcsncmp(out.text, L"生存模式：", 5)) {
        // Original English wrap hints would otherwise land in the middle
        // of the name or detach the difficulty from its parentheses.
        int dst = 5;
        for (int i = 5; i < count; ++i)
            if (out.text[i] != L' ') out.text[dst++] = out.text[i];
        out.text[dst] = 0;
        count = dst;
    }
    int widths[96] = {};
    for (int i = 0; i < count; ++i) {
        const unsigned short* r = LangFontxAtlasRec(6, out.text[i]);
        if (!r) return false;
        widths[i+1] = widths[i] + r[1];
    }
    out.split = 0;
    int widest = out.width[0] = widths[count];
    out.width[1] = 0;
    out.scale = title ? 1.5f : 1.f;
    // A 116-unit line (坚果保龄球 2) fits the 96 x 32 inset at 79%.
    // Balance longer names by advances and keep punctuation attached.
    if (!title && (widest > 116 || (face.page == 2 && wcsstr(out.text, L" (无尽版)")))) {
        int best = INT_MAX, end = 0;
        for (int i = 1; i < count; ++i) {
            int j = i;
            while (j < count && out.text[j] == L' ') ++j;
            if (j == count || wcschr(L"，。！？、：)）", out.text[j]) ||
                wcschr(L"(（", out.text[i-1])) continue;
            int score = abs(widths[i] - (widths[count] - widths[j]));
            if (i != j) score -= 20;
            if (face.page == 0 && out.text[i-1] == L'：') score -= 200;
            if (face.page == 2 && i != j) score -= 75;
            if (face.page == 3 && i != j) score -= 40;
            // Keep the game names and their suffixes intact across lines.
            if (i == 5 && !wcsncmp(out.text, L"坚果保龄球", 5)) score -= 65;
            if (i == 4 && !wcsncmp(out.text, L"宝石迷阵", 4)) score -= 10;
            if (i == 4 && !wcsncmp(out.text, L"僵王博士", 4)) score -= 10;
            if (i == 4 && (!wcsncmp(out.text, L"我是僵尸", 4) ||
                           !wcsncmp(out.text, L"超乎寻常", 4) ||
                           !wcsncmp(out.text, L"你能铲了", 4))) score -= 35;
            if (score < best) { best = score; end = i; out.split = j; }
        }
        if (out.split) {
            out.width[0] = widths[end];
            out.width[1] = widths[count] - widths[out.split];
            if (out.split == end) {
                wmemmove(out.text + end + 1, out.text + end, count - end + 1);
                ++out.split;
            }
            out.text[end] = 0;
            widest = (out.width[0] > out.width[1]) ? out.width[0] : out.width[1];
            out.scale = 0.70f;
        }
    }
    if (!title && widest * out.scale > 92.f) out.scale = 92.f / widest;
    out.pixels = (int)(widest * out.scale + .5f);
    return true;
}

static int __thiscall ChallengeWidth(ChallengeFace* self, const ChallengeString* str) {
    ChallengeLayout run;
    return ChallengeMeasure(*self, str, run) ? run.pixels : 0;
}

static void __thiscall ChallengeDraw(ChallengeFace* self, void* g, int x, int y,
    const ChallengeString* str, const int* rgba, const int* clip) {
    ChallengeLayout run;
    if (!ChallengeMeasure(*self, str, run)) {
        LOG("fontx: invalid challenge string or missing glyph");
        return;
    }
    void* surf = g_presentSrc;
    if (!surf) return;
    {
        // The native callers already subtracted half of StringWidth and
        // supplied the real (including hover) RGBA, clip and translated origin.
        const int cx = x + run.pixels / 2 + (int)*(float*)((char*)g + 8);
        const int cy = y + (int)*(float*)((char*)g + 12) - (self->title ? 11 : 6);
        Color color(rgba[3], rgba[0], rgba[1], rgba[2]);
        for (int i = 0; i <= (run.split != 0); ++i) {
            float top = cy - 11 * run.scale;
            if (run.split) top += i ? 8 : -8;
            float left = cx - run.width[i] * run.scale * .5f;
            if (self->title)
                FontxPaint(g, clip, 6, run.text, left+1, top+2, run.scale, Color(180, 28, 28, 48));
            FontxPaint(g, clip, 6, run.text + (i ? run.split : 0), left, top, run.scale, color);
        }
        static int samples[4] = {};
        if (samples[self->page] < (self->page == 2 ? 23 : 21)) {
            LOG("fontx: ChallengeScreen page=%d %s font6 center=%d,%d width=%d lines=%d scale=%.3f",
                self->page, self->title ? "title" : "card", cx, cy, run.pixels, 1 + !!run.split, run.scale);
            ++samples[self->page];
        }
    }
}

extern "C" void* ChallengeFont6(void* screen, int title) {
    if (!LangIsZh() || !g_langTextReady || !screen ||
        !g_presentSrc || !g_gdiReady || !LangFontxAtlasBitmap(6)) return nullptr;
    const int page = *(int*)((char*)screen + 0x1c8);
    if (page < 0 || page > 3) return nullptr;
    static void* methods[] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        (void*)ChallengeWidth, nullptr, nullptr, (void*)ChallengeDraw};
    static ChallengeFace faces[][2] = {
        {{methods, false, 0}, {methods, true, 0}},
        {{methods, false, 1}, {methods, true, 1}},
        {{methods, false, 2}, {methods, true, 2}},
        {{methods, false, 3}, {methods, true, 3}},
    };
    return &faces[page][title];
}

extern "C" void FontxTitleStub();
extern "C" void FontxSurvivalTitleStub();
extern "C" void FontxPuzzleTitleStub();
extern "C" void FontxCardStub();
static void SbPatchJmp(DWORD, void*, int);
static void InstallChallengeFont6() {
    static const BYTE card[] = {0x8b,0x44,0x24,0x5c,0x83,0xf8,0x0d,0x8b,0xf0,0x7d,0x49};
    static const BYTE title[] = {0x8b,0x1d,0x14,0x77,0x6a,0x00};
    if (memcmp((void*)0x42eb7d, card, sizeof card) ||
        memcmp((void*)0x42f1ef, title, sizeof title) ||
        memcmp((void*)0x42f263, title, sizeof title) ||
        memcmp((void*)0x42f2c7, title, sizeof title)) {
        LOG("fontx: unexpected ChallengeScreen signatures, leaving original fonts");
        return;
    }
    SbPatchJmp(0x42eb7d, (void*)FontxCardStub, sizeof card);
    SbPatchJmp(0x42f1ef, (void*)FontxSurvivalTitleStub, sizeof title);
    SbPatchJmp(0x42f263, (void*)FontxPuzzleTitleStub, sizeof title);
    SbPatchJmp(0x42f2c7, (void*)FontxTitleStub, sizeof title);
    LOG("fontx: installed ChallengeScreen pages 0..3 font selection");
}
