// PvZ 1.0.0.1051 options-dialog mod:
//   * mouse sensitivity row (slider + numeric box)
//   * window size dropdown (windowed only)
//   * scrollable settings list
// Injected as bass.dll proxy.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <ddraw.h>
#include <objidl.h>
#include <propidl.h>
#include <gdiplus.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <wchar.h>
#include <ctype.h>
#include <wctype.h>
#include <shlobj.h>
#include <shellapi.h>
#include <math.h>
#include <initializer_list>
#include <iterator>
#include <imm.h>

#define LEAFVZ_VERSION "3.2.0-alpha"
static constexpr DWORD kBrianne12Slot = 0x6a77f8;

extern "C" {
    extern unsigned char g_font18Atlas[];
extern unsigned char g_font24Atlas[];
extern unsigned char g_showTextBlob[];
static int g_stInit = 0;
static unsigned char* g_stBase = 0;
    extern unsigned char g_font15Atlas[];
    extern unsigned char g_slotImg[];
    extern unsigned char g_knobImg[];
    extern void* g_trampoline;
    extern void* g_trampoline2;
    void SbTranslateKeyTrampoline();
    void SbCallOrigTranslate(const char* key, void* dest);
    void SbSetString(void* dest, const char* value);
    void SbTranslateKeyC(const char* key, void* dest);
    void DrawHook();
    void ResizeHook();
    void OnDialogDrawPost(void* self, void* g);
    extern void* g_drawRet;
    void OnDrawAllPost(void* self, void* g);
    extern void* g_daRet;
    extern void* g_daCallerEbp;
    void DrawAllHook();
    void CallWidgetResize(void* widget, int x, int y, int w, int h);
    void DbgRenderInsertStub();
    void DbgRenderSwitchStub();
    void DebugDrawOverlayC(void* g, void* board);
    void DbgDrawImageScaled(void* g, void* img, float x, float y, float sx, float sy);
}
void* g_trampoline = NULL;
void* g_trampoline2 = NULL;
void* g_daTrampoline = NULL;

using namespace Gdiplus;
#include "embedded/font24-data.h"
#include "embedded/font18-data.h"
#include "embedded/font15-data.h"
#include "embedded/sbstrings.h"
#include "embedded/lang_zh_patches.h"
#include "embedded/lang_zh_text.h"
#include "embedded/lang_fontx_coverage.h"

// ---------------------------------------------------------------------------
//  game constants
// ---------------------------------------------------------------------------
static const DWORD kDrawAddr   = 0x45CB50;
static const DWORD kResizeAddr = 0x45C9D0;

static const int kOffApp      = 0x158;
static const int kOffSelector = 0x17C;
static const int kOffMusic    = 0x15C;
static const int kOffSfx      = 0x160;
static const int kOffFull     = 0x164;
static const int kOffHw       = 0x168;
static const int kOffAlmanac  = 0x16C;
static const int kOffMainMenu = 0x170;
static const int kOffRestart  = 0x174;
static const int kOffBackGame = 0x178;
static const int kOffWX = 0x30, kOffWY = 0x34, kOffWW = 0x38, kOffWH = 0x3C;

// label Y immediates inside NewOptionsDialog::Draw (add $imm,%reg)
static const DWORD kLabelImm[4] = { 0x45CC4E, 0x45CD28, 0x45CE02, 0x45CEED };
static const DWORD kLabelOrig[4] = { 140, 167, 197, 229 };

// ---------------------------------------------------------------------------
//  layout (dialog-local canvas units)
// ---------------------------------------------------------------------------
static const int kDlgW = 423, kDlgH = 498;
static const int kRowPitch = 26;
static const int kRowBase[4] = { 96, 122, 148, 174 };      // game rows
static const int kLabelBase[4] = { 120, 146, 172, 198 };   // label baselines
static const int kRowMouse = 200;                          // our slider row
static const int kRowRatio = 226;                          // our WIN RATIO row
static const int kRowPixel = 252;                          // our PIXEL row
static const int kRowLayout = 278;                         // our LAYOUT row (FIT / STRETCH)
static const int kRowCursor = 304;                          // our CURSOR row (opens the modal picker)
static const int kRowLanguage = 330;                        // our LANGUAGE row (English / 简体中文)
static const int kRowDebugSettings = 362;                   // top of the standalone DEBUG SETTINGS stone button
/* compact Credits-style stone button (IMAGE_BUTTON_LEFT/MIDDLE/RIGHT at 80%) */
static const int kDebugButtonX = 117;
static const int kDebugButtonW = 199;
static const int kDebugButtonH = 37;
static const float kDebugButtonScaleX = 0.95f;
static const float kDebugButtonScaleY = 0.80f;

static const int kViewX0 = 92, kViewX1 = 340;
static const int kViewY0 = 96, kViewY1 = 254;
static const int kContentH = 10 * kRowPitch + 58;          // 318: room for LANGUAGE + scrollable DEBUG SETTINGS button
static const int kScrollMax = kContentH - (kViewY1 - kViewY0);

static const int kSliderX = 199, kSliderW = 73,  kSliderH = 32;   // same length as the original 12/2 layout
static const int kLabelX = 186;
static const int kBoxW = 52, kBoxH = 26, kBoxX = 278;
static const int kComboX = 199, kComboW = 135, kComboH = 24;

static const int kBarX = 342, kBarW = 10;
static const int kListH = 22;

// ---------------------------------------------------------------------------
//  state
// ---------------------------------------------------------------------------
static HWND g_game = NULL;
static HWND g_overlay = NULL;
static FILE* g_log = NULL;

static volatile LONG g_dlgX = 0, g_dlgY = 0;
static volatile LONG g_dy = 0;            // main-menu variant offset
static volatile LONG g_lastDrawTick = 0;
static volatile LONG g_scroll = 0;
static volatile LONG g_listOpen = 0;
static volatile LONG g_sel = -1;          // current PIXEL index (kPixelH)
static volatile LONG g_ratio = 0;         // current WIN RATIO index (kRatios)
static volatile LONG g_sensC = 100;       // sensitivity x100
static volatile LONG g_dragging = 0;
static volatile LONG g_editing = 0;
static volatile LONG g_editFresh = 0;
static volatile LONG g_forceRender = 0;
static volatile LONG g_centerCrop = 0;     // black splash frame: centre the visible slice
static volatile LONG g_stretch = 0;        // LAYOUT: 0 = FIT (letterbox), 1 = STRETCH (fill)
static volatile LONG g_language = 0;       // 0 = English, 1 = 简体中文; persisted as LeafVZLanguage
static int LangIsZh(void) { return g_language == 1; }
static volatile LONG g_tecPause = 0;      // SUPERIOR PAUSE option (legacy registry value TecPause)
static volatile LONG g_ownResize = 0;      // our own SetWindowPos: the size hook must not override it
static volatile LONG g_disableLayout = 0;
static int g_noBlt = 0, g_noOverlay = 0;
static volatile LONG g_uiVisible = 0;


/* ---- CURSOR picker (OPTIONS > CURSOR, modal over OPTIONS via View Almanac) ---- */
static volatile LONG g_cursorUiOpen = 0;
static volatile LONG g_cursorOpenPosted = 0;
static volatile LONG g_cursorScroll = 0;
static volatile LONG g_cursorEnforceLog = 0;
/* index = app->mCursorNum (0 pointer, 1 hand, 2 dragging, 3 text, ... 10 wait);
   this mirrors the reference cursor63.dll's 0..10 numbered cursor slots. */
#define CURSOR_SLOT_COUNT 11
static HCURSOR g_cursorTypeHandle[CURSOR_SLOT_COUNT] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
static wchar_t g_cursorTypeFile[CURSOR_SLOT_COUNT][260] = { { 0 } };
static char g_cursorMsg[160] = { 0 };
static void* g_cursorDialogApp = NULL;
static void CursorRequestOpen(void);
static void CursorOpenModalFromOptions(void);
static void CursorScrollBy(int delta);
static void CursorCloseDialog(void);
static void CursorDrawOptionValue(Graphics& g, float boxX, float boxY, float boxW, float boxH);
static void CursorInit(void);

/* ---- DEBUG SETTINGS page + in-game debug overlay ---- */
#define DBG_PLANT_HEALTH   1
#define DBG_ZOMBIE_HEALTH  2
#define DBG_SLOT_CD        4
#define DBG_WAVES          8
extern "C" volatile LONG g_debugInfoFlags = 0;
static volatile LONG g_debugUiOpen = 0;
static volatile LONG g_debugOpenPosted = 0;
static void DebugRequestOpen(void);
static void DebugOpenModalFromOptions(void);
static void DebugCloseDialog(void);
static void DebugLoadSaved(void);
static void DebugInit(void);
static void* SbImgPtr(DWORD addr);
static void* SbFontPtr(DWORD addr);
static void SbTextWhite(void* g, int x, int y, const char* s, void* font, int center, int spacing);
static void SbTextRGBA(void* g, int x, int y, const char* s, int r, int gr, int b, int a, void* font, int center, int spacing);
static bool EsScreenToCanvas(POINT sp, int* cx, int* cy);

static volatile LONG g_canvasW = 1068, g_canvasH = 600;
static double g_scaleX = 1.0, g_scaleY = 1.0;
static LRESULT CALLBACK HookWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp);
static void EnsureSubclass();
static void RoofRowFixOnGameThread();   /* stock RE / R6E sixth-row consistency, game thread */
static void ApplyModeTitles();          /* borrow/restore base def titles for custom modes (defined below) */
static HWND g_subclassed;
static int ViewBottom() { return g_dy > 0 ? 280 : 234; }   /* in-game: the red-boxed area (above View Almanac) */
static int ScrollMax() {
    int vh = ViewBottom() - kViewY0;
    int ch = kContentH + (int)g_dy;
    int m = ch - vh;
    return m > 0 ? m : 0;
}
static char g_edit[16] = { 0 };
static int  g_editLen = 0;

// WIN RATIO dropdown: the aspect ratios
struct RatioOpt { int num, den; const wchar_t* label; };
static const RatioOpt kRatios[] = {
    { 16,  9, L"16:9"  },
    { 16, 10, L"16:10" },
    {  4,  3, L"4:3"   },
};
static const int kNumRatios = 3;
// PIXEL dropdown: window heights; the width follows the selected ratio
static const int kPixelH[] = { 600, 720, 900, 1080, 1440 };
static const int kNumPixels = 5;
static const wchar_t* kLayoutLabels[2] = { L"FIT", L"STRETCH" };

// ---------------------------------------------------------------------------
//  logging
// ---------------------------------------------------------------------------
static void LogOpen() {
    if (g_log) return;
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    char* slash = strrchr(path, '\\');
    if (slash) slash[1] = 0;
    strcat(path, "bass_mod.log");
    g_log = fopen(path, "a");
}
static void LOG(const char* fmt, ...) {
    LogOpen();
    if (!g_log) return;
    SYSTEMTIME st; GetLocalTime(&st);
    fprintf(g_log, "%02d:%02d:%02d.%03d  ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
    fputc('\n', g_log); fflush(g_log);
}

// ---------------------------------------------------------------------------
//  config (HKCU\Software\PopCap\PlantsVsZombies)
// ---------------------------------------------------------------------------
static const wchar_t* kRegPath = L"Software\\PopCap\\PlantsVsZombies";

static DWORD RegGetDword(const wchar_t* name, DWORD def) {
    DWORD v = def, sz = sizeof(v), t = 0;
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegPath, 0, KEY_READ, &k) != ERROR_SUCCESS) return def;
    if (RegQueryValueExW(k, name, NULL, &t, (BYTE*)&v, &sz) != ERROR_SUCCESS || t != REG_DWORD) v = def;
    RegCloseKey(k);
    return v;
}
static void RegSetDword(const wchar_t* name, DWORD v) {
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegPath, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
        RegSetValueExW(k, name, 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
        RegCloseKey(k);
    }
}
static bool RegGetString(const wchar_t* name, wchar_t* out, DWORD cch) {
    if (!out || cch == 0) return false;
    out[0] = 0;
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegPath, 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    DWORD t = 0, sz = cch * sizeof(wchar_t);
    LONG r = RegQueryValueExW(k, name, NULL, &t, (BYTE*)out, &sz);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS || t != REG_SZ) { out[0] = 0; return false; }
    out[cch - 1] = 0;
    return out[0] != 0;
}
static void RegSetString(const wchar_t* name, const wchar_t* value) {
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegPath, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
        DWORD cb = (DWORD)((wcslen(value) + 1) * sizeof(wchar_t));
        RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)value, cb);
        RegCloseKey(k);
    }
}
static void RegDeleteString(const wchar_t* name) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegPath, 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
        RegDeleteValueW(k, name);
        RegCloseKey(k);
    }
}

/* ===========================================================================
   Bilingual text backend (简体中文).

   Keep the original English ImageFont data for ASCII and hot switches.
   Chinese mode uses the zh\ assets, the CN V2 string-only diff and the
   six original .bin/.dds pairs via ImageFont virtual methods.
   =========================================================================== */
typedef void* (__thiscall *LangPakFOpenFn)(void*, const char*, const char*);
static LangPakFOpenFn g_langFOpenTramp = NULL;
static volatile LONG g_langFOpenHits = 0;
static int g_langTextReady = 0;

static int LangStartsWithI(const char* s, const char* prefix) {
    while (*prefix) {
        if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix)) return 0;
        ++s; ++prefix;
    }
    return 1;
}

// Use the blank English stone in both languages. The version is inscribed
// on the resource itself so movement, alpha and cropping follow the stone.
static bool SelectorStone(const char* path) {
    const char* leaf = path;
    for (; *path; ++path) if (*path == '\\' || *path == '/') leaf = path + 1;
    return LangStartsWithI(leaf, "SelectorScreen_BG_Right");
}
static void InscribeStone(DWORD* pixels, int w, int h);

static thread_local bool readingEnglishWave = false;
static void* __thiscall LangPakFOpenHook(void* self, const char* name, const char* access) {
    // CN V2's ADVICE_HUGE_WAVE is one animated HouseofTerror28 glyph
    // (0x01). Load its map and image together even on English startup:
    // font resources survive a language change, only LawnStrings reloads.
    bool waveFont = !readingEnglishWave && name && (!_stricmp(name, "data\\HouseofTerror28.txt") ||
        !_stricmp(name, "data\\HouseofTerror28.png") ||
        !_stricmp(name, "data/HouseofTerror28.txt") ||
        !_stricmp(name, "data/HouseofTerror28.png"));
    if (name && name[0] && access && access[0] == 'r' && !strchr(access, '+') &&
        (waveFont || (LangIsZh() && !LangStartsWithI(name, "zh\\") &&
        !LangStartsWithI(name, "data\\") && !LangStartsWithI(name, "data/") && !SelectorStone(name)))) {
        size_t n = strlen(name);
        if (n < 480) {
            char buf[512];
            buf[0] = 'z'; buf[1] = 'h'; buf[2] = '\\';
            memcpy(buf + 3, name, n + 1);
            void* r = g_langFOpenTramp(self, buf, access);
            if (r) {
                LONG h = InterlockedIncrement(&g_langFOpenHits);
                if (waveFont || h <= 12) LOG("lang: zh read %s", name);
                return r;
            }
        }
    }
    return g_langFOpenTramp(self, name, access);
}

static void LangInstallFileRedirect(void) {
    if (g_langFOpenTramp) return;
    unsigned char* p = (unsigned char*)0x5D85C0;          /* PakInterface::FOpen */
    static const unsigned char pr[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 };
    if (memcmp(p, pr, 6) != 0) { LOG("lang: FOpen prologue mismatch"); return; }
    unsigned char* tr = (unsigned char*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return;
    memcpy(tr, pr, 6);
    tr[6] = 0xE9;
    *(DWORD*)(tr + 7) = (DWORD)(0x5D85C0 + 6) - (DWORD)(tr + 11);
    DWORD oldp = 0;
    if (!VirtualProtect(p, 8, PAGE_EXECUTE_READWRITE, &oldp)) {
        VirtualFree(tr, 0, MEM_RELEASE);
        return;
    }
    g_langFOpenTramp = (LangPakFOpenFn)tr;
    p[0] = 0xE9;
    *(DWORD*)(p + 1) = (DWORD)(DWORD_PTR)&LangPakFOpenHook - (DWORD)(p + 5);
    p[5] = 0x90;
    VirtualProtect(p, 8, oldp, &oldp);
    FlushInstructionCache(GetCurrentProcess(), p, 8);
    LOG("lang: FOpen zh overlay installed");
}

static bool InstallFontxMethods();

static int LangApplyZhBytePatches(void) {
    int bad = 0, applied = 0;
    for (int i = 0; i < kLangZhBytePatchCount; ++i) {
        const LangZhBytePatch* p = &kLangZhBytePatches[i];
        unsigned char* at = (unsigned char*)(DWORD_PTR)p->va;
        if (memcmp(at, p->newb, p->len) != 0 && memcmp(at, p->oldb, p->len) != 0) {
            ++bad;
            if (bad <= 8) LOG("lang: patch check failed at %08X", p->va);
        }
    }
    if (bad) { LOG("lang: zh text patches rejected (bad=%d)", bad); return 0; }
    for (int i = 0; i < kLangZhBytePatchCount; ++i) {
        const LangZhBytePatch* p = &kLangZhBytePatches[i];
        unsigned char* at = (unsigned char*)(DWORD_PTR)p->va;
        if (memcmp(at, p->newb, p->len) == 0) { ++applied; continue; }
        DWORD oldp = 0;
        if (!VirtualProtect(at, p->len, PAGE_EXECUTE_READWRITE, &oldp)) { ++bad; continue; }
        memcpy(at, p->newb, p->len);
        DWORD dummy = 0;
        VirtualProtect(at, p->len, oldp, &dummy);
        FlushInstructionCache(GetCurrentProcess(), at, p->len);
        ++applied;
    }
    LOG("lang: zh text patches applied=%d bad=%d total=%d", applied, bad, kLangZhBytePatchCount);
    return bad == 0;
}

static int LangRestoreZhBytePatches(void) {
    int restored = 0, bad = 0;
    for (int i = 0; i < kLangZhBytePatchCount; ++i) {
        const LangZhBytePatch* p = &kLangZhBytePatches[i];
        unsigned char* at = (unsigned char*)(DWORD_PTR)p->va;
        if (memcmp(at, p->newb, p->len) == 0) {
            DWORD oldp = 0;
            if (!VirtualProtect(at, p->len, PAGE_EXECUTE_READWRITE, &oldp)) { ++bad; continue; }
            memcpy(at, p->oldb, p->len);
            DWORD dummy = 0;
            VirtualProtect(at, p->len, oldp, &dummy);
            FlushInstructionCache(GetCurrentProcess(), at, p->len);
            ++restored;
        } else if (memcmp(at, p->oldb, p->len) != 0) {
            ++bad;
            if (bad <= 8) LOG("lang: restore check failed at %08X", p->va);
        }
    }
    LOG("lang: text patches restored to original=%d bad=%d", restored, bad);
    return bad == 0;
}

static void LangApplyStartup(void) {
    if (!LangIsZh()) return;
    LangInstallFileRedirect();
    if (!g_langFOpenTramp || !InstallFontxMethods() || !LangApplyZhBytePatches()) {
        LangRestoreZhBytePatches();
        InterlockedExchange(&g_language, 0);
        LOG("lang: Chinese startup unavailable, keeping English");
        return;
    }
    g_langTextReady = 1;
    LOG("lang: zh native fontx ready");
}

typedef void (__cdecl *LangTodStringListLoadFn)(const char*);

static void LangReloadStrings(void) {
    LOG("lang: reload LawnStrings for %s", LangIsZh() ? "zh-CN" : "en");
    ((LangTodStringListLoadFn)0x519390)("Properties\\LawnStrings.txt");
}

#include "lang_selector.h"
static void RefreshChallengeNames();
/* The options selection is consumed on the UI thread, between draws.
   Update the string map and the extra challenge names in the same frame. */
static int LangSwitchRuntime(int idx) {
    if (idx != 0 && idx != 1) return 0;
    if (idx == (int)g_language) return 1;
    LOG("lang: live switch begin -> %d", idx);
    if (idx == 1) {
        InterlockedExchange(&g_language, 1);
        LangApplyStartup();
        if (!g_langTextReady) {
            LOG("lang: live switch failed (text backend)");
            InterlockedExchange(&g_language, 0);
            return 0;
        }
    } else {
        InterlockedExchange(&g_language, 0);
        if (!LangRestoreZhBytePatches()) {
            InterlockedExchange(&g_language, 1);
            LangApplyStartup();
            return 0;
        }
        g_langTextReady = 0;
    }
    if (!SelectorArt::Refresh()) {
        InterlockedExchange(&g_language, 1 - idx);
        if (idx) {
            LangRestoreZhBytePatches();
            g_langTextReady = 0;
        } else LangApplyStartup();
        return 0;
    }
    LangReloadStrings();
    RefreshChallengeNames();
    ApplyModeTitles();
    LOG("language: live switch -> %s", LangIsZh() ? "zh-CN" : "en");
    InterlockedExchange(&g_forceRender, 1);
    return 1;
}

static const wchar_t* LangTextW(const wchar_t* s) {
    if (!LangIsZh() || !s) return s;
    for (int i = 0; i < kLangZhTextCount; ++i)
        if (wcscmp(s, kLangZhText[i].en) == 0) return kLangZhText[i].zh;
    return s;
}
static const char* LangWideToGbk(const wchar_t* w) {
    static char ring[16][1024];
    static int next = 0;
    if (!w) return "";
    char* b = ring[next]; next = (next + 1) & 15;
    int n = WideCharToMultiByte(936, 0, w, -1, b, 1024, NULL, NULL);
    if (n <= 0) { b[0] = 0; return b; }
    b[1023] = 0;
    return b;
}
static const char* LangTextA(const char* s) {
    if (!LangIsZh() || !s || !s[0]) return s;
    for (const unsigned char* p = (const unsigned char*)s; *p; ++p) if (*p >= 0x80) return s;
    wchar_t wb[256];
    int n = 0;
    for (; s[n] && n < 255; ++n) wb[n] = (wchar_t)(unsigned char)s[n];
    if (s[n]) return s;
    wb[n] = 0;
    const wchar_t* z = LangTextW(wb);
    if (z == wb) return s;
    return LangWideToGbk(z);
}

static double SensPos(double s);
static volatile LONG g_dlgSelf = 0;
static bool DlgAlive(void* d);
static bool WidgetInChildren(void* dlg, void* w);
static void* g_testSlider = NULL;     /* our native MOUSE slider (game Slider widget) */

static void SetSensitivity(LONG v) {
    if (v < 10) v = 10;
    if (v > 400) v = 400;
    if (v != g_sensC) {
        InterlockedExchange(&g_sensC, v);
        RegSetDword(L"MouseSensitivity", (DWORD)v);
        InterlockedExchange(&g_forceRender, 1);
        if (g_testSlider && g_dlgSelf && DlgAlive((void*)(DWORD_PTR)g_dlgSelf) &&
            WidgetInChildren((void*)(DWORD_PTR)g_dlgSelf, g_testSlider)) {
            typedef void (__thiscall *SlSetValFn)(void*, double);
            void** slvt = *(void***)g_testSlider;
            if (slvt) ((SlSetValFn)(DWORD_PTR)slvt[0x118 / 4])(g_testSlider, SensPos(v / 100.0));
        }
    }
}

// ---------------------------------------------------------------------------
//  create the game window directly at the saved client size (no 1068x600
//  flash at startup): patch the user32!CreateWindowExA IAT slot
// ---------------------------------------------------------------------------
typedef HWND (WINAPI *CreateWindowExAFn)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
static CreateWindowExAFn g_cweOrig = NULL;
static void* g_cweATramp = NULL;
static void* g_cweWTramp = NULL;
static unsigned char* g_cweAFn = NULL;
static DWORD g_savedW = 0, g_savedH = 0;

static HWND WINAPI CreateWindowExAHook(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h,
                                       HWND parent, HMENU menu, HINSTANCE inst, LPVOID param) {
    /* the class may be an ATOM (small integer) instead of a string: never read it blindly */
    bool isMain = false;
    if (cls && (DWORD_PTR)cls > 0xFFFF && !IsBadStringPtrA(cls, 64)) {
        isMain = (lstrcmpiA(cls, "MainWindow") == 0);
    }
    if (isMain && (style & WS_POPUP) == 0 &&
        g_savedW >= 320 && g_savedW <= 8000 && g_savedH >= 240 && g_savedH <= 8000) {
        RECT r = { 0, 0, (LONG)g_savedW, (LONG)g_savedH };
        if (AdjustWindowRectEx(&r, style, FALSE, ex)) {
            int nw = r.right - r.left, nh = r.bottom - r.top;
            LOG("create MainWindow %dx%d -> saved client %ux%u (%dx%d)", w, h, g_savedW, g_savedH, nw, nh);
            w = nw; h = nh;
        }
    }
    if (!g_cweATramp) return NULL;
    return ((CreateWindowExAFn)g_cweATramp)(ex, cls, title, style, x, y, w, h, parent, menu, inst, param);
}

static void InstallCreateWindowDetour(const char* name, void* hook, void** trampOut) {
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (!u32 || *trampOut) return;
    unsigned char* fn = (unsigned char*)GetProcAddress(u32, name);
    if (!fn) return;
    int len = 0;
    if (fn[0] == 0xFF && fn[1] == 0x25) len = 6;
    else if (fn[0] == 0x8B && fn[1] == 0xFF && fn[2] == 0x55 && fn[3] == 0x8B && fn[4] == 0xEC) len = 5;
    else if (fn[0] == 0x55 && fn[1] == 0x8B && fn[2] == 0xEC) len = 3;
    if (len < 5) { LOG("%s prologue unknown: %02X %02X %02X %02X %02X", name, fn[0], fn[1], fn[2], fn[3], fn[4]); return; }
    unsigned char* tramp = (unsigned char*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) return;
    memcpy(tramp, fn, len);
    tramp[len] = 0xE9;
    *(DWORD*)(tramp + len + 1) = (DWORD)((DWORD_PTR)fn + len) - (DWORD)((DWORD_PTR)tramp + len + 5);
    DWORD old = 0;
    if (!VirtualProtect(fn, 16, PAGE_EXECUTE_READWRITE, &old)) return;
    fn[0] = 0xE9;
    *(DWORD*)(fn + 1) = (DWORD)(DWORD_PTR)hook - (DWORD)((DWORD_PTR)fn + 5);
    for (int i = 5; i < len; i++) fn[i] = 0x90;
    VirtualProtect(fn, 16, old, &old);
    FlushInstructionCache(GetCurrentProcess(), fn, len);
    *trampOut = tramp;
    if (strcmp(name, "CreateWindowExA") == 0) g_cweAFn = fn;
    LOG("%s detour installed (len=%d)", name, len);
}

/* the game sets its window back to the canvas size (1068x600) when it shows
   it (MoveWindow / SetWindowPos): keep the saved size instead */
typedef BOOL (WINAPI *MoveWindowFn)(HWND, int, int, int, int, BOOL);
static MoveWindowFn g_mwTramp = NULL;
static BOOL WINAPI HookMoveWindow(HWND h, int x, int y, int w, int hh, BOOL repaint) {
    if (h && h == g_game && g_savedW >= 320 && g_savedW <= 8000 && g_savedH >= 240 && g_savedH <= 8000) {
        DWORD style = (DWORD)GetWindowLongPtrW(h, GWL_STYLE);
        if (style & WS_CAPTION) {
            RECT r = { 0, 0, (LONG)g_savedW, (LONG)g_savedH };
            if (AdjustWindowRectEx(&r, style, FALSE, (DWORD)GetWindowLongPtrW(h, GWL_EXSTYLE))) {
                int nw = r.right - r.left, nh = r.bottom - r.top;
                if (w != nw || hh != nh) LOG("MoveWindow main %dx%d -> saved %dx%d", w, hh, nw, nh);
                w = nw; hh = nh;
            }
        }
    }
    if (!g_mwTramp) return FALSE;
    return g_mwTramp(h, x, y, w, hh, repaint);
}
typedef BOOL (WINAPI *SetWindowPosFn)(HWND, HWND, int, int, int, int, UINT);
static SetWindowPosFn g_swpTramp = NULL;
static BOOL WINAPI HookSetWindowPos(HWND h, HWND after, int x, int y, int cx, int cy, UINT flags) {
    if (InterlockedCompareExchange(&g_ownResize, 0, 0)) {
        if (!g_swpTramp) return FALSE;
        return g_swpTramp(h, after, x, y, cx, cy, flags);
    }
    if (h && h == g_game && !(flags & SWP_NOSIZE) &&
        g_savedW >= 320 && g_savedW <= 8000 && g_savedH >= 240 && g_savedH <= 8000) {
        DWORD style = (DWORD)GetWindowLongPtrW(h, GWL_STYLE);
        if (style & WS_CAPTION) {
            RECT r = { 0, 0, (LONG)g_savedW, (LONG)g_savedH };
            if (AdjustWindowRectEx(&r, style, FALSE, (DWORD)GetWindowLongPtrW(h, GWL_EXSTYLE))) {
                cx = r.right - r.left; cy = r.bottom - r.top;
            }
        }
    }
    if (!g_swpTramp) return FALSE;
    return g_swpTramp(h, after, x, y, cx, cy, flags);
}

typedef HWND (WINAPI *CreateWindowExWFn)(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
static CreateWindowExWFn g_cweWOrig = NULL;
static HWND WINAPI CreateWindowExWHook(DWORD ex, LPCWSTR cls, LPCWSTR title, DWORD style, int x, int y, int w, int h,
                                       HWND parent, HMENU menu, HINSTANCE inst, LPVOID param) {
    bool isMain = false;
    if (cls && (DWORD_PTR)cls > 0xFFFF && !IsBadStringPtrW(cls, 64)) {
        isMain = (lstrcmpiW(cls, L"MainWindow") == 0);
    }
    if (isMain && (style & WS_POPUP) == 0 &&
        g_savedW >= 320 && g_savedW <= 8000 && g_savedH >= 240 && g_savedH <= 8000) {
        RECT r = { 0, 0, (LONG)g_savedW, (LONG)g_savedH };
        if (AdjustWindowRectEx(&r, style, FALSE, ex)) {
            int nw = r.right - r.left, nh = r.bottom - r.top;
            LOG("create MainWindowW %dx%d -> saved client %ux%u (%dx%d)", w, h, g_savedW, g_savedH, nw, nh);
            w = nw; h = nh;
        }
    }
    if (!g_cweWTramp) return NULL;
    return ((CreateWindowExWFn)g_cweWTramp)(ex, cls, title, style, x, y, w, h, parent, menu, inst, param);
}

static void PatchCreateWindowExAIAT() {    HMODULE mod = GetModuleHandleW(NULL);
    if (!mod) return;
    unsigned char* base = (unsigned char*)mod;
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    DWORD impRva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!impRva) return;
    IMAGE_IMPORT_DESCRIPTOR* imp = (IMAGE_IMPORT_DESCRIPTOR*)(base + impRva);
    for (; imp->Name; imp++) {
        const char* dll = (const char*)(base + imp->Name);
        if (lstrcmpiA(dll, "user32.dll") != 0) continue;
        DWORD oftRva = imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk;
        IMAGE_THUNK_DATA* thunk = (IMAGE_THUNK_DATA*)(base + oftRva);
        IMAGE_THUNK_DATA* iat = (IMAGE_THUNK_DATA*)(base + imp->FirstThunk);
        for (int i = 0; thunk[i].u1.AddressOfData; i++) {
            if (thunk[i].u1.Ordinal & IMAGE_ORDINAL_FLAG) continue;
            IMAGE_IMPORT_BY_NAME* ibn = (IMAGE_IMPORT_BY_NAME*)(base + thunk[i].u1.AddressOfData);
            if (lstrcmpA((const char*)ibn->Name, "CreateWindowExA") == 0) {
                DWORD old = 0;
                if (VirtualProtect(&iat[i], sizeof(DWORD), PAGE_READWRITE, &old)) {
                    g_cweOrig = (CreateWindowExAFn)(DWORD_PTR)iat[i].u1.Function;
                    iat[i].u1.Function = (DWORD_PTR)&CreateWindowExAHook;
                    VirtualProtect(&iat[i], sizeof(DWORD), old, &old);
                    FlushInstructionCache(GetCurrentProcess(), &iat[i], sizeof(DWORD));
                    LOG("CreateWindowExA IAT hooked orig=%p", (void*)(DWORD_PTR)g_cweOrig);
                }
            }
            if (lstrcmpA((const char*)ibn->Name, "CreateWindowExW") == 0) {
                DWORD old = 0;
                if (VirtualProtect(&iat[i], sizeof(DWORD), PAGE_READWRITE, &old)) {
                    g_cweWOrig = (CreateWindowExWFn)(DWORD_PTR)iat[i].u1.Function;
                    iat[i].u1.Function = (DWORD_PTR)&CreateWindowExWHook;
                    VirtualProtect(&iat[i], sizeof(DWORD), old, &old);
                    FlushInstructionCache(GetCurrentProcess(), &iat[i], sizeof(DWORD));
                    LOG("CreateWindowExW IAT hooked orig=%p", (void*)(DWORD_PTR)g_cweWOrig);
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
//  window helpers
// ---------------------------------------------------------------------------
static BOOL CALLBACK FindGameProc(HWND h, LPARAM lp) {
    if (!IsWindowVisible(h)) return TRUE;
    wchar_t cls[64] = { 0 };
    GetClassNameW(h, cls, 64);
    if (wcscmp(cls, L"MainWindow") != 0) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId()) return TRUE;
    *(HWND*)lp = h;
    return FALSE;
}
static HWND FindGameWindow() {
    HWND found = NULL;
    EnumWindows(FindGameProc, (LPARAM)&found);
    return found;
}
/* like FindGameWindow but also finds the window while it is still hidden
   (the game creates it before loading bass.dll and shows it later) */
static BOOL CALLBACK FindGameProcAny(HWND h, LPARAM lp) {
    wchar_t cls[64] = { 0 };
    GetClassNameW(h, cls, 64);
    if (wcscmp(cls, L"MainWindow") != 0) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId()) return TRUE;
    *(HWND*)lp = h;
    return FALSE;
}
static HWND FindGameWindowAny() {
    HWND found = NULL;
    EnumWindows(FindGameProcAny, (LPARAM)&found);
    return found;
}

static void ClientOrigin(HWND h, POINT* o) {
    RECT cr;
    o->x = 0; o->y = 0;
    if (GetClientRect(h, &cr)) ClientToScreen(h, o);
}

static int ViewCanvasW();
static void CanvasBox(HWND h, RECT* out);
static void CanvasOrigin(POINT* o);

static void GetScales(double* sx, double* sy) {
    RECT cr;
    *sx = *sy = 1.0;
    if (!g_game || !GetClientRect(g_game, &cr) || cr.right <= 0 || cr.bottom <= 0) return;
    int visW = ViewCanvasW();
    int visH = (int)g_canvasH;
    if (visW <= 0) visW = (int)g_canvasW;
    if (visH <= 0) visH = 600;
    if (g_stretch || (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION)) {
        /* windowed / STRETCH: the visible canvas is stretched over the whole client */
        *sx = (double)cr.right / visW;
        *sy = (double)cr.bottom / visH;
    } else {
        /* fullscreen: letterboxed, uniform scale */
        double a = (double)cr.right / visW;
        double b = (double)cr.bottom / visH;
        double s = a < b ? a : b;
        *sx = s;
        *sy = s;
    }
}
static bool DialogScreenRect(RECT* out, double* scale) {
    if (!g_game || !IsWindow(g_game)) return false;
    RECT cr;
    if (!GetClientRect(g_game, &cr) || cr.bottom <= 0) return false;
    double sx, sy;
    GetScales(&sx, &sy);
    POINT tl;
    CanvasOrigin(&tl);
    out->left = tl.x + (LONG)((g_dlgX + kViewX0) * sx);
    out->top = tl.y + (LONG)((g_dlgY + kViewY0) * sy);
    out->right = tl.x + (LONG)((g_dlgX + kViewX1) * sx);
    out->bottom = tl.y + (LONG)((g_dlgY + ViewBottom()) * sy);
    *scale = sx;
    return true;
}

// ---------------------------------------------------------------------------
//  surface coverage probe (detects a dialog drawn on top of ours)
// ---------------------------------------------------------------------------
static DWORD g_probeBase = 0;
static volatile LONG g_probeOk = 0;
static volatile LONG g_probeArm = 0;
static volatile LONG g_probeArmTick = 0;
static volatile LONG g_closing = 0;          // latched before shutdown work, never rearmed by a timer
static void* g_boxWidget = NULL;      /* native widget drawing the sensitivity number box */
static void* g_boxVt = NULL;          /* our copied vtable (Slider table + own Draw) */
static void* g_sliderVt = NULL;       /* copied Slider vtable with a no-op deleting dtor */
static void* g_comboWidgets[4] = { NULL, NULL, NULL, NULL }; /* ratio / pixel / layout / language dropdown boxes */
static void* g_comboVt = NULL;        /* copied Slider vtable with our ComboDraw */
static void* g_lawnApp = NULL;        /* LawnApp* (from global 0x6a73d4) */
static void* g_board = NULL;          /* current Board* (found via app scan) */
static int g_moonMode = 0;            /* 0=none,1=ME,2=MGE,3=AQE,4=ZGE,5=D6E,6=N6E,7=R6E,8=M6E,9=FLE,10=PRE (set by the StartChallenge stub) */
static volatile LONG g_roofRowFixPending = 0;  /* WM_APP+0x58 request posted to the game thread */
static int g_noTitleHook = 0;         /* PVZ_NO_TITLE=1 diagnostic */

// ---------------------------------------------------------------------------
//  LeafVZ 6-x Adventure (adv6x)
// ---------------------------------------------------------------------------
extern "C" volatile int g_adv6xActive = 0;
extern "C" volatile int g_adv6xMenuOpen = 0;
extern "C" unsigned char* g_adv6xPoolPtr = NULL;
extern "C" {
    void Adv6xAdventureClickC(void* selector);
    void Adv6xDavesSeedsC(void* seedChooser);
    void Adv6xPrepareCutSceneC(void* cutScene);
    void Adv6xAlmanacMouseUpC(void* self, int x, int y, int clickCount);
    void Adv6xOnShowGameSelectorC(void);
    void Adv6xCallClickedAdventure(void* selector);
    void Adv6xCallButtonDepress(void* listener, int id);
    int  Adv6xEarnedGoldTrophy(void* app);
    int  Adv6xKillAlmanacDialog(void* app);
    void Adv6xCallNativeDavesSeeds(void* seedChooser);
    void Adv6xCallDoContinueDialog(void* app);
    int  Adv6xCallKillDialog(void* app, int dialogId);
    void Adv6xAutoContinueC(void);
    int  Adv6xCallLawnMessageBox(void* app, int dialogId, const char* header,
                                const char* lines, const char* button1,
                                const char* button2, int buttonMode);
    void Adv6xAdventureClickStub(void);
    void Adv6xStartIntroStub(void);
    void Adv6xDavesSeedsStub(void);
    void Adv6xCanSpawnStub(void);
    void Adv6xShowGameSelectorStub(void);
    void Adv6xAlmanacMouseUpStub(void);
    void Adv6xSaveDetailsSkip(void);
    void Adv6xSuppressContinueStub(void);
    int  Adv6xAqeSpawnNoPool(void);
    void Adv6xAqeSpawnPoolSwitch(void);
    int  Adv6xFogLeftColumnForced(void);
    void Adv6xFogLeftColumnSwitch(void);
    void Adv6xRotateLevelMap(void);
    void Adv6xPreNewGameSwitch(void);
    void EsSurvivalFlagsSwitch(void);
}
static void Adv6xInstallHooks();
static int g_adv6xMap = 0;
static int g_adv6xNormalLevel = 0;
static int g_adv6xPrevMoon = 0;
static int g_adv6xCards[3] = { -1, -1, -1 };
static unsigned char g_adv6xPool[64];
static int g_adv6xMenuAction = 0;
static void* g_adv6xMenuSelector = NULL;
static int g_adv6xOpening = 0;
static int g_adv6xSaveSkipPatched = 0;
static unsigned char g_adv6xSaveDetailsOrig[5];
static char g_adv6xSaveFmt[] = "userdata\\adv6x\\game%d_6x.dat";

static DWORD g_lastMoonDraw = 0;      /* tick of the last forced night-roof background draw */
static const char* g_origSeq15Name = NULL;   /* original name pointer of def record 14 (seq15) */
static const char* g_origSeq12Name = NULL;   /* original name pointer of def record 11 (seq12) */
static const char* g_origSeq11Name = NULL;   /* original name pointer of def record 10 (seq11) */
static const char* g_origSeq13Name = NULL;   /* original name pointer of def record 12 (seq13, Pool Endless; also the D6E/N6E/FLE base) */
static void* g_labelFont = NULL;      /* font used for the challenge tile labels (big or small per tile) */
static void* g_bigLabelFont = NULL;   /* FONT_BRIANNETOD12 (original label font) */
static void* g_smallLabelFont = NULL; /* FONT_TINYBOLD (used only for the long MGE title) */
static void* g_barWidget = NULL;      /* native scrollbar widget */
static void* g_barVt = NULL;          /* copied Slider vtable with our BarDraw */
static void* g_labelWidgets[7] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL };   /* MOUSE / RATIO / PIXEL / LAYOUT / CURSOR / LANGUAGE / DEBUG SETTINGS labels */
static void* g_patchWidget = NULL;    /* widget drawing the top strip mask while scrolled */
static void* g_listWidget = NULL;     /* widget drawing the open dropdown list (always last = topmost) */
static void* g_labelVt = NULL, *g_patchVt = NULL, *g_listVt = NULL;

/* Our cloned widgets share the game images with the widget they were copied
   from; letting the game destroy them corrupts the heap (double free / list
   corruption).  A no-op scalar deleting destructor leaks them instead. */
static void* __thiscall DtorStub(void* self, int flags) { (void)flags; return self; }

// ---------------------------------------------------------------------------
//  TEC PAUSE - embedded "advanced pause" (Space = freeze, Ctrl = 0.25x slow)
//  PvZ main loop 0x452650 reads two globals:
//    0x6A9EAA  slow flag (update only 1 frame in 4)
//    0x6A9EAB  pause branch (original: 0x14 = run 20 updates, i.e. fast-forward)
//  The standalone tool rewrote 0x4526D2 `mov eax,0x14` to `mov eax,0` so the same
//  branch now runs 0 updates (= freeze).  We patch the same immediate once and
//  toggle the two flag bytes from our own window-proc hook.  No external exe.
// ---------------------------------------------------------------------------
static void TecPatchBlob(int on) {
    unsigned char* op = (unsigned char*)0x4526D2;       /* ought to be  B8 14 00 00 00 */
    if (op[0] != 0xB8 || op[2] != 0 || op[3] != 0 || op[4] != 0) {
        LOG("SUPERIOR PAUSE: unexpected code at 0x4526D2 (%02X %02X %02X %02X %02X)", op[0], op[1], op[2], op[3], op[4]);
        return;
    }
    unsigned char* imm = op + 1;
    DWORD old;
    if (VirtualProtect(imm, 1, PAGE_EXECUTE_READWRITE, &old)) {
        unsigned char want = on ? 0x00 : 0x14;
        if (*imm != want) { *imm = want; LOG("SUPERIOR PAUSE: 0x4526D3 = %02X", want); }
        VirtualProtect(imm, 1, old, &old);
        FlushInstructionCache(GetCurrentProcess(), imm, 1);
    }
}
static void ToggleTecPauseOption(void) {
    LONG nv = g_tecPause ? 0 : 1;
    InterlockedExchange(&g_tecPause, nv);
    RegSetDword(L"TecPause", (DWORD)nv);
    TecPatchBlob((int)nv);
    if (!nv) {                                          /* off: also give the normal speed back */
        *(unsigned char*)0x6A9EAA = 0;
        *(unsigned char*)0x6A9EAB = 0;
    }
    InterlockedExchange(&g_forceRender, 1);
    LOG("SUPERIOR PAUSE: option %s (slow=%d pause=%d)", nv ? "ON" : "OFF",
        (int)*(unsigned char*)0x6A9EAA, (int)*(unsigned char*)0x6A9EAB);
}
static void TecHotkeyToggle(int which) {               /* 0 = space, 1 = ctrl */
    void* app = *(void**)0x6A9EC0;                     /* gLawnApp */
    if (!app || IsBadReadPtr(app, 0x800)) return;
    if (!*(void**)((char*)app + 0x768)) return;        /* only while a level (Board) is active */
    unsigned char* f = (unsigned char*)(which ? 0x6A9EAA : 0x6A9EAB);
    *f ^= 1;
    LOG("SUPERIOR PAUSE: %s -> %d", which ? "slow(ctrl)" : "pause(space)", (int)*f);
}

static bool SampleFace(DWORD* out) {
    if (!g_game || !IsWindow(g_game)) return false;
    RECT cr; POINT tl;
    if (!GetClientRect(g_game, &cr) || cr.bottom <= 0) return false;
    CanvasOrigin(&tl);
    double sx, sy;
    GetScales(&sx, &sy);
    int x = tl.x + (int)((g_dlgX + 410) * sx);
    int y = tl.y + (int)((g_dlgY + 300) * sy);
    HDC dc = GetDC(NULL);
    if (!dc) return false;
    COLORREF c = GetPixel(dc, x, y);
    ReleaseDC(NULL, dc);
    if (c == CLR_INVALID) return false;
    *out = (DWORD)c;
    return true;
}
static bool FaceCovered() {
    if (!InterlockedCompareExchange(&g_probeOk, 0, 0)) return false;
    DWORD c;
    if (!SampleFace(&c)) return false;
    int dr = abs((int)((c & 0xFF) - (g_probeBase & 0xFF)));
    int dg = abs((int)(((c >> 8) & 0xFF) - ((g_probeBase >> 8) & 0xFF)));
    int db = abs((int)(((c >> 16) & 0xFF) - ((g_probeBase >> 16) & 0xFF)));
    return (dr + dg + db) > 24;
}

// ---------------------------------------------------------------------------
//  layout: push the game's widgets + labels with the scroll offset
// ---------------------------------------------------------------------------
/* the dialog object is gone (destroyed) once its vtable is no longer the
   NewOptionsDialog one or its child list was torn down; never touch it then */
static bool WidgetInChildren(void* dlg, void* w);
/* Resize only when the widget and its parent container are still intact:
   Widget::Resize marks the parent dirty (slot 19 -> 18) and that walks the
   parent child list -- null after destruction (crash 0x537C52) */
static void SafeResize(void* w, int x, int y, int ww, int hh) {
    if (!w || IsBadReadPtr(w, 0x40)) return;
    DWORD vt = *(DWORD*)w;
    /* our cloned widgets use vtable copies in our own heap memory, not the
       game image range -- accept those explicitly */
    bool okVt = (vt >= 0x650000UL && vt <= 0x690000UL) ||
                vt == (DWORD)(DWORD_PTR)g_sliderVt || vt == (DWORD)(DWORD_PTR)g_boxVt ||
                vt == (DWORD)(DWORD_PTR)g_comboVt;
    if (!okVt) return;
    void* parent = *(void**)((char*)w + 0x14);
    if (parent) {
        if (IsBadReadPtr(parent, 0x40)) return;
        if (!*(void**)((char*)parent + 8)) return;
    }
    CallWidgetResize(w, x, y, ww, hh);
}

static bool DlgAlive(void* d) {
    if (!d || IsBadReadPtr(d, 0x24)) return false;
    if (*(DWORD*)d != 0x6686B8UL) return false;
    if (((DWORD_PTR*)d)[2] == 0) return false;
    return true;
}
static bool WidgetLike(void* w, DWORD vt) {
    if (!w || IsBadReadPtr(w, 0x40)) return false;
    return *(DWORD*)w == vt;
}

/* true when a dialog-local point hits one of the scrollable row widgets but lies
   OUTSIDE the scroll viewport: such rows are scrolled out (hidden by the top
   mask / clipped) and must not react to clicks either */
static bool HitScrollWidget(int lx, int ly) {
    if (ly >= kViewY0 && ly <= ViewBottom() && lx >= kViewX0 && lx <= kViewX1) return false;
    void* self = (void*)(DWORD_PTR)g_dlgSelf;
    if (!self || !DlgAlive(self)) return false;
    static const int offs[4] = { kOffMusic, kOffSfx, kOffHw, kOffFull };
    for (int i = 0; i < 4; i++) {
        void* w = *(void**)((char*)self + offs[i]);
        if (!w || IsBadReadPtr(w, 0x40)) continue;
        LONG x = *(LONG*)((char*)w + 0x30), y = *(LONG*)((char*)w + 0x34);
        LONG ww = *(LONG*)((char*)w + 0x38), hh = *(LONG*)((char*)w + 0x3C);
        if (lx >= x && lx < x + ww && ly >= y && ly < y + hh) return true;
    }
    void* ws[6] = { g_testSlider, g_boxWidget, g_comboWidgets[0], g_comboWidgets[1], g_comboWidgets[2], g_comboWidgets[3] };
    for (int i = 0; i < 6; i++) {
        void* w = ws[i];
        // A completely hidden combo must not eat a click on Main Menu.
        if (!w || IsBadReadPtr(w, 0x55) || !*((BYTE*)w + 0x54)) continue;
        LONG x = *(LONG*)((char*)w + 0x30), y = *(LONG*)((char*)w + 0x34);
        LONG ww = *(LONG*)((char*)w + 0x38), hh = *(LONG*)((char*)w + 0x3C);
        if (lx >= x && lx < x + ww && ly >= y && ly < y + hh) return true;
    }
    return false;
}

// The dialog can be resized before its child widgets have been added.
// Apply the same visibility and hit boxes on first draw as on scroll.
static void LayoutOptionCombos(void* self) {
    static const int rows[] = { kRowRatio, kRowPixel, kRowLayout, kRowLanguage };
    for (int k=0; k<4; ++k) {
        BYTE* w = (BYTE*)g_comboWidgets[k];
        if (!w || !WidgetInChildren(self,w)) continue;
        int y = rows[k] + (int)g_dy - (int)g_scroll + 4;
        bool visible = y + kComboH > kViewY0 && y < ViewBottom();
        *(LONG*)(w + 0x34) = visible ? y : -kComboH-1;
        w[0x54] = visible;
        w[0x55] = 0;  // UiDown handles dropdown input within the viewport.
    }
}

static void ApplyGameLayout(void* self) {
    if (!self) return;
    if (!DlgAlive(self)) return;
    bool sel = (*(unsigned char*)((char*)self + kOffSelector)) != 0;
    int ctx[4] = { sel ? 5 : 0, sel ? 10 : 0, sel ? 15 : 0, sel ? 20 : 0 };
    int scroll = g_scroll;
    int off[4] = { kOffMusic, kOffSfx, kOffHw, kOffFull };
    int sizeX[4] = { 199, 199, 283, 284 };
    int sizeW[4] = { 135, 135, 46, 46 };
    int sizeH[4] = { 38, 38, 45, 45 };
    for (int i = 0; i < 4; i++) {
        void* w = *(void**)((char*)self + off[i]);
        DWORD want = (i < 2) ? 0x66FD84UL : 0x67026CUL;
        if (!WidgetLike(w, want)) continue;
        SafeResize(w, sizeX[i], kRowBase[i] + ctx[i] - scroll, sizeW[i], sizeH[i]);
    }
    DWORD old;
    static int once = 0;
    if (!once) { once = 1; LOG("layout applied: row0=%d scroll=%d", kRowBase[0] + ctx[0] - scroll, scroll); }
    {
        int my = kRowMouse + (int)g_dy - (int)g_scroll;
        int vis = (my + kSliderH > kViewY0 && my < ViewBottom()) ? 1 : 0;
        if (g_testSlider && WidgetInChildren(self, g_testSlider)) {
            SafeResize(g_testSlider, kSliderX, my, kSliderW, kSliderH);
            *(unsigned char*)((char*)g_testSlider + 0x54) = vis;
        }
        if (g_boxWidget && WidgetInChildren(self, g_boxWidget)) {
            SafeResize(g_boxWidget, kBoxX, my + 3, kBoxW, kBoxH);
            *(unsigned char*)((char*)g_boxWidget + 0x54) = vis;
        }
        LayoutOptionCombos(self);
        if (g_barWidget && WidgetInChildren(self, g_barWidget)) {
            SafeResize(g_barWidget, kBarX, kViewY0, kBarW, ViewBottom() - kViewY0);
            *(unsigned char*)((char*)g_barWidget + 0x54) = ScrollMax() > 0 ? 1 : 0;
        }
        { static const int rowBase[7] = { kRowMouse, kRowRatio, kRowPixel, kRowLayout, kRowCursor, kRowDebugSettings, kRowLanguage };
          for (int k = 0; k < 7; k++) {
              void* w = g_labelWidgets[k];
              if (!w || !WidgetInChildren(self, w)) continue;
              if (k == 5) {
                  /* the DEBUG SETTINGS entry is a real stone button drawn through
                     the native Graphics; give its (otherwise 1x1) cloned widget
                     the full button rect so DrawAll's clip is not 1x1 */
                  *(LONG*)((char*)w + 0x30) = kDebugButtonX;
                  int top = rowBase[k] + (int)g_dy - (int)g_scroll;
                  *(LONG*)((char*)w + 0x34) = top >= kViewY0 && top + kDebugButtonH <= ViewBottom()
                      ? top : -kDebugButtonH-1;
                  *((BYTE*)w + 0x55) = 0;
                  *(LONG*)((char*)w + 0x38) = kDebugButtonW;
                  *(LONG*)((char*)w + 0x3C) = kDebugButtonH;
              } else {
                  *(LONG*)((char*)w + 0x34) = rowBase[k] + (int)g_dy - (int)g_scroll + 24;
              }
          } }
    }
    for (int i = 0; i < 4; i++) {
        DWORD* p = (DWORD*)kLabelImm[i];
        if (VirtualProtect(p, 4, PAGE_EXECUTE_READWRITE, &old)) {
            *p = (DWORD)(kLabelBase[i] - scroll);
            VirtualProtect(p, 4, old, &old);
            FlushInstructionCache(GetCurrentProcess(), p, 4);
        }
    }
}

// ---------------------------------------------------------------------------
//  window size
// ---------------------------------------------------------------------------
static int FindPixelIndex(int h) {
    int best = 0;
    long bestd = 0x7FFFFFFF;
    for (int i = 0; i < kNumPixels; i++) {
        long d = labs((long)(kPixelH[i] - h));
        if (d < bestd) { bestd = d; best = i; }
    }
    return best;
}
/* window width for the given ratio and pixel height */
static int PixelWidth(int ratio, int h) {
    if (ratio < 0 || ratio >= kNumRatios) ratio = 0;
    if (ratio == 0 && h == 600) return 1068;   /* the game's own 16:9 canvas */
    return (h * kRatios[ratio].num + kRatios[ratio].den / 2) / kRatios[ratio].den;
}
/* 16:9 window width for a pixel height (what the window becomes in STRETCH mode) */
static int Width169(int h) {
    if (h == 600) return 1068;
    return (h * 16 + 4) / 9;
}
/* windowed width for the selected layout */
static int WinWidth(int ratio, int h) {
    return g_stretch ? Width169(h) : PixelWidth(ratio, h);
}
/* which WIN RATIO a window size corresponds to */
static int RatioFromSize(int w, int h) {
    if (h <= 0) return 0;
    int best = 0;
    double bd = 1e9;
    for (int i = 0; i < kNumRatios; i++) {
        double r = (double)kRatios[i].num / (double)kRatios[i].den;
        double d = fabs((double)w / (double)h - r);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
/* the part of the game canvas that is shown for the current ratio
   (16:9 = the whole canvas; 16:10 / 4:3 = only the left part, cropping the right) */
static int ViewCanvasW() {
    LONG r = g_ratio;
    if (r <= 0 || r >= kNumRatios) return (int)g_canvasW;
    int w = (int)g_canvasH * kRatios[r].num / kRatios[r].den;
    if (w <= 0 || w > (int)g_canvasW) w = (int)g_canvasW;
    return w;
}
/* where the visible canvas is drawn inside the client area (client coords):
   windowed = the whole client; fullscreen = letterboxed to the selected ratio */
static void CanvasBoxForClient(HWND h, const RECT& cr, RECT* out) {
    *out = cr;
    if (cr.right <= 0 || cr.bottom <= 0) return;
    if (g_stretch) return;                                      /* STRETCH: fill the whole client */
    if (GetWindowLongPtrW(h, GWL_STYLE) & WS_CAPTION) return;   /* windowed FIT */
    int visW = ViewCanvasW(), visH = (int)g_canvasH;
    if (visW <= 0 || visH <= 0) return;
    double s = (double)cr.right / visW;
    double sy2 = (double)cr.bottom / visH;
    if (sy2 < s) s = sy2;
    int rw = (int)(visW * s + 0.5), rh = (int)(visH * s + 0.5);
    if (rw < 1 || rh < 1) return;
    out->left = (cr.right - rw) / 2;
    out->top = (cr.bottom - rh) / 2;
    out->right = out->left + rw;
    out->bottom = out->top + rh;
}
static void CanvasBox(HWND h, RECT* out) {
    RECT cr = {};
    GetClientRect(h, &cr);
    CanvasBoxForClient(h, cr, out);
}
/* top-left corner of the visible canvas on screen */
static void CanvasOrigin(POINT* o) {
    o->x = 0; o->y = 0;
    if (!g_game || !IsWindow(g_game)) return;
    ClientOrigin(g_game, o);
    RECT box;
    CanvasBox(g_game, &box);
    o->x += box.left;
    o->y += box.top;
}
static const wchar_t* PixelLabel(int ratio, int h) {
    static wchar_t bufs[5][24];
    int slot = 0;
    for (int i = 0; i < kNumPixels; i++) if (kPixelH[i] == h) { slot = i; break; }
    swprintf(bufs[slot], 24, L"%d x %d", WinWidth(ratio, h), h);
    return bufs[slot];
}

static void ApplyWindowSize(int cw, int ch) {
    if (!g_game || !IsWindow(g_game)) return;
    RECT wr, cr;
    GetWindowRect(g_game, &wr);
    GetClientRect(g_game, &cr);
    int bw = (wr.right - wr.left) - cr.right;
    int bh = (wr.bottom - wr.top) - cr.bottom;
    int x = wr.left, y = wr.top;
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int ww = cw + bw, wh = ch + bh;
    if (x + ww > wa.right) x = wa.right - ww;
    if (y + wh > wa.bottom) y = wa.bottom - wh;
    if (x < wa.left) x = wa.left;
    if (y < wa.top) y = wa.top;
    InterlockedExchange(&g_ownResize, 1);
    SetWindowPos(g_game, NULL, x, y, ww, wh, SWP_NOZORDER | SWP_NOACTIVATE);
    InterlockedExchange(&g_ownResize, 0);
}

static void SaveWindowSize(int w, int h) {
    RegSetDword(L"WindowW", (DWORD)w);
    RegSetDword(L"WindowH", (DWORD)h);
    RegSetDword(L"WindowRatio", (DWORD)g_ratio);
    RegSetDword(L"Layout", (DWORD)g_stretch);
    g_savedW = (DWORD)w;
    g_savedH = (DWORD)h;
}

/* the user picked a WIN RATIO: keep the pixel height, recompute the width */
static void ApplyRatioChoice(int idx) {
    if (idx < 0 || idx >= kNumRatios) return;
    if (idx == (int)g_ratio) { InterlockedExchange(&g_forceRender, 1); return; }
    InterlockedExchange(&g_ratio, idx);
    int h = kPixelH[(g_sel >= 0 && g_sel < kNumPixels) ? g_sel : 3];
    int w = WinWidth(idx, h);
    bool windowed = g_game && (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION) != 0;
    if (windowed) ApplyWindowSize(w, h);   /* fullscreen: keep the screen-sized window, letterbox instead */
    SaveWindowSize(w, h);
    InterlockedExchange(&g_forceRender, 1);
    LOG("ratio -> %d (%d x %d) windowed=%d", idx, w, h, windowed ? 1 : 0);
}

/* the user picked a LAYOUT: FIT = keep the ratio (letterbox), STRETCH = fill the window/screen */
static void ApplyLayoutChoice(int idx) {
    if (idx < 0 || idx > 1) return;
    InterlockedExchange(&g_stretch, idx);
    bool windowed = g_game && (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION) != 0;
    int h = kPixelH[(g_sel >= 0 && g_sel < kNumPixels) ? g_sel : 3];
    int w = WinWidth((int)g_ratio, h);
    if (windowed) ApplyWindowSize(w, h);
    SaveWindowSize(w, h);
    InterlockedExchange(&g_forceRender, 1);
    LOG("layout -> %s (%d x %d)", idx ? "STRETCH" : "FIT", w, h);
}

/* the user picked a PIXEL height: width follows the current ratio */
static void ApplyPixelChoice(int idx) {
    if (idx < 0 || idx >= kNumPixels) return;
    InterlockedExchange(&g_sel, idx);
    int h = kPixelH[idx];
    int w = WinWidth((int)g_ratio, h);
    ApplyWindowSize(w, h);
    SaveWindowSize(w, h);
    InterlockedExchange(&g_forceRender, 1);
    LOG("pixel -> %d x %d (ratio %d)", w, h, (int)g_ratio);
}

/* the user picked LANGUAGE: persist and switch the text engine + string table
   in place, without restarting the process. */
static void RefreshOptionsLanguage();
static void ApplyLanguageChoice(int idx) {
    if (idx < 0 || idx > 1) return;
    int changed = (idx != (int)g_language);

    if (changed) {
        if (!LangSwitchRuntime(idx)) {
            LOG("language: live switch failed, registry unchanged");
            MessageBoxW(g_game, L"Language switch failed on this executable.",
                        L"LeafVZ", MB_OK | MB_ICONERROR);
            return;
        }
        RefreshOptionsLanguage();
        RegSetDword(L"LeafVZLanguage", (DWORD)idx);
        LOG("language -> %d (live)", idx);
    }
    InterlockedExchange(&g_forceRender, 1);
}

// ---------------------------------------------------------------------------
//  DirectDraw present hook (stretch the 1068x600 backbuffer to the client)
// ---------------------------------------------------------------------------
typedef HRESULT (STDMETHODCALLTYPE *BltFn)(void*, LPRECT, void*, LPRECT, DWORD, LPDDBLTFX);
static BltFn g_bltOrig = NULL;
static void* g_presentSrc = NULL;
static volatile LONG g_bltHooked = 0;

static void DrawContent(Graphics& g, int scroll, bool windowed, int listOpen, int sel);   /* fwd */
static void DrawList(Graphics& g, int listOpen, int sel, int scroll);                     /* fwd */

typedef HRESULT (STDMETHODCALLTYPE *SurfGetDCFn)(void*, HDC*);
typedef HRESULT (STDMETHODCALLTYPE *SurfReleaseDCFn)(void*, HDC);

/* Paint our rows into the game's own backbuffer just before it is presented, so
   they become part of the game window's pixels.  OBS "Window Capture" (BitBlt or
   Windows Graphics Capture) only sees the game window; our rows used to live in a
   separate topmost layered window, which no window capture includes (a display
   capture would).  The layered window stays for mouse input and for the screen. */
static void CompositeIntoBackbuffer(void* surf) {
    if (!surf || !g_overlay || g_noOverlay) return;
    if (!InterlockedCompareExchange(&g_uiVisible, 0, 0)) return;
    if (!g_lastDrawTick || (GetTickCount() - (DWORD)g_lastDrawTick) >= 150) return;
    void** vt = *(void***)surf;
    if (!vt) return;
    HDC hdc = NULL;
    HRESULT hr = ((SurfGetDCFn)vt[17])(surf, &hdc);        /* IDirectDrawSurface::GetDC */
    if (FAILED(hr) || !hdc) return;
    {
        Graphics g(hdc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        Matrix m(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
        g.SetTransform(&m);
        bool windowed = (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION) != 0;
        DrawContent(g, g_scroll, windowed, (int)g_listOpen, g_sel);
    }
    ((SurfReleaseDCFn)vt[26])(surf, hdc);                  /* ReleaseDC */
}

/* ===================== Endless free-save manager state ===================== */
static volatile LONG g_esOpen = 0;       /* 1 = manager UI showing */
static volatile LONG g_esFreeOn = 0;     /* 1 = challenge save-file name redirected to g_esPath */
/* Board::SurvivalSaveScore() updates mPlayerInfo->mChallengeRecords[GetCurrentChallengeIndex()]
   from GetSurvivalFlagsCompleted().  Manager free saves reuse seq 13, so without this
   guard creating/loading/exiting a free save overwrites the direct PE challenge record. */
extern "C" int EsFreeSaveRecordGuardActive(void) {
    if (!g_esFreeOn) return 0;
    LOG("freesave: blocked SurvivalSaveScore direct-PE record update during free save");
    return 1;
}
static char g_esPath[300] = {0};         /* "userdata\endless\<name>.dat" (relative, same as game's own) */
static int  g_esState = 0;               /* 1 list, 2 new name, 3 flags, 4 sun, 5 rename, 6 delete confirm */
static int  g_esSel = -1, g_esScroll = 0;
static char g_esNames[64][64];
static DWORD g_esAttr[64];
static int  g_esCount = 0;
static char g_esInput[64] = {0};
static int  g_esInLen = 0;
static char g_esFileName[64] = {0};
static char g_esMsg[128] = {0};
static DWORD g_esMsgTick = 0;
static int  g_esNewFlags = -1, g_esNewSun = -1;
/* 5077-style Create A New Save form state */
static char g_esNameField[64] = {0}, g_esFlagsField[16] = {0}, g_esSunField[16] = {0};
static int  g_esFocus = 0;          /* 0 none, 1 name, 2 flags, 3 sun */
static int  g_esBgChoice = 0;       /* 0..9 public backgrounds, 10 Day-6Rows, 11 Night-6Rows, 12 Roof-6Rows, 13 Moon-6Rows, 14 Flood, 15 Pool-Reversed, 16 Mush Garden-6Rows */
static volatile LONG g_esCreateBgActive = 0;  /* 1 while a manager-created board is initializing */
static void* g_sbBgExtraImages[7] = { 0, 0, 0, 0, 0, 0, 0 }; /* IMAGE_BACKGROUND7/8 (D6E/N6E) + R6E + M6E + FLE + PRE + MG6E backgrounds */
static char g_sbBgName7[] = "IMAGE_BACKGROUND7";
static char g_sbBgName8[] = "IMAGE_BACKGROUND8";
static char g_r6eBgName[] = "IMAGE_R6E_BACKGROUND";
static char g_m6eBgName[] = "IMAGE_M6E_BACKGROUND";
static char g_fleBgName[] = "IMAGE_FLE_BACKGROUND";
static char g_preBgName[] = "IMAGE_PRE_BACKGROUND";
static char g_mg6eBgName[] = "IMAGE_MG6E_BACKGROUND";
/* The 5077 resource manifest registers IMAGE_BACKGROUND7/8 and the R6E/M6E manifest
   extensions register IMAGE_R6E_BACKGROUND / IMAGE_M6E_BACKGROUND; the game's
   `main_el.pak` ships images/background7.jpg, background8.jpg, R6E_background.png and
   M6E_background.jpg.  The R6E image is used only by the separate R6E mode (background 4),
   the M6E image only by M6E (mode 8, background 5); stock IMAGE_BACKGROUND5/6 and RE/ME
   keep their original artwork. */
static int  g_esMowers = 1, g_esRake = 1, g_esGold = 0, g_esUnlim = 0;
static int  g_esInitGrave = 1, g_esFogable = 1;   /* 5077 Create-page checkboxes */
static int  g_esMode = 0;           /* Use Mode I / II / EndlessSet */
static unsigned char g_esZomb[33] = {0};
static int  g_esZombSel = 0;        /* any zombie checkbox set at create time */
static int  g_esCurMx = -1, g_esCurMy = -1;
static void EsDismiss();
static int  g_esPendFlags = -1, g_esPendSun = -1;
static void* g_esApp = NULL;
static void* g_esScreen = NULL;
static void* g_sbScreen = NULL;
static void* g_sbGraphics = NULL;    /* Graphics* passed to Screen::Draw */
extern "C" void SbDrawC(void* self, void* g);
extern "C" void* g_sbDrawCaller;
extern "C" void* g_sbUpdateCaller;
static void* g_sbOldFocus = NULL;
static void* g_sbRestoreFocus = NULL;
static int g_sbChallengeArg = 0;     /* ChallengeScreen constructor's 3rd arg (page/mode) */
static DWORD g_esPressTick = 0;
static int g_esPressX = -1, g_esPressY = -1;          /* the ChallengeScreen we were opened from */
static volatile LONG g_esStartReq = 0;
static int  g_esStartNew = 0;
static volatile LONG g_esKeepFree = 0;   /* ModeNote must not clear g_esFreeOn for our own start */
static volatile LONG g_esLoadProbe = 0;  /* manager load in progress: do not run stock-RE row cleanup before R6E detection */
static volatile LONG g_sbClosePending = 0;  /* Close button deferred to WM_APP+0x55 */
static volatile LONG g_sbStartDelayed = 0;  /* manager closed; start after a frame */
static int g_sbDelayedStartNew = 0;
static void EsDraw(HDC hdc);
static void EsStartChallengeNow(int isNew);
static void EsApplyToBoard(void* b);
extern "C" int ModeNote(void* screen, int seq);
/* runtime game targets for the 5077 board-option hooks/steps (set at manager open,
   to keep game VAs out of the DLL's static relocation data) */
extern "C" {
    void* g_sbFn41C040 = NULL;   /* grave init helper */
    void* g_sbJmp40A7F6 = NULL;  /* continue after grave init */
    void* g_sbJmp40AA87 = NULL;  /* skip grave init */
    void* g_sbFn425840 = NULL;   /* challenge/level init after setting flags */
    void* g_sbJmp40ABEF = NULL;  /* board finish init after zombie states */
    void* g_sbJmp41A630 = NULL;  /* continue fog-level logic */
}

// 1051 reads CurUser at 451AB5. Its shutdown-only registry write can be
// skipped when closing the window. Mirror a committed selection immediately.
static void RememberPlayer() {
    auto app = *(BYTE**)0x6a9ec0;
    if (!app) return;
    auto profile = *(BYTE**)(app + 0x82c);
    if (!profile) return;
    const auto& name = *(const SelectorArt::PathString*)profile;
    if (!name.size || name.size > 63 || name.size > name.capacity) return;
    const char* bytes = name.data();
    if (!bytes || bytes[name.size] || memchr(bytes, 0, name.size)) return;
    static char saved[64];
    if (!strcmp(saved, bytes)) return;
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegPath, 0, nullptr, 0,
                        KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    LONG status = RegSetValueExA(key, "CurUser", 0, REG_SZ, (const BYTE*)bytes, name.size+1);
    RegCloseKey(key);
    if (status == ERROR_SUCCESS) {
        memcpy(saved, bytes, name.size+1);
        LOG("profile: CurUser synchronized id=%lu", *(DWORD*)(profile+0x20));
    }
}
#ifdef LEAFVZ_QA
#include "qa_live.h"
#endif

// Roof, Moon and Mushroom Garden share their backgrounds with five-row maps.
static bool HasSixNormalRows(const int* rows) {
    return rows && rows[0] == 1 && rows[1] == 1 && rows[2] == 1 &&
           rows[3] == 1 && rows[4] == 1 && rows[5] == 1;
}

// Flood, Pool and Pool-Reversed all use background 2.
static bool HasFloodRows(const int* rows) {
    return rows && rows[0] == 2 && rows[1] == 2 && rows[2] == 2 &&
           rows[3] == 2 && rows[4] == 2 && rows[5] == 1;
}

static bool HasReversedPoolRows(const int* rows) {
    return rows && rows[0] == 2 && rows[1] == 2 && rows[2] == 1 &&
           rows[3] == 1 && rows[4] == 2 && rows[5] == 2;
}

// 1051's menu and challenge tunes use the same BASS tracker module. Keep
// the game's tune changes running silently while a menu or six-row battle stream is playing.
// The Music slider sets both GVOL_MUSIC (6) and GVOL_STREAM (5) in BASS 2.2.
namespace MenuMusic {
extern "C" {
    extern const BYTE g_menu43Track[];
    extern const DWORD g_menu43Size;
    extern const BYTE g_d6eTrack[];
    extern const DWORD g_d6eSize;
    extern const BYTE g_n6eTrack[];
    extern const DWORD g_n6eSize;
    extern const BYTE g_mg6eTrack[];
    extern const DWORD g_mg6eSize;
    extern const BYTE g_m6eTrack[];
    extern const DWORD g_m6eSize;
    extern const BYTE g_r6eTrack[];
    extern const DWORD g_r6eSize;
    extern const BYTE g_fleTrack[];
    extern const DWORD g_fleSize;
    extern const BYTE g_preTrack[];
    extern const DWORD g_preSize;
}
constexpr DWORD moduleVolume = 6, loop = 4;
struct Bass {
    HMODULE module = GetModuleHandleW(L"bass_original.dll");
    template<class T> T get(const char* name) {
        return module ? reinterpret_cast<T>(GetProcAddress(module, name)) : nullptr;
    }
    DWORD (WINAPI *config)(DWORD) = get<decltype(config)>("BASS_GetConfig");
    DWORD (WINAPI *set)(DWORD, DWORD) = get<decltype(set)>("BASS_SetConfig");
    DWORD (WINAPI *create)(BOOL, const void*, DWORD, DWORD, DWORD) = get<decltype(create)>("BASS_StreamCreateFile");
    BOOL (WINAPI *release)(DWORD) = get<decltype(release)>("BASS_StreamFree");
    BOOL (WINAPI *play)(DWORD, BOOL) = get<decltype(play)>("BASS_ChannelPlay");
    BOOL (WINAPI *pause)(DWORD) = get<decltype(pause)>("BASS_ChannelPause");
    DWORD (WINAPI *active)(DWORD) = get<decltype(active)>("BASS_ChannelIsActive");
};
static Bass& Original() {
    static Bass bass;
    return bass;
}
static DWORD stream;
struct Track {
    const char* tag;
    const char* title;
    const BYTE* data;
    const DWORD& size;
};
static const Track menu = { "menu43", "TAKEDISKRUSH", g_menu43Track, g_menu43Size };
static const Track day = { "d6e", "Canon D Encore", g_d6eTrack, g_d6eSize };
static const Track night = { "n6e", "N6E Presto", g_n6eTrack, g_n6eSize };
static const Track mushroom = { "mg6e", "Colorful Sunshine V5", g_mg6eTrack, g_mg6eSize };
static const Track moon = { "m6e", "Liquid Dusk V2", g_m6eTrack, g_m6eSize };
static const Track roof = { "r6e", "Athletes March EDM V6", g_r6eTrack, g_r6eSize };
static const Track flood = { "fle", "Running Eurobeat V3", g_fleTrack, g_fleSize };
static const Track reversedPool = { "pre", "Three Currents V2", g_preTrack, g_preSize };
static const Track *current = nullptr, *failed = nullptr;
static bool paused;
static LONG savedVolume = -1;

// Forward all BASS settings. During the override remember the latest slider
// value instead of unmuting the module for a frame when the slider moves.
extern "C" DWORD WINAPI MenuSetConfig(DWORD option, DWORD value) {
    auto set = Original().set;
    if (!set) return 0;
    if (option == moduleVolume && savedVolume >= 0) {
        savedVolume = (LONG)value;
        value = 0;
    }
    return set(option, value);
}

static void Restore(Bass& bass) {
    if (stream) bass.release(stream);
    stream = 0;
    current = nullptr;
    paused = false;
    LONG volume = savedVolume;
    savedVolume = -1;
    if (volume >= 0) bass.set(moduleVolume, (DWORD)volume);
}

// Scene 0 is the loading/title screen before Click to Start. The saved
// ratio and layout are already loaded when the first frame is presented.
// Scene 1 covers the selector and its dialogs, 7 the challenge lists.
// The Zen Garden (43) and Tree of Wisdom (50) also use an intro and a
// playable Board. Test GameMode, never the background shared by endless maps.
static bool InMenuOrGarden(int scene, int mode) {
    if (scene == 0 || scene == 1 || scene == 7) return true;
    // Help and the credits invitation reuse the award scene. Keep an
    // existing menu stream there, but never start it on a post-level award.
    if (scene == 5) return current == &menu;
    return (scene == 2 || scene == 3) && (mode == 43 || mode == 50);
}

// Called on the game thread. Navigation can temporarily remove the current
// widget or stop the original tune without ending the menu session.
static void Update(bool closing = false) {
    const bool menuEnabled = g_ratio == 2 && g_stretch && menu.size;
    if (!stream && (closing || (!menuEnabled && !day.size && !night.size && !mushroom.size && !moon.size && !roof.size && !flood.size && !reversedPool.size))) {
        failed = nullptr;
        return;
    }
    auto app = closing ? nullptr : *(BYTE**)0x6a9ec0;
    auto music = app ? *(BYTE**)(app + 0x83c) : nullptr;
    const int scene = app ? *(int*)(app + 0x7fc) : -1;
    const int mode = app ? *(int*)(app + 0x7f8) : -1;
    const bool movie = app && (*(void**)(app + 0x77c) || scene == 6);
    const Track* wanted = nullptr;
    if (music && !music[0x41]) {
        // Direct MG6E uses Night (12). R6E and M6E use Roof (15).
        // Manager saves, D6E, N6E, FLE and PRE use Pool Endless (13).
        const bool adventure6x = mode == 0 && g_adv6xActive;
        if (!movie && scene == 3 && (mode == 12 || mode == 13 || mode == 15 || adventure6x)) {
            auto board = *(BYTE**)(app + 0x768);
            const int bg = board ? *(int*)(board + 0x554c) : -1;
            if ((mode == 13 || adventure6x) && bg == 2) {
                const int* rows = (const int*)(board + 0x5d8);
                if (flood.size && HasFloodRows(rows)) wanted = &flood;
                else if (reversedPool.size && HasReversedPoolRows(rows)) wanted = &reversedPool;
            }
            if (mode == 13 && bg == 10 && day.size) wanted = &day;
            if (mode == 13 && bg == 11 && night.size) wanted = &night;
            if (bg >= 4 && bg <= 6 && HasSixNormalRows((const int*)(board + 0x5d8))) {
                if (bg == 4 && (mode == 15 || mode == 13) && roof.size) wanted = &roof;
                if (bg == 5 && (mode == 15 || mode == 13) && moon.size) wanted = &moon;
                if (bg == 6 && (mode == 12 || mode == 13) && mushroom.size) wanted = &mushroom;
            }
        } else if (menuEnabled && (movie ? current == &menu : InMenuOrGarden(scene, mode))) {
            wanted = &menu;
        }
    }
    if (failed != wanted) failed = nullptr;
    if (!stream && (!wanted || failed == wanted)) return;

    Bass& bass = Original();
    const bool pause = movie || (wanted && wanted != &menu && music[0x40]);
    if (stream) {
        // Follow native battle pauses and keep the menu position across credits.
        bool running = current == wanted && bass.active(stream);
        if (running && pause != paused) {
            running = pause ? bass.pause(stream) : bass.play(stream, FALSE);
            if (running) paused = pause;
        }
        if (running) {
#ifdef LEAFVZ_QA
            static DWORD last;
            static int lastScene = -1, lastTune = -1, lastMode = -1;
            const int tune = *(int*)(music + 8);
            if (GetTickCount() - last >= 1000 || lastScene != scene || lastTune != tune || lastMode != mode) {
                last = GetTickCount();
                lastScene = scene;
                lastTune = tune;
                lastMode = mode;
                auto pos = bass.get<ULONGLONG (WINAPI*)(DWORD)>("BASS_ChannelGetPosition");
                LOG("qa: %s stream=%lu scene=%d mode=%d tune=%d bytes=%llu module=%lu volume=%lu paused=%d",
                    current->tag, stream, scene, mode, tune, pos ? pos(stream) : 0,
                    bass.config(moduleVolume), bass.config(5), paused);
            }
#endif
            return;
        }
        const Track* previous = current;
        Restore(bass);
        LOG("%s: stopped, scene=%d mode=%d module=%lu", previous->tag, scene, mode, bass.config(moduleVolume));
        if (previous == wanted) { failed = wanted; return; }
    }
    // Do not start playback behind the saved-game Continue prompt.
    if (!wanted || pause) return;
    if (!bass.create || !bass.release || !bass.play || !bass.pause || !bass.config || !bass.set || !bass.active) {
        LOG("%s: BASS unavailable, keeping game music", wanted->tag);
        failed = wanted;
        return;
    }
    DWORD volume = bass.config(moduleVolume);
    if (volume > 100) return;
    DWORD next = bass.create(TRUE, wanted->data, 0, wanted->size, loop);
    if (next) {
        savedVolume = (LONG)volume;
        bass.set(moduleVolume, 0);
        stream = next;
        current = wanted;
        if (bass.config(moduleVolume) == 0 && bass.play(stream, FALSE)) {
            LOG("%s: started %s loop, %lu bytes scene=%d", current->tag,
                current->title, current->size, scene);
            return;
        }
        Restore(bass);
    }
    failed = wanted;
    LOG("%s: unable to start stream, keeping game music", wanted->tag);
}
}

// Window-thread only. A forced device teardown can leave a new black
// canvas even when Blt keeps succeeding. Restore live surfaces in place
// and ask the engine to repaint its widgets after the desktop settles.
namespace WakeDisplay {
constexpr UINT_PTR timer = 0x5b59;
static bool waiting;
static DWORD resumeTick;

static void Refresh(HWND h) {
    waiting = false;
    PostMessageW(h, WM_SYSCOLORCHANGE, 0, 0); // native SysColorChangedAll + MarkAllDirty
    InvalidateRect(h, nullptr, FALSE);
}

static void OnMessage(HWND h, UINT msg, WPARAM wp) {
    if (msg == WM_DESTROY || (msg == WM_POWERBROADCAST && wp == PBT_APMSUSPEND)) {
        KillTimer(h, timer);
        waiting = false;
        g_presentSrc = nullptr;
        resumeTick = 0;
        return;
    }
    if (msg == WM_POWERBROADCAST && (wp == PBT_APMRESUMEAUTOMATIC ||
        wp == PBT_APMRESUMESUSPEND || wp == PBT_APMRESUMECRITICAL)) {
        g_presentSrc = nullptr;
        resumeTick = GetTickCount();
        waiting = true;
        LOG("display: resume event=%lu", (DWORD)wp);
    } else if (!(waiting && (msg == WM_DISPLAYCHANGE || msg == WM_SIZE ||
                             (msg == WM_ACTIVATEAPP && wp)))) return;
    if (!SetTimer(h, timer, 450, nullptr)) Refresh(h);
}

static HRESULT Restore(void* surface);
static void OnTimer(HWND h) {
    KillTimer(h, timer);
    if (!waiting || IsIconic(h) || !IsWindowVisible(h)) return;
    // If presents have stopped entirely, use only the current initialized
    // DDInterface, outside a draw. 1051 keeps primary/secondary/draw at 60/64/68.
    auto app = *(BYTE**)0x6a9ec0;
    auto dd = app ? *(BYTE**)(app + 0x36c) : nullptr;
    if (dd && dd[0xcdc] && !dd[0x54] && !app[0x458]) {
        for (int offset = 0x60; offset <= 0x68; offset += 4) {
            void* surface = *(void**)(dd + offset);
            if (surface) {
                HRESULT status = Restore(surface);
                LOG("display: surface +%x status=%08lx", offset, (DWORD)status);
            }
        }
    }
    Refresh(h);
    LOG("display: full repaint after resume");
}

// Never use the old cached pointer. A restored surface needs a fresh redraw.
static HRESULT Restore(void* surface) {
    auto s = static_cast<IDirectDrawSurface*>(surface);
    HRESULT hr = s->IsLost();
    return hr == DDERR_SURFACELOST ? s->Restore() : hr;
}

static bool Recover(void* primary, void* canvas) {
    g_presentSrc = nullptr;
    HRESULT front = Restore(primary);
    HRESULT back = Restore(canvas);
    if (SUCCEEDED(front) && SUCCEEDED(back)) {
        LOG("display: restored lost surfaces");
        Refresh(g_game);
        return true;
    }
    // During desktop transition, avoid rebuilding against an unavailable
    // display. Leave persistent failures to the native error handler.
    return resumeTick && GetTickCount() - resumeTick < 2500;
}
}

// DirectDraw can scan out a color fill before the following Blt. Keep the
// previous frame visible even when FIT leaves just one row of padding.
static void ClearLetterboxBars(void* primary, const RECT& client, const RECT& image) {
    if (EqualRect(&client, &image) || IsRectEmpty(&image)) return;
    RECT bars[] = {
        {client.left, client.top, client.right, image.top},
        {client.left, image.bottom, client.right, client.bottom},
        {client.left, image.top, image.left, image.bottom},
        {image.right, image.top, client.right, image.bottom}
    };
    DDBLTFX fill = {};
    fill.dwSize = sizeof(fill);
    for (RECT& bar : bars) {
        if (!IsRectEmpty(&bar))
            g_bltOrig(primary, &bar, nullptr, nullptr, DDBLT_COLORFILL | DDBLT_WAIT, &fill);
    }
}

static HRESULT STDMETHODCALLTYPE BltHook(void* self, LPRECT dst, void* src, LPRECT srcRect, DWORD flags, LPDDBLTFX fx) {
    if (g_bltOrig && src && srcRect && g_game && IsWindow(g_game)) {
        /* the game recreates its DirectDraw surfaces when toggling fullscreen /
           windowed: identify the present by the full-canvas source rect, not by
           a cached surface pointer */
        if (srcRect->left == 0 && srcRect->top == 0 &&
            srcRect->right == g_canvasW && srcRect->bottom == g_canvasH) {
            if (g_presentSrc != src) { g_presentSrc = src; LOG("present surface -> %p", src); }
            if (!g_closing && GetCurrentThreadId() == GetWindowThreadProcessId(g_game, nullptr)) {
                RememberPlayer();
                MenuMusic::Update();
            }
#ifdef LEAFVZ_QA
            QaPresent();
#endif
            RECT cr;
            POINT tl = {};
            if (GetClientRect(g_game, &cr)) {
                // Minimized clients have no drawable pixels. Use one size
                // snapshot for the image and its margins during mode changes.
                if (IsRectEmpty(&cr)) return DD_OK;
                if (!ClientToScreen(g_game, &tl))
                    return g_bltOrig(self, dst, src, srcRect, flags, fx);
                RECT box; CanvasBoxForClient(g_game, cr, &box);
                RECT sr = *srcRect;
                int vw = ViewCanvasW();
                if (vw > 0 && vw < (int)g_canvasW) {   /* WIN RATIO: crop the right part */
                    if (InterlockedCompareExchange(&g_centerCrop, 0, 0)) {
                        int off = ((int)g_canvasW - vw) / 2;   /* PopCap logo screen: centre the slice */
                        sr.left = off; sr.right = off + vw;
                    } else {
                        sr.right = vw;
                    }
                }
                RECT d = { tl.x + box.left, tl.y + box.top, tl.x + box.right, tl.y + box.bottom };
                { static RECT last = {0,0,0,0}; if (last.left != d.left || last.top != d.top || last.right != d.right || last.bottom != d.bottom) { last = d; LOG("blt dst -> %ld,%ld %ldx%ld srcRect=%ld,%ld-%ld,%ld", d.left, d.top, d.right-d.left, d.bottom-d.top, sr.left, sr.top, sr.right, sr.bottom); } }
                OffsetRect(&cr, tl.x, tl.y);
                ClearLetterboxBars(self, cr, d);
                /* the open dropdown list goes on top of the game's own child widgets:
                   those are drawn by the widget manager AFTER the dialog's Draw, so
                   the list is painted here, right before the present */
                if (0 && g_uiVisible && g_listOpen) {
                    void** svt = *(void***)src;
                    if (svt) {
                        HDC hdc = NULL;
                        if (SUCCEEDED(((SurfGetDCFn)svt[17])(src, &hdc)) && hdc) {
                            Graphics gl(hdc);
                            gl.SetSmoothingMode(SmoothingModeAntiAlias);
                            gl.SetTextRenderingHint(TextRenderingHintAntiAlias);
                            Matrix ml(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
                            gl.SetTransform(&ml);
                            DrawList(gl, (int)g_listOpen, (int)g_sel, (int)g_scroll);
                            ((SurfReleaseDCFn)svt[26])(src, hdc);
                        }
                    }
                }
                {
                    static int bltLogged = 0;
                    if (!bltLogged) { bltLogged = 1; LOG("blt: caller=%p", __builtin_return_address(0)); }
                }
                HRESULT hr = g_bltOrig(self, &d, src, &sr, flags, fx);
                if (hr == DDERR_SURFACELOST && !g_closing &&
                    GetCurrentThreadId() == GetWindowThreadProcessId(g_game, nullptr) &&
                    WakeDisplay::Recover(self, src)) return DD_OK;
                if (FAILED(hr)) g_presentSrc = nullptr;
                return hr;
            }
        }
    }
    return g_bltOrig(self, dst, src, srcRect, flags, fx);
}

static void PatchBltVtable(void* iface) {
    if (!iface) return;
    void** vt = *(void***)iface;
    if (!vt) return;
    HMODULE dd = GetModuleHandleA("ddraw.dll");
    if (!dd) return;
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery((void*)vt[5], &mbi, sizeof(mbi)) <= 0) return;
    if (mbi.AllocationBase != dd) return;
    if (g_bltOrig != NULL && (void*)vt[5] == (void*)&BltHook) return;
    DWORD old;
    if (VirtualProtect(&vt[5], 4, PAGE_EXECUTE_READWRITE, &old)) {
        if (!g_bltOrig) g_bltOrig = (BltFn)vt[5];
        vt[5] = (void*)&BltHook;
        VirtualProtect(&vt[5], 4, old, &old);
        FlushInstructionCache(GetCurrentProcess(), &vt[5], 4);
        InterlockedExchange(&g_bltHooked, 1);
    }
}

static void TryHookDirectDraw() {
    if (g_bltOrig) return;
    HMODULE h = GetModuleHandleA("ddraw.dll");
    if (!h) return;
    typedef HRESULT (WINAPI *PFN)(LPGUID, LPDIRECTDRAW*, IUnknown*);
    PFN p = (PFN)GetProcAddress(h, "DirectDrawCreate");
    if (!p) return;
    LPDIRECTDRAW dd = NULL;
    HRESULT hr = p(NULL, &dd, NULL);
    if (FAILED(hr) || !dd) return;
    HWND w = CreateWindowExW(0, L"STATIC", L"dv", WS_POPUP, 0, 0, 1, 1, NULL, NULL, NULL, NULL);
    if (SUCCEEDED(dd->SetCooperativeLevel(w, DDSCL_NORMAL))) {
        DDSURFACEDESC d;
        ZeroMemory(&d, sizeof(d));
        d.dwSize = sizeof(d);
        d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
        d.dwWidth = 32; d.dwHeight = 32;
        d.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
        LPDIRECTDRAWSURFACE s = NULL;
        if (SUCCEEDED(dd->CreateSurface(&d, &s, NULL)) && s) {
            LPDIRECTDRAWSURFACE7 s7 = NULL;
            if (SUCCEEDED(s->QueryInterface(IID_IDirectDrawSurface7, (void**)&s7)) && s7) { PatchBltVtable(s7); s7->Release(); }
            LPDIRECTDRAWSURFACE4 s4 = NULL;
            if (SUCCEEDED(s->QueryInterface(IID_IDirectDrawSurface4, (void**)&s4)) && s4) { PatchBltVtable(s4); s4->Release(); }
            LPDIRECTDRAWSURFACE s1 = NULL;
            if (SUCCEEDED(s->QueryInterface(IID_IDirectDrawSurface, (void**)&s1)) && s1) { PatchBltVtable(s1); s1->Release(); }
            s->Release();
        }
    }
    if (w) DestroyWindow(w);
    dd->Release();
    LOG("ddraw blt hooked=%ld", g_bltHooked);
}

// ---------------------------------------------------------------------------
//  GDI+ overlay rendering
// ---------------------------------------------------------------------------
static ULONG_PTR g_gdiToken = 0;
static bool g_gdiReady = false;
// Same-frame copy of the native options header, used by the scroll widget.
// Both the capture and the restore run on the game thread, in canvas units.
static HBITMAP g_patchHbm = NULL;
static bool g_headerReady = false;

static void EnsureGdiplus() {
    if (g_gdiReady) return;
    GdiplusStartupInput in;
    if (GdiplusStartup(&g_gdiToken, &in, NULL) == Ok) g_gdiReady = true;
}

static void OptionsHeader(bool capture) {
    if (capture) g_headerReady = false;
    if (g_scroll <= 0 || (!capture && !g_headerReady)) return;
    void* surf = g_presentSrc;
    if (!surf) return;
    void** vt = *(void***)surf;
    HDC dc = nullptr;
    if (FAILED(((SurfGetDCFn)vt[17])(surf, &dc)) || !dc) return;
    if (!g_patchHbm && capture) g_patchHbm = CreateCompatibleBitmap(dc, kDlgW, kViewY0);
    HDC mem = g_patchHbm ? CreateCompatibleDC(dc) : nullptr;
    if (mem) {
        HGDIOBJ old = SelectObject(mem, g_patchHbm);
        if (old && old != HGDI_ERROR) {
            if (capture)
                g_headerReady = BitBlt(mem, 0, 0, kDlgW, kViewY0, dc, g_dlgX, g_dlgY, SRCCOPY) != FALSE;
            else
                BitBlt(dc, g_dlgX, g_dlgY, kDlgW, kViewY0, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
        }
        DeleteDC(mem);
    }
    ((SurfReleaseDCFn)vt[26])(surf, dc);
}

static void EnableRound(Graphics& g) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
}

// ---------------------------------------------------------------------------
//  game bitmap font (DwarvenTodcraft 18 / 15) from the original font atlas
// ---------------------------------------------------------------------------
static Bitmap* g_atlas18 = NULL;
static Bitmap* g_atlas15 = NULL;
static Bitmap* g_atlas24 = NULL;

static Bitmap* EnsureAtlas(Bitmap** slot, unsigned char* data) {
    if (*slot) return *slot;
    if (!data) return NULL;
    int w = *(int*)data, h = *(int*)(data + 4);
    if (w <= 0 || h <= 0 || w > 8192 || h > 512) return NULL;
    *slot = new Bitmap(w, h, w * 4, PixelFormat32bppARGB, data + 8);
    return *slot;
}

// Native FontX labels and embedded Yan Kai share the same canvas.
static int LangHasCjk(const wchar_t* s) {
    if (!s) return 0;
    for (; *s; ++s) if ((unsigned int)*s > 0x7E) return 1;
    return 0;
}
static int LangFontxCovered(unsigned int cp) {
    int lo = 0, hi = (int)(sizeof(kLangFontxCoverage) / sizeof(kLangFontxCoverage[0])) - 1;
    while (lo <= hi) {
        int mid = (lo + hi) >> 1;
        unsigned int v = kLangFontxCoverage[mid];
        if (v == cp) return 1;
        if (v < cp) lo = mid + 1; else hi = mid - 1;
    }
    return 0;
}
static int LangFontxAllCovered(const wchar_t* s) {
    if (!s) return 0;
    for (; *s; ++s) if (!LangFontxCovered((unsigned int)*s)) return 0;
    return 1;
}
#include "fontx_atlas.h"

static int LangFontxAtlasPick(float px, float* scale) {
    if (px >= 22.0f) { *scale = px / 24.0f; return 3; }
    if (px >= 16.0f) { *scale = px / 18.0f; return 6; }
    *scale = px / 15.0f; return 4;
}
static float LangFontxAtlasMeasureN(const wchar_t* s, int n, float sc) {
    if (n < 1 || n > 6 || sc <= 0.0f) return -1.0f;
    if (!LangIsZh() || !g_langTextReady || !s || !s[0] || !LangFontxAllCovered(s)) return -1.0f;
    if (!LangFontxAtlasBitmap(n)) return -1.0f;
    float w = 0.0f;
    for (const wchar_t* p = s; *p; ++p) {
        const unsigned short* r = LangFontxAtlasRec(n, *p);
        if (!r) return -1.0f;
        w += (float)r[1];
    }
    return w * sc;
}
static float LangFontxAtlasMeasure(const wchar_t* s, float px) {
    float sc; int n = LangFontxAtlasPick(px, &sc);
    return LangFontxAtlasMeasureN(s, n, sc);
}
static void FontxRasterize(Graphics& g, Bitmap* img, int n, const wchar_t* s,
                               float start, float yTop, float sc, Color color) {
    ColorMatrix cm = {
        color.GetR() / 255.0f, 0, 0, 0, 0,
        0, color.GetG() / 255.0f, 0, 0, 0,
        0, 0, color.GetB() / 255.0f, 0, 0,
        0, 0, 0, color.GetA() / 255.0f, 0,
        0, 0, 0, 0, 1
    };
    ImageAttributes ia;
    ia.SetColorMatrix(&cm);
    float pen = start;
    for (const wchar_t* p = s; *p; ++p) {
        const unsigned short* r = LangFontxAtlasRec(n, *p);
        if (!r) return;
        float gw = (float)r[1], gh = (float)r[3];
        RectF d(pen, yTop, gw * sc, gh * sc);
        g.DrawImage(img, d, (REAL)r[5], (REAL)r[7], gw, gh, UnitPixel, &ia);
        pen += gw * sc;
    }
}
#include "fontx_runs.h"
static int LangFontxAtlasDrawN(Graphics& g, const wchar_t* s, float x, float yTop, int n,
                                float sc, Color color, int shadow, int center) {
    if (!LangIsZh() || !g_langTextReady || !s || !s[0]) return 0;
    float w = LangFontxAtlasMeasureN(s, n, sc);
    if (w < 0.0f) return 0;
    Bitmap* img = LangFontxAtlasBitmap(n);
    if (!img) return 0;
    float start = center ? (x - w * 0.5f) : x;
    if (shadow) LangFontxAtlasPass(g, img, n, s, start + 1.0f, yTop + 1.0f, sc, Color(190, 12, 10, 9));
    LangFontxAtlasPass(g, img, n, s, start, yTop, sc, color);
    return 1;
}
static int LangFontxAtlasDraw(Graphics& g, const wchar_t* s, float x, float yTop, float px,
                               Color color, int shadow, int center) {
    float sc; int n = LangFontxAtlasPick(px, &sc);
    return LangFontxAtlasDrawN(g, s, x, yTop, n, sc, color, shadow, center);
}

#include "fontx_challenge.h"
extern "C" {
    BYTE* g_sbNameEditor = nullptr;
    extern volatile int g_sbDialogMode;
}
static bool g_sbDrawingName = false;
#include "yankai.h"
#include "fontx_native.h"

// Non-owning ASCII slice for the game's ImageFont. The version stone uses
// BrianneTod12. The achievement labels pass their own title font.
static ChallengeString BrianneText(const char* s, int len) {
    ChallengeString str = {};
    str.size = len;
    if (len < 16) {
        str.capacity = 15;
        memcpy(str.small, s, len);
    } else {
        str.ptr = s;
        str.capacity = len;
    }
    return str;
}
static int BrianneWidth(void* font, const char* s, int len) {
    auto str = BrianneText(s, len);
    return ((StockWidthFn)0x58df70)(font, &str);
}
static void BrianneDraw(void* font, void* g, const char* s, int len, int x, int y, Color ink) {
    auto str = BrianneText(s, len);
    const int rgba[] = {ink.GetR(), ink.GetG(), ink.GetB(), ink.GetA()};
    ((StockDrawFn)0x58e290)(font, g, x, y, &str, rgba, (int*)((BYTE*)g + 0x20), nullptr, nullptr);
}

// Rasterize the stock ImageFont on a temporary 1051 software surface.
static bool NativeStoneMask(void* font,const char* label,int len,int baseline,
                            DWORD* mask,int sw,int sh) {
    for(int i=0;i<sw*sh;++i) mask[i]=0xff000000;
    using namespace SelectorArt;
    using MakeGraphics = void* (__thiscall*)(SelectorArt::Image*, void*);
    auto storage = ((void* (__cdecl*)(size_t))0x61c130)(0xec);
    if(!storage) return false;
    auto canvas = ((SelectorArt::Image* (__stdcall*)(void*))0x56b910)(storage);
    ((SetBits)kSetBits)(canvas, mask, sw, sh, 0);
    alignas(16) BYTE gfx[0x68] = {};
    ((MakeGraphics)0x586a30)(canvas, gfx);
    BrianneDraw(font, gfx, label, len, 4, baseline, Color(255,255,255,255));
    ((void (__thiscall*)(void*))0x586b10)(gfx);
    auto bits = ((GetBits)canvas->vt[0x7c/4])(canvas);
    if(bits) memcpy(mask, bits, sw*sh*sizeof(DWORD));
    // Selector refresh may already hold its lifetime lock.
    ((Destroy)kDestroy)(canvas, 1);
    return bits!=nullptr;
}

static void InscribeStone(DWORD* pixels, int w, int h) {
    if (!pixels || w != 730 || h != 560) return;
    EnsureGdiplus();
    void* font = SbFontPtr(kBrianne12Slot);
    if (!font || !g_gdiReady || !*(void**)0x6a9f38) {
        LOG("selector: BrianneTod12 not ready for stone");
        return;
    }
    static const char label[] = "LeafVZ " LEAFVZ_VERSION;
    constexpr int len = sizeof(label) - 1;
    // Render once on the native software surface. Rotating its alpha mask
    // preserves the game's metrics and the existing recessed stone effect.
    constexpr int sw = 220, sh = 24;
    const int width = BrianneWidth(font, label, len);
    if (width <= 0 || width > sw-8) return;
    DWORD mask[sw*sh];
    if(!NativeStoneMask(font,label,len,17,mask,sw,sh)) return;
    Bitmap surface(w, h, w*4, PixelFormat32bppARGB, (BYTE*)pixels);
    Graphics gr(&surface);
    gr.SetPixelOffsetMode(PixelOffsetModeHalf);
    gr.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    gr.TranslateTransform(386.f, 392.f);
    gr.RotateTransform(12.2f);
    float scale = width > 132 ? 132.f / width : 1.f;
    gr.ScaleTransform(scale, scale);
    for (auto& pixel : mask) pixel = (pixel & 255) << 24;
    auto layer = [&](DWORD rgb, float dx, float dy) {
        for (auto& pixel : mask) pixel = (pixel & 0xff000000) | rgb;
        Bitmap glyphs(sw, sh, sw*4, PixelFormat32bppARGB, (BYTE*)mask);
        gr.DrawImage(&glyphs, dx - width*.5f - 4.f, dy - 11.f, (float)sw, (float)sh);
    };
    layer(0x9999ae, .6f, 1.f);
    layer(0x171627, 0.f, 0.f);
    LOG("selector: stone %s BrianneTod12 width=%d", label, width);
}

extern "C" void FontxSetLabel(void* button, const void* key, DWORD method);

// The open dialog owns already translated labels. Reloading LawnStrings
// alone leaves those bytes in the old language until the next open.
static void RefreshOptionsLanguage() {
    char* dlg = (char*)(DWORD_PTR)g_dlgSelf;
    if (!dlg || !DlgAlive(dlg)) return;
    const bool selector = dlg[kOffSelector] != 0;
    auto refresh = [dlg](int offset, const char* key) {
        void* button = *(void**)(dlg + offset);
        if (!button || !WidgetInChildren(dlg, button)) return;
        ChallengeString s = {};
        ((void (__thiscall *)(void*, const char*))0x404450)(&s, key);
        FontxSetLabel(button, &s, offset == kOffBackGame ? 0x4484e0 : 0x448550);
        ((void (__thiscall *)(void*))0x404420)(&s);
    };
    refresh(kOffBackGame, selector ? "[DIALOG_BUTTON_OK]" : "[BACK_TO_GAME]");
    refresh(kOffMainMenu, selector ? "[CREDITS]" : "[MAIN_MENU_BUTTON]");
    if (!selector) {
        refresh(kOffAlmanac, "[VIEW_ALMANAC_BUTTON]");
        refresh(kOffRestart, "[RESTART_LEVEL]");
    }
}



static void LangCjkDraw(Graphics& g, const wchar_t* s, float x, float yTop, float px,
                        Color color, int shadow) {
    if (LangFontxAtlasDraw(g, s, x, yTop, px, color, shadow, 0)) return;
    YanKai::Label(g, s, x-1, yTop, 1024, px+4, (int)roundf(px), color, shadow, false);
}

static float GameTextWidth(const wchar_t* s, const unsigned char* adv) {
    s = LangTextW(s);
    if (LangHasCjk(s)) {
        int px = (adv == kfont24Adv) ? 24 : ((adv == kfont18Adv) ? 18 : 15);
        float aw = LangFontxAtlasMeasure(s, (float)px);
        if (aw >= 0.0f) return aw;
        return (float)YanKai::Width(s, px);
    }
    float w = 0;
    for (const wchar_t* p = s; *p; ++p) {
        int c = *p;
        if (c < 0 || c > 255) continue;
        int a = adv[c];
        if (a > 0) w += a;
        else if (c == ' ') w += 8;
    }
    return w;
}

static void DrawGameTextSz(Graphics& g, const wchar_t* s, float x, float yTop, int sz, Color color) {
    s = LangTextW(s);
    if (LangHasCjk(s)) {
        LangCjkDraw(g, s, x, yTop, (float)sz, color, 0);
        return;
    }
    const unsigned char* adv; const unsigned short* rx; const unsigned short* ry;
    const unsigned char* rw; const unsigned char* rh;
    const signed char* ox; const signed char* oy;
    Bitmap* atlas;
    if (sz == 24) {
        adv = kfont24Adv; rx = kfont24Rx; ry = kfont24Ry; rw = kfont24Rw; rh = kfont24Rh; ox = kfont24Ox; oy = kfont24Oy;
        atlas = EnsureAtlas(&g_atlas24, g_font24Atlas);
    } else if (sz == 18) {
        adv = kfont18Adv; rx = kfont18Rx; ry = kfont18Ry; rw = kfont18Rw; rh = kfont18Rh; ox = kfont18Ox; oy = kfont18Oy;
        atlas = EnsureAtlas(&g_atlas18, g_font18Atlas);
    } else {
        adv = kfont15Adv; rx = kfont15Rx; ry = kfont15Ry; rw = kfont15Rw; rh = kfont15Rh; ox = kfont15Ox; oy = kfont15Oy;
        atlas = EnsureAtlas(&g_atlas15, g_font15Atlas);
    }
    if (!atlas) return;
    ImageAttributes ia;
    ColorMatrix cm = {
        color.GetR() / 255.0f, 0, 0, 0, 0,
        0, color.GetG() / 255.0f, 0, 0, 0,
        0, 0, color.GetB() / 255.0f, 0, 0,
        0, 0, 0, color.GetA() / 255.0f, 0,
        0, 0, 0, 0, 1
    };
    ia.SetColorMatrix(&cm);
    float pen = x;
    for (const wchar_t* p = s; *p; ++p) {
        int c = *p;
        if (c < 0 || c > 255) continue;
        int a = adv[c];
        if (a == 0) { if (c == 32) pen += 8; continue; }
        int gw = rw[c], gh = rh[c];
        if (gw > 0 && gh > 0) {
            RectF d(pen + ox[c], yTop + oy[c], (REAL)gw, (REAL)gh);
            g.DrawImage(atlas, d, (REAL)rx[c], (REAL)ry[c], (REAL)gw, (REAL)gh, UnitPixel, &ia);
        }
        pen += a;
    }
}
static void DrawGameText(Graphics& g, const wchar_t* s, float x, float yTop, bool big,
                         Color color, bool shadow, float scale = 1.0f) {
    s = LangTextW(s);
    if (LangHasCjk(s)) {
        if (LangFontxAtlasDrawN(g, s, x, yTop, big ? 6 : 4, scale, color, shadow ? 1 : 0, 0)) return;
        float px = (big ? 18.0f : 15.0f) * scale;
        LangCjkDraw(g, s, x, yTop, px, color, shadow ? 1 : 0);
        return;
    }
    const unsigned char* adv = big ? kfont18Adv : kfont15Adv;
    const unsigned short* rx = big ? kfont18Rx : kfont15Rx;
    const unsigned short* ry = big ? kfont18Ry : kfont15Ry;
    const unsigned char* rw = big ? kfont18Rw : kfont15Rw;
    const unsigned char* rh = big ? kfont18Rh : kfont15Rh;
    const signed char* ox = big ? kfont18Ox : kfont15Ox;
    const signed char* oy = big ? kfont18Oy : kfont15Oy;
    Bitmap* atlas = EnsureAtlas(big ? &g_atlas18 : &g_atlas15, big ? g_font18Atlas : g_font15Atlas);
    if (!atlas) return;
    ImageAttributes ia;
    ColorMatrix cm = {
        color.GetR() / 255.0f, 0, 0, 0, 0,
        0, color.GetG() / 255.0f, 0, 0, 0,
        0, 0, color.GetB() / 255.0f, 0, 0,
        0, 0, 0, color.GetA() / 255.0f, 0,
        0, 0, 0, 0, 1
    };
    ia.SetColorMatrix(&cm);
    ImageAttributes iaShadow;
    if (shadow) {
        ColorMatrix cm2 = {
            0.06f, 0, 0, 0, 0,
            0, 0.06f, 0, 0, 0,
            0, 0, 0.07f, 0, 0,
            0, 0, 0, 0.75f, 0,
            0, 0, 0, 0, 1
        };
        iaShadow.SetColorMatrix(&cm2);
    }
    float pen = x;
    for (const wchar_t* p = s; *p; ++p) {
        int c = *p;
        if (c < 0 || c > 255) continue;
        int a = adv[c];
        if (a == 0) { if (c == ' ') pen += 8 * scale; continue; }
        int gw = rw[c], gh = rh[c];
        if (gw > 0 && gh > 0) {
            if (shadow) {
                RectF d2(pen + ox[c] * scale + 1.0f, yTop + oy[c] * scale + 1.0f, (REAL)gw * scale, (REAL)gh * scale);
                g.DrawImage(atlas, d2, (REAL)rx[c], (REAL)ry[c], (REAL)gw, (REAL)gh, UnitPixel, &iaShadow);
            }
            RectF d(pen + ox[c] * scale, yTop + oy[c] * scale, (REAL)gw * scale, (REAL)gh * scale);
            g.DrawImage(atlas, d, (REAL)rx[c], (REAL)ry[c], (REAL)gw, (REAL)gh, UnitPixel, &ia);
        }
        pen += a * scale;
    }
}
static void DrawLabel(Graphics& g, const wchar_t* s, float rightX, float baseY, float size, bool enabled, float scale = 1.0f) {
    (void)size;
    if (LangIsZh()) scale = 1.f; // abbreviated English labels used different fit factors
    float w = GameTextWidth(s, kfont18Adv) * scale;
    DrawGameText(g, s, rightX - w, baseY - 21.0f * scale, true,
                 enabled ? Color(255, 107, 109, 145) : Color(255, 84, 86, 116), false, scale);
}

static double SensPos(double s) {
    if (s < 0.20) s = 0.20;
    if (s > 4.00) s = 4.00;
    return log(s / 0.20) / log(4.00 / 0.20);
}
static int SensFromPos(double t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    double s = 0.20 * pow(4.00 / 0.20, t);
    double steps = floor(s * 100.0 / 5.0 + 0.5);
    int v = (int)(steps * 5.0);
    if (v < 20) v = 20;
    if (v > 400) v = 400;
    return v;
}

static void DrawBox(Graphics& g, float x, float y, float w, float h, float radius, bool hi) {
    GraphicsPath path;
    path.AddArc(x, y, radius * 2, radius * 2, 180, 90);
    path.AddArc(x + w - radius * 2, y, radius * 2, radius * 2, 270, 90);
    path.AddArc(x + w - radius * 2, y + h - radius * 2, radius * 2, radius * 2, 0, 90);
    path.AddArc(x, y + h - radius * 2, radius * 2, radius * 2, 90, 90);
    path.CloseFigure();
    SolidBrush fill(Color(235, 38, 41, 52));
    g.FillPath(&fill, &path);
    Pen border(hi ? Color(255, 224, 188, 92) : Color(255, 26, 28, 35), 1.2f);
    g.DrawPath(&border, &path);
}

static void RoundRect(GraphicsPath& p, float x, float y, float w, float h, float r) {
    if (r < 0.5f) r = 0.5f;
    if (r > w * 0.5f) r = w * 0.5f;
    if (r > h * 0.5f) r = h * 0.5f;
    p.AddArc(x, y, r * 2, r * 2, 180, 90);
    p.AddArc(x + w - r * 2, y, r * 2, r * 2, 270, 90);
    p.AddArc(x + w - r * 2, y + h - r * 2, r * 2, r * 2, 0, 90);
    p.AddArc(x, y + h - r * 2, r * 2, r * 2, 90, 90);
    p.CloseFigure();
}

static void DrawTextIn(Graphics& g, const wchar_t* s, float x, float y, float w, float h, float size) {
    s = LangTextW(s);
    if (LangHasCjk(s) && YanKai::Label(g, s, x, y, w, h, 17, Color(255, 218, 222, 236))) return;
    (void)size;
    float tw = GameTextWidth(s, kfont15Adv);
    DrawGameText(g, s, x + (w - tw) * 0.5f, y + h - 8.0f - 18.0f, false,
                 Color(255, 198, 202, 216), false);
}

static Bitmap* g_slotBmp = NULL;
static Bitmap* g_knobBmp = NULL;
static Bitmap* MakeRawBitmap(Bitmap** slot, unsigned char* data, int w, int h) {
    if (*slot) return *slot;
    if (!data) return NULL;
    *slot = new Bitmap(w, h, w * 4, PixelFormat32bppARGB, data);
    return *slot;
}

/* same look as the game's own volume sliders: options_sliderslot + options_sliderknob2 */
static void DrawSlider(Graphics& g, float x, float y, float w, float h, float t) {
    Bitmap* slot = MakeRawBitmap(&g_slotBmp, g_slotImg, 135, 10);
    Bitmap* knob = MakeRawBitmap(&g_knobBmp, g_knobImg, 22, 29);
    if (slot) {
        float sy = y + (h - 10.0f) * 0.5f;
        g.DrawImage(slot, RectF(x, sy, (REAL)w, 10.0f), 0.0f, 0.0f, (REAL)w, 10.0f, UnitPixel);
    }
    if (knob) {
        float kx = x + (w - 22.0f) * t;
        float ky = y + (h - 29.0f) * 0.5f;
        g.DrawImage(knob, RectF(kx, ky, 22.0f, 29.0f), 0.0f, 0.0f, 22.0f, 29.0f, UnitPixel);
    }
}

static void ScrollTo(int s);

/* dropdown list geometry: below the combo, or above it when the list would leave
   the scroll viewport; the list is always clipped to the viewport */
static void ListGeom(int kind, int scroll, int* outX, int* outY, int* outW, int* outH, int* outCount) {
    int baseRow, count;
    if (kind == 1) { baseRow = kRowRatio; count = kNumRatios; }
    else if (kind == 2) { baseRow = kRowPixel; count = kNumPixels; }
    else if (kind == 4) { baseRow = kRowLanguage; count = 2; }
    else { baseRow = kRowLayout; count = 2; }
    int row = baseRow + (int)g_dy - scroll;
    int lh = count * kListH;
    int y = row + 4 + kComboH + 1;
    if (y + lh > ViewBottom() && row + 4 - lh >= kViewY0) y = row + 4 - lh;
    *outX = kComboX; *outY = y; *outW = kComboW; *outH = lh; *outCount = count;
}

/* make the whole list visible: scroll just enough (if possible) so it fits the viewport */
static void EnsureListFits(int kind) {
    int baseRow, count;
    if (kind == 1) { baseRow = kRowRatio; count = kNumRatios; }
    else if (kind == 2) { baseRow = kRowPixel; count = kNumPixels; }
    else if (kind == 4) { baseRow = kRowLanguage; count = 2; }
    else { baseRow = kRowLayout; count = 2; }
    int lh = count * kListH;
    int row = baseRow + (int)g_dy - (int)g_scroll;
    if (row + 4 + kComboH + 1 + lh <= ViewBottom()) return;      /* fits below */
    if (row + 4 - lh >= kViewY0) return;                          /* fits above */
    int sm = ScrollMax();
    int needUp = baseRow + (int)g_dy - (kViewY0 + lh - 4);        /* scroll <= needUp -> fits above */
    int needDown = baseRow + (int)g_dy - (ViewBottom() - (4 + kComboH + 1) - lh);
    if (needDown >= 0 && needDown <= sm) { ScrollTo(needDown); return; }
    if (needUp >= 0) { ScrollTo(needUp > sm ? sm : needUp); return; }
    ScrollTo(sm);
}

/* native widget Draw: the sensitivity number box (cloned Slider whose Draw slot
   we replaced; coordinates are dialog-local like the other child widgets) */
static void __thiscall BoxDraw(void* self, void* g) {
    (void)g;
    if (!g_presentSrc) return;
    void** svt = *(void***)g_presentSrc;
    if (!svt) return;
    HDC hdc = NULL;
    if (FAILED(((SurfGetDCFn)svt[17])(g_presentSrc, &hdc)) || !hdc) return;
    {
        Graphics gr(hdc);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);
        gr.SetTextRenderingHint(TextRenderingHintAntiAlias);
        Matrix m(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
        gr.SetTransform(&m);
        /* clip to the scroll viewport: native widgets are drawn by the engine and
           are not clipped by our row clip, so a partially scrolled combo leaked
           past the view bottom (mask incomplete) */
        { Region vc(RectF((REAL)kViewX0, (REAL)kViewY0, (REAL)(kViewX1 - kViewX0), (REAL)(ViewBottom() - kViewY0))); gr.SetClip(&vc); }
        float bx = (float)*(LONG*)((char*)self + 0x30);
        float by = (float)*(LONG*)((char*)self + 0x34);
        DrawBox(gr, bx, by, (float)kBoxW, (float)kBoxH, 4.0f, g_editing != 0);
        wchar_t buf[32];
        if (g_editing) MultiByteToWideChar(CP_UTF8, 0, g_edit, -1, buf, 32);
        else swprintf(buf, 32, L"x%.2f", g_sensC / 100.0f);
        DrawTextIn(gr, buf, bx, by, (float)kBoxW, (float)kBoxH, 15.0f);
    }
    ((SurfReleaseDCFn)svt[26])(g_presentSrc, hdc);
}

static void __thiscall ComboDraw(void* self, void* g) {
    (void)g;
    if (!g_presentSrc) return;
    void** svt = *(void***)g_presentSrc;
    if (!svt) return;
    HDC hdc = NULL;
    if (FAILED(((SurfGetDCFn)svt[17])(g_presentSrc, &hdc)) || !hdc) return;
    int kind = (int)*(DWORD*)((char*)self + 0x98);   /* 102 ratio / 103 pixel / 104 layout */
    {
        Graphics gr(hdc);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);
        gr.SetTextRenderingHint(TextRenderingHintAntiAlias);
        Matrix m(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
        gr.SetTransform(&m);
        { Region vc(RectF((REAL)kViewX0, (REAL)kViewY0, (REAL)(kViewX1 - kViewX0), (REAL)(ViewBottom() - kViewY0))); gr.SetClip(&vc); }
        float cx = (float)*(LONG*)((char*)self + 0x30);
        float cy = (float)*(LONG*)((char*)self + 0x34);
        bool isOpen = (g_listOpen == kind);
        bool windowed = g_game && (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION) != 0;
        DrawBox(gr, cx, cy, (float)kComboW, (float)kComboH, 4.0f, isOpen);
        const wchar_t* txt = L"";
        int r = (int)g_ratio; if (r < 0 || r >= kNumRatios) r = 0;
        if (kind == 102) txt = kRatios[r].label;
        else if (kind == 103) {
            int s = (int)g_sel; if (s < 0) s = 0; if (s >= kNumPixels) s = kNumPixels - 1;
            txt = PixelLabel(r, kPixelH[s]);
        } else if (kind == 113) {
            txt = LangIsZh() ? L"简体中文" : L"English";
        } else {
            txt = kLayoutLabels[g_stretch ? 1 : 0];
        }
        DrawTextIn(gr, txt, cx, cy, (float)kComboW - 12, (float)kComboH, 14.5f);
        PointF a[3] = { PointF(cx + kComboW - 20, cy + 9), PointF(cx + kComboW - 8, cy + 9), PointF(cx + kComboW - 14, cy + 16) };
        SolidBrush ab((kind == 103 && !windowed) ? Color(255, 110, 114, 126) : Color(255, 226, 214, 140));
        gr.FillPolygon(&ab, a, 3);
    }
    ((SurfReleaseDCFn)svt[26])(g_presentSrc, hdc);
}

static void __thiscall BarDraw(void* self, void* g) {
    (void)g;
    if (!g_presentSrc) return;
    void** svt = *(void***)g_presentSrc;
    if (!svt) return;
    if (ScrollMax() <= 0) return;
    HDC hdc = NULL;
    if (FAILED(((SurfGetDCFn)svt[17])(g_presentSrc, &hdc)) || !hdc) return;
    {
        Graphics gr(hdc);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);
        gr.SetTextRenderingHint(TextRenderingHintAntiAlias);
        Matrix m(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
        gr.SetTransform(&m);
        /* NOTE: no view clip here -- the bar sits OUTSIDE the x range of the row
           clip (kBarX > kViewX1); clipping it away made the scrollbar vanish */
        float trackY = (float)kViewY0, trackH = (float)(ViewBottom() - kViewY0);
        float bx = (float)kBarX, bw = (float)kBarW;
        float content = (float)(kContentH + (int)g_dy);
        GraphicsPath trk;
        RoundRect(trk, bx, trackY, bw, trackH, bw * 0.5f);
        SolidBrush tr(Color(135, 10, 12, 18));
        gr.FillPath(&tr, &trk);
        Pen trp(Color(110, 104, 108, 130), 1.0f);
        gr.DrawPath(&trp, &trk);
        float thumbH = trackH * (float)(ViewBottom() - kViewY0) / content;
        if (thumbH < 30) thumbH = 30;
        if (thumbH > trackH - 2) thumbH = trackH - 2;
        float travel = trackH - thumbH;
        float pos = ScrollMax() > 0 ? (float)g_scroll / (float)ScrollMax() : 0.0f;
        float ty = trackY + travel * pos;
        GraphicsPath thp;
        RoundRect(thp, bx + 1.0f, ty + 1.0f, bw - 2.0f, thumbH - 2.0f, (bw - 2.0f) * 0.5f);
        LinearGradientBrush lg(PointF(bx, ty), PointF(bx + bw, ty), Color(255, 234, 210, 134), Color(255, 156, 124, 56));
        gr.FillPath(&lg, &thp);
        Pen thb(Color(210, 250, 236, 182), 1.0f);
        gr.DrawPath(&thb, &thp);
    }
    ((SurfReleaseDCFn)svt[26])(g_presentSrc, hdc);
}

static void* MakeWidgetVt(void* drawFn) {
    void* vt = VirtualAlloc(NULL, 0x200, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!vt) return NULL;
    memcpy(vt, (void*)0x66fd84, 0x140);
    ((void**)vt)[0] = (void*)&DtorStub;
    ((void**)vt)[26] = drawFn;
    return vt;
}

/* ---- DEBUG SETTINGS entry: compact stone button, Credits-style ---------- */
/* A Silver Sunflower is awarded for finishing Adventure once.  The original
   Credits button uses the same HasFinishedAdventure() gate.  Gold implies at
   least one completed Adventure, so mFinishedAdventure > 0 covers both. */
static int DebugSilverUnlocked(void) {
    void* a = *(void**)0x6A9EC0;
    if (!a) a = g_lawnApp;
    if (!a || IsBadReadPtr(a, 0x830)) return 0;
    void* pi = *(void**)((char*)a + 0x82C);
    if (!pi || IsBadReadPtr(pi, 0x30)) return 0;
    return *(int*)((char*)pi + 0x2C) > 0 ? 1 : 0;
}

static int DebugButtonTop(void) {
    return kRowDebugSettings + (int)g_dy - (int)g_scroll;
}
static int DebugButtonFullyVisible(int top) {
    return top >= kViewY0 && top + kDebugButtonH <= ViewBottom();
}
static int DebugButtonHit(int x, int y) {
    int top = DebugButtonTop();
    if (!DebugSilverUnlocked() || !DebugButtonFullyVisible(top)) return 0;
    return x >= kDebugButtonX && x < kDebugButtonX + kDebugButtonW &&
           y >= top && y < top + kDebugButtonH;
}
static int DebugCursorOverButton(int top) {
    POINT cp; int cx = 0, cy = 0;
    if (!g_game || !IsWindow(g_game) || !GetCursorPos(&cp)) return 0;
    if (!EsScreenToCanvas(cp, &cx, &cy)) return 0;
    int lx = cx - (int)g_dlgX, ly = cy - (int)g_dlgY;
    return lx >= kDebugButtonX && lx < kDebugButtonX + kDebugButtonW &&
           ly >= top && ly < top + kDebugButtonH;
}

/* Draw the stock three-slice stone button (IMAGE_BUTTON_LEFT/MIDDLE/RIGHT)
   at 80% of the Credits button scale.  Native golden-green button lettering is
   matched with the embedded DwarvenTodcraft18 atlas tinted to the same green. */
static void DebugDrawSettingsButton(void* nativeG, int top, int hover) {
    const float sx = kDebugButtonScaleX, sy = kDebugButtonScaleY;
    int x = kDebugButtonX;
    void* aLeft = SbImgPtr(0x6A72A0);
    void* aMid = SbImgPtr(0x6A78F4);
    void* aRight = SbImgPtr(0x6A7258);
    /* Widget Draw receives a Graphics already translated by the widget's
       (dialog-local) mX/mY.  Convert our absolute dialog coords to its space. */
    float nx = (float)g_dlgX + (float)x - *(float*)((char*)nativeG + 8);
    float ny = (float)g_dlgY + (float)top - *(float*)((char*)nativeG + 0xc);
    float mx = nx + 36.0f * sx;
    if (aLeft) DbgDrawImageScaled(nativeG, aLeft, nx, ny, sx, sy);
    if (aMid) {
        for (int i = 0; i < 3; i++) {
            DbgDrawImageScaled(nativeG, aMid, mx, ny, sx, sy);
            mx += 46.0f * sx;
        }
    }
    if (aRight) DbgDrawImageScaled(nativeG, aRight, mx, ny, sx, sy);

    void* font = SbFontPtr(hover ? 0x6A7248 : 0x6A7AD4);
    if (font) SbTextWhite(nativeG, nx + (float)kDebugButtonW * 0.5f, ny + 24.0f,
                          "DEBUG SETTINGS", font, 1, 0);
}

static void __thiscall LabelDraw(void* self, void* g) {
    if (!g) return;
    if (!g_presentSrc) return;
    void** svt = *(void***)g_presentSrc;
    if (!svt) return;
    HDC hdc = NULL;
    if (FAILED(((SurfGetDCFn)svt[17])(g_presentSrc, &hdc)) || !hdc) return;
    int kind = (int)*(DWORD*)((char*)self + 0x98);   /* 106..111 */
    int debugTop = -1, debugHover = 0;
    {
        Graphics gr(hdc);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);
        gr.SetTextRenderingHint(TextRenderingHintAntiAlias);
        Matrix m(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
        gr.SetTransform(&m);
        {
            Region vc(RectF((REAL)kViewX0, (REAL)kViewY0,
                            (REAL)(kViewX1 - kViewX0), (REAL)(ViewBottom() - kViewY0)));
            gr.SetClip(&vc);
        }
        float rx = (float)*(LONG*)((char*)self + 0x30);
        float by = (float)*(LONG*)((char*)self + 0x34);
        bool windowed = g_game && (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION) != 0;
        if (kind == 106) DrawLabel(gr, L"MOUSE", rx, by, 18.0f, true);
        else if (kind == 107) DrawLabel(gr, L"WIN RATIO", rx, by, 18.0f, true, 0.75f);
        else if (kind == 108) DrawLabel(gr, L"PIXEL", rx, by, 18.0f, windowed);
        else if (kind == 109) DrawLabel(gr, L"LAYOUT", rx, by, 18.0f, true);
        else if (kind == 110) {
            DrawLabel(gr, L"CURSOR", rx, by, 18.0f, true);
            CursorDrawOptionValue(gr, (float)kComboX, by - 20.0f, (float)kComboW, (float)kComboH);
        }
        else if (kind == 112) {
            DrawLabel(gr, LangIsZh() ? L"语言" : L"LANGUAGE", rx, by, 18.0f, true, 0.70f);
        }
        else if (kind == 111 && DebugSilverUnlocked()) {
            debugTop = (int)by;
            if (DebugButtonFullyVisible(debugTop))
                debugHover = DebugCursorOverButton(debugTop);
            else
                debugTop = -1;
        }
    }
    ((SurfReleaseDCFn)svt[26])(g_presentSrc, hdc);
    /* Draw the native button after releasing the surface DC. */
    if (debugTop >= 0) DebugDrawSettingsButton(g, debugTop, debugHover);
}

extern "C" void OptionsBeforeLabels();
extern "C" void CaptureOptionsHeader() { OptionsHeader(true); }
static void __thiscall PatchDraw(void*, void*) {
    OptionsHeader(false);
}

static void __thiscall ListDraw(void* self, void* g) {
    (void)self;
    if (!g_listOpen) return;
    if (!g_presentSrc) return;
    void** svt = *(void***)g_presentSrc;
    if (!svt) return;
    HDC hdc = NULL;
    if (FAILED(((SurfGetDCFn)svt[17])(g_presentSrc, &hdc)) || !hdc) return;
    {
        Graphics gr(hdc);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);
        gr.SetTextRenderingHint(TextRenderingHintAntiAlias);
        Matrix m(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
        gr.SetTransform(&m);
        int s = (int)g_sel; if (s < 0) s = 0; if (s >= kNumPixels) s = kNumPixels - 1;
        DrawList(gr, (int)g_listOpen, s, (int)g_scroll);
    }
    ((SurfReleaseDCFn)svt[26])(g_presentSrc, hdc);
}

/* draw the open dropdown list (used both inside the dialog Draw and, on top of
   the game's own child widgets, at present time) */
static void DrawList(Graphics& g, int listOpen, int sel, int scroll) {
    if (listOpen != 1 && listOpen != 2 && listOpen != 3 && listOpen != 4) return;
    int baseRow, count, cur, gx, gy, gw, gh, gc;
    if (listOpen == 1) { baseRow = kRowRatio; count = kNumRatios; cur = (int)g_ratio; }
    else if (listOpen == 2) { baseRow = kRowPixel; count = kNumPixels; cur = sel; }
    else if (listOpen == 4) { baseRow = kRowLanguage; count = 2; cur = (int)g_language; if (cur < 0 || cur > 1) cur = 0; }
    else { baseRow = kRowLayout; count = 2; cur = g_stretch ? 1 : 0; }
    ListGeom(listOpen, scroll, &gx, &gy, &gw, &gh, &gc);
    { Region cclip(RectF((REAL)kViewX0, (REAL)kViewY0, (REAL)(kViewX1 - kViewX0), (REAL)(ViewBottom() - kViewY0))); g.SetClip(&cclip); }
    float lx = (float)gx, ly = (float)gy;
    float lw = (float)gw, lh = (float)gh;
    SolidBrush bg(Color(245, 26, 28, 36));
    g.FillRectangle(&bg, lx, ly, lw, lh);
    Pen p(Color(255, 150, 154, 170), 1.0f);
    g.DrawRectangle(&p, lx, ly, lw, lh);
    for (int i = 0; i < count; i++) {
        float iy = ly + i * kListH;
        if (i == cur) {
            SolidBrush hl(Color(200, 80, 92, 120));
            g.FillRectangle(&hl, lx + 1, iy + 1, lw - 2, (REAL)kListH - 2);
        }
        const wchar_t* txt = (listOpen == 1) ? kRatios[i].label
                            : (listOpen == 2) ? PixelLabel((int)g_ratio, kPixelH[i])
                            : (listOpen == 4) ? (i == 0 ? L"English" : L"简体中文")
                            : kLayoutLabels[i];
        txt = LangTextW(txt);
        if (LangHasCjk(txt) && YanKai::Label(g, txt, lx, iy, lw, kListH, 17,
            Color(255, 226, 214, 140))) continue;
        if (LangFontxAtlasDraw(g, txt, lx + lw * 0.5f, iy + 3.0f, 15.0f, Color(255, 226, 214, 140), 0, 1)) continue;
        float tw = GameTextWidth(txt, kfont15Adv);
        DrawGameText(g, txt, lx + (lw-tw)*.5f, iy + 2, false, Color(255,226,214,140), false);
    }
}

static void DrawContent(Graphics& g, int scroll, bool windowed, int listOpen, int sel) {
    // clip the rows to the scroll viewport
    {
        Region clip(RectF(0.0f, (REAL)kViewY0, (REAL)kDlgW, (REAL)(ViewBottom() - kViewY0)));
        g.SetClip(&clip);
    }
    float t = (float)SensPos(g_sensC / 100.0);
    if (t < 0) t = 0;
    if (t > 1) t = 1;

    // ---- MOUSE row
    int dy = g_dy;
    int my = kRowMouse + dy - scroll;
    if (my > kViewY0 - 40 && my < ViewBottom()) {
        DrawLabel(g, L"MOUSE", (float)kLabelX, (float)(my + 24), 18.0f, true);
        /* the slider itself is a native game Slider widget now */
        /* the sensitivity box is a native widget now (BoxDraw) */
    }

    // ---- WIN RATIO row
    int ry = kRowRatio + dy - scroll;
    if (ry > kViewY0 - 40 && ry < ViewBottom()) {
        int r = (int)g_ratio;
        if (r < 0 || r >= kNumRatios) r = 0;
        DrawLabel(g, L"WIN RATIO", (float)kLabelX, (float)(ry + 24), 18.0f, true, 0.75f);
        (void)r;   /* the value box is a native combo widget now */
    }

    // ---- PIXEL row
    int py = kRowPixel + dy - scroll;
    if (py > kViewY0 - 40 && py < ViewBottom()) {
        int r = (int)g_ratio;
        if (r < 0 || r >= kNumRatios) r = 0;
        if (sel < 0) sel = 0;
        if (sel >= kNumPixels) sel = kNumPixels - 1;
        DrawLabel(g, L"PIXEL", (float)kLabelX, (float)(py + 24), 18.0f, windowed);
        (void)r;   /* the value box is a native combo widget now */
    }

    // ---- LAYOUT row
    int ly = kRowLayout + dy - scroll;
    if (ly > kViewY0 - 40 && ly < ViewBottom()) {
        int st = g_stretch ? 1 : 0;
        DrawLabel(g, L"LAYOUT", (float)kLabelX, (float)(ly + 24), 18.0f, true);
        (void)st;   /* the value box is a native combo widget now */
    }

    // ---- DEBUG SETTINGS row (the native label widget also draws the value box)
    int gy = kRowLanguage + dy - scroll;
    if (gy > kViewY0 - 40 && gy < ViewBottom()) {
        DrawLabel(g, LangIsZh() ? L"语言" : L"LANGUAGE", (float)kLabelX, (float)(gy + 24), 18.0f, true, 0.70f);
    }

    // ---- DEBUG SETTINGS row (the native label widget also draws the value box)
    int ty = kRowDebugSettings + dy - scroll;
    if (ty > kViewY0 - 40 && ty < ViewBottom()) {
        DrawLabel(g, L"DEBUG SETTINGS", (float)kLabelX, (float)(ty + 24), 18.0f, true, 0.70f);
    }

    g.ResetClip();

    /* the scrollbar is a native widget now (BarDraw) */

    // ---- dropdown list (WIN RATIO / PIXEL / LAYOUT)
    if (listOpen == 1 || listOpen == 2 || listOpen == 3 || listOpen == 4) DrawList(g, listOpen, sel, scroll);
}

static void EditStart();
static void EditFinish(bool commit);
static void EditAppend(char c);
static void EditBackspace();
// ---------------------------------------------------------------------------
//  overlay window
// ---------------------------------------------------------------------------
static const wchar_t* kOverlayClass = L"PvZOptRow";
static double g_scale = 1.0;


static void ScrollTo(int s) {
    if (s < 0) s = 0;
    if (s > ScrollMax()) s = ScrollMax();
    if (s == g_scroll) return;
    InterlockedExchange(&g_scroll, s);
    InterlockedExchange(&g_forceRender, 1);
    void* self = (void*)(DWORD_PTR)g_dlgSelf;
    if (self) ApplyGameLayout(self);
}
/* Input for our rows: handled inside the game window's own message stream (see
   HookWndProc), so the rows behave exactly like the game's own controls.  The
   coordinates are dialog-local logical units (canvas - dialog position). */
static void EditStart();

static bool UiDown(int x, int y) {
    int scroll = g_scroll;
    bool windowed = g_game && (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION);
    /* rows scrolled outside the viewport are clipped/invisible -> not clickable */
    if (y < kViewY0 || y >= ViewBottom()) return false;
    // list open?
    if (g_listOpen) {
        int kind = (int)g_listOpen;
        int baseRow, count;
        if (kind == 1) { baseRow = kRowRatio; count = kNumRatios; }
        else if (kind == 2) { baseRow = kRowPixel; count = kNumPixels; }
        else if (kind == 4) { baseRow = kRowLanguage; count = 2; }
        else { baseRow = kRowLayout; count = 2; }
        int gx, gy, gw, gh, gc;
        ListGeom(kind, scroll, &gx, &gy, &gw, &gh, &gc);
        int idx = -1;
        if (x >= gx && x < gx + gw && y >= gy && y < gy + gh) {
            idx = (int)((y - gy) / kListH);
            if (idx < 0 || idx >= count) idx = -1;
        }
        InterlockedExchange(&g_listOpen, 0);
        if (idx >= 0 && (kind != 2 || windowed)) {
            if (kind == 1) ApplyRatioChoice(idx);
            else if (kind == 2) ApplyPixelChoice(idx);
            else if (kind == 4) ApplyLanguageChoice(idx);
            else ApplyLayoutChoice(idx);
        }
        InterlockedExchange(&g_forceRender, 1);
        return true;
    }
    // dropdown?
    {
        int ry = kRowRatio + g_dy - scroll;
        if (x >= kComboX && x < kComboX + kComboW && y >= ry + 4 && y < ry + 4 + kComboH) {
            InterlockedExchange(&g_listOpen, 1);
            EnsureListFits(1);
            InterlockedExchange(&g_forceRender, 1);
            return true;
        }
        int py = kRowPixel + g_dy - scroll;
        if (x >= kComboX && x < kComboX + kComboW && y >= py + 4 && y < py + 4 + kComboH) {
            if (windowed) {
                InterlockedExchange(&g_listOpen, 2);
                EnsureListFits(2);
                InterlockedExchange(&g_forceRender, 1);
            }
            return true;
        }
        int ly = kRowLayout + g_dy - scroll;
        if (x >= kComboX && x < kComboX + kComboW && y >= ly + 4 && y < ly + 4 + kComboH) {
            InterlockedExchange(&g_listOpen, 3);
            EnsureListFits(3);
            InterlockedExchange(&g_forceRender, 1);
            return true;
        }
        int gy = kRowLanguage + g_dy - scroll;
        if (x >= kComboX && x < kComboX + kComboW && y >= gy + 4 && y < gy + 4 + kComboH) {
            InterlockedExchange(&g_listOpen, 4);
            EnsureListFits(4);
            InterlockedExchange(&g_forceRender, 1);
            return true;
        }
    }
    // DEBUG SETTINGS stone button? (only when visible and Silver Sunflower unlocked)
    if (DebugButtonHit(x, y)) {
        InterlockedExchange(&g_listOpen, 0);
        DebugRequestOpen();
        return true;
    }
    // CURSOR row? (opens the modal picker on the game thread)
    {
        int cy = kRowCursor + (int)g_dy - scroll;
        if (cy + kRowPitch > kViewY0 && cy < ViewBottom() &&
            x >= kViewX0 && x < kViewX1 && y >= cy && y < cy + kRowPitch) {
            InterlockedExchange(&g_listOpen, 0);
            CursorRequestOpen();
            return true;
        }
    }
    // numeric box?
    {
        int my = kRowMouse + g_dy - scroll;
        if (x >= kBoxX && x < kBoxX + kBoxW && y >= my + 3 && y < my + 3 + kBoxH) {
            EditStart();
            return true;
        }
    }
    // slider?  (now a native game Slider widget: the click goes to the widget)
    {
        int my = kRowMouse + g_dy - scroll;
        if (0 && x >= kSliderX - 6 && x < kSliderX + kSliderW + 6 && y >= my - 2 && y < my + kSliderH + 2) {
            InterlockedExchange(&g_dragging, 1);
            double t = (double)(x - kSliderX) / (double)(kSliderW - 22);
            if (t < 0) t = 0;
            if (t > 1) t = 1;
            SetSensitivity(SensFromPos(t));
            SetCapture(g_game);
            return true;
        }
    }
    // scrollbar?
    {
        if (x >= kBarX - 4 && x < kBarX + kBarW + 4 && y >= kViewY0 - 2 && y < ViewBottom() + 2) {
            int trackH = ViewBottom() - kViewY0;
            float thumbH = (float)trackH * (float)trackH / (float)(kContentH + (int)g_dy);
            if (thumbH < 30) thumbH = 30;
            if (thumbH > trackH - 2) thumbH = trackH - 2;
            float travel = trackH - thumbH;
            float pos = (float)(y - kViewY0 - thumbH * 0.5f) / travel;
            if (pos < 0) pos = 0; if (pos > 1) pos = 1;
            int s = (int)(pos * ScrollMax() + 0.5f);
            ScrollTo(s);
            InterlockedExchange(&g_dragging, 2);
            ReleaseCapture();
            SetCapture(g_game);
            return true;
        }
    }
    return false;
}

static void UiMove(int x, int y) {
    if (g_dragging == 1) {
        double t = (double)(x - kSliderX) / (double)(kSliderW - 22);
        if (t < 0) t = 0; if (t > 1) t = 1;
        SetSensitivity(SensFromPos(t));
    } else if (g_dragging == 2) {
        int trackH = ViewBottom() - kViewY0;
        float thumbH = (float)trackH * (float)trackH / (float)(kContentH + (int)g_dy);
        if (thumbH < 30) thumbH = 30;
        if (thumbH > trackH - 2) thumbH = trackH - 2;
        float travel = trackH - thumbH;
        float pos = (float)(y - kViewY0 - thumbH * 0.5f) / travel;
        if (pos < 0) pos = 0; if (pos > 1) pos = 1;
        int s = (int)(pos * ScrollMax() + 0.5f);
        ScrollTo(s);
    }
}

static void UiUp() {
    if (g_dragging) {
        InterlockedExchange(&g_dragging, 0);
        if (GetCapture() == g_game) ReleaseCapture();
    }
}

static LRESULT CALLBACK OverlayProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_LBUTTONDOWN: {
        int x = (int)(GET_X_LPARAM(lp) / (g_scaleX > 0 ? g_scaleX : 1.0));
        int y = (int)(GET_Y_LPARAM(lp) / (g_scaleY > 0 ? g_scaleY : 1.0));
        int scroll = g_scroll;
        bool windowed = g_game && (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION);
        // list open?
        if (g_listOpen) {
            int kind = (int)g_listOpen;
            int baseRow, count;
            if (kind == 1) { baseRow = kRowRatio; count = kNumRatios; }
            else if (kind == 2) { baseRow = kRowPixel; count = kNumPixels; }
            else if (kind == 4) { baseRow = kRowLanguage; count = 2; }
            else { baseRow = kRowLayout; count = 2; }
            int gx, gy, gw, gh, gc;
            ListGeom(kind, scroll, &gx, &gy, &gw, &gh, &gc);
            int idx = -1;
            if (x >= gx && x < gx + gw && y >= gy && y < gy + gh) {
                idx = (int)((y - gy) / kListH);
                if (idx < 0 || idx >= count) idx = -1;
            }
            InterlockedExchange(&g_listOpen, 0);
            if (idx >= 0 && (kind != 2 || windowed)) {
                if (kind == 1) ApplyRatioChoice(idx);
                else if (kind == 2) ApplyPixelChoice(idx);
                else if (kind == 4) ApplyLanguageChoice(idx);
                else ApplyLayoutChoice(idx);
            }
            InterlockedExchange(&g_forceRender, 1);
            return 0;
        }
        // dropdown?
        {
            int ry = kRowRatio + g_dy - scroll;
            if (x >= kComboX && x < kComboX + kComboW && y >= ry + 4 && y < ry + 4 + kComboH) {
                InterlockedExchange(&g_listOpen, 1);
                InterlockedExchange(&g_forceRender, 1);
                return 0;
            }
            int py = kRowPixel + g_dy - scroll;
            if (x >= kComboX && x < kComboX + kComboW && y >= py + 4 && y < py + 4 + kComboH) {
                if (windowed) {
                    InterlockedExchange(&g_listOpen, 2);
                    InterlockedExchange(&g_forceRender, 1);
                }
                return 0;
            }
            int ly = kRowLayout + g_dy - scroll;
            if (x >= kComboX && x < kComboX + kComboW && y >= ly + 4 && y < ly + 4 + kComboH) {
                InterlockedExchange(&g_listOpen, 3);
                InterlockedExchange(&g_forceRender, 1);
                return 0;
            }
            int gy = kRowLanguage + g_dy - scroll;
            if (x >= kComboX && x < kComboX + kComboW && y >= gy + 4 && y < gy + 4 + kComboH) {
                InterlockedExchange(&g_listOpen, 4);
                InterlockedExchange(&g_forceRender, 1);
                return 0;
            }
        }
        // DEBUG SETTINGS stone button?
        if (DebugButtonHit(x, y)) {
            InterlockedExchange(&g_listOpen, 0);
            DebugRequestOpen();
            return 0;
        }
        // CURSOR row?
        {
            int cy = kRowCursor + g_dy - scroll;
            if (cy + kRowPitch > kViewY0 && cy < ViewBottom() &&
                x >= kViewX0 && x < kViewX1 && y >= cy && y < cy + kRowPitch) {
                InterlockedExchange(&g_listOpen, 0);
                CursorRequestOpen();
                return 0;
            }
        }
        // numeric box?
        {
            int my = kRowMouse + g_dy - scroll;
            if (x >= kBoxX && x < kBoxX + kBoxW && y >= my + 3 && y < my + 3 + kBoxH) {
                EditStart();
                return 0;
            }
        }
        // slider?
        {
            int my = kRowMouse + g_dy - scroll;
            if (x >= kSliderX - 6 && x < kSliderX + kSliderW + 6 && y >= my - 2 && y < my + kSliderH + 2) {
                InterlockedExchange(&g_dragging, 1);
                double t = (double)(x - kSliderX) / (double)(kSliderW - 22);
                if (t < 0) t = 0;
                if (t > 1) t = 1;
                SetSensitivity(SensFromPos(t));
                SetCapture(h);
                return 0;
            }
        }
        // scrollbar?
        {
            if (x >= kBarX - 4 && x < kBarX + kBarW + 4 && y >= kViewY0 - 2 && y < ViewBottom() + 2) {
                int trackH = ViewBottom() - kViewY0;
                float thumbH = (float)trackH * (float)trackH / (float)(kContentH + (int)g_dy);
                if (thumbH < 30) thumbH = 30;
                if (thumbH > trackH - 2) thumbH = trackH - 2;
                float travel = trackH - thumbH;
                float pos = (float)(y - kViewY0 - thumbH * 0.5f) / travel;
                if (pos < 0) pos = 0; if (pos > 1) pos = 1;
                int s = (int)(pos * ScrollMax() + 0.5f);
                ScrollTo(s);
                InterlockedExchange(&g_dragging, 2);
                SetCapture(h);
                return 0;
            }
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        int x = (int)(GET_X_LPARAM(lp) / (g_scaleX > 0 ? g_scaleX : 1.0));
        int y = (int)(GET_Y_LPARAM(lp) / (g_scaleY > 0 ? g_scaleY : 1.0));
        if (g_dragging == 1) {
            double t = (double)(x - kSliderX) / (double)(kSliderW - 22);
            if (t < 0) t = 0; if (t > 1) t = 1;
            SetSensitivity(SensFromPos(t));
        } else if (g_dragging == 2) {
            int trackH = ViewBottom() - kViewY0;
            float thumbH = (float)trackH * (float)trackH / (float)(kContentH + (int)g_dy);
            if (thumbH < 30) thumbH = 30;
            if (thumbH > trackH - 2) thumbH = trackH - 2;
            float travel = trackH - thumbH;
            float pos = (float)(y - kViewY0 - thumbH * 0.5f) / travel;
            if (pos < 0) pos = 0; if (pos > 1) pos = 1;
            int s = (int)(pos * ScrollMax() + 0.5f);
            ScrollTo(s);
        }
        return 0;
    }
    case WM_LBUTTONUP:
        if (g_dragging) {
            InterlockedExchange(&g_dragging, 0);
            ReleaseCapture();
        }
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static bool CreateOverlay() {
    WNDCLASSEXW wc = { 0 };
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = OverlayProc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = kOverlayClass;
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassExW(&wc);
    g_overlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                kOverlayClass, L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, wc.hInstance, NULL);
    if (!g_overlay) return false;
    ShowWindow(g_overlay, SW_HIDE);
    return true;
}

// ---------------------------------------------------------------------------
//  numeric editing
// ---------------------------------------------------------------------------
static void EditStart() {
    if (g_editing) return;
    snprintf(g_edit, sizeof(g_edit), "%.2f", g_sensC / 100.0);
    g_editLen = (int)strlen(g_edit);
    InterlockedExchange(&g_editing, 1);
    InterlockedExchange(&g_editFresh, 1);
    InterlockedExchange(&g_forceRender, 1);
}
static void EditFinish(bool commit) {
    if (!g_editing) return;
    if (commit) {
        double v = atof(g_edit);
        if (v > 0.001) SetSensitivity((LONG)(v * 100.0 + 0.5));
    }
    InterlockedExchange(&g_editing, 0);
    InterlockedExchange(&g_forceRender, 1);
}
static void EditAppend(char c) {
    if (!g_editing) return;
    if (g_editFresh) { g_editLen = 0; InterlockedExchange(&g_editFresh, 0); g_edit[0] = 0; }
    if (c == '.' && strchr(g_edit, '.')) return;
    if (g_editLen >= 6) return;
    g_edit[g_editLen++] = c;
    g_edit[g_editLen] = 0;
    InterlockedExchange(&g_forceRender, 1);
}
static void EditBackspace() {
    if (!g_editing) return;
    if (g_editFresh) { g_editLen = 0; InterlockedExchange(&g_editFresh, 0); g_edit[0] = 0; }
    else if (g_editLen > 0) g_editLen--;
    g_edit[g_editLen] = 0;
    InterlockedExchange(&g_forceRender, 1);
}

// ---------------------------------------------------------------------------
//  Endless free-save manager  (opened from the "Advanced..." tile, seq 74)
//  - files live in  userdata\endless\<name>.dat  and are the game's own challenge-save format
//  - carrier level: the game's [SURVIVAL_POOL_ENDLESS] (seq 13); its save-file name is redirected by
//    the 0x4568F8 hook while g_esFreeOn is set (see PatchChallengeLimit74)
//  - normal endless starts are NOT intercepted; ModeNote clears g_esFreeOn for every other seq
//  - the UI is painted into the game's own 1068x600 canvas right before present, so it follows the
//    same ratio-crop / stretch / window scaling as every normal game screen
// ---------------------------------------------------------------------------
static const int kEsRows = 10;
static const int kEsRowH = 35;
static const float kEsRowY0 = 102.0f;
static const int kEsBtnY = 524;
static const int kEsBtnH = 46;

/* art assets copied from the free-save reference mod (plain images only, no code):
   mod_source\es\bg.jpg  = Challenge_Background.jpg
   mod_source\es\btn.png = SeedChooser_Button.png      (brown row buttons)
   mod_source\es\bl.png / bm.png / br.png = button_left/middle/right.png (stone buttons) */
static Bitmap* g_esArtBg = NULL; static Bitmap* g_esArtBtn = NULL;
static Bitmap* g_esArtBl = NULL; static Bitmap* g_esArtBm = NULL; static Bitmap* g_esArtBr = NULL;
static Bitmap* g_esArtCb0 = NULL; static Bitmap* g_esArtCb1 = NULL;
static Bitmap* EsArt(Bitmap** slot, const wchar_t* file) {
    if (*slot) return *slot;
    Bitmap* b = Bitmap::FromFile(file, FALSE);
    if (b && b->GetLastStatus() != Ok) { delete b; b = NULL; }
    *slot = b;
    return b;
}
static int EsSzFromBig(bool big, float scale) {
    if (!big) return 15;
    return (scale > 1.25f) ? 24 : 18;
}
static float EsTextWidth(const wchar_t* s, int sz) {
    s = LangTextW(s);
    float aw = LangHasCjk(s) ? LangFontxAtlasMeasure(s, (float)sz) : -1.f;
    if (aw >= 0.0f) return aw;
    const unsigned char* adv = (sz == 24) ? kfont24Adv : (sz == 18 ? kfont18Adv : kfont15Adv);
    return GameTextWidth(s, adv);
}
static void EsText(Graphics& g, const wchar_t* s, float x, float y, bool big, float scale, Color fill, bool outline) {
    (void)outline;
    DrawGameTextSz(g, s, x, y, EsSzFromBig(big, scale), fill);
}
static void EsTextC(Graphics& g, const wchar_t* s, float cx, float y, bool big, float scale, Color fill, bool outline) {
    int sz = EsSzFromBig(big, scale);
    float w = EsTextWidth(s, sz);
    EsText(g, s, floorf(cx - w * 0.5f), floorf(y), big, scale, fill, outline);
}static void EsArtButton(Graphics& g, Bitmap* bmp, int x, int y, int w, int h) {
    if (bmp) g.DrawImage(bmp, RectF((REAL)x, (REAL)y, (REAL)w, (REAL)h), 0.0f, 0.0f, (REAL)bmp->GetWidth(), (REAL)bmp->GetHeight(), UnitPixel);
    else { SolidBrush b(Color(255, 160, 114, 62)); SolidBrush d(Color(255, 74, 48, 24)); g.FillRectangle(&d, x, y, w, h); g.FillRectangle(&b, x + 2, y + 2, w - 4, h - 4); }
}
static void EsStoneButton(Graphics& g, int x, int y, int w, int h, const wchar_t* label) {
    Bitmap* bl = EsArt(&g_esArtBl, L"mod_source\\es\\bl.png");
    Bitmap* bm = EsArt(&g_esArtBm, L"mod_source\\es\\bm.png");
    Bitmap* br = EsArt(&g_esArtBr, L"mod_source\\es\\br.png");
    if (bl && bm && br) {
        int lw = 36, rw = 35;
        if (w < lw + rw + 10) { lw = w / 4; rw = w / 4; }
        g.DrawImage(bl, RectF((REAL)x, (REAL)y, (REAL)lw, (REAL)h), 0.0f, 0.0f, 36.0f, 46.0f, UnitPixel);
        if (w > lw + rw) g.DrawImage(bm, RectF((REAL)(x + lw), (REAL)y, (REAL)(w - lw - rw), (REAL)h), 0.0f, 0.0f, 46.0f, 46.0f, UnitPixel);
        g.DrawImage(br, RectF((REAL)(x + w - rw), (REAL)y, (REAL)rw, (REAL)h), 0.0f, 0.0f, 35.0f, 46.0f, UnitPixel);
    } else {
        SolidBrush b(Color(255, 120, 128, 150)); g.FillRectangle(&b, x, y, w, h);
    }
    if (label && label[0]) EsTextC(g, label, x + w * 0.5f, (float)y + (h - 26) * 0.5f, true, 0.9f, Color(255, 124, 206, 132), true);
}
static void EsMsgSet(const char* s) { snprintf(g_esMsg, sizeof(g_esMsg), "%s", s ? s : ""); g_esMsgTick = GetTickCount(); }
static void EsW(const char* s, wchar_t* out, int cap) { if (!out || cap <= 0) return; MultiByteToWideChar(CP_ACP, 0, s ? s : "", -1, out, cap); out[cap - 1] = 0; }
static bool EsNameChar(int c) {
    if (c >= 'a' && c <= 'z') return true;
    if (c >= 'A' && c <= 'Z') return true;
    if (c >= '0' && c <= '9') return true;
    return (c == ' ' || c == '_' || c == '-' || c == '.');
}
static bool EsValidName(const char* s) {
    int n = (int)strlen(s);
    if (n <= 0 || n > 40) return false;
    for (int i = 0; i < n; i++) { if (!EsNameChar((unsigned char)s[i])) return false; }
    if (s[0] == ' ' || s[n - 1] == ' ' || s[0] == '.') return false;
    return true;
}
static void EsMakePath(const char* name, char* out, int cap) { snprintf(out, cap, "userdata\\endless\\%s.dat", name); }

/* the game resolves "userdata\..." to  %COMMONAPPDATA%\PopCap Games\PlantsVsZombies\userdata
   (that is where user1.dat / game1_*.dat live).  Our own file operations must use the same place. */
static char g_esDataDir[400] = {0};
static const char* EsDataDir() {
#ifdef LEAFVZ_QA
    return "userdata";
#endif
    if (g_esDataDir[0]) return g_esDataDir;
    {
        char pd[300] = {0};
        if (GetEnvironmentVariableA("ProgramData", pd, sizeof(pd)) && pd[0]) {
            char c[400]; snprintf(c, sizeof(c), "%s\\PopCap Games\\PlantsVsZombies\\userdata", pd);
            if (GetFileAttributesA(c) != INVALID_FILE_ATTRIBUTES) strcpy(g_esDataDir, c);
        }
    }
    if (g_esDataDir[0]) return g_esDataDir;
    wchar_t base[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_COMMON_APPDATA, NULL, 0, base))) {
        wchar_t full[MAX_PATH * 2] = {0};
        swprintf(full, MAX_PATH * 2, L"%s\\PopCap Games\\PlantsVsZombies\\userdata", base);
        if (GetFileAttributesW(full) != INVALID_FILE_ATTRIBUTES) {
            WideCharToMultiByte(CP_ACP, 0, full, -1, g_esDataDir, sizeof(g_esDataDir), NULL, NULL);
        }
    }
    if (!g_esDataDir[0]) strcpy(g_esDataDir, "userdata");
    return g_esDataDir;
}
static void EsMakeFullPath(const char* name, char* out, int cap) { snprintf(out, cap, "%s\\endless\\%s.dat", EsDataDir(), name); }
static void EsEnsureDir() {
    char d[400];
    snprintf(d, sizeof(d), "%s\\endless", EsDataDir());
    CreateDirectoryA(EsDataDir(), NULL);
    CreateDirectoryA(d, NULL);
}

static void EsRefresh() {
    EsEnsureDir();
    g_esCount = 0;
    WIN32_FIND_DATAA fd;
    char wild[400]; snprintf(wild, sizeof(wild), "%s\\endless\\*.dat", EsDataDir());
    HANDLE h = FindFirstFileA(wild, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            int n = (int)strlen(fd.cFileName);
            if (n <= 4 || _stricmp(fd.cFileName + n - 4, ".dat") != 0) continue;
            int ln = n - 4;
            if (ln >= (int)sizeof g_esNames[0] || strchr(fd.cFileName, '%')) continue;
            memcpy(g_esNames[g_esCount], fd.cFileName, ln); g_esNames[g_esCount][ln] = 0;
            char full[400]; EsMakeFullPath(g_esNames[g_esCount], full, sizeof(full));
            g_esAttr[g_esCount] = GetFileAttributesA(full);
            if (++g_esCount >= 64) break;
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    /* Keep the raw FindFirstFile order: 5077's list page walks the directory
       directly and does not sort the save names. */
    if (g_esScroll > g_esCount - kEsRows) g_esScroll = g_esCount - kEsRows;
    if (g_esScroll < 0) g_esScroll = 0;
}

static void EsCb(Graphics& g, int x, int y, int on) {
    Bitmap* b = EsArt(on ? &g_esArtCb1 : &g_esArtCb0, on ? L"mod_source\\es\\cb1.png" : L"mod_source\\es\\cb0.png");
    if (b) g.DrawImage(b, RectF((REAL)x, (REAL)y, 26.0f, 24.0f), 0.0f, 0.0f, (REAL)b->GetWidth(), (REAL)b->GetHeight(), UnitPixel);
    else { SolidBrush s(on ? Color(255, 60, 150, 70) : Color(255, 84, 48, 22)); g.FillRectangle(&s, x, y, 24, 22); }
}
static void EsField(Graphics& g, int x, int y, int w, const char* text, bool focused, Color ink) {
    SolidBrush dk(Color(255, 92, 70, 40)); SolidBrush bgc(Color(255, 250, 238, 208));
    g.FillRectangle(&dk, x, y, w, 28);
    g.FillRectangle(&bgc, x + 2, y + 2, w - 4, 24);
    if (focused) { Pen p(Color(255, 40, 140, 40), 2.0f); g.DrawRectangle(&p, x, y, w, 28); }
    if (text && text[0]) { wchar_t w[80]; EsW(text, w, 80); EsText(g, w, (float)(x + 6), (float)(y + 3), false, 1.0f, ink, false); }
}
static void EsHl(Graphics& g, int x, int y, int w, int h) {
    bool hover = g_esCurMx >= x && g_esCurMx < x + w && g_esCurMy >= y && g_esCurMy < y + h;
    bool press = ((GetTickCount() - g_esPressTick) < 160) && g_esPressX >= x && g_esPressX < x + w && g_esPressY >= y && g_esPressY < y + h;
    if (hover || press) {
        Pen p(press ? Color(255, 255, 236, 120) : Color(255, 255, 255, 210), press ? 3.0f : 2.0f);
        g.DrawRectangle(&p, x, y, w, h);
    }
}
static void EsInputReset(const char* init) {
    g_esInLen = 0; g_esInput[0] = 0;
    if (init) { g_esInLen = (int)strlen(init); if (g_esInLen > 50) g_esInLen = 50; memcpy(g_esInput, init, g_esInLen); g_esInput[g_esInLen] = 0; }
}
static void EsInputAppend(int c) { if (g_esInLen < 50) { g_esInput[g_esInLen++] = (char)c; g_esInput[g_esInLen] = 0; } }

static void EsOpenManager() {
    if (!g_esApp) g_esApp = g_lawnApp;
    EsRefresh();
    g_esState = 1; g_esSel = -1; g_esScroll = 0; g_esMsg[0] = 0;
    g_esMsgTick = 0;
    g_esOpen = 1;
    LOG("freesave: manager opened (%d saves) app=%p", g_esCount, g_esApp);
}

/* R6E/M6E free-save boards use the two stock roof backgrounds (4/5) with row 5
   NORMAL.  Free-save D6E/N6E use backgrounds 10/11, so this pair identifies a
   manager-created R6E/M6E save after a load without adding a challenge record
   or changing the direct Limbo R6E/M6E save numbering. */
static int EsFreeSixRowModeFromBoard(void* b) {
    if (!b || IsBadReadPtr(b, 0x600)) return 0;
    int bg = *(int*)((char*)b + 0x554C);
    int* rr = (int*)((char*)b + 0x5D8);
    /* FLE manager saves share stock Pool bg 2 with PE, but mode 9 persisted
       row types: rows 0..4 water (2), row 5 land (1).  PRE manager saves also
       use bg 2 with the reversed pattern {2,2,1,1,2,2}.  Stock Pool saves have
       {1,1,2,2,1,1}, so both patterns are unambiguous. */
    if (bg == 2 && HasReversedPoolRows(rr)) return 10;
    if (bg == 2 && HasFloodRows(rr)) return 9;
    /* MG6E manager saves use MGE's stock background 6 with all six rows NORMAL.
       Stock MGE (and the manager's plain "Mushroom" background) leave row 5 DIRT,
       so this full six-row grass pattern is unambiguous. */
    if (bg == 6 && HasSixNormalRows(rr)) return 11;
    if (bg != 4 && bg != 5) return 0;
    if (rr[5] != 1) return 0;
    return bg == 4 ? 7 : 8;
}

/* runs on the game thread (from HookWndProc, WM_APP+0x52): starts the free-save challenge (seq 13).
   g_esPath is the file GetSavedGameName will return while g_esFreeOn is set. */
// The free-save manager uses Pool Endless for every background. Keep the
// display name separate from g_moonMode (geometry, rules and score routing).
static int g_esTitleMode = 0;
static int EsTitleModeForBackground(int bg) {
    // Stock backgrounds 5..9: Moon, Mushroom, Zen, Aquarium, Wisdom Tree.
    static const int modes[] = {0,0,0,0,0,1,2,4,3,0,5,6,7,8,9,10,11};
    return bg >= 0 && bg < (int)(sizeof modes / sizeof *modes) ? modes[bg] : 0;
}
static void EsStartChallengeNow(int isNew) {
    if (!isNew) {
        InterlockedExchange(&g_esCreateBgActive, 0);
        g_esUnlim = 0;
    }
    if (!g_esApp) g_esApp = g_lawnApp;
    if (!g_esApp) { EsMsgSet("no app pointer"); return; }
    void* app = g_esApp;
    int rawBg = g_esBgChoice;
    int managerMode = 0;
    if (isNew) {
        if (rawBg == 12) managerMode = 7;
        else if (rawBg == 13) managerMode = 8;
        else if (rawBg == 14) managerMode = 9;
        else if (rawBg == 15) managerMode = 10;
        else if (rawBg == 16) managerMode = 11;
    }
    LOG("freesave: start %s via StartChallenge(13) file=%s", isNew ? "new" : "load", g_esPath);
    /* 5077 New_SelectBoard after its wait: call 0x44FD00 to clear the challenge
       screen, then StartChallenge(0x0D, arg2) with arg2=0 for create / 1 for
       load.  Calling ChallengeScreen::ButtonPress(212) on a recreated screen
       entered a modal wait that never pumped/drew the board; the direct call is
       what the 5077 manager does. */
    ModeNote(NULL, 13);   /* resets g_moonMode/titles; g_esKeepFree preserves g_esFreeOn */
    g_esTitleMode = isNew ? EsTitleModeForBackground(rawBg) : 0;
    /* The manager's Create page uses its own background indices.  R6E/M6E are
       the two new entries (12/13); the engine only knows stock backgrounds 4/5,
       so map them here.  The direct Limbo R6E/M6E records/sequences are not
       involved: g_esFreeOn keeps every save/load on userdata\endless\<name>.dat. */
    if (managerMode) {
        g_moonMode = managerMode;
        g_esBgChoice = (managerMode == 7 ? 4 : (managerMode == 8 ? 5 :
                       (managerMode == 11 ? 6 : 2)));
        LOG("freesave: manager create %s rawbg=%d -> boardbg=%d mode=%d",
            managerMode == 7 ? "R6E" : (managerMode == 8 ? "M6E" :
            (managerMode == 9 ? "FLE" : (managerMode == 10 ? "PRE" : "MG6E"))),
            rawBg, g_esBgChoice, g_moonMode);
    }
    ApplyModeTitles();
    __asm__ __volatile__(
        "movl %0, %%esi\n\t"
        "movl $0x44fd00, %%eax\n\t"
        "call *%%eax\n\t"
        :: "r"(app) : "eax", "ecx", "edx", "esi", "memory");
    int loadArg = isNew ? 0 : 1;   /* StartChallenge arg2: 0=new, 1=load */
    /* While a manager save is being loaded, the worker thread's stock-RE row
       cleanup could otherwise see the persisted R6E row5 (NORMAL) before this
       function restores mode 7 and clear it.  Only the load window is guarded. */
    InterlockedExchange(&g_esLoadProbe, isNew ? 0 : 1);
    __asm__ __volatile__(
        "movl %0, %%esi\n\t"
        "pushl %1\n\t"
        "pushl $0x0D\n\t"
        "movl $0x44f560, %%eax\n\t"
        "call *%%eax\n\t"
        :: "r"(app), "r"(loadArg) : "eax", "ecx", "edx", "esi", "memory");
    InterlockedExchange(&g_esCreateBgActive, 0);
    void* b = *(void**)((char*)app + 0x768);
    LOG("freesave: StartChallenge returned board=%p", b);
    /* A loaded manager save has no Create-page selection to consult.  Detect an
       R6E/M6E board from its persisted background + row 5, then restore the same
       mode value the direct R6E/M6E paths use for the geometry/image hooks. */
    if (g_esFreeOn && b && !IsBadReadPtr(b, 0x600)) {
        int got = EsFreeSixRowModeFromBoard(b);
        int bg = *(int*)((char*)b + 0x554C);
        int r5 = *((int*)((char*)b + 0x5D8) + 5);
        if (got) {
            int r0 = *((int*)((char*)b + 0x5D8) + 0);
            int r2 = *((int*)((char*)b + 0x5D8) + 2);
            int expectedBg = (got == 7 ? 4 : (got == 8 ? 5 : (got == 11 ? 6 : 2)));
            if (g_moonMode != got || g_esBgChoice != expectedBg) {
                if (got == 9)
                    LOG("freesave: detected FLE save (bg=%d row0=%d row5=%d), mode=%d -> 9",
                        bg, r0, r5, g_moonMode);
                else if (got == 10)
                    LOG("freesave: detected PRE save (bg=%d row0=%d row2=%d row5=%d), mode=%d -> 10",
                        bg, r0, r2, r5, g_moonMode);
                else if (got == 11)
                    LOG("freesave: detected MG6E save (bg=%d rows=1,1,1,1,1,1), mode=%d -> 11",
                        bg, g_moonMode);
                else
                    LOG("freesave: detected %s save (bg=%d row5=%d), mode=%d -> %d",
                        got == 7 ? "R6E" : "M6E", bg, r5, g_moonMode, got);
            }
            g_moonMode = got;
            g_esBgChoice = expectedBg;
        } else if (!isNew && (g_moonMode == 7 || g_moonMode == 8 || g_moonMode == 9 || g_moonMode == 10 || g_moonMode == 11)) {
            g_moonMode = 0;
        } else if (isNew && managerMode) {
            LOG("freesave: WARNING manager create %s did not take: bg=%d row5=%d mode=%d",
                managerMode == 7 ? "R6E" : (managerMode == 8 ? "M6E" :
                (managerMode == 9 ? "FLE" : (managerMode == 10 ? "PRE" : "MG6E"))),
                bg, r5, g_moonMode);
        }
        if (!isNew) g_esTitleMode = got ? got : EsTitleModeForBackground(bg);
        ApplyModeTitles();
    }
    if (!isNew && b && g_esFreeOn && !IsBadReadPtr(b, 0x5777)) {
        g_esUnlim = ((BYTE*)b)[0x5775] == 1;
        if (g_esUnlim) *(int*)((char*)b + 0x5560) = 9990;
        LOG("freesave: restored board UnlimitedSun=%d", g_esUnlim);
    }
    InterlockedExchange(&g_esLoadProbe, 0);
    if (isNew && b && !IsBadReadPtr(b, 0x5600)) {
        EsApplyToBoard(b);
    }
}
/* Start the challenge on the next game message after the modal unwinds. */
static void EsStartChallenge(int isNew) {
    g_esOpen = 0;
    g_esFreeOn = 1;
    InterlockedExchange(&g_esCreateBgActive, isNew ? 1 : 0);
    if (isNew) { g_esPendFlags = (g_esNewFlags >= 0 ? g_esNewFlags : 0); g_esPendSun = (g_esNewSun >= 0 ? g_esNewSun : 50); }
    else { g_esPendFlags = -1; g_esPendSun = -1; }
    g_esStartNew = isNew;
    InterlockedExchange(&g_esKeepFree, 1);
    InterlockedExchange(&g_esStartReq, 1);
    LOG("freesave: request %s: seq13 file=%s", isNew ? "new" : "load", g_esPath);
    if (g_game && IsWindow(g_game)) PostMessageW(g_game, WM_APP + 0x52, 0, 0);
    else { InterlockedExchange(&g_esStartReq, 0); EsStartChallengeNow(isNew); }
}
/* Native 5077 manager: arm the pending start but keep the manager screen open.
   The screen is ended with Screen::SetResult and WaitForResult removes it; the
   result handler then calls EsStartChallengeNow from the game thread. */
static void EsPrepareStart(int isNew) {
    g_esFreeOn = 1;
    InterlockedExchange(&g_esCreateBgActive, isNew ? 1 : 0);
    if (isNew) { g_esPendFlags = (g_esNewFlags >= 0 ? g_esNewFlags : 0); g_esPendSun = (g_esNewSun >= 0 ? g_esNewSun : 50); }
    else { g_esPendFlags = -1; g_esPendSun = -1; }
    g_esStartNew = isNew;
    InterlockedExchange(&g_esKeepFree, 1);
    InterlockedExchange(&g_esStartReq, 0);
    LOG("freesave: prepare %s: seq13 file=%s", isNew ? "new" : "load", g_esPath);
}

static void EsApplyToBoard(void* b) {
    if (!b || IsBadReadPtr(b, 0x5600)) return;
    int flags = g_esPendFlags, sun = g_esPendSun;

    /* 5077 New_SelectBoard board-application order: board option bytes first,
       then sun, then the challenge flags / 0x425840 init, then zombie states
       and the 0x40ABEF board-finish init. */
    if (!IsBadWritePtr((char*)b + 0x5774, 4)) {
        /* 5077 board fields: +0x5774=!DropGold, +0x5775=UnlimitedSun, +0x5776=!Fogable */
        ((unsigned char*)b)[0x5774] = (unsigned char)(g_esGold ? 0 : 1);
        ((unsigned char*)b)[0x5775] = (unsigned char)(g_esUnlim ? 1 : 0);
        /* 5077: board+0x5776 = !Create_List_SetFog (0 when Fogable is checked) */
        ((unsigned char*)b)[0x5776] = (unsigned char)(g_esFogable ? 0 : 1);
    }
    if (g_esUnlim) sun = 9990;
    if (sun >= 0) *(int*)((char*)b + 0x5560) = sun;
    void* ch = *(void**)((char*)b + 0x160);
    if (ch && !IsBadReadPtr(ch, 0x80)) {
        int half = flags / 2;
        *(int*)((char*)ch + 0x6c) = half;
        *(int*)((char*)b + 0x553c) = half * 20;
        if (g_sbFn425840) {
            /* 5077: pushad; esi=[board+0x160]; call 0x425840; popad */
            __asm__ __volatile__(
                "movl %0, %%ecx\n\t"
                "call _SbCall425840\n\t"
                :: "r"(ch) : "eax", "ecx", "edx", "cc", "memory");
        }
    }
    if (g_esZombSel && !IsBadWritePtr((char*)b + 0x54d4, 33)) {
        memcpy((char*)b + 0x54d4, g_esZomb, 33);
    }
    if (g_sbJmp40ABEF) {
        /* 5077: jump into 0x40ABEF with EDI=board, EBX=0, ECX=app; the game
           epilogue restores ebx/esi/edi and returns here. */
        __asm__ __volatile__(
            "movl %0, %%ecx\n\t"
            "call _SbInitBoardZombies\n\t"
            :: "r"(b) : "eax", "ecx", "edx", "cc", "memory");
    }
    LOG("freesave: board %p set flags=%d sun=%d zombiesel=%d gold=%d unlim=%d", b, flags, sun, g_esZombSel, g_esGold, g_esUnlim);
    g_esPendFlags = -1; g_esPendSun = -1;
}

static void EsDoRename() {
    if (!EsValidName(g_esInput)) { EsMsgSet("Invalid name"); return; }
    char oldp[400], newp[400];
    EsMakeFullPath(g_esFileName, oldp, sizeof(oldp));
    EsMakeFullPath(g_esInput, newp, sizeof(newp));
    if (GetFileAttributesA(newp) != INVALID_FILE_ATTRIBUTES) { EsMsgSet("A save with this name already exists"); return; }
    if (!MoveFileA(oldp, newp)) { EsMsgSet("Rename failed"); return; }
    EsRefresh(); g_esState = 1; EsMsgSet("Renamed");
}
static void EsDoDelete() {
    char p[400]; EsMakeFullPath(g_esFileName, p, sizeof(p));
    if (!DeleteFileA(p)) { EsMsgSet("Delete failed"); } else EsMsgSet("Deleted");
    EsRefresh(); g_esState = 1;
}

/* ---------- 5077-style "Create A New Save" (page 10) and Zombie List (page 11) ---------- */
static const wchar_t* kEsBgNames[12] = {
    L"Day", L"Night", L"Pool", L"Fog", L"Roof", L"MoonNight",
    L"Mushroom", L"Garden", L"Aquarium", L"Wisdom Tree", L"Day-6Rows", L"Night-6Rows"
};
static const wchar_t* kEsZombNames[33] = {
    L"Zombie", L"Flag Zombie", L"Conehead Zombie",
    L"Buckethead Zombie", L"Pole Vaulting Zombie", L"Newspaper Zombie",
    L"Screen Door Zombie", L"Football Zombie", L"Dancing Zombie",
    L"Backup Dancer", L"Ducky Tube Zombie", L"Snorkel Zombie",
    L"Zomboni", L"Zombie Bobsled Team", L"Dolphin Rider Zombie",
    L"Jack-in-the-Box Zombie", L"Balloon Zombie", L"Digger Zombie",
    L"Pogo Zombie", L"Zombie Yeti", L"Bungee Zombie",
    L"Ladder Zombie", L"Catapult Zombie", L"Gargantuar",
    L"Imp", L"Dr. Zomboss", L"Peashooter Zombie",
    L"Wall-nut Zombie", L"Jalapeno Zombie", L"Gatling Zombie",
    L"Squash Zombie", L"Tall-nut Zombie", L"Giga-gargantuar"
};
static void EsNewSaveInit() {
    g_esNameField[0] = 0; g_esFlagsField[0] = 0; g_esSunField[0] = 0; g_esFocus = 0;
    g_esBgChoice = 0; g_esMowers = 1; g_esRake = 1; g_esGold = 0; g_esUnlim = 0; g_esMode = 0;
    memset(g_esZomb, 0, sizeof(g_esZomb));
    g_esState = 10; g_esScroll = 0; EsMsgSet("");
}
static void EsCreateNewSave() {
    if (!EsValidName(g_esNameField)) { EsMsgSet("Invalid name"); return; }
    char fp[400]; EsMakeFullPath(g_esNameField, fp, sizeof(fp));
    if (GetFileAttributesA(fp) != INVALID_FILE_ATTRIBUTES) { EsMsgSet("A save with this name already exists"); return; }
    long flags = 0;
    for (const char* q = g_esFlagsField; *q; ++q) if (*q >= '0' && *q <= '9') flags = flags * 10 + (*q - '0');
    long sun = 50;
    if (g_esSunField[0]) { sun = 0; for (const char* q = g_esSunField; *q; ++q) if (*q >= '0' && *q <= '9') sun = sun * 10 + (*q - '0'); }
    if (flags < 0) flags = 0; if (flags > 99999) flags = 99999;
    if (sun < 0) sun = 0; if (sun > 99999) sun = 99999;
    g_esNewFlags = (int)flags; g_esNewSun = (int)sun;
    { int any = 0; for (int i = 0; i < 33; i++) if (g_esZomb[i]) any = 1; g_esZombSel = any; }
    strcpy(g_esFileName, g_esNameField);
    EsMakePath(g_esNameField, g_esPath, sizeof(g_esPath));
    LOG("freesave: create name=%s flags=%d sun=%d bg=%d mower=%d rake=%d gold=%d unlim=%d mode=%d", g_esNameField, (int)flags, (int)sun, g_esBgChoice, g_esMowers, g_esRake, g_esGold, g_esUnlim, g_esMode);
    EsStartChallenge(1);
}
static void EsClickCreate(int dx, int dy) {
    if (dx >= 24 && dx < 324) {
        if (dy >= 100 && dy < 128) { g_esFocus = 1; return; }
        if (dy >= 348 && dy < 376) { g_esFocus = 2; return; }
        if (dy >= 442 && dy < 470) { g_esFocus = 3; return; }
    }
    if (dy >= 136 && dy < 166) {
        if (dx >= 24 && dx < 128) {
            g_esMode = 0; g_esMowers = 1; g_esRake = 1; g_esGold = 1; g_esUnlim = 0;
            memset(g_esZomb, 0, sizeof(g_esZomb));
            return;
        }
        if (dx >= 136 && dx < 246) {
            static const int kMode2Zombies[] = { 0, 1, 2, 3, 7, 15, 20, 21, 22, 23, 32 };
            g_esMode = 1; g_esMowers = 0; g_esRake = 0; g_esGold = 0; g_esUnlim = 1;
            memset(g_esZomb, 0, sizeof(g_esZomb));
            for (int i = 0; i < (int)(sizeof(kMode2Zombies) / sizeof(kMode2Zombies[0])); i++) g_esZomb[kMode2Zombies[i]] = 1;
            return;
        }
        if (dx >= 254 && dx < 386) { g_esMode = 2; return; }  /* EndlessSet: no-op in the 5077 build */
    }
    if (dy >= 190 && dy < 320) {
        for (int i = 0; i < 12; i++) { int col = i % 3, row = i / 3; int x = 24 + col * 232, y = 194 + row * 32;
            if (dx >= x && dx < x + 210 && dy >= y && dy < y + 30) { g_esBgChoice = i; return; } }
    }
    if (dy >= 384 && dy < 416) {
        int xs[4] = { 24, 196, 330, 486 };
        for (int i = 0; i < 4; i++) if (dx >= xs[i] && dx < xs[i] + 170) {
            if (i == 0) g_esMowers = !g_esMowers; else if (i == 1) g_esRake = !g_esRake; else if (i == 2) g_esGold = !g_esGold; else g_esUnlim = !g_esUnlim;
            return;
        }
    }
    if (dy >= 472 && dy < 514) { g_esState = 11; g_esFocus = 0; return; }
    if (dy >= 524 && dy < 570) {
        if (dx >= 24 && dx < 144) { EsCreateNewSave(); return; }
        if (dx >= 700 && dx < 796) { EsDismiss(); return; }
    }
    g_esFocus = 0;
}
static void EsClickZombies(int dx, int dy) {
    for (int i = 0; i < 33; i++) { int col = i % 3, row = i / 3; int x = 24 + col * 242, y = 122 + row * 34;
        if (dx >= x && dx < x + 230 && dy >= y && dy < y + 30) { g_esZomb[i] ^= 1; return; } }
    if (dy >= 516 && dy < 562) {
        if (dx >= 24 && dx < 144) { EsCreateNewSave(); return; }
        if (dx >= 700 && dx < 796) { EsDismiss(); return; }
    }
}
static void EsDrawCreatePage(Graphics& g, Color ink, Color dim, Color white, Bitmap* btn) {
    EsText(g, L"Save Name:", 24.0f, 74.0f, false, 1.0f, white, false);
    EsField(g, 24, 100, 300, g_esNameField, g_esFocus == 1, white);
    EsHl(g, 24, 100, 300, 28);
    EsArtButton(g, btn, 24, 136, 104, 30); EsTextC(g, L"Use Mode I", 76.0f, 141.0f, false, 1.0f, white, true); EsHl(g, 24, 136, 104, 30);
    EsArtButton(g, btn, 136, 136, 110, 30); EsTextC(g, L"Use Mode II", 191.0f, 141.0f, false, 1.0f, white, true); EsHl(g, 136, 136, 110, 30);
    EsArtButton(g, btn, 254, 136, 132, 30); EsTextC(g, L"EndlessSet", 320.0f, 141.0f, false, 1.0f, white, true); EsHl(g, 254, 136, 132, 30);
    EsText(g, L"Set Background:", 24.0f, 172.0f, false, 1.0f, white, false);
    for (int i = 0; i < 12; i++) {
        int col = i % 3, row = i / 3; int x = 24 + col * 232, y = 194 + row * 32;
        EsCb(g, x, y, g_esBgChoice == i);
        EsText(g, kEsBgNames[i], (float)x + 30.0f, (float)y + 2.0f, false, 0.95f, white, false);
        EsHl(g, x, y, 200, 30);
    }
    EsText(g, L"SetFlags:", 24.0f, 326.0f, false, 1.0f, white, false);
    EsField(g, 24, 348, 300, g_esFlagsField, g_esFocus == 2, white);
    EsHl(g, 24, 348, 300, 28);
    {
        int xs[4] = { 24, 196, 330, 486 };
        int on[4] = { g_esMowers, g_esRake, g_esGold, g_esUnlim };
        const wchar_t* nm[4] = { L"LawnMowers", L"Rake", L"Drop Gold", L"Unlimited Sun" };
        for (int i = 0; i < 4; i++) {
            EsCb(g, xs[i], 386, on[i]);
            EsText(g, nm[i], (float)xs[i] + 30.0f, 388.0f, false, 0.95f, white, false);
            EsHl(g, xs[i], 386, 170, 30);
        }
    }
    EsText(g, L"Define Sun:", 24.0f, 420.0f, false, 1.0f, white, false);
    EsField(g, 24, 442, 300, g_esSunField, g_esFocus == 3, white);
    EsHl(g, 24, 442, 300, 28);
    EsText(g, L"Zombie List:", 24.0f, 472.0f, false, 1.0f, white, false);
    EsText(g, L"(If None is selected,it will be natural)", 24.0f, 494.0f, false, 0.9f, white, false);
    EsHl(g, 24, 472, 400, 44);
    EsArtButton(g, btn, 24, 524, 120, 30); EsTextC(g, L"Create", 84.0f, 529.0f, false, 1.0f, white, true); EsHl(g, 24, 524, 120, 30);
    EsStoneButton(g, 700, 524, 96, 46, L"Close"); EsHl(g, 700, 524, 96, 46);
    if (g_esMsg[0] && (GetTickCount() - g_esMsgTick) < 4000) {
        wchar_t wm[160]; EsW(g_esMsg, wm, 160);
        EsText(g, wm, 350.0f, 530.0f, false, 1.0f, Color(255, 170, 30, 30), false);
    }
}
static void EsDrawZombiePage(Graphics& g, Color ink, Color dim, Color white, Bitmap* btn) {
    EsText(g, L"Zombie List:", 24.0f, 72.0f, false, 1.0f, white, false);
    EsText(g, L"(If None is selected,it will be natural)", 24.0f, 94.0f, false, 0.9f, white, false);
    for (int i = 0; i < 33; i++) {
        int col = i % 3, row = i / 3; int x = 24 + col * 242, y = 122 + row * 34;
        EsCb(g, x, y, g_esZomb[i]);
        EsText(g, LangIsZh() ? kLangZhZombieNames[i] : kEsZombNames[i],
               (float)x + 30.0f, (float)y + 2.0f, false, 0.9f, white, false);
        EsHl(g, x, y, 230, 30);
    }
    EsArtButton(g, btn, 24, 520, 120, 30); EsTextC(g, L"Create", 84.0f, 525.0f, false, 1.0f, white, true); EsHl(g, 24, 520, 120, 30);
    EsStoneButton(g, 700, 516, 96, 46, L"Close"); EsHl(g, 700, 516, 96, 46);
}
static bool EsScreenToCanvas(POINT sp, int* cx, int* cy) {
    if (!g_game || !IsWindow(g_game)) return false;
    POINT q = sp; ScreenToClient(g_game, &q);
    RECT box; CanvasBox(g_game, &box);
    double sx, sy; GetScales(&sx, &sy);
    if (sx <= 0.0 || sy <= 0.0) return false;
    *cx = (int)((q.x - box.left) / sx);
    *cy = (int)((q.y - box.top) / sy);
    return true;
}

static void EsClick(int cx, int cy) {
    if (!g_esOpen) return;
    float dx = (float)cx;
    float dy = (float)cy;
    if (g_esState == 10) { EsClickCreate((int)dx, (int)dy); return; }
    if (g_esState == 11) { EsClickZombies((int)dx, (int)dy); return; }
    if (g_esState == 1) {
        if (dy >= kEsRowY0 && dy < kEsRowY0 + kEsRows * kEsRowH) {
            int i = (int)((dy - kEsRowY0) / kEsRowH);
            int ry = (int)kEsRowY0 + i * kEsRowH;
            int idx = g_esScroll + i;
            if (idx < 0 || idx >= g_esCount) return;
            if (dy - ry >= 30) return;
            if (dx >= 283 && dx < 361) {
                EsMakePath(g_esNames[idx], g_esPath, sizeof(g_esPath));
                EsStartChallenge(0);
            } else if (dx >= 410 && dx < 486) {
                char p[400]; EsMakeFullPath(g_esNames[idx], p, sizeof(p));
                DWORD a = GetFileAttributesA(p);
                if (a != INVALID_FILE_ATTRIBUTES) {
                    DWORD na = (a & FILE_ATTRIBUTE_READONLY) ? (a & ~FILE_ATTRIBUTE_READONLY) : (a | FILE_ATTRIBUTE_READONLY);
                    if (SetFileAttributesA(p, na)) { g_esAttr[idx] = na; EsMsgSet((na & FILE_ATTRIBUTE_READONLY) ? "Locked (read-only)" : "Unlocked"); }
                }
            } else if (dx >= 524 && dx < 607) {
                strcpy(g_esFileName, g_esNames[idx]);
                EsInputReset(g_esNames[idx]);
                g_esState = 5;
            } else if (dx >= 634 && dx < 717) {
                strcpy(g_esFileName, g_esNames[idx]);
                g_esState = 6;
            }
        } else if (dy >= kEsBtnY && dy < kEsBtnY + kEsBtnH) {
            if (dx >= 228 && dx < 608) { EsNewSaveInit(); }
            else if (dx >= 700 && dx < 796) EsDismiss();
        }
    }
}
static bool EsCharInput(int ch) {
    if (!g_esOpen || g_esState != 10 || g_esFocus == 0) return false;
    if (ch < 32 || ch > 126) return true;   /* swallow IME control chars */
    char* buf = NULL; int maxLen = 0;
    if (g_esFocus == 1) { buf = g_esNameField; maxLen = 40; }
    else if (g_esFocus == 2) { buf = g_esFlagsField; maxLen = 6; }
    else if (g_esFocus == 3) { buf = g_esSunField; maxLen = 6; }
    if (!buf) return false;
    int c = ch;
    if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    if (g_esFocus == 1) { if (!EsNameChar(c)) return true; }
    else { if (c < '0' || c > '9') return true; }
    int n = (int)strlen(buf);
    if (n < maxLen) { buf[n] = (char)c; buf[n + 1] = 0; }
    return true;
}
static bool EsKey(int vk) {
    if (!g_esOpen) return false;
    if (g_esState == 10) {
        if (vk == VK_ESCAPE) { if (g_esFocus) { g_esFocus = 0; return true; } g_esState = 1; return true; }
        if (vk == VK_RETURN) { if (g_esFocus) { g_esFocus = 0; return true; } EsCreateNewSave(); return true; }
        char* buf = NULL; int maxLen = 0;
        if (g_esFocus == 1) { buf = g_esNameField; maxLen = 40; }
        else if (g_esFocus == 2) { buf = g_esFlagsField; maxLen = 6; }
        else if (g_esFocus == 3) { buf = g_esSunField; maxLen = 6; }
        if (vk == VK_BACK) {
            if (buf) { int n = (int)strlen(buf); if (n > 0) buf[n - 1] = 0; }
            return true;
        }
        if (g_esFocus == 0) return false;
        return false;   /* printable characters are appended from WM_CHAR */
    }
    if (g_esState == 11) {
        if (vk == VK_ESCAPE) { g_esState = 10; return true; }
        if (vk == VK_RETURN) { EsCreateNewSave(); return true; }
        return false;
    }
    if (g_esState == 1) {
        if (vk == VK_ESCAPE) { EsDismiss(); return true; }
        else if (vk == VK_UP) { if (g_esScroll > 0) g_esScroll--; return true; }
        else if (vk == VK_DOWN) { if (g_esScroll < g_esCount - kEsRows) g_esScroll++; return true; }
        else if (vk == VK_PRIOR) { g_esScroll -= kEsRows; if (g_esScroll < 0) g_esScroll = 0; return true; }
        else if (vk == VK_NEXT) { g_esScroll += kEsRows; if (g_esScroll > g_esCount - kEsRows) g_esScroll = g_esCount - kEsRows; if (g_esScroll < 0) g_esScroll = 0; return true; }
        return false;
    }
    if (g_esState == 2 || g_esState == 5) {
        if (vk == VK_ESCAPE) { g_esState = 1; return true; }
        if (vk == VK_BACK) { if (g_esInLen > 0) g_esInput[--g_esInLen] = 0; return true; }
        if (vk == VK_RETURN) {
            if (!EsValidName(g_esInput)) { EsMsgSet("Invalid name"); return true; }
            if (g_esState == 5) { EsDoRename(); return true; }
            char p[400]; EsMakeFullPath(g_esInput, p, sizeof(p));
            if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) { EsMsgSet("A save with this name already exists"); return true; }
            strcpy(g_esFileName, g_esInput);
            EsInputReset(""); g_esState = 3; EsMsgSet("");
            return true;
        }
        int c = vk;
        if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
        if (!EsNameChar(c)) return false;
        EsInputAppend(c);
        return true;
    }
    if (g_esState == 3 || g_esState == 4) {
        int d = -1;
        if (vk >= '0' && vk <= '9') d = vk - '0';
        else if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) d = vk - VK_NUMPAD0;
        if (vk == VK_ESCAPE) { g_esState = (g_esState == 3 ? 2 : 3); EsInputReset(""); return true; }
        if (vk == VK_BACK) { if (g_esInLen > 0) g_esInput[--g_esInLen] = 0; return true; }
        if (vk == VK_RETURN) {
            int v = 0;
            for (int i = 0; i < g_esInLen; i++) v = v * 10 + (g_esInput[i] - '0');
            if (g_esState == 3) {
                if (v > 99) v = 99;
                g_esNewFlags = v;
                EsInputReset(""); g_esState = 4;
            } else {
                if (g_esInLen == 0) v = -1;
                if (v > 9999) v = 9999;
                g_esNewSun = v;
                char path[300]; EsMakePath(g_esFileName, path, sizeof(path));
                strcpy(g_esPath, path);
                EsStartChallenge(1);
            }
            return true;
        }
        if (d >= 0) { EsInputAppend('0' + d); return true; }
        return false;
    }
    if (g_esState == 6) {
        if (vk == VK_RETURN || vk == 'Y') EsDoDelete();
        else if (vk == VK_ESCAPE || vk == 'N') g_esState = 1;
    }
}

static void EsDraw(HDC hdc) {
    if (!g_esOpen || !hdc) return;
    Graphics g(hdc);
    g.SetSmoothingMode(SmoothingModeNone);
    g.SetInterpolationMode(InterpolationModeNearestNeighbor);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    { SolidBrush blk(Color(255, 0, 0, 0)); g.FillRectangle(&blk, 0, 0, 1068, 600); }
    Bitmap* bg = EsArt(&g_esArtBg, L"mod_source\\es\\bg.jpg");
    SolidBrush paper(Color(255, 236, 222, 190));
    if (bg) g.DrawImage(bg, RectF(0.0f, 0.0f, 800.0f, 600.0f), 0.0f, 0.0f, (REAL)bg->GetWidth(), (REAL)bg->GetHeight(), UnitPixel);
    else g.FillRectangle(&paper, 0, 0, 800, 600);
    Color ink(255, 62, 40, 20);
    Color dim(255, 120, 96, 70);
    Color white(255, 255, 255, 255);
    EsTextC(g, L"ENDLESS", 398.0f, 20.0f, true, 1.55f, Color(255, 255, 255, 255), true);
    Bitmap* btn = EsArt(&g_esArtBtn, L"mod_source\\es\\btn.png");
    /* hover / press feedback (the same kind of highlight a normal game button gives) */
    POINT cp = {0,0}; int pmx = 0, pmy = 0; bool hasM = false;
    if (GetCursorPos(&cp) && EsScreenToCanvas(cp, &pmx, &pmy)) hasM = (pmx >= 0 && pmy >= 0 && pmx < 800 && pmy < 600);
    bool pressedNow = (GetTickCount() - g_esPressTick) < 160;
    auto hl = [&](int rx, int ry, int rw, int rh) {
        bool hover = hasM && pmx >= rx && pmx < rx + rw && pmy >= ry && pmy < ry + rh;
        bool press = pressedNow && g_esPressX >= rx && g_esPressX < rx + rw && g_esPressY >= ry && g_esPressY < ry + rh;
        if (hover || press) {
            Pen p(press ? Color(255, 255, 236, 120) : Color(255, 255, 255, 210), press ? 3.0f : 2.0f);
            g.DrawRectangle(&p, rx, ry, rw, rh);
        }
    };
    g_esCurMx = hasM ? pmx : -1; g_esCurMy = hasM ? pmy : -1;
    if (g_esState == 10) { EsDrawCreatePage(g, ink, dim, white, btn); return; }
    if (g_esState == 11) { EsDrawZombiePage(g, ink, dim, white, btn); return; }
    for (int i = 0; i < kEsRows; i++) {
        int idx = g_esScroll + i;
        if (idx >= g_esCount) break;
        int ry = (int)kEsRowY0 + i * kEsRowH;
        wchar_t wn[80]; EsW(g_esNames[idx], wn, 80);
        EsText(g, wn, 46.0f, (float)(ry + 3), true, 0.95f, white, true);
        EsArtButton(g, btn, 283, ry, 78, 30);
        EsTextC(g, L"Load", 322.0f, (float)(ry + 5), true, 0.85f, white, true);
        bool locked = (g_esAttr[idx] & FILE_ATTRIBUTE_READONLY) != 0;
        EsArtButton(g, btn, 410, ry, 76, 30);
        EsTextC(g, locked ? L"Unlock" : L"Lock", 448.0f, (float)(ry + 5), true, 0.85f, white, true);
        EsArtButton(g, btn, 524, ry, 83, 30);
        EsTextC(g, L"Rename", 565.0f, (float)(ry + 5), true, 0.85f, white, true);
        EsArtButton(g, btn, 634, ry, 83, 30);
        EsTextC(g, L"Delete", 675.0f, (float)(ry + 5), true, 0.85f, white, true);
        hl(283, ry, 78, 30); hl(410, ry, 76, 30); hl(524, ry, 83, 30); hl(634, ry, 83, 30);
    }
    if (g_esCount == 0) EsText(g, L"No saves yet - click CREATE A NEW SAVE...", 70.0f, 290.0f, false, 1.0f, dim, false);
    if (g_esMsg[0] && (GetTickCount() - g_esMsgTick) < 4000) {
        wchar_t wm[160]; EsW(g_esMsg, wm, 160);
        EsText(g, wm, 24.0f, 494.0f, false, 1.0f, Color(255, 170, 30, 30), false);
    }
    {
        int shown = g_esCount > kEsRows ? kEsRows : g_esCount;
        wchar_t sc[64];
        if (g_esCount > 0) swprintf(sc, 64, L"%d-%d / %d", g_esScroll + 1, g_esScroll + shown, g_esCount);
        else wcscpy(sc, L"0 / 0");
        EsText(g, sc, 610.0f, 26.0f, false, 1.0f, dim, false);
    }
    EsStoneButton(g, 228, kEsBtnY, 380, kEsBtnH, L"Create A New Save...");
    EsStoneButton(g, 700, kEsBtnY, 96, kEsBtnH, L"Close");
    hl(228, kEsBtnY, 380, kEsBtnH); hl(700, kEsBtnY, 96, kEsBtnH);

    if (g_esState >= 2 && g_esState <= 6) {
        SolidBrush dk(Color(255, 80, 56, 30));
        SolidBrush pp(Color(255, 244, 234, 208));
        g.FillRectangle(&dk, 166, 146, 468, 262);
        g.FillRectangle(&pp, 170, 150, 460, 254);
        const wchar_t* title = L"";
        if (g_esState == 2) title = L"New Save - name";
        else if (g_esState == 3) title = L"Flags number (0 - 99)";
        else if (g_esState == 4) title = L"Starting sun (0 - 9999)";
        else if (g_esState == 5) title = L"Rename save";
        else if (g_esState == 6) title = L"Delete save";
        EsTextC(g, title, 400.0f, 164.0f, true, 1.3f, ink, true);
        if (g_esState == 6) {
            wchar_t wd[160]; wchar_t wn[80]; EsW(g_esFileName, wn, 80);
            swprintf(wd, 160, L"Delete \"%s\" ?", wn);
            EsTextC(g, wd, 400.0f, 240.0f, true, 1.1f, ink, false);
            EsTextC(g, L"Enter = Yes     Esc = No", 400.0f, 320.0f, false, 1.0f, dim, false);
        } else {
            SolidBrush ib(Color(255, 255, 252, 240));
            SolidBrush ibd(Color(255, 110, 84, 50));
            g.FillRectangle(&ibd, 200, 222, 400, 46);
            g.FillRectangle(&ib, 203, 225, 394, 40);
            wchar_t wi[80]; EsW(g_esInput, wi, 80);
            EsText(g, wi, 216.0f, 234.0f, true, 1.15f, ink, false);
            const wchar_t* hint = L"";
            if (g_esState == 2) hint = L"letters / digits / space _ - .    Enter = OK   Esc = cancel";
            else if (g_esState == 3) hint = L"digits, empty = 0    Enter = OK   Esc = back";
            else if (g_esState == 4) hint = L"digits, empty = 50    Enter = OK   Esc = back";
            else if (g_esState == 5) hint = L"new name    Enter = OK   Esc = cancel";
            EsTextC(g, hint, 400.0f, 292.0f, false, 1.0f, dim, false);
            if (g_esMsg[0] && (GetTickCount() - g_esMsgTick) < 4000) {
                wchar_t wm[160]; EsW(g_esMsg, wm, 160);
                EsTextC(g, wm, 400.0f, 336.0f, false, 1.0f, Color(255, 170, 30, 30), false);
            }
        }
    }
}
// ---------------------------------------------------------------------------
/* ---------------- native 5077-style Screen (Window_SelectBoard) ---------------- */
/* vtable copied from 5077 (0x7944CE): plain Screen methods + our four overrides.
   slots: 0x58 Update, 0x68 Draw, 0xDC MouseUp, 0xEC MouseWheel */
extern "C" {
void SbUpdateThunk();
void SbDrawThunk();
void SbMouseUpThunk();
void SbMouseWheelThunk();
void SbDrawC(void* self, void* g);
void SbUpdateC(void* self);
void SbMouseUpC(void* self, int x, int y, int a, int b);
void SbMouseWheelC(void* self, int delta);
}
static void* SbVtable[] = {
    (void*)0x456E80, (void*)0x537010, (void*)0x537030, (void*)0x5370A0,
    (void*)0x5371C0, (void*)0x537160, (void*)0x539D90, (void*)0x536FB0,
    (void*)0x539D90, (void*)0x5374F0, (void*)0x537510, (void*)0x5376B0,
    (void*)0x537780, (void*)0x537850, (void*)0x537960, (void*)0x537A90,
    (void*)0x537E90, (void*)0x537BE0, (void*)0x537C20, (void*)0x537C00,
    (void*)0x457160, (void*)0x4571B0, (void*)&SbUpdateThunk, (void*)0x537F60,
    (void*)0x539D90, (void*)0x5380F0, (void*)&SbDrawThunk,  (void*)0x538240,
    (void*)0x538430, (void*)0x5509A0, (void*)0x540C80, (void*)0x5398D0,
    (void*)0x539920, (void*)0x5399C0, (void*)0x5404B0, (void*)0x539B50,
    (void*)0x539AE0, (void*)0x539C90, (void*)0x539DA0, (void*)0x539BD0,
    (void*)0x4573D0, (void*)0x4566F0, (void*)0x539C80, (void*)0x539900,
    (void*)0x539D90, (void*)0x539D10, (void*)0x539D20, (void*)0x539D90,
    (void*)0x539D90, (void*)0x539D90, (void*)0x5509A0, (void*)0x5509A0,
    (void*)0x539E40, (void*)0x540F81, (void*)0x539DD0, (void*)&SbMouseUpThunk,
    (void*)0x539E50, (void*)0x4566F0, (void*)0x540E50, (void*)&SbMouseWheelThunk,
    (void*)0x5398C0, (void*)0x539F40, (void*)0x539EC0, (void*)0x53A050,
    (void*)0x53A0A0, (void*)0x53A0E0, (void*)0x53A100, (void*)0x53A120,
    (void*)0x53A230, (void*)0x53A270, (void*)0x540540, (void*)0x540590,
    (void*)0x5405C0, (void*)0x540750, (void*)0x540FA0, (void*)0x540FB0,
    (void*)0x457230, (void*)0x457320, (void*)0x401000, (void*)0x4572E0,
    (void*)0x539D90, (void*)0x539D90, (void*)0x539D90, (void*)0x483370
};
static void EsDismiss() {
    g_esOpen = 0;
    g_sbScreen = NULL;
    void* app = g_lawnApp ? g_lawnApp : g_esApp;
    if (app && !IsBadReadPtr(app, 0x800)) {
        __asm__ __volatile__("movl %0, %%eax\n\tmovl $0x44feb0, %%edx\n\tcall *%%edx\n\t" :: "r"(app) : "eax", "edx", "ecx", "memory");
        void* wm = *(void**)((char*)app + 0x320);
        if (wm) {
            __asm__ __volatile__("pushl $0\n\tmovl %0, %%ecx\n\tmovl (%%ecx), %%eax\n\tcall *0x20(%%eax)\n\t"
                :: "r"(wm) : "eax", "ecx", "edx", "memory");
        }
    }
}
/* resolve the 5077 [ELSELECT_*] keys to their English LawnStrings values.
   Everything else is passed through to the game's own 0x5195D0. */
static const char* SbResolveKey(const char* key) {
    if (!key) return "";
    for (int i = 0; i < kSbTrTableCount; i++)
        if (strcmp(key, kSbTrTable[i].key) == 0) return LangTextA(kSbTrTable[i].val);
    return key;
}
extern "C" void SbTranslateKeyC(const char* key, void* dest) {
    if (!dest) return;
    if (!key) { SbSetString(dest, ""); return; }
    for (int i = 0; i < kSbTrTableCount; i++) {
        if (strcmp(key, kSbTrTable[i].key) == 0) {
            SbSetString(dest, LangTextA(kSbTrTable[i].val));
            return;
        }
    }
    SbCallOrigTranslate(key, dest);
}
static unsigned char* EnsureShowText() {
    if (g_stInit) return g_stBase;
    g_stInit = 1;
    void* mem = VirtualAlloc(NULL, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    LOG("showtext: alloc %p", mem);
    if (!mem) return NULL;
    memcpy(mem, g_showTextBlob, 435);
    /* Moving the instructions changes the displacement needed to reach the
       original game functions: rel_new = target - (new_instr + 5)
       = rel_old - (new_base - 0x794031).  The only call whose target stays
       inside the blob is ShowTextB -> ShowTextA at 0x7941ce; its original
       rel32 already points at a moved ShowTextA, so it must be left alone. */
    {
        static const int relSites[] = { 0x22, 0x85, 0xa2, 0xde, 0xfb, 0x107, 0x125, 0x177, 0x1a4 };
        int delta = (int)((char*)mem - (char*)0x794031);
        for (int i = 0; i < (int)(sizeof(relSites) / sizeof(relSites[0])); i++) {
            int* pr = (int*)((char*)mem + relSites[i] + 1);
            *pr -= delta;
        }
    }
    /* ShowTextB's call to 0x5195D0 now goes through our localization shim
       (ELSELECT_* keys resolve to the 5077 English strings, all other keys
       fall back to the game's real 0x5195D0). */
    {
        int* pr = (int*)((char*)mem + 0x177 + 1);
        *pr = (int)((char*)&SbTranslateKeyTrampoline - ((char*)mem + 0x177 + 5));
        LOG("showtext: translate shim -> %p", (void*)&SbTranslateKeyTrampoline);
    }
    g_stBase = (unsigned char*)mem;
    LOG("showtext: blob relocated to %p", mem);
    return g_stBase;
}
extern "C" void SbShowTextBAsm(void*, int, int, const char*, int, int, int, int, void*, int, int, void*);
static void SbShowTextBEx(void* g, int x, int y, const char* key, int r, int gr, int b, int a, void* font, int center, int line) {
    unsigned char* base = EnsureShowText();
    if (!base || !g) return;
    SbShowTextBAsm(g, x, y, key, r, gr, b, a, font, center, line, base + 0x134);
}

/* ===================== 5077 Window_SelectBoard UI ===================== */
/* The manager's draw/update logic follows the 5077 Endless Edition code
   exactly: the same images/fonts/data-table layout, the same 800x600
   coordinates, and the same screen+0x16C/0x174 page/scroll fields. */
extern "C" void SbShowTextAAsm(void*, int, int, const char*, int, int, int, int, void*, int, int, void*);
extern "C" void SbDrawImageAsm(void*, void*, int, int);
extern "C" void SbDrawButtonImageAsm(void*, void*, int, int);
extern "C" void SbDrawImage9Asm(void*, void*, int, int, int, int);

static int g_sbBgSel[17] = { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
static int g_sbZombSel[33] = { 0 };
extern "C" {
    int g_sbChkInitGrave = 1;
}
static int g_sbChkFogable = 1;
static int g_sbChkMowers = 1, g_sbChkRake = 1, g_sbChkDropGold = 1, g_sbChkUnlimitedSun = 0;
static char g_sbName[64] = { 0 }, g_sbFlags[32] = { 0 }, g_sbSun[32] = { 0 };

static void* SbImgPtr(DWORD addr) {
    if (IsBadReadPtr((void*)addr, 4)) return NULL;
    void* p = *(void**)addr;
    if (!p || IsBadReadPtr(p, 4)) return NULL;
    return p;
}
static void* SbFontPtr(DWORD addr) {
    if (IsBadReadPtr((void*)addr, 4)) return NULL;
    void* p = *(void**)addr;
    if (!p || IsBadReadPtr(p, 4)) return NULL;
    return p;
}
static bool SbInRect(int mx, int my, int x, int y, int w, int h) {
    return mx >= x && my >= y && mx <= x + w && my <= y + h;
}
static void SbTextRGBA(void* g, int x, int y, const char* s, int r, int gr, int b, int a, void* font, int center, int spacing) {
    if (!g || !s || !s[0] || !font) return;
    s = LangTextA(s);
    unsigned char* base = EnsureShowText();
    if (!base) return;
    SbShowTextAAsm(g, x, y, s, r, gr, b, a, font, center, spacing, base);
}
static void SbTextWhite(void* g, int x, int y, const char* s, void* font, int center, int spacing) {
    SbTextRGBA(g, x, y, s, 255, 255, 255, 255, font, center, spacing);
}
static void SbLabelRGBA(void* g, int x, int y, const char* key, int r, int gr, int b, int a, void* font, int center, int spacing) {
    if (!g || !key || !key[0] || !font) return;
    SbShowTextBEx(g, x, y, key, r, gr, b, a, font, center, spacing);
}
static void SbLabelWhite(void* g, int x, int y, const char* key, void* font, int center, int spacing) {
    SbLabelRGBA(g, x, y, key, 255, 255, 255, 255, font, center, spacing);
}
static void SbDrawImageAt(void* g, DWORD addr, int x, int y) {
    void* img = SbImgPtr(addr);
    if (img) SbDrawImageAsm(g, img, x, y);
}
static void SbDrawButton(void* g, int x, int y, const char* label, int disabled, int hover) {
    void* img = SbImgPtr(disabled ? 0x6A76FC : 0x6A79CC);
    if (img) SbDrawButtonImageAsm(g, img, x, y);
    int c = disabled ? 0x7F : 0xFF;
    void* font = SbFontPtr(0x6A74B0);
    if (label && font) SbLabelRGBA(g, x + 0x3A, y + 0x1E, label, c, c, c, c, font, 1, 0);
    if (hover && !disabled) {
        void* hv = SbImgPtr(0x6A77E0);
        if (hv) SbDrawButtonImageAsm(g, hv, x, y);
    }
}
static void SbDrawCheckbox(void* g, int x, int y, int on, const char* label) {
    void* img = SbImgPtr(on ? 0x6A71B4 : 0x6A7B4C);
    if (img) SbDrawImageAsm(g, img, x, y);
    void* font = SbFontPtr(0x6A74B0);
    if (label && font) SbLabelWhite(g, x + 42, y + 27, label, font, 0, 20);
}
static const char* SbFieldText(int id) {
    if (id == 0) return g_sbName;
    if (id == 1) return g_sbFlags;
    if (id == 2) return g_sbSun;
    return "";
}
static void SbDrawField(void* g, int x, int y, int id) {
    void* img = SbImgPtr(0x6A7890);
    if (img) SbDrawImage9Asm(g, img, x, y, 300, 40);
    const char* s = SbFieldText(id);
    void* font = SbFontPtr(0x6A7224);
    g_sbDrawingName = id == 0;
    if (s && s[0]) SbTextWhite(g, x + 10, y + 30, s, font, 0, 0);
    g_sbDrawingName = false;
}
static int SbBgSelected(void) {
    for (int i = 0; i < 17; i++) if (g_sbBgSel[i]) return i;
    return 0;
}
static int SbTextLines(const char* s) {
    int n = 1;
    for (; s && *s; ++s) if (*s == '\n') ++n;
    return n;
}

/* The 5077 Create-page data table.  type: 0 text, 1 checkbox, 2 grid,
   3 text field, 4 button.  addX starts a new x run (using the previous
   handler's dX) and addY advances y by the previous handler's dY. */
enum { SB_IT_TEXT = 0, SB_IT_CHECK = 1, SB_IT_GRID = 2, SB_IT_FIELD = 3, SB_IT_BUTTON = 4 };
enum { SB_VIS_NONE = 0, SB_VIS_INIT_GRAVE = 1, SB_VIS_FOGABLE = 2, SB_VIS_DEFINE_SUN = 3 };
enum { SB_ACT_MODE_I = 0, SB_ACT_MODE_II = 1, SB_ACT_ENDLESSSET = 2, SB_ACT_CREATE = 3 };
struct SbCreateItem {
    int type;
    const char* text;
    int id;
    int* state;
    int addX;
    int addY;
    int vis;
};
static SbCreateItem kSbCreateItems[] = {
    { SB_IT_TEXT,   kSbSetName,     0, NULL,               0, 1, SB_VIS_NONE },
    { SB_IT_FIELD,  NULL,           0, NULL,               0, 1, SB_VIS_NONE },
    { SB_IT_BUTTON, kSbMode1,       SB_ACT_MODE_I,   NULL, 0, 1, SB_VIS_NONE },
    { SB_IT_BUTTON, kSbMode2,       SB_ACT_MODE_II,  NULL, 1, 0, SB_VIS_NONE },
    { SB_IT_BUTTON, kSbMode3,       SB_ACT_ENDLESSSET,NULL,1, 0, SB_VIS_NONE },
    { SB_IT_TEXT,   kSbSetBg,       0, NULL,               0, 1, SB_VIS_NONE },
    { SB_IT_GRID,   NULL,           0, NULL,               0, 1, SB_VIS_NONE },
    { SB_IT_CHECK,  kSbInitGrave,   0, &g_sbChkInitGrave,  0, 1, SB_VIS_INIT_GRAVE },
    { SB_IT_CHECK,  kSbFogable,     0, &g_sbChkFogable,    0, 1, SB_VIS_FOGABLE },
    { SB_IT_TEXT,   kSbSetFlags,    0, NULL,               0, 1, SB_VIS_NONE },
    { SB_IT_FIELD,  NULL,           1, NULL,               0, 1, SB_VIS_NONE },
    { SB_IT_CHECK,  kSbMowers,      0, &g_sbChkMowers,     0, 1, SB_VIS_NONE },
    { SB_IT_CHECK,  kSbRake,        0, &g_sbChkRake,       1, 0, SB_VIS_NONE },
    { SB_IT_CHECK,  kSbDropGold,    0, &g_sbChkDropGold,   1, 0, SB_VIS_NONE },
    { SB_IT_CHECK,  kSbUnlim,       0, &g_sbChkUnlimitedSun,1, 0, SB_VIS_NONE },
    { SB_IT_TEXT,   kSbDefineSun,   0, NULL,               0, 1, SB_VIS_DEFINE_SUN },
    { SB_IT_FIELD,  NULL,           2, NULL,               0, 1, SB_VIS_DEFINE_SUN },
    { SB_IT_TEXT,   kSbZombieList,  0, NULL,               0, 1, SB_VIS_NONE },
    { SB_IT_GRID,   NULL,           1, NULL,               0, 1, SB_VIS_NONE },
    { SB_IT_BUTTON, kSbCreate,      SB_ACT_CREATE,  NULL,  0, 1, SB_VIS_NONE },
};
static const int kSbCreateItemCount = (int)(sizeof(kSbCreateItems) / sizeof(kSbCreateItems[0]));

static bool SbItemVisible(const SbCreateItem* it) {
    if (it->vis == SB_VIS_INIT_GRAVE) return g_sbBgSel[1] != 0 || g_sbBgSel[11] != 0;
    if (it->vis == SB_VIS_FOGABLE) return g_sbBgSel[3] != 0;
    if (it->vis == SB_VIS_DEFINE_SUN) return g_sbChkUnlimitedSun == 0;
    return true;
}
static int SbGridCount(int id) { return id == 0 ? 17 : 33; }
static int* SbGridState(int id, int i) { return id == 0 ? &g_sbBgSel[i] : &g_sbZombSel[i]; }
static const char* SbGridLabel(int id, int i) {
    if (id == 0) return kSbBgKeys[i];
    return LangIsZh() ? LangWideToGbk(kLangZhZombieNames[i]) : kSbZombNames[i];
}

static void SbDrawGrid(void* g, int x, int y, int id) {
    int count = SbGridCount(id);
    for (int i = 0; i < count; i++) {
        int col = i % 3, row = i / 3;
        SbDrawCheckbox(g, x + col * 225, y + row * 39, *SbGridState(id, i) != 0, SbGridLabel(id, i));
    }
}

static void SbDrawCreatePage(void* g, void* self, int focus, int mx, int my) {
    int scroll = *(int*)((char*)self + 0x16C);
    /* 5077's long page is clipped by the Graphics clip rect: y=89..565. */
    if (!IsBadWritePtr((char*)g + 0x2C, 4)) {
        *(int*)((char*)g + 0x24) = 0x59;
        *(int*)((char*)g + 0x2C) = 0x1DC;
    }
    int x = 30, y = 100 - scroll, dx = 0, dy = 0;
    for (int i = 0; i < kSbCreateItemCount; i++) {
        SbCreateItem* it = &kSbCreateItems[i];
        if (!SbItemVisible(it)) continue;
        if (it->addX) x += dx; else x = 30;
        if (it->addY) y += dy;
        switch (it->type) {
        case SB_IT_TEXT: {
            void* font = SbFontPtr(0x6A74B0);
            if (font && it->text) SbLabelWhite(g, x, y + 20, it->text, font, 0, 20);
            dy = 25 + (SbTextLines(SbResolveKey(it->text)) - 1) * 20;
            break;
        }
        case SB_IT_CHECK: {
            SbDrawCheckbox(g, x, y, it->state && *it->state, it->text);
            dx = 150;
            dy = 39;
            break;
        }
        case SB_IT_GRID: {
            SbDrawGrid(g, x, y, it->id);
            int rows = (SbGridCount(it->id) + 2) / 3;
            dy = rows * 39;
            break;
        }
        case SB_IT_FIELD:
            SbDrawField(g, x, y, it->id);
            dx = 156;
            dy = 52;
            break;
        case SB_IT_BUTTON: {
            int hov = focus && SbInRect(mx, my, x, y, 117, 42);
            SbDrawButton(g, x, y, it->text, 0, hov);
            dx = 156;
            dy = 52;
            break;
        }
        }
    }
    if (!IsBadWritePtr((char*)g + 0x2C, 4)) {
        *(int*)((char*)g + 0x24) = 0;
        *(int*)((char*)g + 0x2C) = 600;
    }
}

static void SbDrawNewSaveButton(void* g, int y, int focus, int mx, int my, void* self) {
    (void)self;
    SbDrawImageAt(g, 0x6A72A0, 226, y);              /* left */
    for (int x = 262; x < 538; x += 46) SbDrawImageAt(g, 0x6A78F4, x, y);
    SbDrawImageAt(g, 0x6A7258, 538, y);              /* right */
    int hov = focus && SbInRect(mx, my, 226, y, 348, 46);
    void* font = SbFontPtr(hov ? 0x6A7248 : 0x6A7AD4);
    if (font) SbLabelWhite(g, 400, y + 28, kSbNewSave, font, 1, 0);
}

static void SbDrawListPage(void* g, void* self, int focus, int mx, int my) {
    int scroll = *(int*)((char*)self + 0x16C);
    *(int*)((char*)self + 0x170) = g_esCount;
    void* listFont = SbFontPtr(0x6A75C8);
    for (int r = 0; r < 10; r++) {
        int idx = scroll + r;
        if (idx < 0 || idx >= g_esCount) break;
        /* 5077's list code subtracts the scroll value from the 1-based
           FindFirstFile index, so visible rows use y=98+43*r (buttons) and
           y=129+43*r (text); the old 0-based y=55/86 overlapped the title. */
        int row = r + 1;
        int ry = 55 + row * 43;
        int ty = 86 + row * 43;
        char num[16];
        snprintf(num, sizeof(num), "%02d.", idx + 1);
        if (listFont) {
            SbTextWhite(g, 60, ty, num, listFont, 2, 0);
            g_sbDrawingName = true;
            SbTextWhite(g, 70, ty, g_esNames[idx], listFont, 0, 0);
            g_sbDrawingName = false;
        }
        int locked = (g_esAttr[idx] & FILE_ATTRIBUTE_READONLY) != 0;
        SbDrawButton(g, 280, ry, kSbLoad, 0, focus && SbInRect(mx, my, 280, ry, 117, 42));
        SbDrawButton(g, 405, ry, locked ? kSbUnlock : kSbLock, 0, focus && SbInRect(mx, my, 405, ry, 117, 42));
        SbDrawButton(g, 530, ry, kSbRename, locked ? 1 : 0, focus && SbInRect(mx, my, 530, ry, 117, 42));
        SbDrawButton(g, 655, ry, kSbDelete, locked ? 1 : 0, focus && SbInRect(mx, my, 655, ry, 117, 42));
    }
    int shown = g_esCount - scroll;
    if (shown > 10) shown = 10;
    if (shown < 0) shown = 0;
    int by = 100 + shown * 43;
    SbDrawNewSaveButton(g, by, focus, mx, my, self);
}

static void SbDrawCloseAndTitle(void* g, void* self, int* outFocus, int* outMx, int* outMy) {
    int focus = 0, mx = -1, my = -1;
    if (self && !IsBadReadPtr(self, 0x40)) {
        void* wm = *(void**)((char*)self + 0x10);
        if (wm && !IsBadReadPtr(wm, 0x120)) {
            focus = (*(void**)((char*)wm + 0x88) == self);
            if (focus) {
                mx = *(int*)((char*)wm + 0xE0) - *(int*)((char*)self + 0x30);
                my = *(int*)((char*)wm + 0xE4) - *(int*)((char*)self + 0x34);
            }
        }
    }
    *outFocus = focus; *outMx = mx; *outMy = my;
    /* background image (IMAGE_CHALLENGE_BLANK) at 0,0 */
    SbDrawImageAt(g, 0x6A780C, 0, 0);
    /* close button image + hover highlight */
    DWORD closeImg = (focus && SbInRect(mx, my, 700, 570, 89, 26)) ? 0x6A75A4 : 0x6A7660;
    SbDrawImageAt(g, closeImg, 700, 570);
    void* closeFont = SbFontPtr(0x6A77F8);
    if (closeFont) SbLabelRGBA(g, 712, 589, kSbClose, 42, 42, 90, 255, closeFont, 0, 0);
    void* titleFont = SbFontPtr(0x6A7714);
    if (titleFont) SbLabelWhite(g, 400, 60, kSbTitle, titleFont, 1, 0);
}

/* load the Almanac image group: 5077's New_SelectBoard does this so that
   IMAGE_ALMANAC_CLOSEBUTTON/HIGHLIGHT are available for the Close button */
static void SbLoadAlmanacImages() {
    void* app = g_lawnApp ? g_lawnApp : g_esApp;
    if (!app || IsBadReadPtr(app, 0x640)) return;
    void* rm = *(void**)((char*)app + 0x634);
    if (!rm || IsBadReadPtr(rm, 4)) { LOG("sb: no resource manager"); return; }
    if (IsBadReadPtr((void*)0x655418, 0x12)) return;
    alignas(4) unsigned char str[0x1C];
    memset(str, 0, sizeof(str));
    void* sp = str;
    __asm__ __volatile__(
        "movl %0, %%ecx\n\t"
        "pushl $0x655418\n\t"
        "movl $0x404450, %%eax\n\t"
        "call *%%eax\n\t"
        "movl %1, %%ecx\n\t"
        "movl %0, %%eax\n\t"
        "movl $0x513140, %%edx\n\t"
        "call *%%edx\n\t"
        "movl %0, %%ecx\n\t"
        "movl $0x404420, %%eax\n\t"
        "call *%%eax\n\t"
        : : "r"(sp), "r"(rm) : "eax", "ecx", "edx", "memory");
    LOG("sb: DelayLoad_Almanac done close=%p hover=%p", SbImgPtr(0x6A7660), SbImgPtr(0x6A75A4));
}
extern "C" void SbDrawC(void* self, void* g) {
    static int once = 0;
    if (!once) { once = 1; LOG("sb: draw self=%p arg=%p argvt=%p", self, g, (g && !IsBadReadPtr(g, 4)) ? *(void**)g : NULL); }
    if (!g_esOpen || !self || !g) return;
    g_sbGraphics = g;
    int focus = 0, mx = -1, my = -1;
    SbDrawCloseAndTitle(g, self, &focus, &mx, &my);
    int page = *(int*)((char*)self + 0x174);
    {
        static int draws = 0;
        draws++;
        if (draws <= 3 || (draws % 120) == 0)
            LOG("sb: draw #%d page=%d scroll=%d focus=%d mouse=%d,%d caller=%p", draws, page, *(int*)((char*)self + 0x16C), focus, mx, my, g_sbDrawCaller);
    }
    if (page == 1) SbDrawCreatePage(g, self, focus, mx, my);
    else SbDrawListPage(g, self, focus, mx, my);
}
/* ===================== 5077 native NameDialog integration ===================== */
/* 5077 reuses the base game's NameDialog (0x451180) for Save Name, Flags, Sun
   and Rename.  The base dialog's prompt/title/max-length and its OK result
   handler are patched to C/asm hooks so the dialog shows the 5077 text and
   applies the result to this manager.  Field ID 0 means "behave exactly like
   the base game" (keep the normal new-user name dialog working). */
extern "C" volatile int g_sbDialogMode = 0;   /* 0=base,1=name,2=flags,3=sun,4=rename */
extern "C" const char* g_sbDialogPrompt = NULL;
extern "C" const char* g_sbDialogTitle = NULL;
extern "C" int g_sbDialogLimit = 12;
/* runtime-initialised absolute game jump targets (avoids PE relocation of
   game VAs in the DLL's code/data) */
extern "C" void* g_sbJmp45D65D = NULL;
extern "C" void* g_sbJmp45D68D = NULL;
extern "C" void* g_sbJmp45D79C = NULL;
extern "C" void* g_sbJmp451292 = NULL;
extern "C" void* g_sbJmp4512FA = NULL;
extern "C" void* g_sbJmp4512AA = NULL;
extern "C" void* g_sbJmp45131D = NULL;
extern "C" void* g_sbJmp4512A4 = NULL;
extern "C" void* g_sbJmp451459 = NULL;
extern "C" void* g_sbFn51CE10 = NULL;

static const char kSbPromptName[] = "Please enter save name:";
static const char kSbPromptFlags[] = "Please enter flags number:";
static const char kSbPromptSun[] = "Please enter sun number:";
static const char kSbPromptRename[] = "Please enter new name:";

alignas(4) static char g_sbDialogInitial[0x20];
static int g_sbDialogInitialValid = 0;
static int g_sbRenameIdx = -1;
static int g_sbNameHooksInstalled = 0;

static void SbMarkDirty(void* self);
static void SbDialogFocusLog(const char* tag);

extern "C" void SbNamePromptHook(void);
extern "C" void SbNameTitleHook(void);
extern "C" void SbNameLimitHook(void);
extern "C" void SbNameFindWindowsHook(void);
extern "C" void SbNamePassFindCorHook(void);
extern "C" void SbNameClearHook(void);
extern "C" void SbNameOKHook(void);
extern "C" void SbInitGraveHook(void);
extern "C" void SbFogHook(void);

static void SbDestroySexyString(void* p) {
    __asm__ __volatile__("movl %0, %%ecx\n\tmovl $0x404420, %%eax\n\tcall *%%eax\n\t"
        :: "r"(p) : "eax", "ecx", "edx", "memory");
}
#include "endless_name.h"
static void SbOpenNameDialog(void* app, int mode, const char* initial, const char* prompt, const char* title, int limit) {
    if (!app) return;
    LOG("sb: open NameDialog mode=%d prevMode=%d init='%s' limit=%d", mode, g_sbDialogMode, initial ? initial : "", limit);
    if (g_sbDialogInitialValid) { SbDestroySexyString(g_sbDialogInitial); g_sbDialogInitialValid = 0; }
    SbSetString(g_sbDialogInitial, initial ? initial : "");
    g_sbDialogInitialValid = 1;
    static char localized[80];
    if (LangIsZh()) {
        const wchar_t* zh = mode == 1 ? L"请输入存档名称" : mode == 2 ? L"请输入旗数" :
                            mode == 3 ? L"请输入阳光数量" : L"请输入新名称";
        WideCharToMultiByte(936, 0, zh, -1, localized, sizeof(localized), nullptr, nullptr);
        prompt = localized;
    }
    g_sbDialogPrompt = prompt;
    g_sbDialogTitle = title;
    g_sbNameEditor = nullptr;
    g_sbDialogLimit = (mode == 1 || mode == 4) ? 60 : limit;
    g_sbDialogMode = mode;
    /* 0x451180 is a usercall: EDI=LawnApp*, stack arg = SexyString* initial text */
    __asm__ __volatile__(
        "pushl %0\n\t"
        "movl %1, %%edi\n\t"
        "movl $0x451180, %%eax\n\t"
        "call *%%eax\n\t"
        :: "r"(g_sbDialogInitial), "r"(app) : "eax", "ecx", "edx", "edi", "memory");
    SbDialogFocusLog("dialog-opened");
}
static void SbSexyGetText(const void* obj, char* out, int cap) {
    if (!out || cap <= 0) return;
    out[0] = 0;
    if (!obj || IsBadReadPtr(obj, 0x1C)) return;
    int len = *(const int*)((const char*)obj + 0x14);
    if (len <= 0) return;
    const char* data = (len > 0xF) ? *(const char* const*)((const char*)obj + 4) : (const char*)obj + 4;
    if (!data || IsBadReadPtr(data, 1)) return;
    int n = len;
    if (n > cap - 1) n = cap - 1;
    memcpy(out, data, n);
    out[n] = 0;
}
typedef int (__stdcall *SbDoDialogFn)(void*, int, const char*, const char*, const char*, const char*, int);
static void SbDialogFocusLog(const char* tag) {
    void* app = g_lawnApp ? g_lawnApp : g_esApp;
    if (!app) { LOG("sb: %s focus app=null", tag); return; }
    void* wm = *(void**)((char*)app + 0x320);
    void* f = (wm && !IsBadReadPtr(wm, 0x100)) ? *(void**)((char*)wm + 0x88) : NULL;
    int id = (f && !IsBadReadPtr((char*)f + 0x13C, 4)) ? *(int*)((char*)f + 0x13C) : -1;
    LOG("sb: %s focus=%p id=%d manager=%p", tag, f, id, g_sbScreen);
}
static int SbDoDialogInfo(const char* title, const char* body) {
    void* app = g_lawnApp ? g_lawnApp : g_esApp;
    if (!app) return 0;
    SbDoDialogFn f = (SbDoDialogFn)0x4504B0;
    /* same 7-arg pattern as the 5077 Create NoName / conflict / numeric errors */
    SbDialogFocusLog("info-before");
    int r = f(app, 0x30, title, body, (const char*)0x658BAC, (const char*)0x65540C, 3);
    SbDialogFocusLog("info-after");
    return r;
}
static int SbDoDialogConfirm(const char* title, const char* body) {
    void* app = g_lawnApp ? g_lawnApp : g_esApp;
    if (!app) return 0;
    SbDoDialogFn f = (SbDoDialogFn)0x4504B0;
    /* same 7-arg pattern as the 5077 Delete confirmation (YES/NO) */
    SbDialogFocusLog("confirm-before");
    int r = f(app, 0x30, title, body, (const char*)0x66545C, (const char*)0x665448, 1);
    SbDialogFocusLog("confirm-after");
    return r;
}
static void SbClampListScroll(void) {
    if (!g_sbScreen || IsBadWritePtr((char*)g_sbScreen + 0x16C, 4)) return;
    int max = g_esCount - 1;
    if (max < 0) max = 0;
    int* ps = (int*)((char*)g_sbScreen + 0x16C);
    if (*ps > max) *ps = max;
    if (*ps < 0) *ps = 0;
    SbMarkDirty(g_sbScreen);
}
static int SbParseDigits(const char* s, int def) {
    if (!s || !s[0]) return def;
    long v = 0;
    for (; *s; ++s) {
        if (*s < '0' || *s > '9') break;
        v = v * 10 + (*s - '0');
        if (v > 999999) { v = 999999; break; }
    }
    return (int)v;
}
static int SbSelectedBackground(void) {
    for (int i = 0; i < 17; i++) if (g_sbBgSel[i]) return i;
    return 0;
}
static void SbApplyNewSaveGlobals(void) {
    snprintf(g_esNameField, sizeof(g_esNameField), "%s", g_sbName);
    int flags = SbParseDigits(g_sbFlags, 0);
    int sun = g_sbSun[0] ? SbParseDigits(g_sbSun, 50) : 50;
    if (flags < 0) flags = 0;
    if (flags > 99999) flags = 99999;
    if (sun < 0) sun = 0;
    if (sun > 99999) sun = 99999;
    g_esNewFlags = flags;
    g_esNewSun = sun;
    g_esBgChoice = SbSelectedBackground();
    g_esMowers = g_sbChkMowers;
    g_esRake = g_sbChkRake;
    g_esGold = g_sbChkDropGold;
    g_esUnlim = g_sbChkUnlimitedSun;
    g_esInitGrave = g_sbChkInitGrave;
    g_esFogable = g_sbChkFogable;
    int any = 0;
    for (int i = 0; i < 33; i++) {
        g_esZomb[i] = (unsigned char)(g_sbZombSel[i] ? 1 : 0);
        if (g_sbZombSel[i]) any = 1;
    }
    g_esZombSel = any;
    snprintf(g_esFileName, sizeof(g_esFileName), "%s", g_sbName);
    EsMakePath(g_sbName, g_esPath, sizeof(g_esPath));
    LOG("freesave: manager create name=%s flags=%d sun=%d bg=%d mower=%d rake=%d gold=%d unlim=%d grave=%d fog=%d zombies=%d",
        g_sbName, flags, sun, g_esBgChoice, g_esMowers, g_esRake, g_esGold, g_esUnlim,
        g_esInitGrave, g_esFogable, g_esZombSel);
}
static char g_sbQueuedTitle[128];
static char g_sbQueuedBody[256];
static volatile int g_sbQueuedMsg = 0;
static void SbShowQueuedDialog(void) {
    if (!g_sbQueuedMsg) return;
    g_sbQueuedMsg = 0;
    SbDoDialogInfo(g_sbQueuedTitle, g_sbQueuedBody);
}
/* Queue the validation box for the next message-loop iteration.  Creating a
   message dialog (blocking or not) while the NameDialog's OK callback frame is
   still on the stack corrupts the base/5077 dialog return path.  Instead the
   NameDialog is closed through its normal success cleanup, and the box is shown
   from a posted WM_APP message after that callback has fully unwound. */
static int SbQueueNameDialogError(const char* title, const char* body) {
    snprintf(g_sbQueuedTitle, sizeof(g_sbQueuedTitle), "%s", title ? title : "");
    snprintf(g_sbQueuedBody, sizeof(g_sbQueuedBody), "%s", body ? body : "");
    g_sbQueuedMsg = 1;
    LOG("sb: queue NameDialog error title='%s'", g_sbQueuedTitle);
    if (g_game && IsWindow(g_game)) PostMessageW(g_game, WM_APP + 0x54, 0, 0);
    else LOG("sb: queue error PostMessage skipped (no game window)");
    return 1;   /* take the normal NameDialog success cleanup (close/focus manager) */
}
extern "C" int SbNameDialogOKC(void* s) {
    int mode = g_sbDialogMode;
    char text[128];
    SbSexyGetText(s, text, sizeof(text));
    LOG("sb: NameDialogOK mode=%d text='%s'", mode, text);
    if ((mode == 1 || mode == 4) && !SbValidSaveName(text)) {
        return SbQueueNameDialogError(LangIsZh() ? LangWideToGbk(L"存档名称") : "Save name",
            LangIsZh() ? LangWideToGbk(L"请输入1到15个中文、字母或数字。") :
            "Use 1 to 15 characters. Choose a valid file name.");
    }
    if (mode == 1) {
        char path[400];
        EsMakeFullPath(text, path, sizeof(path));
        if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
            LOG("sb: name conflict '%s'", text);
            return SbQueueNameDialogError(SbResolveKey("[ELSELECT_RENAME_AGAIN_TITLE]"), SbResolveKey("[ELSELECT_RENAME_AGAIN_BODY]"));
        }
        strcpy(g_sbName, text);
        LOG("sb: name accepted '%s'", g_sbName);
        if (g_sbScreen) SbMarkDirty(g_sbScreen);
        return 1;
    }
    if (mode == 2 || mode == 3) {
        for (const char* p = text; *p; ++p) {
            if (*p < '0' || *p > '9') {
                LOG("sb: non-numeric mode=%d text='%s'", mode, text);
                return SbQueueNameDialogError(SbResolveKey("[ELSELECT_RENAME_NONUM_TITLE]"), SbResolveKey("[ELSELECT_RENAME_NONUM_BODY]"));
            }
        }
        char* dst = (mode == 2) ? g_sbFlags : g_sbSun;
        int maxlen = (mode == 2) ? 8 : 4;
        int n = (int)strlen(text); if (n > maxlen) n = maxlen;
        memcpy(dst, text, n); dst[n] = 0;
        LOG("sb: field mode=%d accepted '%s'", mode, dst);
        if (g_sbScreen) SbMarkDirty(g_sbScreen);
        return 1;
    }
    if (mode == 4) {
        if (!text[0]) {
            LOG("sb: rename empty ignored");
            g_sbRenameIdx = -1;
            return 1;
        }
        if (g_sbRenameIdx < 0 || g_sbRenameIdx >= g_esCount) {
            g_sbRenameIdx = -1;
            return 1;
        }
        char newName[64];
        snprintf(newName, sizeof(newName), "%s", text);
        char oldPath[400], newPath[400];
        EsMakeFullPath(g_esNames[g_sbRenameIdx], oldPath, sizeof(oldPath));
        EsMakeFullPath(newName, newPath, sizeof(newPath));
        if (GetFileAttributesA(newPath) != INVALID_FILE_ATTRIBUTES) {
            LOG("sb: rename conflict '%s'", newName);
            g_sbRenameIdx = -1;
            return SbQueueNameDialogError(SbResolveKey("[ELSELECT_RENAME_AGAIN_TITLE]"), SbResolveKey("[ELSELECT_RENAME_AGAIN_BODY]"));
        }
        if (!MoveFileA(oldPath, newPath)) {
            LOG("sb: rename failed old=%s new=%s err=%lu", oldPath, newPath, (unsigned long)GetLastError());
            g_sbRenameIdx = -1;
            return 1;
        }
        LOG("sb: rename ok '%s' -> '%s'", g_esNames[g_sbRenameIdx], newName);
        EsRefresh();
        g_sbRenameIdx = -1;
        SbClampListScroll();
        return 1;
    }
    return 1;
}
static void SbPatchJmp(DWORD target, void* stub, int nbytes) {
    DWORD oldp;
    if (!VirtualProtect((void*)target, nbytes, PAGE_EXECUTE_READWRITE, &oldp)) return;
    unsigned char* c = (unsigned char*)target;
    c[0] = 0xE9;
    DWORD rel = (DWORD)(DWORD_PTR)stub - (target + 5);
    memcpy(c + 1, &rel, 4);
    for (int i = 5; i < nbytes; i++) c[i] = 0x90;
    VirtualProtect((void*)target, nbytes, oldp, &oldp);
    FlushInstructionCache(GetCurrentProcess(), (void*)target, nbytes);
}
static void SbPatchCall(DWORD target, void* stub) {
    DWORD oldp;
    if (!VirtualProtect((void*)target, 5, PAGE_EXECUTE_READWRITE, &oldp)) return;
    unsigned char* c = (unsigned char*)target;
    c[0] = 0xE8;
    DWORD rel = (DWORD)(DWORD_PTR)stub - (target + 5);
    memcpy(c + 1, &rel, 4);
    VirtualProtect((void*)target, 5, oldp, &oldp);
    FlushInstructionCache(GetCurrentProcess(), (void*)target, 5);
}
// 1051 chooses boss, puzzle and conveyor music before its terrain fallback.
// The original MakeSureMusicIsPlaying keeps
// the current position on repeated requests for the same tune.
extern "C" void FieldMusicStub();
extern "C" void GardenMusicStub();
extern "C" void GardenStoreMusicStub();
static int TerrainTune(int background) {
    switch (background) {
        case 5: return 12; // Moon / Brainiac Maniac (also M6E fallback)
        case 6: return 11; // Mushroom Garden / Ultimate Battle (also MG6E fallback)
        case 7: return 8;  // Zen Garden battlefield
        case 8: return 9;  // Aquarium / Cerebrawl
        default: return 0;
    }
}

extern "C" int BattleFieldTune(BYTE* board) {
    BYTE* app = *(BYTE**)(board + 0x8c);
    int mode = *(int*)(app + 0x7f8);
    if ((unsigned)mode > 15 && mode != 23) return 0;
    return TerrainTune(*(int*)(board + 0x554c));
}

// The garden switcher also calls StartGameMusic, but takes a separate
// branch. MenuMusic retains the same stream across gardens in stretch mode.
extern "C" int GardenTune(BYTE* app) {
    BYTE* board = *(BYTE**)(app + 0x768);
    if (!board || *(int*)(app + 0x7f8) != 43 || (g_ratio == 2 && g_stretch)) return 8;
    int bg = *(int*)(board + 0x554c);
    return bg == 6 || bg == 8 ? TerrainTune(bg) : 8;
}

// A legacy save contains Music itself, including offsets into the previous
// module. Adjust the in-memory paused state after native pointer fixup.
// Do not seek a new track to an old song's position or restart matching saves.
extern "C" void LoadedMusicStub();
extern "C" void FixLoadedTune(BYTE* board) {
    int tune = BattleFieldTune(board);
    if (!tune) return;
    BYTE* app = *(BYTE**)(board + 0x8c);
    BYTE* music = *(BYTE**)(app + 0x83c);
    int& saved = *(int*)(music + 8);
    if (saved < 1 || saved > 5) return;
    LOG("battle: old field tune=%d -> %d paused=%d", saved, tune, music[0x40]);
    saved = tune;
    *(int*)(music + 0x10) = *(int*)(music + 0x14) = -1; // no drums or hi-hat module
    *(int*)(music + 0x24) = *(int*)(music + 0x2c) = 0;
    *(int*)(music + 0x30) = -1;
    *(int*)(music + 0x38) = *(int*)(music + 0x3c) = -1;
}

static void ClearClassicMargin(void* g);

// Preserve MessageWidget::Draw, including its native wave animation.
static void __stdcall DrawBattleMessage(BYTE* msg, void* graphics) {
    auto app = *(BYTE**)0x6a9ec0;
    if (app && *(int*)(app + 0x7f8) == 50) ClearClassicMargin(graphics);
    using Draw = void (__stdcall*)(BYTE*, void*);
    ((Draw)0x4599e0)(msg, graphics);
}

// The CN V2 image has a -140 horizontal bearing. The English executable
// also centers the 288-pixel glyph during layout. Translate the temporary
// transform, never the saved reanimation or its time, alpha and scale.
extern "C" void WaveMatrixStub();
extern "C" void CenterWave(BYTE* msg, float* transform) {
    if (*(int*)(msg + 0x8c) == 15 && msg[4] == 1 && msg[5] == 0)
        transform[0] += 140.f + (ViewCanvasW() - 800) * .5f;
}

static void InstallBattleHooks() {
    const BYTE field[] = {0xbf,3,0,0,0};
    const BYTE draw[] = {0xe8,0x89,0xed,3,0};
    const BYTE garden[] = {0x83,0x7e,8,8,0x74,0x14};
    const BYTE store[] = {0x83,0x7e,8,8,0x74,0x12};
    if (!memcmp((void*)0x45b905, garden, sizeof garden) &&
        !memcmp((void*)0x52220d, store, sizeof store)) {
        SbPatchJmp(0x45b905, (void*)GardenMusicStub, sizeof garden);
        SbPatchJmp(0x52220d, (void*)GardenStoreMusicStub, sizeof store);
    }
    if (*(BYTE*)0x482073 == 0xe8 && *(DWORD*)0x482074 == (DWORD)(0x481ce0 - 0x482078))
        SbPatchCall(0x482073, (void*)LoadedMusicStub);
    if (!memcmp((void*)0x45b86b, field, sizeof field))
        SbPatchJmp(0x45b86b, (void*)FieldMusicStub, sizeof field);
    if (!memcmp((void*)0x41ac52, draw, sizeof draw))
        SbPatchCall(0x41ac52, (void*)DrawBattleMessage);
    if (*(BYTE*)0x4598cd == 0xe8 && *(DWORD*)0x4598ce == 0x4720f0 - 0x4598d2)
        SbPatchCall(0x4598cd, (void*)WaveMatrixStub);
    LOG("battle: field music=%d wave matrix=%d message pass=%d", *(BYTE*)0x45b86b == 0xe9,
        *(DWORD*)0x4598ce == (DWORD)WaveMatrixStub - 0x4598d2,
        *(DWORD*)0x41ac53 == (DWORD)DrawBattleMessage - 0x41ac57);
}

static void InstallNameDialogHooks(void) {
    if (g_sbNameHooksInstalled) return;
    g_sbNameHooksInstalled = 1;
    g_sbJmp45D65D = (void*)0x45D65D;
    g_sbJmp45D68D = (void*)0x45D68D;
    g_sbJmp45D79C = (void*)0x45D79C;
    g_sbJmp451292 = (void*)0x451292;
    g_sbJmp4512FA = (void*)0x4512FA;
    g_sbJmp4512AA = (void*)0x4512AA;
    g_sbJmp45131D = (void*)0x45131D;
    g_sbJmp4512A4 = (void*)0x4512A4;
    g_sbJmp451459 = (void*)0x451459;
    g_sbFn51CE10 = (void*)0x51CE10;
    SbPatchJmp(0x45D658, (void*)&SbNamePromptHook, 5);
    SbPatchJmp(0x45D687, (void*)&SbNameTitleHook, 6);
    SbPatchJmp(0x45D792, (void*)&SbNameLimitHook, 5);
    SbPatchJmp(0x45128D, (void*)&SbNameFindWindowsHook, 5);
    SbPatchJmp(0x4512F5, (void*)&SbNamePassFindCorHook, 5);
    SbPatchJmp(0x4512A4, (void*)&SbNameClearHook, 6);
    SbPatchJmp(0x451318, (void*)&SbNameOKHook, 5);
    LOG("sb: NameDialog hooks installed");
}
/* 5077 board-option hooks and the helper targets used when applying the Create
   page settings to the new board (see EsApplyToBoard). */
extern "C" void EsSunFormatStub();
extern "C" void EsSurvivalReturnStub();
extern "C" const char* EsSunFormat(BYTE* board) {
    // The board byte is serialized by the original save routine. It also
    // survives a cold start and follows the save during a rename.
    if (!g_esFreeOn || !board || board[0x5775] != 1 ||
        !g_esApp || *(BYTE**)((BYTE*)g_esApp + 0x768) != board ||
        *(int*)((BYTE*)g_esApp + 0x7f8) != 13)
        return (const char*)0x657b78;
    *(int*)(board + 0x5560) = 9990;
    return LangIsZh() ? "\xce\xde\xcf\xde" : "Infinite";
}
extern "C" int EsBackToList(void* app) {
    return g_esFreeOn && !g_adv6xActive && app && app == g_esApp &&
           *(int*)((BYTE*)app + 0x7f8) == 13;
}
extern "C" void EsAfterSurvival(void* app) {
    if (!EsBackToList(app)) return;
    void* screen = *(void**)((BYTE*)app + 0x780);
    g_esFreeOn = 0;
    g_esUnlim = 0;
    g_esScreen = nullptr;
    g_sbChallengeArg = 0;
    if (screen && g_game && !g_closing && PostMessageW(g_game, WM_APP + 0x59, (WPARAM)screen, 0))
        LOG("freesave: returning to formation list");
}
static void InstallBoardOptionHooks(void) {
    static int installed = 0;
    if (installed) return;
    installed = 1;
    g_sbFn41C040 = (void*)0x41C040;
    g_sbJmp40A7F6 = (void*)0x40A7F6;
    g_sbJmp40AA87 = (void*)0x40AA87;
    g_sbJmp41A630 = (void*)0x41A630;
    g_sbFn425840 = (void*)0x425840;
    g_sbJmp40ABEF = (void*)0x40ABEF;
    if (!memcmp((void*)0x48983c, "\x68\x78\x7b\x65\x00", 5))
        SbPatchJmp(0x48983c, (void*)&EsSunFormatStub, 5);
    else LOG("freesave: unexpected sun format site");
    for (DWORD site : {0x433a26u, 0x4525d1u, 0x457e92u}) {
        if (*(BYTE*)site == 0xe8 && site + 5 + *(DWORD*)(site+1) == 0x44fc30)
            SbPatchCall(site, (void*)&EsSurvivalReturnStub);
        else LOG("freesave: unexpected return site %08lx", site);
    }
    SbPatchJmp(0x40A7F1, (void*)&SbInitGraveHook, 5);  /* call 0x41C040 */
    SbPatchJmp(0x41A62A, (void*)&SbFogHook, 6);        /* mov eax,[ebp+0x5D4] */
    LOG("sb: board option hooks installed (InitGrave 0x40A7F1, Fogable 0x41A62A)");
}

/* ---------- 5077 Update / MouseUp / MouseWheel and dirty integration ---------- */
static void SbMarkDirty(void* self) {
    if (self && !IsBadWritePtr((char*)self + 0x2C, 1))
        *(unsigned char*)((char*)self + 0x2C) = 1;
}
/* returns 1 when the manager Screen is the widget manager's focus; mx/my are
   screen-local coordinates (same convention as the 5077 code). */
static int SbLocalMouse(void* self, int* mx, int* my) {
    *mx = -1; *my = -1;
    if (!self || IsBadReadPtr(self, 0x40)) return 0;
    void* wm = *(void**)((char*)self + 0x10);
    if (!wm || IsBadReadPtr(wm, 0x120)) return 0;
    int focus = (*(void**)((char*)wm + 0x88) == self);
    if (focus) {
        *mx = *(int*)((char*)wm + 0xE0) - *(int*)((char*)self + 0x30);
        *my = *(int*)((char*)wm + 0xE4) - *(int*)((char*)self + 0x34);
    }
    return focus;
}
/* 0x5548C0 is LawnApp::SetCursorType: [app+0x4B0]=eax; app->vt[0x30]() */
static void SbSetCursorEx(void* self, int type) {
    if (!self || IsBadReadPtr(self, 0x20)) return;
    void* wm = *(void**)((char*)self + 0x10);
    if (!wm || IsBadReadPtr(wm, 0x64)) return;
    void* app = *(void**)((char*)wm + 0x5C);
    if (!app || IsBadReadPtr(app, 0x800)) return;
    __asm__ __volatile__("movl %1, %%eax\n\tmovl %0, %%ecx\n\tmovl $0x5548c0, %%edx\n\tcall *%%edx\n\t"
        :: "r"(app), "r"(type) : "eax", "ecx", "edx", "memory");
}
/* 0 = Load, 1 = Lock, 2 = Rename, 3 = Delete, 4 = Create A New Save */
static bool SbListButtonAt(void* self, int mx, int my, int* outIdx, int* outBtn) {
    if (!self || !g_esOpen) return false;
    int scroll = *(int*)((char*)self + 0x16C);
    for (int r = 0; r < 10; r++) {
        int idx = scroll + r;
        if (idx < 0 || idx >= g_esCount) break;
        int row = r + 1;
        int ry = 55 + row * 43;
        if (my < ry || my > ry + 42) continue;
        int locked = (g_esAttr[idx] & FILE_ATTRIBUTE_READONLY) != 0;
        int btn = -1;
        if (mx >= 280 && mx <= 397) btn = 0;
        else if (mx >= 405 && mx <= 522) btn = 1;
        else if (!locked && mx >= 530 && mx <= 647) btn = 2;
        else if (!locked && mx >= 655 && mx <= 772) btn = 3;
        if (btn >= 0) {
            if (outIdx) *outIdx = idx;
            if (outBtn) *outBtn = btn;
            return true;
        }
    }
    int shown = g_esCount - scroll;
    if (shown > 10) shown = 10;
    if (shown < 0) shown = 0;
    int by = 100 + shown * 43;
    if (mx >= 226 && mx <= 574 && my >= by && my <= by + 46) {
        if (outIdx) *outIdx = -1;
        if (outBtn) *outBtn = 4;
        return true;
    }
    return false;
}
struct SbCreateHit { int index; int cell; };
static bool SbCreateHitTest(void* self, int mx, int my, SbCreateHit* out) {
    if (!self || !out) return false;
    int scroll = *(int*)((char*)self + 0x16C);
    int x = 30, y = 100 - scroll, dx = 0, dy = 0;
    for (int i = 0; i < kSbCreateItemCount; i++) {
        SbCreateItem* it = &kSbCreateItems[i];
        if (!SbItemVisible(it)) continue;
        if (it->addX) x += dx; else x = 30;
        if (it->addY) y += dy;
        switch (it->type) {
        case SB_IT_TEXT:
            dy = 25 + (SbTextLines(SbResolveKey(it->text)) - 1) * 20;
            break;
        case SB_IT_CHECK:
            if (SbInRect(mx, my, x, y, 42, 39)) { out->index = i; out->cell = -1; return true; }
            dx = 150; dy = 39;
            break;
        case SB_IT_GRID: {
            int count = SbGridCount(it->id);
            for (int c = 0; c < count; c++) {
                int col = c % 3, row = c / 3;
                if (SbInRect(mx, my, x + col * 225, y + row * 39, 42, 39)) {
                    out->index = i; out->cell = c; return true;
                }
            }
            dy = ((count + 2) / 3) * 39;
            break;
        }
        case SB_IT_FIELD:
            if (SbInRect(mx, my, x, y, 300, 40)) { out->index = i; out->cell = -1; return true; }
            dx = 156; dy = 52;
            break;
        case SB_IT_BUTTON:
            if (SbInRect(mx, my, x, y, 117, 42)) { out->index = i; out->cell = -1; return true; }
            dx = 156; dy = 52;
            break;
        }
    }
    return false;
}
static void SbWheelC(void* self, int delta) {
    if (!g_esOpen || !self) return;
    int page = *(int*)((char*)self + 0x174);
    int scroll = *(int*)((char*)self + 0x16C);
    if (page == 0) {
        scroll += -delta * 3;
        int max = g_esCount - 1; if (max < 0) max = 0;
        if (scroll > max) scroll = max;
    } else {
        scroll += -delta * 30;
        if (scroll > 700) scroll = 700;
    }
    if (scroll < 0) scroll = 0;
    *(int*)((char*)self + 0x16C) = scroll;
    SbMarkDirty(self);
}
/* 5077 Window_SelectBoard_MouseUp / Create actions end the manager screen with
   Screen::SetResult (=0x541040, ECX = screen+0x88) and let the modal
   WaitForResult remove it. */
static void SbSetScreenResult(void* self, int result) {
    if (!self) return;
    __asm__ __volatile__(
        "pushl %1\n\t"
        "leal 0x88(%0), %%ecx\n\t"
        "movl $0x541040, %%eax\n\t"
        "call *%%eax\n\t"
        :: "r"(self), "r"(result) : "eax", "ecx", "edx", "memory");
}
/* 5077 closes the modal Screen through Screen::SetResult(1000) and then the
   WaitForResult(kill=1) removes the screen with app[0x134](screenId) and
   restores the previous focus.  This direct helper remains for the older
   non-modal paths. */
static void SbCloseManager(void* self, int recreateChallenge) {
    if (!self) return;
    void* app = g_lawnApp ? g_lawnApp : g_esApp;
    void* wm = (app && !IsBadReadPtr(app, 0x800)) ? *(void**)((char*)app + 0x320) : NULL;
    LOG("sb: close start oldfocus=%p g_esScreen=%p focus=%p", g_sbOldFocus, g_esScreen ? g_esScreen : NULL,
        (wm && !IsBadReadPtr(wm, 0x100)) ? *(void**)((char*)wm + 0x88) : NULL);
    __asm__ __volatile__(
        "pushl $1000\n\t"
        "leal 0x88(%0), %%ecx\n\t"
        "movl $0x541040, %%edx\n\t"
        "call *%%edx\n\t"
        :: "r"(self) : "eax", "ecx", "edx", "memory");
    LOG("sb: close after setresult focus=%p", (wm && !IsBadReadPtr(wm, 0x100)) ? *(void**)((char*)wm + 0x88) : NULL);
    if (app && !IsBadReadPtr(app, 0x800)) {
        __asm__ __volatile__(
            "pushl $0x64\n\t"
            "movl %0, %%ecx\n\t"
            "movl (%%ecx), %%eax\n\t"
            "call *0x134(%%eax)\n\t"
            :: "r"(app) : "eax", "ecx", "edx", "memory");
        LOG("sb: close after kill focus=%p", (wm && !IsBadReadPtr(wm, 0x100)) ? *(void**)((char*)wm + 0x88) : NULL);
        if (recreateChallenge) {
            /* The Advanced-tile click's focus change and the return from the
               StartChallenge handler destroyed the old ChallengeScreen screen
               widget before the manager opened, so it cannot be focused again
               (5077's Endless tile keeps its screen alive because its modal wait
               holds the handler open).  Recreate a fresh ChallengeScreen with the
               game's own constructor/factory instead, using the page argument
               saved from the original screen. */
            void* oldChallenge = *(void**)((char*)app + 0x780);
            LOG("sb: close old challenge=%p arg=%d", oldChallenge, g_sbChallengeArg);
            __asm__ __volatile__(
                "pushl %0\n\t"
                "movl %1, %%esi\n\t"
                "movl $0x44fc30, %%eax\n\t"
                "call *%%eax\n\t"
                :: "r"(g_sbChallengeArg), "r"(app) : "eax", "ecx", "edx", "esi", "memory");
            void* newBase = *(void**)((char*)app + 0x780);
            LOG("sb: recreated challenge=%p wm focus=%p", newBase,
                (wm && !IsBadReadPtr(wm, 0x100)) ? *(void**)((char*)wm + 0x88) : NULL);
            if (newBase && !IsBadReadPtr(newBase, 0x1D0)) {
                g_esScreen = (void*)((char*)newBase + 0x88);
                g_sbChallengeArg = *(int*)((char*)newBase + 0x1C8);
                if (!IsBadWritePtr((char*)newBase + 0x2C, 1)) *(unsigned char*)((char*)newBase + 0x2C) = 1;
            }
        } else {
            /* Create/Load: 5077 New_SelectBoard restores the focus it saved
               before the manager opened, then StartChallenge(0x0D,...) creates
               and focuses the board itself (no recreated ChallengeScreen). */
            void* oldFocus = g_sbOldFocus;
            LOG("sb: close for start old challenge=%p oldfocus=%p", *(void**)((char*)app + 0x780), oldFocus);
            if (wm && !IsBadReadPtr(wm, 0x100)) {
                __asm__ __volatile__(
                    "pushl %1\n\t"
                    "movl %0, %%ecx\n\t"
                    "movl (%%ecx), %%eax\n\t"
                    "call *0x20(%%eax)\n\t"
                    :: "r"(wm), "r"(oldFocus) : "eax", "ecx", "edx", "memory");
            }
            g_esScreen = NULL;
        }
    }
    LOG("sb: close after restore focus=%p", (wm && !IsBadReadPtr(wm, 0x100)) ? *(void**)((char*)wm + 0x88) : NULL);
    g_sbScreen = NULL;
    g_sbGraphics = NULL;
    g_sbOldFocus = NULL;
    g_esOpen = 0;
    LOG(recreateChallenge ? "sb: manager closed (ChallengeScreen focus restored)"
                         : "sb: manager closed (start pending)");
}
extern "C" void SbUpdateC(void* self) {
    if (!g_esOpen || !self) return;
    int mx = -1, my = -1;
    int focus = SbLocalMouse(self, &mx, &my);
    if (focus) {
        void* wm = *(void**)((char*)self + 0x10);
        if (wm && !IsBadReadPtr(wm, 0x120)) {
            if (*(unsigned char*)((char*)wm + 0x11A) == 1) SbWheelC(self, 1);
            if (*(unsigned char*)((char*)wm + 0x11C) == 1) SbWheelC(self, -1);
        }
        /* Invalid NameDialog input returns through 0x451459 (no 0x4512A4
           ClearThings).  The manager is focused again at this point, so clear
           the mode here; otherwise a later field click would be ignored and
           the next dialog could reuse stale prompt/title state. */
        if (g_sbDialogMode != 0) {
            LOG("sb: clearing stale dialog mode %d (manager focused)", g_sbDialogMode);
            g_sbDialogMode = 0;
        }
        if (SbInRect(mx, my, 700, 570, 89, 26)) {
            SbSetCursorEx(self, 1);
            SbMarkDirty(self);
            return;
        }
        int page = *(int*)((char*)self + 0x174);
        int hot = 0;
        if (page == 0) {
            int idx = -1, btn = -1;
            hot = SbListButtonAt(self, mx, my, &idx, &btn) ? 1 : 0;
        } else if (my >= 89 && my <= 565) {
            SbCreateHit h;
            hot = SbCreateHitTest(self, mx, my, &h) ? 1 : 0;
        }
        SbSetCursorEx(self, hot);
        /* Only force redraw while the manager is the focus.  While a native
           NameDialog/message box is on top, let those screens own the frame;
           redrawing the manager behind a modal dialog every update caused
           re-entrant drawing when the dialog's result handler pumped frames. */
        SbMarkDirty(self);
    }
}
extern "C" void SbMouseUpC(void* self, int x, int y, int a, int b) {
    (void)a; (void)b;
    if (!g_esOpen || !self) return;
    int page = *(int*)((char*)self + 0x174);
    LOG("sb: mouseup x=%d y=%d page=%d", x, y, page);
    /* Close button: on the Create page it returns to the List page; on the
       List page it finishes the manager and restores the ChallengeScreen. */
    if (x >= 700 && x <= 789 && y >= 570 && y <= 596) {
        if (page == 1) {
            *(int*)((char*)self + 0x174) = 0;
            *(int*)((char*)self + 0x16C) = 0;
            SbMarkDirty(self);
        } else {
            /* 5077 CLOSE on the list page ends the modal screen with result 1000.
               The modal WaitForResult is pumping its own app update; defer the
               result to the next message so the widget manager finishes the
               Close-button MouseUp iteration before the screen is removed. */
            if (InterlockedExchange(&g_sbClosePending, 1) == 0) {
                if (g_game && IsWindow(g_game)) PostMessageW(g_game, WM_APP + 0x55, 0, 0);
                else { InterlockedExchange(&g_sbClosePending, 0); SbSetScreenResult(self, 1000); }
            }
        }
        return;
    }
    if (page == 0) {
        int idx = -1, btn = -1;
        if (!SbListButtonAt(self, x, y, &idx, &btn)) return;
        if (btn == 4) {
            *(int*)((char*)self + 0x174) = 1;
            *(int*)((char*)self + 0x16C) = 0;
            SbMarkDirty(self);
            return;
        }
        if (idx < 0 || idx >= g_esCount) return;
        if (btn == 0) {
            strcpy(g_esFileName, g_esNames[idx]);
            EsMakePath(g_esNames[idx], g_esPath, sizeof(g_esPath));
            EsPrepareStart(0);
            SbSetScreenResult(self, 1001);
            return;
        } else if (btn == 1) {
            char p[400]; EsMakeFullPath(g_esNames[idx], p, sizeof(p));
            DWORD at = GetFileAttributesA(p);
            if (at != INVALID_FILE_ATTRIBUTES) {
                DWORD na = (at & FILE_ATTRIBUTE_READONLY) ? (at & ~FILE_ATTRIBUTE_READONLY) : (at | FILE_ATTRIBUTE_READONLY);
                if (SetFileAttributesA(p, na)) { g_esAttr[idx] = na; SbMarkDirty(self); }
            }
        } else if (btn == 2) {
            void* app = g_lawnApp ? g_lawnApp : g_esApp;
            g_sbRenameIdx = idx;
            char init[64];
            snprintf(init, sizeof(init), "%s", g_esNames[idx]);
            SbOpenNameDialog(app, 4, init, kSbPromptRename, SbResolveKey("[ELSELECT_RENAME_TITLE]"), 15);
            return;
        } else if (btn == 3) {
            int r = SbDoDialogConfirm(SbResolveKey("[ELSELECT_DELETE_TITLE]"), SbResolveKey("[ELSELECT_DELETE_BODY]"));
            /* 5077: result 1001 is the NO button (skip); delete for any other result. */
            if (r != 1001) {
                char p[400];
                EsMakeFullPath(g_esNames[idx], p, sizeof(p));
                if (DeleteFileA(p)) {
                    EsRefresh();
                    SbClampListScroll();
                    SbMarkDirty(self);
                } else {
                    LOG("sb: delete failed %s err=%lu", p, (unsigned long)GetLastError());
                }
            }
            return;
        }
        return;
    }
    if (y < 89 || y > 565) return;
    SbCreateHit h;
    if (!SbCreateHitTest(self, x, y, &h)) return;
    SbCreateItem* it = &kSbCreateItems[h.index];
    if (it->type == SB_IT_CHECK) {
        if (it->state) *it->state = !*it->state;
    } else if (it->type == SB_IT_GRID) {
        int* st = SbGridState(it->id, h.cell);
        if (st) {
            *st = !*st;
            if (*st && it->id == 0) {
                for (int i = 0; i < 17; i++) if (i != h.cell) g_sbBgSel[i] = 0;
            }
        }
    } else if (it->type == SB_IT_FIELD) {
        int fid = it->id;
        if (fid < 0 || fid > 2) return;
        void* app = g_lawnApp ? g_lawnApp : g_esApp;
        const char* prompt = (fid == 0) ? kSbPromptName : (fid == 1 ? kSbPromptFlags : kSbPromptSun);
        const char* title = (fid == 0) ? SbResolveKey("[ELSELECT_SETNAME]")
                          : (fid == 1 ? SbResolveKey("[ELSELECT_SETWAVE]") : SbResolveKey("[ELSELECT_SETSUN]"));
        int limit = (fid == 0) ? 15 : (fid == 1 ? 8 : 4);
        const char* cur = SbFieldText(fid);
        if (!cur) cur = "";
        char init[64];
        int n = (int)strlen(cur); if (fid != 0 && n > limit) n = limit;
        memcpy(init, cur, n); init[n] = 0;
        SbOpenNameDialog(app, fid + 1, init, prompt, title, limit);
        return;
    } else if (it->type == SB_IT_BUTTON) {
        switch (it->id) {
        case SB_ACT_MODE_I:
            g_sbChkMowers = 1; g_sbChkRake = 1; g_sbChkDropGold = 1; g_sbChkUnlimitedSun = 0;
            memset(g_sbZombSel, 0, sizeof(g_sbZombSel));
            break;
        case SB_ACT_MODE_II: {
            g_sbChkMowers = 0; g_sbChkRake = 0; g_sbChkDropGold = 0; g_sbChkUnlimitedSun = 1;
            memset(g_sbZombSel, 0, sizeof(g_sbZombSel));
            static const int z[] = { 0, 1, 2, 3, 7, 15, 20, 21, 22, 23, 32 };
            for (int i = 0; i < (int)(sizeof(z) / sizeof(z[0])); i++) g_sbZombSel[z[i]] = 1;
            break;
        }
        case SB_ACT_ENDLESSSET:
            break;
        case SB_ACT_CREATE:
            if (!g_sbName[0]) {
                SbDoDialogInfo(SbResolveKey("[ELSELECT_RENAME_NONAME_TITLE]"), SbResolveKey("[ELSELECT_RENAME_NONAME_BODY]"));
                return;
            }
            SbApplyNewSaveGlobals();
            EsPrepareStart(1);
            SbSetScreenResult(self, 1001);
            return;
        }
    }
    SbMarkDirty(self);
}
extern "C" void SbMouseWheelC(void* self, int delta) {
    if (!g_esOpen) return;
    LOG("sb: wheel delta=%d", delta);
    SbWheelC(self, delta);
}
static void* SbCreateObj(void* app) {
    void* ret;
    __asm__ __volatile__(
        "pushl $0x6a533c\n\tpushl $0x6a533c\n\tpushl $0x6a533c\n\tpushl $0x6a533c\n\t"
        "pushl $1\n\tpushl $0x64\n\t"
        "movl %1, %%ecx\n\tmovl (%%ecx), %%eax\n\tcall *0x64(%%eax)\n\t"
        : "=a"(ret) : "r"(app) : "ecx", "edx", "memory");
    return ret;
}
static void SbOpenScreen() {
    if (g_sbScreen) return;
    // Chinese user names remain readable when the surrounding UI is English.
    InstallFontxMethods();
    void* app = g_lawnApp;
    if (!app || IsBadReadPtr(app, 0x800)) return;
    InstallNameDialogHooks();
    InstallBoardOptionHooks();
    /* 5077's New_SelectBoard starts by loading the DelayLoad_Almanac group,
       which provides IMAGE_ALMANAC_CLOSEBUTTON/HIGHLIGHT for the Close button. */
    SbLoadAlmanacImages();
    memset(g_sbName, 0, sizeof(g_sbName));
    memset(g_sbFlags, 0, sizeof(g_sbFlags));
    memset(g_sbSun, 0, sizeof(g_sbSun));
    void* wm0 = *(void**)((char*)app + 0x320);
    if (wm0 && !IsBadReadPtr(wm0, 0x100)) g_sbOldFocus = *(void**)((char*)wm0 + 0x88);
    {
        void* base = g_esScreen ? (void*)((char*)g_esScreen - 0x88) : NULL;
        if (base && !IsBadReadPtr(base, 0x1D0) && *(void**)((char*)base + 0x88) == (void*)0x657B30) {
            g_sbChallengeArg = *(int*)((char*)base + 0x1C8);
            LOG("sb: screen base=%p vt=%p +10=%p +14=%p +1c0=%p +1c8=%d +88=%p wm=%p",
                base, *(void**)base, *(void**)((char*)base + 0x10), *(void**)((char*)base + 0x14),
                *(void**)((char*)base + 0x1C0), g_sbChallengeArg,
                *(void**)((char*)base + 0x88), wm0);
        }
    }
    {
        void* of = g_sbOldFocus;
        int id = (of && !IsBadReadPtr((char*)of + 0x13C, 4)) ? *(int*)((char*)of + 0x13C) : -1;
        LOG("sb: open oldfocus=%p id13c=%d (g_esScreen=%p)", of, id, g_esScreen ? g_esScreen : NULL);
    }
    __asm__ __volatile__("pushl $0x64\n\tmovl %0, %%ecx\n\tmovl (%%ecx), %%eax\n\tcall *0x134(%%eax)\n\t"
        :: "r"(app) : "eax", "ecx", "edx", "memory");
    void* scr = SbCreateObj(app);
    if (!scr) { LOG("sb: create failed"); return; }
    *(void**)scr = (void*)SbVtable;
    *(int*)((char*)scr + 0xC) = 0xC;
    *(int*)((char*)scr + 0x16C) = 0;
    *(int*)((char*)scr + 0x170) = 0;
    *(int*)((char*)scr + 0x174) = 0;
    __asm__ __volatile__("pushl $0x258\n\tpushl $0x320\n\tpushl $0\n\tpushl $0\n\tmovl %0, %%ecx\n\tmovl (%%ecx), %%eax\n\tcall *0x9c(%%eax)\n\t"
        :: "r"(scr) : "eax", "ecx", "edx", "memory");
    __asm__ __volatile__("pushl %1\n\tpushl $0x64\n\tmovl %0, %%ecx\n\tmovl (%%ecx), %%eax\n\tcall *0x12c(%%eax)\n\t"
        :: "r"(app), "r"(scr) : "eax", "ecx", "edx", "memory");
    void* wm = *(void**)((char*)app + 0x320);
    if (wm) {
        __asm__ __volatile__("pushl %1\n\tmovl %0, %%ecx\n\tmovl (%%ecx), %%eax\n\tcall *0x20(%%eax)\n\t"
            :: "r"(wm), "r"(scr) : "eax", "ecx", "edx", "memory");
    }
    g_sbScreen = scr;
    LOG("sb: native screen %p created (wm=%p) origin=%d,%d close=%p hover=%p bg=%p",
        scr, wm, *(int*)((char*)scr + 0x30), *(int*)((char*)scr + 0x34),
        SbImgPtr(0x6A7660), SbImgPtr(0x6A75A4), SbImgPtr(0x6A780C));
}
/* Recreate the ChallengeScreen after the modal manager has ended with CLOSE
   (result 1000).  The game's normal caller/ChallengeScreen is gone because the
   manager is opened from the Advanced... StartChallenge interception, so this
   restores the same widget the old direct-close path used to build. */
static void SbRecreateChallengeScreen(void) {
    void* app = g_lawnApp ? g_lawnApp : g_esApp;
    if (!app || IsBadReadPtr(app, 0x800)) return;
    void* oldChallenge = *(void**)((char*)app + 0x780);
    LOG("sb: modal close old challenge=%p arg=%d", oldChallenge, g_sbChallengeArg);
    if (!oldChallenge) __asm__ __volatile__(
        "pushl %0\n\t"
        "movl %1, %%esi\n\t"
        "movl $0x44fc30, %%eax\n\t"
        "call *%%eax\n\t"
        :: "r"(g_sbChallengeArg), "r"(app) : "eax", "ecx", "edx", "esi", "memory");
    void* newBase = *(void**)((char*)app + 0x780);
    void* wm = *(void**)((char*)app + 0x320);
    LOG("sb: modal recreated challenge=%p wmfocus=%p", newBase,
        (wm && !IsBadReadPtr(wm, 0x100)) ? *(void**)((char*)wm + 0x88) : NULL);
    if (newBase && !IsBadReadPtr(newBase, 0x1D0)) {
        g_esScreen = (void*)((char*)newBase + 0x88);
        g_sbChallengeArg = *(int*)((char*)newBase + 0x1C8);
        if (!IsBadWritePtr((char*)newBase + 0x2C, 1)) *(unsigned char*)((char*)newBase + 0x2C) = 1;
    }
}
/* 5077 New_SelectBoard runs the manager as a modal Screen:
     screen->WaitForResult(kill=1)   (0x540FB0, ECX=screen, arg=1)
   It pumps the app update loop until the manager action calls Screen::SetResult
   (1000 CLOSE / 1001 Create-Load), then removes the screen with
   app[0x134](screenId).  The result handler restores the old focus and either
   starts the challenge or rebuilds the ChallengeScreen. */
static void SbRunManagerModal(void) {
    void* self = g_sbScreen;
    if (!self) return;
    void* app = g_lawnApp ? g_lawnApp : g_esApp;
    if (!app || IsBadReadPtr(app, 0x800)) return;
    void* wm = *(void**)((char*)app + 0x320);
    void* oldFocus = g_sbOldFocus;
    LOG("sb: modal wait begin screen=%p +10=%p result=%08x id=%d oldfocus=%p",
        self, *(void**)((char*)self + 0x10), (unsigned)*(int*)((char*)self + 0x144),
        *(int*)((char*)self + 0x13C), oldFocus);
    int result = 0;
    __asm__ __volatile__(
        "pushl $1\n\t"
        "movl %1, %%ecx\n\t"
        "movl $0x540fb0, %%eax\n\t"
        "call *%%eax\n\t"
        : "=a"(result)
        : "r"(self)
        : "ecx", "edx", "memory");
    LOG("sb: modal wait returned %d", result);
    g_sbScreen = NULL;
    g_sbGraphics = NULL;
    g_sbOldFocus = NULL;
    g_esOpen = 0;
    LOG("sb: modal manager removed (result=%d)", result);
    if (result == 1001) {
        if (wm && !IsBadReadPtr(wm, 0x100)) {
            __asm__ __volatile__(
                "pushl %1\n\t"
                "movl %0, %%ecx\n\t"
                "movl (%%ecx), %%eax\n\t"
                "call *0x20(%%eax)\n\t"
                :: "r"(wm), "r"(oldFocus) : "eax", "ecx", "edx", "memory");
        }
        int isNew = g_esStartNew;
        EsStartChallengeNow(isNew);
    } else {
        InterlockedExchange(&g_esKeepFree, 0);
        InterlockedExchange(&g_esStartReq, 0);
        InterlockedExchange(&g_esCreateBgActive, 0);
        g_esFreeOn = 0;
        /* Close: defer rebuilding/focusing the ChallengeScreen to the next
           message-loop iteration.  Rebuilding it inside the modal wait's
           unwind can leave the widget manager walking a stale list. */
        if (g_game && IsWindow(g_game) && SetTimer(g_game, 0x5B58, 120, NULL)) {
            LOG("sb: manager close restore timer started (result=%d)", result);
        } else {
            SbRecreateChallengeScreen();
            LOG("sb: manager closed (ChallengeScreen focus restored, result=%d)", result);
        }
    }
}
// ---------------------------------------------------------------------------
//  hook targets
// ---------------------------------------------------------------------------
typedef void* (*NewFn)(size_t);
static bool WidgetInChildren(void* dlg, void* w) {
    if (!dlg || !w) return false;
    DWORD* sent = *(DWORD**)((char*)dlg + 8);
    if (!sent) return false;
    DWORD node = sent[0];
    for (int i = 0; i < 200 && node != (DWORD)(DWORD_PTR)sent; i++) {
        if (IsBadReadPtr((void*)(DWORD_PTR)node, 12)) break;
        DWORD* q = (DWORD*)(DWORD_PTR)node;
        if (q[2] == (DWORD)(DWORD_PTR)w) return true;
        node = q[0];
    }
    return false;
}

static void AddTestSlider(void* dlg) {
    if (g_testSlider) return;
    void* music = *(void**)((char*)dlg + kOffMusic);
    if (!music) return;
    NewFn pnew = (NewFn)0x61c130;
    void* mem = pnew(0xB8);
    if (!mem) return;
    memcpy(mem, music, 0xB8);
    if (!g_sliderVt) {
        g_sliderVt = VirtualAlloc(NULL, 0x200, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        memcpy(g_sliderVt, (void*)0x66fd84, 0x140);
        ((void**)g_sliderVt)[0] = (void*)&DtorStub;
    }
    *(void**)mem = g_sliderVt;
    *(DWORD*)((char*)mem + 0x98) = 100;           /* slider id: our own */
    DWORD* sent = *(DWORD**)((char*)dlg + 8);
    if (!sent) return;
    DWORD* node = (DWORD*)pnew(12);
    node[0] = (DWORD)(DWORD_PTR)sent;
    node[1] = sent[1];
    node[2] = (DWORD)(DWORD_PTR)mem;
    ((DWORD*)(DWORD_PTR)sent[1])[0] = (DWORD)(DWORD_PTR)node;
    sent[1] = (DWORD)(DWORD_PTR)node;
    SafeResize(mem, kSliderX, kRowMouse + (int)g_dy - (int)g_scroll, kSliderW, kSliderH);
    {
        typedef void (__thiscall *SlSetValFn)(void*, double);
        void** slvt = *(void***)mem;
        if (slvt) ((SlSetValFn)(DWORD_PTR)slvt[0x118 / 4])(mem, SensPos(g_sensC / 100.0));
    }
    g_testSlider = mem;
    LOG("test slider inserted %p wm=%p sent=%p", mem, *(void**)((char*)dlg + 0x10), sent);
}

static void MoveWidgetToTail(void* dlg, void* w) {
    if (!dlg || !w) return;
    DWORD* sent = *(DWORD**)((char*)dlg + 8);
    if (!sent) return;
    DWORD node = sent[0];
    for (int i = 0; i < 200 && node != (DWORD)(DWORD_PTR)sent; i++) {
        DWORD* q = (DWORD*)(DWORD_PTR)node;
        if (IsBadReadPtr(q, 12)) break;
        if (q[2] == (DWORD)(DWORD_PTR)w) {
            if (node == sent[1]) return;                /* already the tail */
            DWORD prev = q[1], next = q[0];
            ((DWORD*)(DWORD_PTR)prev)[0] = next;
            ((DWORD*)(DWORD_PTR)next)[1] = prev;
            DWORD* tail = (DWORD*)(DWORD_PTR)sent[1];
            q[0] = (DWORD)(DWORD_PTR)sent;
            q[1] = sent[1];
            tail[0] = node;
            sent[1] = node;
            return;
        }
        node = q[0];
    }
}

/* =====================================================================
   CURSOR picker
   - OPTIONS > CURSOR opens the stock View Almanac modal (DoAlmanacDialog +
     WaitForResult) on top of OPTIONS; the global AlmanacDialog vtable slots
     route Draw/Update/MouseDown/MouseUp here while g_cursorUiOpen != 0.
   - Close kills the AlmanacDialog, so the modal returns to OPTIONS.
   - cursor files live in <game>\cursor\*.ani / *.cur (first level).
   - every first-level subfolder of <game>\cursor is a preset row. Its files
     supply both pointer and hand (0/1, pointer.* or hand.*, or exactly two
     naturally ordered cursor files); the pointer and hand files are applied
     together. Preset names may contain CJK and are drawn with a system font.
   - after the preset rows, top-level cursor files remain available as before.
   - numbered files mirror the reference cursor63 convention: 0 = pointer,
     1 = hand, 2..10 = dragging/text/resize/wait; other filenames keep the
     legacy behaviour and target the pointer. A custom handle is substituted
     per app->mCursorNum by hooking the EnforceCursor vtable slot
     (LawnApp vtable +0x30); unset slots keep the stock game cursor.
   - Open Folder launches <game>\cursor in Explorer; Refresh rescans presets
     and top-level files without closing this page.
   ===================================================================== */
#define CURSOR_WM_OPEN      (WM_APP + 0x5A)
#define CURSOR_MAX_ITEMS    128
#define CURSOR_VISIBLE_ROWS 10
#define CURSOR_ROW_Y0       98      /* 55 + 1*43, same rows as the ENDLESS list */
#define CURSOR_ROW_STEP     43
#define CURSOR_TILE_SIZE    36
#define CURSOR_APPLY_X      655
#define CURSOR_APPLY_W      117
#define CURSOR_APPLY_H      42
#define CURSOR_RESTORE_X    226
#define CURSOR_RESTORE_Y    530
#define CURSOR_RESTORE_W    348
#define CURSOR_RESTORE_H    46
#define CURSOR_OPEN_X       20
#define CURSOR_OPEN_Y       530
#define CURSOR_OPEN_W       164
#define CURSOR_OPEN_H       46
#define CURSOR_REFRESH_X    576
#define CURSOR_REFRESH_Y    530
#define CURSOR_REFRESH_W    118
#define CURSOR_REFRESH_H    46
#define CURSOR_CLOSE_X      700
#define CURSOR_CLOSE_Y      570
#define CURSOR_CLOSE_W      89
#define CURSOR_CLOSE_H      26
static const float kCursorNameMaxW = 520.0f;
static const COLORREF kCursorTileBg = RGB(226, 205, 168);

#define CURSOR_ITEM_FILE    0
#define CURSOR_ITEM_PRESET  1
struct CursorItem {
    int kind;                 /* CURSOR_ITEM_FILE or CURSOR_ITEM_PRESET */
    wchar_t file[260];        /* file row: top-level name; preset: folder name */
    wchar_t disp[260];        /* row label (file stem or preset folder name) */
    wchar_t ptrRel[260];      /* preset: folder\pointer cursor relative path */
    wchar_t handRel[260];     /* preset: folder\hand cursor relative path */
    HCURSOR icon;
    HBITMAP thumb;
};
static CursorItem g_cursorItems[CURSOR_MAX_ITEMS];
static int g_cursorCount = 0;

static void CursorSetMsg(const char* msg) {
    if (!msg) msg = "";
    strncpy(g_cursorMsg, msg, sizeof(g_cursorMsg) - 1);
    g_cursorMsg[sizeof(g_cursorMsg) - 1] = 0;
}
static bool CursorAllowedName(const wchar_t* fn) {
    if (!fn || !fn[0]) return false;
    if (wcschr(fn, L'\\') || wcschr(fn, L'/')) return false;
    const wchar_t* dot = wcsrchr(fn, L'.');
    if (!dot) return false;
    return lstrcmpiW(dot, L".ani") == 0 || lstrcmpiW(dot, L".cur") == 0;
}
/* Registry values may be either a top-level filename or one preset folder plus
   filename (e.g. <preset>\0.ani). Keep the relative form strictly inside the
   cursor folder: one backslash at most, no drive/absolute path, no "..". */
static bool CursorStoredRelAllowed(const wchar_t* rel) {
    if (!rel || !rel[0]) return false;
    if (rel[0] == L'\\' || rel[0] == L'/' || wcschr(rel, L':')) return false;
    const wchar_t* sep = wcsrchr(rel, L'\\');
    if (!sep) return CursorAllowedName(rel);
    if (wcschr(rel, L'/')) return false;
    size_t n = (size_t)(sep - rel);
    if (n == 0 || n >= 260) return false;
    wchar_t folder[260];
    memcpy(folder, rel, n * sizeof(wchar_t));
    folder[n] = 0;
    if (wcschr(folder, L'\\')) return false;              /* only one folder level */
    if (wcscmp(folder, L".") == 0 || wcscmp(folder, L"..") == 0) return false;
    return CursorAllowedName(sep + 1);
}
static void CursorDirW(wchar_t* out, int cch) {
    if (!out || cch <= 0) return;
    out[0] = 0;
    wchar_t exe[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return;
    wchar_t* slash = wcsrchr(exe, L'\\');
    if (slash) *(slash + 1) = 0; else exe[0] = 0;
    _snwprintf(out, cch, L"%scursor", exe);
    out[cch - 1] = 0;
}
static void CursorDisplayFromFile(const wchar_t* file, wchar_t* out, int cch) {
    if (!out || cch <= 1) return;
    out[0] = 0;
    if (!file) return;
    wchar_t tmp[260];
    wcsncpy(tmp, file, 259); tmp[259] = 0;
    wchar_t* dot = wcsrchr(tmp, L'.');
    if (dot && dot != tmp) *dot = 0;
    int j = 0;
    for (int i = 0; tmp[i] && j < cch - 1; i++) {
        wchar_t c = tmp[i];
        if (c > 0x7E || c < 0x20) c = L'?';
        out[j++] = c;
    }
    out[j] = 0;
}
static void CursorDisplayFromStored(const wchar_t* rel, wchar_t* out, int cch) {
    const wchar_t* base = rel;
    if (rel) {
        const wchar_t* sep = wcsrchr(rel, L'\\');
        if (sep) base = sep + 1;
    }
    CursorDisplayFromFile(base, out, cch);
}
/* numbered filenames follow the reference cursor63 convention:
   0.ani/.cur = pointer, 1 = hand, 2..10 = dragging/text/resize/wait.
   Other names keep the old behaviour and act as pointer cursors. */
static int CursorFileSlot(const wchar_t* file) {
    if (!file || !file[0]) return 0;
    wchar_t stem[260];
    wcsncpy(stem, file, 259); stem[259] = 0;
    wchar_t* dot = wcsrchr(stem, L'.');
    if (dot && dot != stem) *dot = 0;
    if (!stem[0]) return 0;
    int value = 0;
    for (int i = 0; stem[i]; i++) {
        if (stem[i] < L'0' || stem[i] > L'9') return 0;
        value = value * 10 + (int)(stem[i] - L'0');
        if (value > CURSOR_SLOT_COUNT - 1) return 0;
    }
    return value;
}
static void CursorSlotKey(int slot, wchar_t* out, int cch) {
    if (!out || cch <= 0) return;
    if (slot <= 0) {
        wcsncpy(out, L"CursorFile", cch - 1);
        out[cch - 1] = 0;
    } else {
        _snwprintf(out, cch, L"CursorFile%d", slot);
        out[cch - 1] = 0;
    }
}
/* Resolve a file inside a preset folder to a cursor role:
   0 = pointer, 1 = hand, -2 = another numbered cursor slot (2..10),
   -1 = unrecognised.  Numeric 0/1 matches the reference layout; named files
   such as pointer.cur/hand.cur or 指针.cur/手.cur also work.  The Chinese
   keywords are written as universal character names so the source stays ASCII. */
static int CursorPresetRole(const wchar_t* file) {
    if (!file || !file[0]) return -1;
    wchar_t stem[260];
    wcsncpy(stem, file, 259); stem[259] = 0;
    wchar_t* dot = wcsrchr(stem, L'.');
    if (dot && dot != stem) *dot = 0;
    if (!stem[0]) return -1;
    int allDigits = 1, value = 0;
    for (int i = 0; stem[i]; i++) {
        if (stem[i] < L'0' || stem[i] > L'9') { allDigits = 0; break; }
        value = value * 10 + (int)(stem[i] - L'0');
        if (value > 1000) { allDigits = 0; break; }
    }
    if (allDigits) {
        if (value == 0) return 0;
        if (value == 1) return 1;
        return -2;
    }
    wchar_t lower[260];
    int j = 0;
    for (; stem[j] && j < 259; j++)
        lower[j] = (stem[j] < 0x80) ? (wchar_t)towlower(stem[j]) : stem[j];
    lower[j] = 0;
    if (wcsstr(lower, L"pointer") || wcsstr(lower, L"arrow") ||
        wcsstr(stem, L"\u6307\u9488") || wcsstr(stem, L"\u7bad\u5934")) return 0;
    if (wcsstr(lower, L"hand") || wcsstr(stem, L"\u624b")) return 1;
    return -1;
}
static void CursorActiveDisplayName(wchar_t* out, int cch) {
    if (!out || cch <= 0) return;
    wchar_t parts[CURSOR_SLOT_COUNT][260];
    int count = 0;
    for (int i = 0; i < CURSOR_SLOT_COUNT; i++) {
        if (!g_cursorTypeFile[i][0]) continue;
        wchar_t disp[260];
        const wchar_t* rel = g_cursorTypeFile[i];
        const wchar_t* sep = wcsrchr(rel, L'\\');
        if (sep && sep != rel) {
            size_t n = (size_t)(sep - rel);
            if (n > 259) n = 259;
            memcpy(disp, rel, n * sizeof(wchar_t));
            disp[n] = 0;
        } else {
            CursorDisplayFromStored(rel, disp, 260);
        }
        int duplicate = 0;
        for (int j = 0; j < count; j++)
            if (lstrcmpiW(parts[j], disp) == 0) { duplicate = 1; break; }
        if (!duplicate && count < CURSOR_SLOT_COUNT) {
            wcsncpy(parts[count], disp, 259);
            parts[count][259] = 0;
            count++;
        }
    }
    wchar_t tmp[1024];
    tmp[0] = 0;
    for (int i = 0; i < count; i++) {
        size_t used = wcslen(tmp);
        if (used > 0 && used < 1023) { tmp[used++] = L'+'; tmp[used] = 0; }
        if (used < 1023) wcsncat(tmp, parts[i], 1023 - used);
    }
    if (!tmp[0]) wcsncpy(tmp, L"Default", 1023);
    wcsncpy(out, tmp, cch - 1);
    out[cch - 1] = 0;
}
static void CursorFitW(const wchar_t* src, float maxW, const unsigned char* adv, wchar_t* out, int cch) {
    if (!out || cch <= 0) return;
    out[0] = 0;
    if (!src) return;
    if (GameTextWidth(src, adv) <= maxW) { wcsncpy(out, src, cch - 1); out[cch - 1] = 0; return; }
    if (cch < 5) return;
    const wchar_t* ell = L"...";
    float ew = GameTextWidth(ell, adv);
    float w = 0.0f;
    int n = 0;
    for (const wchar_t* p = src; *p && n < cch - 4; ++p) {
        int c = *p;
        if (c < 0 || c > 255) continue;
        float cw = adv[c] > 0 ? (float)adv[c] : (c == 32 ? 8.0f : 0.0f);
        if (w + cw + ew > maxW) break;
        out[n++] = (wchar_t)c;
        w += cw;
    }
    out[n] = 0;
    wcsncat(out, ell, cch - (int)wcslen(out) - 1);
}
/* Native ImageFont width. StringWidth itself only needs a SexyString (MSVC
   std::string), which we cannot build safely from MinGW; ImageFont::StringWidth
   sums CharWidthKern(char, prev) anyway, so walk the ASCII name and call the
   same vtable method. Slot 9 = CharWidthKern (vt[7] StringWidth calls it). */
static int CursorNativeTextWidth(void* font, const char* s) {
    if (!font || !s || !s[0]) return 0;
    void** vt = *(void***)font;
    if (!vt || IsBadReadPtr(vt, 10 * 4)) return 0;
    typedef int (__thiscall *FontKernWidthFn)(void*, int, int);
    FontKernWidthFn kern = (FontKernWidthFn)vt[9];
    if (!kern || IsBadReadPtr((void*)kern, 1)) return 0;
    int total = 0, prev = 0;
    for (const unsigned char* p = (const unsigned char*)s; *p; ++p) {
        total += kern(font, (int)*p, prev);
        prev = (int)*p;
    }
    return total;
}
static void CursorFitAnsiNative(const char* src, void* font, int maxW, char* out, int cch) {
    if (!out || cch <= 0) return;
    out[0] = 0;
    if (!src) return;
    int fullW = CursorNativeTextWidth(font, src);
    if (fullW <= maxW) { strncpy(out, src, cch - 1); out[cch - 1] = 0; return; }
    if (cch < 5) return;
    int len = (int)strlen(src);
    int n = 0;
    char tmp[260];
    for (int i = 1; i <= len && i < (int)sizeof(tmp) && n < cch - 4; i++) {
        memcpy(tmp, src, (size_t)i); tmp[i] = 0;
        int w = CursorNativeTextWidth(font, tmp);
        if (w <= 0) continue;                      /* unrenderable/unknown chars */
        if (w + CursorNativeTextWidth(font, "...") > maxW) break;
        n = i;
    }
    if (n <= 0) n = 0;
    memcpy(out, src, (size_t)n);
    out[n] = 0;
    strncat(out, "...", (size_t)(cch - n - 1));
}
static void CursorAnsiToWide(const char* s, wchar_t* out, int cch) {
    if (!out || cch <= 0) return;
    int i = 0;
    if (s) for (; s[i] && i < cch - 1; i++) out[i] = (wchar_t)(unsigned char)s[i];
    out[i] = 0;
}
static void CursorWideToAnsi(const wchar_t* w, char* out, int cch) {
    if (!out || cch <= 0) return;
    out[0] = 0;
    if (!w) return;
    int i = 0;
    for (; w[i] && i < cch - 1; i++) out[i] = (w[i] >= 32 && w[i] < 127) ? (char)w[i] : '?';
    out[i] = 0;
}
static int CursorHasWideChars(const wchar_t* s) {
    if (!s) return 0;
    for (const wchar_t* p = s; *p; ++p) if ((unsigned int)*p > 0x7E) return 1;
    return 0;
}
static HCURSOR CursorLoadIconPath(const wchar_t* rel) {
    wchar_t dir[MAX_PATH];
    CursorDirW(dir, MAX_PATH);
    if (!dir[0]) return NULL;
    wchar_t path[2048];
    _snwprintf(path, sizeof(path) / sizeof(path[0]), L"%s\\%s", dir, rel);
    path[(sizeof(path) / sizeof(path[0])) - 1] = 0;
    HCURSOR h = LoadCursorFromFileW(path);
    if (!h) LOG("cursor: LoadCursorFromFile failed: %ls", path);
    return h;
}
static HCURSOR CursorLoadIconFile(const wchar_t* file) {
    if (!CursorAllowedName(file)) return NULL;
    return CursorLoadIconPath(file);
}
static HCURSOR CursorLoadIconRel(const wchar_t* rel) {
    if (!CursorStoredRelAllowed(rel)) return NULL;
    return CursorLoadIconPath(rel);
}
static HBITMAP CursorMakeThumb(HCURSOR h) {
    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = CURSOR_TILE_SIZE;
    bmi.bmiHeader.biHeight = -CURSOR_TILE_SIZE;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    HDC dc = CreateCompatibleDC(NULL);
    if (!dc) return NULL;
    void* bits = NULL;
    HBITMAP hb = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!hb) { DeleteDC(dc); return NULL; }
    HGDIOBJ old = SelectObject(dc, hb);
    HBRUSH br = CreateSolidBrush(kCursorTileBg);
    RECT rc = { 0, 0, CURSOR_TILE_SIZE, CURSOR_TILE_SIZE };
    FillRect(dc, &rc, br);
    DeleteObject(br);
    if (h) DrawIconEx(dc, (CURSOR_TILE_SIZE - 32) / 2, (CURSOR_TILE_SIZE - 32) / 2, h, 32, 32, 0, NULL, DI_NORMAL);
    if (bits) {
        unsigned char* p = (unsigned char*)bits;
        for (int i = 0; i < CURSOR_TILE_SIZE * CURSOR_TILE_SIZE; i++, p += 4) p[3] = 255;
    }
    SelectObject(dc, old);
    DeleteDC(dc);
    return hb;
}
static int CursorNameNaturalCmp(const wchar_t* a, const wchar_t* b) {
    while (*a && *b) {
        if (iswdigit(*a) && iswdigit(*b)) {
            wchar_t* ea = NULL; wchar_t* eb = NULL;
            unsigned long va = wcstoul(a, &ea, 10);
            unsigned long vb = wcstoul(b, &eb, 10);
            if (va != vb) return va < vb ? -1 : 1;
            a = ea; b = eb;
            continue;
        }
        wchar_t ca = (wchar_t)towlower(*a), cb = (wchar_t)towlower(*b);
        if (ca != cb) return ca < cb ? -1 : 1;
        a++; b++;
    }
    return *a ? 1 : (*b ? -1 : 0);
}
static int CursorItemCmp(const void* pa, const void* pb) {
    const CursorItem* a = (const CursorItem*)pa;
    const CursorItem* b = (const CursorItem*)pb;
    if (a->kind != b->kind) return (a->kind == CURSOR_ITEM_PRESET) ? -1 : 1;
    int c = CursorNameNaturalCmp(a->disp, b->disp);
    if (c) return c;
    return lstrcmpiW(a->file, b->file);
}
static void CursorPageCleanup(void) {
    for (int i = 0; i < g_cursorCount; i++) {
        if (g_cursorItems[i].icon) DestroyCursor(g_cursorItems[i].icon);
        if (g_cursorItems[i].thumb) DeleteObject(g_cursorItems[i].thumb);
        memset(&g_cursorItems[i], 0, sizeof(g_cursorItems[i]));
    }
    g_cursorCount = 0;
    InterlockedExchange(&g_cursorScroll, 0);
    CursorSetMsg("");
}
#define CURSOR_PRESET_SCAN_MAX 48
static int CursorNameOnlyCmp(const void* pa, const void* pb) {
    return CursorNameNaturalCmp((const wchar_t*)pa, (const wchar_t*)pb);
}
/* Scan one preset folder for its pointer and hand files.  The preferred layout
   is 0.* (pointer) + 1.* (hand); filenames containing pointer/hand (or the
   Chinese equivalents) also work.  If a folder holds exactly two unnamed
   cursor files and neither is explicitly numbered 2..10, the naturally first
   file becomes pointer and the second hand. */
static void CursorResolvePreset(const wchar_t* folderName, wchar_t* ptrRel, int ptrCch,
                                wchar_t* handRel, int handCch) {
    if (ptrRel && ptrCch > 0) ptrRel[0] = 0;
    if (handRel && handCch > 0) handRel[0] = 0;
    if (!folderName || !folderName[0]) return;
    wchar_t dir[MAX_PATH];
    CursorDirW(dir, MAX_PATH);
    if (!dir[0]) return;
    wchar_t folderPath[MAX_PATH * 2];
    _snwprintf(folderPath, sizeof(folderPath) / sizeof(folderPath[0]), L"%s\\%s", dir, folderName);
    folderPath[(sizeof(folderPath) / sizeof(folderPath[0])) - 1] = 0;
    wchar_t pat[MAX_PATH * 2 + 8];
    _snwprintf(pat, sizeof(pat) / sizeof(pat[0]), L"%s\\*", folderPath);
    pat[(sizeof(pat) / sizeof(pat[0])) - 1] = 0;
    wchar_t names[CURSOR_PRESET_SCAN_MAX][260];
    int count = 0;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            if (!CursorAllowedName(fd.cFileName)) continue;
            if (count >= CURSOR_PRESET_SCAN_MAX) { count = CURSOR_PRESET_SCAN_MAX; break; }
            wcsncpy(names[count], fd.cFileName, 259); names[count][259] = 0;
            count++;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    qsort(names, (size_t)count, sizeof(names[0]), CursorNameOnlyCmp);
    int roles[CURSOR_PRESET_SCAN_MAX];
    int ptr = -1, hand = -1, hasOtherNumeric = 0;
    for (int i = 0; i < count; i++) {
        roles[i] = CursorPresetRole(names[i]);
        if (roles[i] == 0 && ptr < 0) ptr = i;
        else if (roles[i] == 1 && hand < 0) hand = i;
        else if (roles[i] == -2) hasOtherNumeric = 1;
    }
    if ((ptr < 0 || hand < 0) && count == 2 && !hasOtherNumeric) {
        if (ptr < 0 && hand < 0) { ptr = 0; hand = 1; }
        else if (ptr < 0) ptr = (hand == 0) ? 1 : 0;
        else hand = (ptr == 0) ? 1 : 0;
    }
    if (ptr >= 0 && ptrRel && ptrCch > 0) {
        if (_snwprintf(ptrRel, (size_t)ptrCch, L"%s\\%s", folderName, names[ptr]) >= ptrCch)
            ptrRel[0] = 0;
        ptrRel[ptrCch - 1] = 0;
    }
    if (hand >= 0 && handRel && handCch > 0) {
        if (_snwprintf(handRel, (size_t)handCch, L"%s\\%s", folderName, names[hand]) >= handCch)
            handRel[0] = 0;
        handRel[handCch - 1] = 0;
    }
    if (ptrRel && handRel) {
        LOG("cursor: preset files=%d pointer=%s hand=%s", count,
            ptrRel[0] ? "ok" : "missing", handRel[0] ? "ok" : "missing");
    }
}
static void CursorPagePrepare(void) {
    CursorPageCleanup();
    wchar_t dir[MAX_PATH];
    CursorDirW(dir, MAX_PATH);
    if (!dir[0]) { CursorSetMsg("Cannot locate the game folder"); return; }
    CreateDirectoryW(dir, NULL);
    int presetCount = 0, fileCount = 0;
    wchar_t dirPat[MAX_PATH + 8];
    _snwprintf(dirPat, sizeof(dirPat) / sizeof(dirPat[0]), L"%s\\*", dir);
    dirPat[(sizeof(dirPat) / sizeof(dirPat[0])) - 1] = 0;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(dirPat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            if (g_cursorCount >= CURSOR_MAX_ITEMS) { CursorSetMsg("Too many presets/files (showing first 128)"); break; }
            CursorItem* it = &g_cursorItems[g_cursorCount++];
            memset(it, 0, sizeof(*it));
            it->kind = CURSOR_ITEM_PRESET;
            wcsncpy(it->file, fd.cFileName, 259); it->file[259] = 0;
            wcsncpy(it->disp, fd.cFileName, 259); it->disp[259] = 0;
            CursorResolvePreset(fd.cFileName, it->ptrRel, 260, it->handRel, 260);
            presetCount++;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    static const wchar_t* patterns[2] = { L"\\*.ani", L"\\*.cur" };
    for (int e = 0; e < 2; e++) {
        wchar_t pat[MAX_PATH + 16];
        _snwprintf(pat, sizeof(pat) / sizeof(pat[0]), L"%s%s", dir, patterns[e]);
        pat[(sizeof(pat) / sizeof(pat[0])) - 1] = 0;
        WIN32_FIND_DATAW fdf;
        HANDLE hf = FindFirstFileW(pat, &fdf);
        if (hf == INVALID_HANDLE_VALUE) continue;
        do {
            if (fdf.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            if (!CursorAllowedName(fdf.cFileName)) continue;
            if (g_cursorCount >= CURSOR_MAX_ITEMS) { CursorSetMsg("Too many presets/files (showing first 128)"); break; }
            CursorItem* it = &g_cursorItems[g_cursorCount++];
            memset(it, 0, sizeof(*it));
            it->kind = CURSOR_ITEM_FILE;
            wcsncpy(it->file, fdf.cFileName, 259); it->file[259] = 0;
            CursorDisplayFromFile(it->file, it->disp, 260);
            fileCount++;
        } while (FindNextFileW(hf, &fdf));
        FindClose(hf);
    }
    qsort(g_cursorItems, (size_t)g_cursorCount, sizeof(CursorItem), CursorItemCmp);
    for (int i = 0; i < g_cursorCount; i++) {
        CursorItem* it = &g_cursorItems[i];
        HCURSOR hcur = NULL;
        if (it->kind == CURSOR_ITEM_PRESET) {
            if (it->ptrRel[0]) hcur = CursorLoadIconRel(it->ptrRel);
            if (!hcur && it->handRel[0]) hcur = CursorLoadIconRel(it->handRel);
        } else {
            hcur = CursorLoadIconFile(it->file);
        }
        if (!hcur) continue;
        it->icon = hcur;
        it->thumb = CursorMakeThumb(hcur);
    }
    LOG("cursor: page prepared count=%d presets=%d files=%d dir=%ls", g_cursorCount, presetCount, fileCount, dir);
}
static int CursorIsApplied(int idx) {
    if (idx < 0 || idx >= g_cursorCount) return 0;
    CursorItem* it = &g_cursorItems[idx];
    if (it->kind == CURSOR_ITEM_PRESET) {
        return it->ptrRel[0] && it->handRel[0] &&
               g_cursorTypeFile[0][0] && g_cursorTypeFile[1][0] &&
               lstrcmpiW(it->ptrRel, g_cursorTypeFile[0]) == 0 &&
               lstrcmpiW(it->handRel, g_cursorTypeFile[1]) == 0;
    }
    int slot = CursorFileSlot(it->file);
    return g_cursorTypeFile[slot][0] &&
           lstrcmpiW(it->file, g_cursorTypeFile[slot]) == 0;
}
static int CursorHitApply(int mx, int my) {
    for (int r = 0; r < CURSOR_VISIBLE_ROWS; r++) {
        int idx = (int)g_cursorScroll + r;
        if (idx >= g_cursorCount) break;
        int ry = CURSOR_ROW_Y0 + r * CURSOR_ROW_STEP;
        if (SbInRect(mx, my, CURSOR_APPLY_X, ry, CURSOR_APPLY_W, CURSOR_APPLY_H)) return idx;
    }
    return -1;
}
static HDC CursorGetHdcFromGraphics(void* g) {
    if (!g || IsBadReadPtr(g, 0x84)) return NULL;
    for (int off = 0; off <= 0x80; off += 4) {
        DWORD_PTR v = *(DWORD_PTR*)((char*)g + off);
        if (v > 0x10000 && GetObjectType((HGDIOBJ)v) == OBJ_DC) return (HDC)v;
    }
    return NULL;
}
static void CursorDrawApplyLabel(void* g, int x, int y, const char* label, int disabled, int hover) {
    void* img = SbImgPtr(disabled ? 0x6A76FC : 0x6A79CC);
    if (img) SbDrawButtonImageAsm(g, img, x, y);
    int c = disabled ? 0x7F : 0xFF;
    void* font = SbFontPtr(0x6A74B0);
    if (label && font) SbTextRGBA(g, x + 0x3A, y + 0x1E, label, c, c, c, c, font, 1, 0);
    if (hover && !disabled) {
        void* hv = SbImgPtr(0x6A77E0);
        if (hv) SbDrawButtonImageAsm(g, hv, x, y);
    }
}
static void CursorDrawStoneButtonRect(void* g, int x, int y, int w, const char* label, int hover) {
    if (w < 72) w = 72;
    SbDrawImageAt(g, 0x6A72A0, x, y);
    for (int cx = x + 36; cx < x + w - 36; cx += 46) SbDrawImageAt(g, 0x6A78F4, cx, y);
    SbDrawImageAt(g, 0x6A7258, x + w - 36, y);
    void* font = SbFontPtr(hover ? 0x6A7248 : 0x6A7AD4);
    if (font && label) SbTextWhite(g, x + w / 2, y + 28, label, font, 1, 0);
}
static void CursorDrawStoneButton(void* g, int y, int hover) {
    CursorDrawStoneButtonRect(g, CURSOR_RESTORE_X, y, CURSOR_RESTORE_W, "Restore Default", hover);
}
static HDC CursorAcquireGdiHdc(void* g, int* own) {
    if (own) *own = 0;
    HDC h = CursorGetHdcFromGraphics(g);
    if (h) return h;
    /* The AlmanacDialog's Graphics target is a MemoryImage (no DC of its own).
       The manager/options rows get a DC from the presented DDraw surface; do the
       same here so GDI+ rows land in the frame the game is about to present. */
    if (!g_presentSrc || IsBadReadPtr(g_presentSrc, 4)) return NULL;
    void** svt = *(void***)g_presentSrc;
    if (!svt || IsBadReadPtr(svt, 27 * 4) || !svt[17] || !svt[26]) return NULL;
    HDC hdc = NULL;
    if (SUCCEEDED(((SurfGetDCFn)svt[17])(g_presentSrc, &hdc)) && hdc) {
        if (own) *own = 1;
        return hdc;
    }
    return NULL;
}
static void CursorReleaseGdiHdc(HDC h, int own) {
    if (!h || !own || !g_presentSrc || IsBadReadPtr(g_presentSrc, 4)) return;
    void** svt = *(void***)g_presentSrc;
    if (svt && !IsBadReadPtr(svt, 27 * 4) && svt[26]) ((SurfReleaseDCFn)svt[26])(g_presentSrc, h);
}
static void CursorDrawPage(void* self, void* g) {
    if (!g) return;
    int focus = 0, mx = -1, my = -1;
    focus = SbLocalMouse(self, &mx, &my);
    HDC preHdc = NULL;
    int preOwn = 0;
    if (SbImgPtr(0x6A780C)) SbDrawImageAt(g, 0x6A780C, 0, 0);
    else {
        preHdc = CursorAcquireGdiHdc(g, &preOwn);
        if (preHdc) {
            Graphics bg(preHdc);
            SolidBrush fill(Color(255, 236, 214, 166));
            bg.FillRectangle(&fill, 0, 0, 800, 600);
        }
        CursorReleaseGdiHdc(preHdc, preOwn);
    }
    void* titleFont = SbFontPtr(0x6A7714);
    if (titleFont) SbTextWhite(g, 400, 60, "CURSOR", titleFont, 1, 0);
    for (int r = 0; r < CURSOR_VISIBLE_ROWS; r++) {
        int idx = (int)g_cursorScroll + r;
        if (idx >= g_cursorCount) break;
        int ry = CURSOR_ROW_Y0 + r * CURSOR_ROW_STEP;
        int applied = CursorIsApplied(idx);
        CursorDrawApplyLabel(g, CURSOR_APPLY_X, ry, applied ? "Applied" : "Apply", applied ? 1 : 0,
                             focus && !applied && SbInRect(mx, my, CURSOR_APPLY_X, ry, CURSOR_APPLY_W, CURSOR_APPLY_H));
    }
    CursorDrawStoneButtonRect(g, CURSOR_OPEN_X, CURSOR_OPEN_Y, CURSOR_OPEN_W, "Open Folder",
                              focus && SbInRect(mx, my, CURSOR_OPEN_X, CURSOR_OPEN_Y, CURSOR_OPEN_W, CURSOR_OPEN_H));
    CursorDrawStoneButton(g, CURSOR_RESTORE_Y, focus && SbInRect(mx, my, CURSOR_RESTORE_X, CURSOR_RESTORE_Y, CURSOR_RESTORE_W, CURSOR_RESTORE_H));
    CursorDrawStoneButtonRect(g, CURSOR_REFRESH_X, CURSOR_REFRESH_Y, CURSOR_REFRESH_W, "Refresh",
                              focus && SbInRect(mx, my, CURSOR_REFRESH_X, CURSOR_REFRESH_Y, CURSOR_REFRESH_W, CURSOR_REFRESH_H));
    DWORD closeImg = (focus && SbInRect(mx, my, CURSOR_CLOSE_X, CURSOR_CLOSE_Y, CURSOR_CLOSE_W, CURSOR_CLOSE_H)) ? 0x6A75A4 : 0x6A7660;
    SbDrawImageAt(g, closeImg, CURSOR_CLOSE_X, CURSOR_CLOSE_Y);
    void* closeFont = SbFontPtr(0x6A77F8);
    if (closeFont) SbLabelRGBA(g, 712, 589, kSbClose, 42, 42, 90, 255, closeFont, 0, 0);

    int ownHdc = 0;
    HDC hdc = CursorAcquireGdiHdc(g, &ownHdc);
    if (hdc) {
        static int hdcLogged = 0;
        if (!hdcLogged) { hdcLogged = 1; LOG("cursor: gdi hdc=%p own=%d present=%p g=%p", hdc, ownHdc, g_presentSrc, g); }
        Graphics gr(hdc);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);
        gr.SetTextRenderingHint(TextRenderingHintAntiAlias);
        if (!titleFont) {
            float tw = GameTextWidth(L"CURSOR", kfont24Adv);
            DrawGameTextSz(gr, L"CURSOR", 400.0f - tw * 0.5f, 38.0f, 24, Color(255, 255, 255, 255));
        }
        for (int r = 0; r < CURSOR_VISIBLE_ROWS; r++) {
            int idx = (int)g_cursorScroll + r;
            if (idx >= g_cursorCount) break;
            int top = CURSOR_ROW_Y0 + r * CURSOR_ROW_STEP;
            CursorItem* it = &g_cursorItems[idx];
            float tx = 68.0f;
            float ty = (float)(top + 3);
            if (it->thumb) {
                Bitmap tb(it->thumb, NULL);
                gr.DrawImage(&tb, RectF(tx, ty, (REAL)CURSOR_TILE_SIZE, (REAL)CURSOR_TILE_SIZE),
                             0, 0, CURSOR_TILE_SIZE, CURSOR_TILE_SIZE, UnitPixel);
            } else {
                SolidBrush fill(Color(255, 226, 205, 168));
                gr.FillRectangle(&fill, tx, ty, (REAL)CURSOR_TILE_SIZE, (REAL)CURSOR_TILE_SIZE);
                DrawGameText(gr, L"?", tx + 13.0f, ty + 6.0f, true, Color(255, 90, 70, 40), false, 1.0f);
            }
            Pen border(Color(255, 110, 80, 45), 1.5f);
            gr.DrawRectangle(&border, tx, ty, (REAL)CURSOR_TILE_SIZE, (REAL)CURSOR_TILE_SIZE);
        }
        if (g_cursorMsg[0]) {
            wchar_t wmsg[160], fitMsg[160];
            CursorAnsiToWide(g_cursorMsg, wmsg, 160);
            CursorFitW(wmsg, 520.0f, kfont15Adv, fitMsg, 160);
            DrawGameText(gr, fitMsg, 20.0f, 576.0f, false, Color(255, 255, 218, 120), true, 0.9f);
        }
    }
    CursorReleaseGdiHdc(hdc, ownHdc);

    /* row numbers/names use the same native 5077 list font as the ENDLESS
       manager; the name is truncated to a fixed pixel width measured by the
       native ImageFont (so the Apply button can never be overlapped). */
    void* listFont = SbFontPtr(0x6A75C8);
    if (listFont) {
        static int nativeFontLogged = 0;
        if (!nativeFontLogged) {
            nativeFontLogged = 1;
            LOG("cursor: native listFont=%p w(CURSOR)=%d w(Apply)=%d w(...)=%d", listFont,
                CursorNativeTextWidth(listFont, "CURSOR"), CursorNativeTextWidth(listFont, "Apply"),
                CursorNativeTextWidth(listFont, "..."));
        }
        for (int r = 0; r < CURSOR_VISIBLE_ROWS; r++) {
            int idx = (int)g_cursorScroll + r;
            if (idx >= g_cursorCount) break;
            int top = CURSOR_ROW_Y0 + r * CURSOR_ROW_STEP;
            int baseY = top + 31;
            char num[16], name[260], fit[260];
            snprintf(num, sizeof(num), "%02d.", idx + 1);
            int wide = CursorHasWideChars(g_cursorItems[idx].disp);
            SbTextWhite(g, 60, baseY, num, listFont, 2, 0);
            auto run = wide ? YanKai::Run(g_cursorItems[idx].disp, 22, (int)kCursorNameMaxW,
                                           Color(255,255,255,255), 2) : nullptr;
            if (!run || !FontxBlit(g, run, 109 + (int)*(float*)((BYTE*)g+8),
                    baseY - 10 - run->h/2 + (int)*(float*)((BYTE*)g+12))) {
                CursorWideToAnsi(g_cursorItems[idx].disp, name, 260);
                CursorFitAnsiNative(name, listFont, (int)kCursorNameMaxW, fit, 260);
                SbTextWhite(g, 112, baseY, fit, listFont, 0, 0);
            }
        }
        if (g_cursorCount == 0) {
            SbTextWhite(g, 400, 270, "No presets or cursor files found in the cursor folder.", listFont, 1, 0);
            SbTextWhite(g, 400, 302, "Create a preset folder with pointer and hand cursors, then click Refresh.", listFont, 1, 0);
        }
        if (g_cursorMsg[0] && !hdc) {
            char fitMsg[160];
            CursorFitAnsiNative(g_cursorMsg, listFont, 520, fitMsg, sizeof(fitMsg));
            SbTextRGBA(g, 20, 590, fitMsg, 255, 218, 120, 255, listFont, 0, 0);
        }
    }
}
static void CursorRefresh(void);
static void CursorDrawOptionValue(Graphics& g, float boxX, float boxY, float boxW, float boxH) {
    DrawBox(g, boxX, boxY, boxW, boxH, 4.0f, false);
    wchar_t active[64], fit[64];
    CursorActiveDisplayName(active, 64);
    const wchar_t* label = LangTextW(active);
    if (CursorHasWideChars(label) && YanKai::Label(g, label, boxX+4, boxY, boxW-8, boxH,
            17, Color(255, 218, 222, 236))) return;
    CursorFitW(active, boxW - 10.0f, kfont15Adv, fit, 64);
    DrawGameText(g, fit, boxX + 5.0f, boxY + 4.0f, false, Color(255, 255, 255, 255), false, 1.0f);
}

/* =====================================================================
   DEBUG SETTINGS
   - OPTIONS > DEBUG SETTINGS opens a CURSOR-style modal page over the
     stock View Almanac modal (same AlmanacDialog vtable hooks as CURSOR).
   - The page has five switch rows:
       show plant health / show zombie health / show slot CD / show waves
       superior pause (the old TEC PAUSE option, now rendered here)
     plus a bottom-centre Restore Default button and a bottom-right Close.
   - The first four switches are implemented by the Board::DrawGameObjects
     render overlay below (the same in-game information the user's external
     fixer showed): plant health bars, zombie health bars + HP text, seed
     packet cooldown text and the current/total wave text.
   - superior pause still uses the existing TecPause registry value so an
     already-enabled TEC PAUSE state survives the rename/move of the option.
   ===================================================================== */
#define DEBUGSET_WM_OPEN     (WM_APP + 0x5B)
#define DEBUGSET_ROW_Y0      106
#define DEBUGSET_ROW_STEP    50
#define DEBUGSET_ROW_H       48
#define DEBUGSET_LABEL_X     82
#define DEBUGSET_CHECK_X     700
#define DEBUGSET_CHECK_DY    1
#define DEBUGSET_RESTORE_X   226
#define DEBUGSET_RESTORE_Y   530
#define DEBUGSET_RESTORE_W   348
#define DEBUGSET_RESTORE_H   46
#define DEBUGSET_CLOSE_X     700
#define DEBUGSET_CLOSE_Y     570
#define DEBUGSET_CLOSE_W     89
#define DEBUGSET_CLOSE_H     26

static const wchar_t* const kDebugKeyNames[4] = {
    L"DebugShowPlantHealth", L"DebugShowZombieHealth", L"DebugShowSlotCD", L"DebugShowWaves"
};
static const char* const kDebugRowNames[4] = {
    "show plant health", "show zombie health", "show slot CD", "show waves"
};

static int DebugRowOn(int row) {
    if (row == 0) return (g_debugInfoFlags & DBG_PLANT_HEALTH) != 0;
    if (row == 1) return (g_debugInfoFlags & DBG_ZOMBIE_HEALTH) != 0;
    if (row == 2) return (g_debugInfoFlags & DBG_SLOT_CD) != 0;
    if (row == 3) return (g_debugInfoFlags & DBG_WAVES) != 0;
    if (row == 4) return g_tecPause != 0;
    return 0;
}
/* 0..4 = switch rows, 5 = Restore Default, 6 = Close, -1 = none */
static int DebugPageHit(int mx, int my) {
    for (int i = 0; i < 5; i++) {
        int top = DEBUGSET_ROW_Y0 + i * DEBUGSET_ROW_STEP;
        if (mx >= 60 && mx < 760 && my >= top && my < top + DEBUGSET_ROW_H) return i;
    }
    if (SbInRect(mx, my, DEBUGSET_RESTORE_X, DEBUGSET_RESTORE_Y,
                 DEBUGSET_RESTORE_W, DEBUGSET_RESTORE_H)) return 5;
    if (SbInRect(mx, my, DEBUGSET_CLOSE_X, DEBUGSET_CLOSE_Y,
                 DEBUGSET_CLOSE_W, DEBUGSET_CLOSE_H)) return 6;
    return -1;
}
static void DebugDrawPage(void* self, void* g) {
    if (!g) return;
    int focus = 0, mx = -1, my = -1;
    focus = SbLocalMouse(self, &mx, &my);
    HDC preHdc = NULL;
    int preOwn = 0;
    if (SbImgPtr(0x6A780C)) SbDrawImageAt(g, 0x6A780C, 0, 0);
    else {
        preHdc = CursorAcquireGdiHdc(g, &preOwn);
        if (preHdc) {
            Graphics bg(preHdc);
            SolidBrush fill(Color(255, 236, 214, 166));
            bg.FillRectangle(&fill, 0, 0, 800, 600);
        }
        CursorReleaseGdiHdc(preHdc, preOwn);
    }

    void* titleFont = SbFontPtr(0x6A7714);
    if (titleFont) SbTextWhite(g, 400, 60, "DEBUG SETTINGS", titleFont, 1, 0);
    void* listFont = SbFontPtr(0x6A75C8);
    int hot = focus ? DebugPageHit(mx, my) : -1;
    for (int i = 0; i < 5; i++) {
        int top = DEBUGSET_ROW_Y0 + i * DEBUGSET_ROW_STEP;
        const char* label = (i < 4) ? kDebugRowNames[i] : "superior pause";
        if (listFont) {
            if (hot == i)
                SbTextRGBA(g, DEBUGSET_LABEL_X, top + 31, label, 255, 236, 140, 255, listFont, 0, 0);
            else
                SbTextWhite(g, DEBUGSET_LABEL_X, top + 31, label, listFont, 0, 0);
        }
        int on = DebugRowOn(i);
        void* chk = SbImgPtr(on ? 0x6A71B4 : 0x6A7B4C);
        if (chk) SbDrawImageAsm(g, chk, DEBUGSET_CHECK_X, top + DEBUGSET_CHECK_DY);
        else if (listFont)
            SbTextWhite(g, DEBUGSET_CHECK_X + 8, top + 31, on ? "ON" : "OFF", listFont, 0, 0);
    }
    CursorDrawStoneButtonRect(g, DEBUGSET_RESTORE_X, DEBUGSET_RESTORE_Y,
                              DEBUGSET_RESTORE_W, "Restore Default", hot == 5);
    DWORD closeImg = (hot == 6) ? 0x6A75A4 : 0x6A7660;
    SbDrawImageAt(g, closeImg, DEBUGSET_CLOSE_X, DEBUGSET_CLOSE_Y);
    void* closeFont = SbFontPtr(0x6A77F8);
    if (closeFont) SbLabelRGBA(g, 712, 589, kSbClose, 42, 42, 90, 255, closeFont, 0, 0);
}
static void DebugAlmUpdateImpl(void* self) {
    if (!g_debugUiOpen) return;
    int mx = -1, my = -1;
    int focus = SbLocalMouse(self, &mx, &my);
    int hot = focus && DebugPageHit(mx, my) >= 0;
    if (focus) SbSetCursorEx(self, hot ? 1 : 0);
    SbMarkDirty(self);
}
static void DebugAlmDrawImpl(void* self, void* g) {
    if (g_debugUiOpen) DebugDrawPage(self, g);
}
static void DebugAlmMouseDownImpl(void* self, int x, int y, int clickCount) {
    (void)self; (void)x; (void)y; (void)clickCount;
}
static void DebugSetInfoFlag(int row, int on) {
    LONG bit = 1L << row;
    LONG f = g_debugInfoFlags;
    LONG nf = on ? (f | bit) : (f & ~bit);
    InterlockedExchange(&g_debugInfoFlags, nf);
    RegSetDword(kDebugKeyNames[row], (DWORD)(on ? 1 : 0));
    LOG("debugsettings: %s -> %s (flags=%ld)", kDebugRowNames[row], on ? "ON" : "OFF", nf);
}
static void DebugToggleRow(int row) {
    if (row >= 0 && row < 4) DebugSetInfoFlag(row, !DebugRowOn(row));
    else if (row == 4) ToggleTecPauseOption();
}
static void DebugRestoreDefaults(void) {
    LONG oldf = g_debugInfoFlags;
    InterlockedExchange(&g_debugInfoFlags, 0);
    for (int i = 0; i < 4; i++) RegSetDword(kDebugKeyNames[i], 0);
    if (g_tecPause) ToggleTecPauseOption();
    else {
        RegSetDword(L"TecPause", 0);
        TecPatchBlob(0);
        *(unsigned char*)0x6A9EAA = 0;
        *(unsigned char*)0x6A9EAB = 0;
    }
    InterlockedExchange(&g_forceRender, 1);
    LOG("debugsettings: restored defaults (old flags=%ld, superiorPause now=%d)", oldf, (int)g_tecPause);
}
static void DebugAlmMouseUpImpl(void* self, int x, int y, int clickCount) {
    (void)clickCount;
    int hit = DebugPageHit(x, y);
    if (hit == 6) { DebugCloseDialog(); return; }
    if (hit == 5) { DebugRestoreDefaults(); SbMarkDirty(self); return; }
    if (hit >= 0) { DebugToggleRow(hit); SbMarkDirty(self); }
}
static void DebugLoadSaved(void) {
    LONG f = 0;
    if (RegGetDword(kDebugKeyNames[0], 0) & 1) f |= DBG_PLANT_HEALTH;
    if (RegGetDword(kDebugKeyNames[1], 0) & 1) f |= DBG_ZOMBIE_HEALTH;
    if (RegGetDword(kDebugKeyNames[2], 0) & 1) f |= DBG_SLOT_CD;
    if (RegGetDword(kDebugKeyNames[3], 0) & 1) f |= DBG_WAVES;
    InterlockedExchange(&g_debugInfoFlags, f);
    LOG("debugsettings: loaded flags=%ld (plant=%d zombie=%d cd=%d waves=%d) superiorPause=%d",
        f, (f & DBG_PLANT_HEALTH) != 0, (f & DBG_ZOMBIE_HEALTH) != 0,
        (f & DBG_SLOT_CD) != 0, (f & DBG_WAVES) != 0, (int)g_tecPause);
}

static void CursorScrollBy(int delta) {
    int max = g_cursorCount - CURSOR_VISIBLE_ROWS;
    if (max < 0) max = 0;
    int s = (int)g_cursorScroll + delta;
    if (s < 0) s = 0;
    if (s > max) s = max;
    InterlockedExchange(&g_cursorScroll, s);
}
static void CursorCloseDialog(void) {
    void* app = g_cursorDialogApp ? g_cursorDialogApp : g_lawnApp;
    if (app) Adv6xKillAlmanacDialog(app);
}
static void CursorOpenFolder(void) {
    wchar_t dir[MAX_PATH];
    CursorDirW(dir, MAX_PATH);
    if (!dir[0]) { CursorSetMsg("Cannot locate the cursor folder"); return; }
    CreateDirectoryW(dir, NULL);
    INT_PTR r = (INT_PTR)ShellExecuteW(NULL, L"open", dir, NULL, NULL, SW_SHOWNORMAL);
    LOG("cursor: open folder %ls result=%d", dir, (int)r);
    if (r <= 32) CursorSetMsg("Cannot open the cursor folder in Explorer");
}
static void CursorReloadList(void) {
    CursorPagePrepare();
    if (!g_cursorMsg[0]) CursorSetMsg("Cursor presets refreshed");
}
static void CursorApplyItem(int idx) {
    if (idx < 0 || idx >= g_cursorCount) return;
    CursorItem* it = &g_cursorItems[idx];
    if (it->kind == CURSOR_ITEM_PRESET) {
        if (!it->ptrRel[0] || !it->handRel[0]) {
            CursorSetMsg("Preset needs pointer and hand cursor files");
            return;
        }
        if (g_cursorTypeFile[0][0] && g_cursorTypeFile[1][0] &&
            lstrcmpiW(it->ptrRel, g_cursorTypeFile[0]) == 0 &&
            lstrcmpiW(it->handRel, g_cursorTypeFile[1]) == 0) return;
        HCURSOR h0 = CursorLoadIconRel(it->ptrRel);
        HCURSOR h1 = CursorLoadIconRel(it->handRel);
        if (!h0 || !h1) {
            if (h0) DestroyCursor(h0);
            if (h1) DestroyCursor(h1);
            CursorSetMsg("Cannot load the preset's cursor files");
            return;
        }
        HCURSOR old0 = g_cursorTypeHandle[0];
        HCURSOR old1 = g_cursorTypeHandle[1];
        g_cursorTypeHandle[0] = h0;
        g_cursorTypeHandle[1] = h1;
        wcsncpy(g_cursorTypeFile[0], it->ptrRel, 259); g_cursorTypeFile[0][259] = 0;
        wcsncpy(g_cursorTypeFile[1], it->handRel, 259); g_cursorTypeFile[1][259] = 0;
        wchar_t key[32];
        CursorSlotKey(0, key, 32); RegSetString(key, g_cursorTypeFile[0]);
        CursorSlotKey(1, key, 32); RegSetString(key, g_cursorTypeFile[1]);
        InterlockedExchange(&g_cursorEnforceLog, 1);
        CursorRefresh();
        if (old0 && old0 != h0) DestroyCursor(old0);
        if (old1 && old1 != h1) DestroyCursor(old1);
        CursorSetMsg("");
        LOG("cursor: applied preset folder=%ls ptr=%ls hand=%ls handles=%p/%p",
            it->file, it->ptrRel, it->handRel, h0, h1);
        return;
    }
    int slot = CursorFileSlot(it->file);
    if (g_cursorTypeFile[slot][0] &&
        lstrcmpiW(g_cursorTypeFile[slot], it->file) == 0) return;
    HCURSOR h = CursorLoadIconFile(it->file);
    if (!h) { CursorSetMsg("Cannot load the selected cursor file"); return; }
    HCURSOR old = g_cursorTypeHandle[slot];
    g_cursorTypeHandle[slot] = h;
    wcsncpy(g_cursorTypeFile[slot], it->file, 259); g_cursorTypeFile[slot][259] = 0;
    wchar_t key[32];
    CursorSlotKey(slot, key, 32);
    RegSetString(key, g_cursorTypeFile[slot]);
    InterlockedExchange(&g_cursorEnforceLog, 1);
    CursorRefresh();
    if (old && old != h) DestroyCursor(old);
    CursorSetMsg("");
    LOG("cursor: applied slot=%d file=%ls handle=%p", slot, it->file, h);
}
static void CursorRestoreDefault(void) {
    HCURSOR old[CURSOR_SLOT_COUNT];
    for (int i = 0; i < CURSOR_SLOT_COUNT; i++) {
        old[i] = g_cursorTypeHandle[i];
        g_cursorTypeHandle[i] = NULL;
        g_cursorTypeFile[i][0] = 0;
        wchar_t key[32];
        CursorSlotKey(i, key, 32);
        RegDeleteString(key);
    }
    CursorRefresh();
    for (int i = 0; i < CURSOR_SLOT_COUNT; i++) if (old[i]) DestroyCursor(old[i]);
    CursorSetMsg("");
    LOG("cursor: restored default for all cursor slots");
}
static void CursorLoadSaved(void) {
    int loaded = 0;
    for (int i = 0; i < CURSOR_SLOT_COUNT; i++) {
        wchar_t key[32];
        CursorSlotKey(i, key, 32);
        wchar_t fn[260];
        if (!RegGetString(key, fn, 260)) continue;
        if (!CursorStoredRelAllowed(fn)) { LOG("cursor: invalid saved slot %d ignored", i); continue; }
        HCURSOR h = CursorLoadIconRel(fn);
        if (!h) { LOG("cursor: saved slot %d file cannot be loaded: %ls", i, fn); continue; }
        if (g_cursorTypeHandle[i]) DestroyCursor(g_cursorTypeHandle[i]);
        g_cursorTypeHandle[i] = h;
        wcsncpy(g_cursorTypeFile[i], fn, 259); g_cursorTypeFile[i][259] = 0;
        loaded++;
        LOG("cursor: loaded saved slot=%d file=%ls handle=%p", i, fn, h);
    }
    if (loaded) {
        InterlockedExchange(&g_cursorEnforceLog, 1);
        CursorRefresh();
    }
}

/* ---- view-almanac modal hooks + EnforceCursor vtable hook ---- */
typedef void (__thiscall *CursorEnforceFn)(void*);
typedef void (__thiscall *CursorAlmUpdateFn)(void*);
typedef void (__thiscall *CursorAlmDrawFn)(void*, void*);
typedef void (__thiscall *CursorAlmMouseFn)(void*, int, int, int);
typedef void (__thiscall *CursorOptButtonDepressFn)(void*, int);
static CursorEnforceFn g_cursorEnforceOrig = NULL;
static CursorAlmUpdateFn g_cursorAlmUpdateOrig = NULL;
static CursorAlmDrawFn g_cursorAlmDrawOrig = NULL;
static CursorAlmMouseFn g_cursorAlmMouseDownOrig = NULL;
static CursorAlmMouseFn g_cursorAlmMouseUpOrig = NULL;

static void __thiscall CursorEnforceImpl(void* self) {
    if (self && !IsBadReadPtr(self, 0x4d0)) {
        int cn = *(int*)((char*)self + 0x4b0);
        if (cn >= 0 && cn < CURSOR_SLOT_COUNT && g_cursorTypeHandle[cn]) {
            unsigned char seh = *(unsigned char*)((char*)self + 0x340);
            unsigned char in = *(unsigned char*)((char*)self + 0x4cc);
            void* ov = *(void**)((char*)self + 0x3e8);
            if (!seh && in && !ov) {
                /* Do NOT run the game's original EnforceCursor here: it would set
                   the stock cursor for this slot with a separate SetCursor call
                   first and only then return to us. That intermediate stock
                   cursor became a one-frame flash when Apply switched back to
                   pointer. The stock-cursor branch has no other side effects, so
                   substitute the custom handle for this cursor slot directly. */
                SetCursor(g_cursorTypeHandle[cn]);
                if (InterlockedExchange(&g_cursorEnforceLog, 0))
                    LOG("cursor: custom slot=%d enforced handle=%p", cn, g_cursorTypeHandle[cn]);
                return;
            }
            static DWORD lastSuspendedLog = 0;
            DWORD now = GetTickCount();
            if ((DWORD)(now - lastSuspendedLog) > 250) {
                lastSuspendedLog = now;
                LOG("cursor: custom slot=%d suspended (seh=%d in=%d override=%p)", cn, (int)seh, (int)in, ov);
            }
        }
    }
    if (g_cursorEnforceOrig) g_cursorEnforceOrig(self);
}
static void CursorRefresh(void) {
    void* app = g_lawnApp ? g_lawnApp : g_esApp;
    if (!app) app = g_cursorDialogApp;
    if (!app || IsBadReadPtr(app, 0x4d0)) return;
    CursorEnforceImpl(app);
}
static void __thiscall CursorAlmUpdateImpl(void* self) {
    if (g_debugUiOpen) { DebugAlmUpdateImpl(self); return; }
    if (!g_cursorUiOpen) { if (g_cursorAlmUpdateOrig) g_cursorAlmUpdateOrig(self); return; }
    if (!self) return;
    void* app = *(void**)((char*)self + 0x16C);
    g_cursorDialogApp = app ? app : g_lawnApp;
    int mx = -1, my = -1;
    int focus = SbLocalMouse(self, &mx, &my);
    int hot = 0;
    if (focus) {
        if (SbInRect(mx, my, CURSOR_CLOSE_X, CURSOR_CLOSE_Y, CURSOR_CLOSE_W, CURSOR_CLOSE_H)) hot = 1;
        else if (SbInRect(mx, my, CURSOR_RESTORE_X, CURSOR_RESTORE_Y, CURSOR_RESTORE_W, CURSOR_RESTORE_H)) hot = 1;
        else if (SbInRect(mx, my, CURSOR_OPEN_X, CURSOR_OPEN_Y, CURSOR_OPEN_W, CURSOR_OPEN_H)) hot = 1;
        else if (SbInRect(mx, my, CURSOR_REFRESH_X, CURSOR_REFRESH_Y, CURSOR_REFRESH_W, CURSOR_REFRESH_H)) hot = 1;
        else {
            int idx = CursorHitApply(mx, my);
            if (idx >= 0 && !CursorIsApplied(idx)) hot = 1;
        }
    }
    if (focus) SbSetCursorEx(self, hot ? 1 : 0);
    SbMarkDirty(self);
}
static void __thiscall CursorAlmDrawImpl(void* self, void* g) {
    if (g_debugUiOpen) { DebugAlmDrawImpl(self, g); return; }
    if (!g_cursorUiOpen) {
        if (g_cursorAlmDrawOrig) {
            g_cursorAlmDrawOrig(self, g);
            if (!g_adv6xMenuOpen) ClearClassicMargin(g);
        }
        return;
    }
    static int logged = 0;
    if (!logged) {
        logged = 1;
        LOG("cursor: page draw self=%p vt=%p g=%p hdc=%p count=%d bg=%p titleFont=%p",
            self, (self && !IsBadReadPtr(self, 4)) ? *(void**)self : NULL, g,
            CursorGetHdcFromGraphics(g), g_cursorCount, SbImgPtr(0x6A780C), SbFontPtr(0x6A7714));
    }
    CursorDrawPage(self, g);
}
static void __thiscall CursorAlmMouseDownImpl(void* self, int x, int y, int clickCount) {
    if (g_debugUiOpen) { DebugAlmMouseDownImpl(self, x, y, clickCount); return; }
    if (!g_cursorUiOpen) { if (g_cursorAlmMouseDownOrig) g_cursorAlmMouseDownOrig(self, x, y, clickCount); return; }
}
static void __thiscall CursorAlmMouseUpImpl(void* self, int x, int y, int clickCount) {
    if (g_debugUiOpen) { DebugAlmMouseUpImpl(self, x, y, clickCount); return; }
    if (!g_cursorUiOpen) { if (g_cursorAlmMouseUpOrig) g_cursorAlmMouseUpOrig(self, x, y, clickCount); return; }
    (void)clickCount;
    if (!self) return;
    if (SbInRect(x, y, CURSOR_CLOSE_X, CURSOR_CLOSE_Y, CURSOR_CLOSE_W, CURSOR_CLOSE_H)) { CursorCloseDialog(); return; }
    if (SbInRect(x, y, CURSOR_OPEN_X, CURSOR_OPEN_Y, CURSOR_OPEN_W, CURSOR_OPEN_H)) {
        CursorOpenFolder(); SbMarkDirty(self); return;
    }
    if (SbInRect(x, y, CURSOR_REFRESH_X, CURSOR_REFRESH_Y, CURSOR_REFRESH_W, CURSOR_REFRESH_H)) {
        CursorReloadList(); SbMarkDirty(self); return;
    }
    if (SbInRect(x, y, CURSOR_RESTORE_X, CURSOR_RESTORE_Y, CURSOR_RESTORE_W, CURSOR_RESTORE_H)) {
        CursorRestoreDefault(); SbMarkDirty(self); return;
    }
    int idx = CursorHitApply(x, y);
    if (idx >= 0) {
        CursorApplyItem(idx);
        /* the clicked Apply button is now disabled/Applied; switch from the hand
           cursor back to pointer in the same MouseUp instead of waiting a frame */
        if (CursorIsApplied(idx)) SbSetCursorEx(self, 0);
        SbMarkDirty(self);
    }
}
static bool CursorPatchSlot(DWORD slotAddr, void* expect, void* replacement, void** origOut) {
    void** p = (void**)slotAddr;
    if (IsBadReadPtr(p, 4)) { LOG("cursor: slot %08lX unreadable", (unsigned long)slotAddr); return false; }
    if (*p != expect) { LOG("cursor: slot %08lX mismatch cur=%p exp=%p", (unsigned long)slotAddr, *p, expect); return false; }
    DWORD op = 0;
    if (!VirtualProtect(p, 4, PAGE_EXECUTE_READWRITE, &op)) { LOG("cursor: VirtualProtect failed at %08lX", (unsigned long)slotAddr); return false; }
    if (origOut) *origOut = *p;
    *p = replacement;
    VirtualProtect(p, 4, op, &op);
    FlushInstructionCache(GetCurrentProcess(), p, 4);
    return true;
}
static void CursorInstallHooks(void) {
    static int installed = 0;
    if (installed) return;
    installed = 1;
    bool ok1 = CursorPatchSlot(0x667BD0, (void*)0x455930, (void*)&CursorEnforceImpl, (void**)&g_cursorEnforceOrig);
    bool ok2 = CursorPatchSlot(0x655618, (void*)0x401D30, (void*)&CursorAlmUpdateImpl, (void**)&g_cursorAlmUpdateOrig);
    bool ok3 = CursorPatchSlot(0x655628, (void*)0x403810, (void*)&CursorAlmDrawImpl, (void**)&g_cursorAlmDrawOrig);
    bool ok4 = CursorPatchSlot(0x655698, (void*)0x403D00, (void*)&CursorAlmMouseDownImpl, (void**)&g_cursorAlmMouseDownOrig);
    bool ok5 = CursorPatchSlot(0x6556A0, (void*)0x403C60, (void*)&CursorAlmMouseUpImpl, (void**)&g_cursorAlmMouseUpOrig);
    LOG("cursor: vtable hooks enforce=%d almUpdate=%d almDraw=%d almDown=%d almUp=%d", ok1, ok2, ok3, ok4, ok5);
}
static void CursorLoadResourceGroup(const char* name) {
    void* app = g_cursorDialogApp ? g_cursorDialogApp : (g_lawnApp ? g_lawnApp : g_esApp);
    if (!app || IsBadReadPtr(app, 0x640)) { LOG("cursor: no app for resource group %s", name); return; }
    void* rm = *(void**)((char*)app + 0x634);
    if (!rm || IsBadReadPtr(rm, 4)) { LOG("cursor: no resource manager"); return; }
    alignas(4) unsigned char str[0x1C];
    memset(str, 0, sizeof(str));
    void* sp = str;
    __asm__ __volatile__(
        "movl %0, %%ecx\n\t"
        "pushl %2\n\t"
        "movl $0x404450, %%eax\n\t"
        "call *%%eax\n\t"
        "movl %1, %%ecx\n\t"
        "movl %0, %%eax\n\t"
        "movl $0x513140, %%edx\n\t"
        "call *%%edx\n\t"
        "movl %0, %%ecx\n\t"
        "movl $0x404420, %%eax\n\t"
        "call *%%eax\n\t"
        : : "r"(sp), "r"(rm), "r"(name) : "eax", "ecx", "edx", "memory");
    LOG("cursor: resource group %s loaded bg=%p", name, SbImgPtr(0x6A780C));
}
static void CursorRequestOpen(void) {
    if (g_cursorUiOpen) return;
    if (InterlockedExchange(&g_cursorOpenPosted, 1)) return;
    if (!g_game || !IsWindow(g_game) || !PostMessageW(g_game, CURSOR_WM_OPEN, 0, 0))
        InterlockedExchange(&g_cursorOpenPosted, 0);
}
static void CursorOpenModalFromOptions(void) {
    if (g_cursorUiOpen) return;
    void* self = (void*)(DWORD_PTR)g_dlgSelf;
    if (!self || !DlgAlive(self)) { LOG("cursor: options dialog not alive"); return; }
    void* app = *(void**)((char*)self + 0x158);        /* NewOptionsDialog::mApp */
    if (!app || IsBadReadPtr(app, 0x800)) { LOG("cursor: options dialog has no app (self=%p)", self); return; }
    g_cursorDialogApp = app;                            /* keep g_lawnApp untouched in the main menu */
    InterlockedExchange(&g_listOpen, 0);
    InterlockedExchange(&g_editing, 0);
    InterlockedExchange(&g_dragging, 0);
    if (GetCapture() == g_game) ReleaseCapture();
    g_cursorUiOpen = 1;
    CursorPagePrepare();
    CursorLoadResourceGroup("DelayLoad_ChallengeScreen");
    void* listener = (void*)((char*)self + 0x88);      /* ButtonListener subobject of NewOptionsDialog */
    void** lvt = (void**)(*(void**)listener);
    CursorOptButtonDepressFn depress = (lvt && lvt[2]) ? (CursorOptButtonDepressFn)lvt[2] : (CursorOptButtonDepressFn)0x45D310;
    LOG("cursor: opening page count=%d bg=%p titleFont=%p buttonFont=%p closeImg=%p app=%p listener=%p depress=%p",
        g_cursorCount, SbImgPtr(0x6A780C), SbFontPtr(0x6A7714), SbFontPtr(0x6A74B0), SbImgPtr(0x6A7660),
        app, listener, (void*)depress);
    depress(listener, 0);                              /* same as the stock View Almanac button */
    LOG("cursor: page closed");
    /* Our Update set CURSOR_HAND while hovering Apply/Close. The options/main
       menu underneath does not necessarily reset it, so leave OPTIONS with the
       normal pointer (our EnforceCursor hook substitutes custom slot 0 again
       when one is active). */
    if (self && DlgAlive(self)) SbSetCursorEx(self, 0);
    g_cursorUiOpen = 0;
    g_cursorDialogApp = NULL;
    CursorPageCleanup();
}
static void CursorInit(void) {
    CursorInstallHooks();
    CursorLoadSaved();
    int active = 0;
    for (int i = 0; i < CURSOR_SLOT_COUNT; i++) if (g_cursorTypeHandle[i]) active++;
    LOG("cursor: init done activeSlots=%d ptr=%p hand=%p", active, g_cursorTypeHandle[0], g_cursorTypeHandle[1]);
}

/* ---- DEBUG SETTINGS modal page opening (CURSOR uses the same View Almanac
       modal; the AlmanacDialog vtable dispatch above routes to this page). ---- */
static void DebugRequestOpen(void) {
    if (g_debugUiOpen || g_cursorUiOpen) return;
    if (!DebugSilverUnlocked()) return;                /* Silver Sunflower required */
    if (InterlockedExchange(&g_debugOpenPosted, 1)) return;
    if (!g_game || !IsWindow(g_game) || !PostMessageW(g_game, DEBUGSET_WM_OPEN, 0, 0))
        InterlockedExchange(&g_debugOpenPosted, 0);
}
static void DebugCloseDialog(void) {
    void* app = g_cursorDialogApp ? g_cursorDialogApp : g_lawnApp;
    if (app) Adv6xKillAlmanacDialog(app);
}
static void DebugOpenModalFromOptions(void) {
    if (g_debugUiOpen || g_cursorUiOpen) return;
    if (!DebugSilverUnlocked()) {
        LOG("debugsettings: blocked (Silver Sunflower not earned)");
        return;
    }
    void* self = (void*)(DWORD_PTR)g_dlgSelf;
    if (!self || !DlgAlive(self)) { LOG("debugsettings: options dialog not alive"); return; }
    void* app = *(void**)((char*)self + 0x158);        /* NewOptionsDialog::mApp */
    if (!app || IsBadReadPtr(app, 0x800)) { LOG("debugsettings: options dialog has no app (self=%p)", self); return; }
    g_cursorDialogApp = app;
    InterlockedExchange(&g_listOpen, 0);
    InterlockedExchange(&g_editing, 0);
    InterlockedExchange(&g_dragging, 0);
    if (GetCapture() == g_game) ReleaseCapture();
    g_debugUiOpen = 1;
    CursorLoadResourceGroup("DelayLoad_ChallengeScreen");
    void* listener = (void*)((char*)self + 0x88);
    void** lvt = (void**)(*(void**)listener);
    CursorOptButtonDepressFn depress = (lvt && lvt[2]) ? (CursorOptButtonDepressFn)lvt[2] : (CursorOptButtonDepressFn)0x45D310;
    LOG("debugsettings: opening page flags=%ld superiorPause=%d silver=%d bg=%p titleFont=%p listFont=%p closeImg=%p app=%p listener=%p",
        (LONG)g_debugInfoFlags, (int)g_tecPause, DebugSilverUnlocked(), SbImgPtr(0x6A780C), SbFontPtr(0x6A7714),
        SbFontPtr(0x6A75C8), SbImgPtr(0x6A7660), app, listener);
    depress(listener, 0);
    LOG("debugsettings: page closed");
    if (self && DlgAlive(self)) SbSetCursorEx(self, 0);
    g_debugUiOpen = 0;
    g_cursorDialogApp = NULL;
}
static bool DebugPatchCode(DWORD addr, const unsigned char* expect, int n, void* target) {
    if (!addr || !expect || !target || n < 5) return false;
    if (IsBadReadPtr((void*)addr, (SIZE_T)n) || memcmp((void*)addr, expect, (size_t)n) != 0) {
        LOG("debugsettings: code mismatch at %08lX", (unsigned long)addr);
        return false;
    }
    DWORD op = 0;
    if (!VirtualProtect((void*)addr, (SIZE_T)n, PAGE_EXECUTE_READWRITE, &op)) {
        LOG("debugsettings: VirtualProtect failed at %08lX", (unsigned long)addr);
        return false;
    }
    unsigned char* p = (unsigned char*)addr;
    p[0] = 0xE9;
    *(int*)(p + 1) = (int)((char*)target - (char*)(addr + 5));
    for (int i = 5; i < n; i++) p[i] = 0x90;
    VirtualProtect((void*)addr, (SIZE_T)n, op, &op);
    FlushInstructionCache(GetCurrentProcess(), (void*)addr, (SIZE_T)n);
    return true;
}
static void DebugInit(void) {
    static int installed = 0;
    if (installed) return;
    installed = 1;
    static const unsigned char insExpect[6] = { 0x39, 0x98, 0x68, 0x07, 0x00, 0x00 };
    static const unsigned char swExpect[6] = { 0x8B, 0x43, 0xF8, 0x83, 0xF8, 0x18 };
    bool a = DebugPatchCode(0x416EDE, insExpect, 6, (void*)&DbgRenderInsertStub);
    bool b = DebugPatchCode(0x416FA0, swExpect, 6, (void*)&DbgRenderSwitchStub);
    LOG("debugsettings: render hooks insert=%d switch=%d flags=%ld", a, b, (LONG)g_debugInfoFlags);
}

/* ---- the four in-game information displays, ported from the user's
   fixer-ver1.08.exe Cheat Engine table ("信息显示").
   The table added a synthetic RenderItem (type 60) to Board::DrawGameObjects
   and handled it in the switch by walking zombies/plants and the seed bank
   with the actual game Graphics.  We do the same from C: the two asm stubs
   insert the item and call this routine with (Graphics* g, Board* board).  ---- */
extern "C" void DbgGfxFill(void* g, int x, int y, int w, int h);

static void DbgSetColor(void* g, int r, int gr, int b, int a) {
    volatile LONG* c = (volatile LONG*)((char*)g + 0x30);
    c[0] = r; c[1] = gr; c[2] = b; c[3] = a;
}

// The stock book repaints only 800x600. Clear the exposed strip after its
// animations, including on the index and plant pages reached from Zombies.
static void ClearClassicMargin(void* g) {
    constexpr int classicWidth = 800;
    if (ViewCanvasW() <= classicWidth) return;
    auto gfx = static_cast<BYTE*>(g);
    auto target = *reinterpret_cast<SelectorArt::Image**>(gfx + 4);
    if (!target || target->w != g_canvasW || target->h != g_canvasH) return;

    // FillRect applies the widget translation and clip. Temporarily clip to
    // just the margin on the canvas, then restore both clip and ink.
    int tx = (int)*(float*)(gfx + 8), ty = (int)*(float*)(gfx + 12);
    int margin[] = {classicWidth, 0, target->w - classicWidth, target->h};
    LONG saved[8];
    memcpy(saved, gfx + 0x20, sizeof saved);
    memcpy(gfx + 0x20, margin, sizeof margin);
    DbgSetColor(g, 0, 0, 0, 255);
    DbgGfxFill(g, classicWidth - tx, -ty, margin[2], margin[3]);
    memcpy(gfx + 0x20, saved, sizeof saved);
}

static int DbgClamp(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// Only the chooser call to ToolTipWidget::Draw uses this layout. The stock
// TinyBold/Pico ascent does not fit either font6 or BrianneTod12.
struct SeedTipWidget {
    ChallengeString title, label, warning;
    int x, y, width, height;
    BYTE visible, center;
    int minLeft, maxBottom, lineWidth, flash;
};
static_assert(offsetof(SeedTipWidget, flash) == 0x74);

extern "C" int FontxSeedTip(void* g, const SeedTipWidget* tip) {
    if (!tip || !tip->visible) return 1;
    const bool zh = LangIsZh();
    void* brianne = zh ? nullptr : SbFontPtr(kBrianne12Slot);
    if (zh ? (!g_langTextReady || !g_presentSrc || !g_gdiReady) : !brianne) return 0;
    struct Line {
        wchar_t text[97];
        const char* ascii;
        int len;
        float scale;
        int width, height;
        bool warning;
    };
    Line rows[8];
    int count = 0, w = 0, h = 8;
    auto measure = [&](const ChallengeString& str, float scale, bool warning = false) {
        if (!str.size) return true;
        if (str.size > str.capacity || str.size > 384) return false;
        auto p = str.capacity < 16 ? str.small : str.ptr;
        auto end = p + str.size;
        // Upgrade cards contain a second line naming the required plant.
        while (p < end) {
            if (*p == '\r' || *p == '\n' || *p == ' ') { ++p; continue; }
            const char* first = p;
            while (p < end && *p != '\r' && *p != '\n') ++p;
            auto last = p;
            while (last > first && last[-1] == ' ') --last;
            while (first < last) {
                if (count >= (int)std::size(rows)) return false;
                auto& row = rows[count++];
                row.warning = warning;
                if (zh) {
                    int n = MultiByteToWideChar(936, MB_ERR_INVALID_CHARS, first, last-first, row.text, 96);
                    if (!n) return false;
                    row.text[n] = 0;
                    float width = LangFontxAtlasMeasureN(row.text, 6, scale);
                    if (width < 0 || width > 760) return false;
                    row.scale = scale;
                    row.width = (int)ceilf(width);
                    row.height = (int)ceilf(22 * scale) + 1;
                    first = last;
                } else {
                    // Fit whole English words in the native face, respecting
                    // explicit newlines before "(requires ...)".
                    constexpr int limit = 210;
                    int width = BrianneWidth(brianne, first, last-first);
                    auto stop = last;
                    if (width > limit) {
                        // Prefer two centred lines of similar width over a
                        // nearly full first line followed by just one word.
                        int best = INT_MAX;
                        for (auto space = first+1; space < last; ++space) {
                            if (*space != ' ' || space[-1] == ' ') continue;
                            int left = BrianneWidth(brianne, first, space-first);
                            if (left > limit && stop != last) break;
                            int right = BrianneWidth(brianne, space+1, last-space-1);
                            int cost = abs(left-right) + (right > limit ? 1000 : 0);
                            if (cost < best) {
                                best = cost;
                                width = left;
                                stop = space;
                            }
                            if (left >= right) break;
                        }
                    }
                    if (width <= 0 || width > 760) return false;
                    row.ascii = first;
                    row.len = stop-first;
                    row.width = width;
                    row.height = 18;
                    first = stop;
                    while (first < last && *first == ' ') ++first;
                }
                if (row.width > w) w = row.width;
                h += row.height;
            }
        }
        return true;
    };
    if (!measure(tip->title, 1.f) || !measure(tip->warning, .80f, true) ||
        !measure(tip->label, .80f) || !w) return 0;
    w += 16;
    auto gfx = (BYTE*)g;
    int tx = (int)*(float*)(gfx + 8), ty = (int)*(float*)(gfx + 12);
    int x = tip->x + (tip->center ? -w / 2 : (tip->width - w) / 2);
    int y = tip->y;
    // The imitater preview opens above the button, anchored by its bottom.
    auto app = *(BYTE**)0x6a9ec0;
    auto chooser = app ? *(BYTE**)(app + 0x774) : nullptr;
    if (chooser && *(int*)(chooser + 0xd2c) == -1) y += tip->height - h;
    else if (y + ty + h > tip->maxBottom) y -= 70 + h;
    x = DbgClamp(x + tx, tip->minLeft, 800 - w);
    y = DbgClamp(y + ty, 0, tip->maxBottom - h);
    LONG saved[4];
    memcpy(saved, gfx + 0x30, sizeof saved);
    DbgSetColor(g, 0, 0, 0, 255);
    DbgGfxFill(g, x-tx, y-ty, w, h);
    DbgSetColor(g, 255, 255, 200, 255);
    DbgGfxFill(g, x-tx+1, y-ty+1, w-2, h-2);
    memcpy(gfx + 0x30, saved, sizeof saved);
    y += 4;
    for (int i = 0; i < count; ++i) {
        const auto& row = rows[i];
        bool red = row.warning && !(tip->flash > 0 && tip->flash % 20 < 10);
        Color ink = red ? Color(255, 190, 15, 12) : Color(255, 20, 15, 8);
        int left = x + (w-row.width)/2;
        if (zh) FontxPaint(g, nullptr, 6, row.text, left, y, row.scale, ink);
        else BrianneDraw(brianne, g, row.ascii, row.len, left-tx, y-ty+14, ink);
        y += row.height;
    }
    return 1;
}
extern "C" void FontxSeedTipStub();
static void InstallSeedTooltip() {
    constexpr DWORD site = 0x484c0c;
    if (*(BYTE*)site != 0xe8 || *(DWORD*)(site+1) != 0x51aa50 - (site + 5)) {
        LOG("fontx: unexpected SeedChooserScreen tooltip call");
        return;
    }
    SbPatchCall(site, (void*)FontxSeedTipStub);
    LOG("fontx: SeedChooserScreen tooltip zh=font6 en=BrianneTod12");
}

// DrawPlants passes translated text to three wrapped text calls. Leave all
// other dialog pages, English text and unknown custom formats with 1051.
static int __cdecl DrawPlantInfo(void* g, const ChallengeString* text, const int* rect,
        void* font, int align, int draw, int r, int green, int b, int a) {
    if (LangIsZh() && g_langTextReady) {
        int height = FontxAlmanacInfo(g, text, rect, false);
        if (height >= 0) return height;
#ifdef LEAFVZ_QA
        static int misses;
        if (misses++ < 6) LOG("qa: plant fallback x=%d y=%d len=%lu", rect[0], rect[1], text->size);
#endif
    }
    return ((decltype(&DrawPlantInfo))0x519b50)(g, text, rect, font, align, draw, r, green, b, a);
}
extern "C" void AlmanacZombieInfoSwitch();
extern "C" int DrawZombieInfo(void* g, const ChallengeString* text, const int* rect) {
    if (!LangIsZh() || !g_langTextReady) return 0;
    int height = FontxAlmanacInfo(g, text, rect, true);
#ifdef LEAFVZ_QA
    static int misses;
    if (height < 0 && misses++ < 6) LOG("qa: zombie fallback x=%d y=%d len=%lu", rect[0], rect[1], text->size);
#endif
    return height >= 0;
}
static void InstallAlmanacInfoFont() {
    constexpr DWORD sites[] = {0x402618, 0x4027cc, 0x402b15};
    for (DWORD site : sites) {
        if (*(BYTE*)site != 0xe8 || *(DWORD*)(site+1) != 0x519b50 - (site+5)) {
            LOG("fontx: unexpected AlmanacDialog::DrawPlants call");
            return;
        }
    }
    for (DWORD site : sites) SbPatchCall(site, (void*)DrawPlantInfo);
    LOG("fontx: AlmanacDialog plant description, cost and recharge zh=font6");
    constexpr DWORD zombieSite = 0x40379a;
    if (*(BYTE*)zombieSite != 0xe8 || *(DWORD*)(zombieSite+1) != 0x51a040 - (zombieSite+5)) {
        LOG("fontx: unexpected AlmanacDialog::DrawZombies call");
        return;
    }
    SbPatchCall(zombieSite, (void*)AlmanacZombieInfoSwitch);
    LOG("fontx: AlmanacDialog zombie description zh=font6");
}

static int DbgZombieOk(const char* z) {
    if (*(int*)(z + 0x64) == 9) return 0;            /* mZombieHeight */
    int phase = *(int*)(z + 0x28);
    if (phase == 4 || phase == 5) return 0;           /* mZombiePhase */
    return 1;
}
static int DbgPlantSkipType(int t) {
    return t == 35;                                   /* same SeedType skip as the table */
}

namespace Ach { static void notice(void*,void*); }
extern "C" void DebugDrawOverlayC(void* g, void* board) {
    if(g && board) Ach::notice(g,board);
    LONG flags = g_debugInfoFlags;
    if (!flags || !g || !board) return;
    if (IsBadReadPtr(g, 0x48)) return;
    if (IsBadReadPtr(board, 0x5580)) return;
    void* app = *(void**)((char*)board + 0x8c);
    if (!app || IsBadReadPtr(app, 0x800)) return;

    float* ptx = (float*)((char*)g + 8);
    float* pty = (float*)((char*)g + 0xc);
    float baseX = *ptx, baseY = *pty;
    LONG oldColor[4];
    memcpy(oldColor, (char*)g + 0x30, sizeof(oldColor));
    void* oldFont = *(void**)((char*)g + 0x40);
    void* font = SbFontPtr(0x6A7498);
    int scene = (app && !IsBadReadPtr(app, 0x800)) ? *(int*)((char*)app + 0x7fc) : 0;

    /* ---- show zombie health: 82x19 three-colour bar + HP text ---- */
    if (flags & DBG_ZOMBIE_HEALTH) {
        char* arr = (char*)*(void**)((char*)board + 0x90);
        int n = *(int*)((char*)board + 0x94);
        if (arr && n > 0 && n <= 4096 && !IsBadReadPtr(arr, (SIZE_T)n * 0x15c)) {
            for (int i = 0; i < n; i++) {
                char* z = arr + (SIZE_T)i * 0x15c;
                if ((*(DWORD*)(z + 0x158) & 0xffff0000u) == 0) continue;
                if (*(unsigned char*)(z + 0xec) != 0) continue; /* mDead */
                if (!DbgZombieOk(z)) continue;
                int body = *(int*)(z + 0xc8), helm = *(int*)(z + 0xd0), shield = *(int*)(z + 0xdc);
                int cur = body + helm + shield;
                int max = *(int*)(z + 0xcc) + *(int*)(z + 0xd4) + *(int*)(z + 0xe0);
                if (cur <= 0 || max <= 0) continue;
                int type = *(int*)(z + 0x24);
                int ox = 10, oy = 21;
                if (type == 24) oy += 20;
                if (type == 32 || type == 23) oy -= 20;
                oy += (int)((1.0f - *(float*)(z + 0x11c)) * 80.0f);
                if (type == 25) { ox = 720; oy = 300; }
                // Round cumulative endpoints. A full bar always ends at pixel
                // 80, even when each individual armour fraction is non-integral.
                auto endPixel = [max](int health) {
                    return (int)((80LL * DbgClamp(health, 0, max) + max / 2) / max);
                };
                int end = endPixel(cur);
                int armorEnd = DbgClamp(endPixel(body + helm), 0, end);
                int bodyEnd = DbgClamp(endPixel(body), 0, armorEnd);
                *ptx = baseX + (float)*(int*)(z + 8) + (float)ox;
                *pty = baseY + (float)*(int*)(z + 0xc) + (float)oy;
                // Never stack a dark backing under the coloured segments.
                // A single translucent pass keeps the zombie visible.
                DbgSetColor(g, 19, 23, 33, 160);
                DbgGfxFill(g, 0, 0, 82, 1);
                DbgGfxFill(g, 0, 18, 82, 1);
                DbgGfxFill(g, 0, 1, 1, 17);
                DbgGfxFill(g, 81, 1, 1, 17);
                if (end < 80) {
                    DbgSetColor(g, 19, 23, 33, 96);
                    DbgGfxFill(g, 1 + end, 1, 80 - end, 17);
                }
                if (bodyEnd > 0) {
                    DbgSetColor(g, 11, 174, 119, 140);
                    DbgGfxFill(g, 1, 1, bodyEnd, 17);
                }
                if (armorEnd > bodyEnd) {
                    DbgSetColor(g, 225, 145, 25, 144);
                    DbgGfxFill(g, 1 + bodyEnd, 1, armorEnd - bodyEnd, 17);
                }
                if (end > armorEnd) {
                    DbgSetColor(g, 66, 129, 238, 144);
                    DbgGfxFill(g, 1 + armorEnd, 1, end - armorEnd, 17);
                }
                if (font) {
                    char hp[32];
                    snprintf(hp, sizeof(hp), "HP:%d", cur);
                    int hx = (82 - CursorNativeTextWidth(font, hp)) / 2;
                    SbTextRGBA(g, hx+1, 15, hp, 16, 18, 20, 255, font, 0, 0);
                    DbgSetColor(g, 0xff, 0xff, 0xff, 0xff);
                    SbTextRGBA(g, hx, 14, hp, 255, 255, 255, 255, font, 0, 0);
                }
            }
        }
    }
    *ptx = baseX; *pty = baseY;

    /* ---- show plant health: 67x13 bar, green normally / warm for 2000+ HP ---- */
    if (flags & DBG_PLANT_HEALTH) {
        char* arr = (char*)*(void**)((char*)board + 0xac);
        int n = *(int*)((char*)board + 0xb0);
        if (arr && n > 0 && n <= 4096 && !IsBadReadPtr(arr, (SIZE_T)n * 0x14c)) {
            for (int i = 0; i < n; i++) {
                char* p = arr + (SIZE_T)i * 0x14c;
                if ((*(DWORD*)(p + 0x148) & 0xffff0000u) == 0) continue;
                if (*(unsigned char*)(p + 0x141) != 0) continue;
                int type = *(int*)(p + 0x24);
                if (DbgPlantSkipType(type)) continue;
                int cur = *(int*)(p + 0x40), max = *(int*)(p + 0x44);
                if (cur <= 0 || max <= 0) continue;
                int ox = 5, oy = 20;
                if (type == 33 || type == 16) oy += 40;
                if (type == 30) oy += 20;
                int w = DbgClamp((int)(66.0f * (float)cur / (float)max), 0, 66);
                *ptx = baseX + (float)*(int*)(p + 8) + (float)ox;
                *pty = baseY + (float)*(int*)(p + 0xc) + (float)oy;
                DbgSetColor(g, 0x1f, 0x1f, 0x1f, 0xff);
                DbgGfxFill(g, 0, 0, 1, 13);
                DbgGfxFill(g, 0, 0, 67, 1);
                DbgGfxFill(g, 67, 0, 1, 13);
                DbgGfxFill(g, 0, 12, 67, 1);
                if (max >= 2000) DbgSetColor(g, 0xbf, 0xff, 0x1f, 0x8f);
                else DbgSetColor(g, 0x1f, 0xff, 0x1f, 0x8f);
                DbgGfxFill(g, 1, 1, w, 10);
            }
        }
    }
    *ptx = baseX; *pty = baseY;

    /* ---- show waves: Squirrel's gold centered counter on the native bar ----
       The progress bar itself stays untouched (flags, green fill, zombie head
       and LEVEL PROGRESS all come from the original DrawProgressMeter).  We
       only add the centered counter with the exact Squirrel font/color:
       FONT_DWARVENTODCRAFT12 = global 0x6A7630 (NOT 0x6A7498, which is the
       smaller HP text face), RGB(224,187,98), center x=600+158/2=679, y=589. */
    if ((flags & DBG_WAVES) && scene == 3) {
        int cur = *(int*)((char*)board + 0x557c);
        int total = *(int*)((char*)board + 0x5564);
        void* waveFont = SbFontPtr(0x6A7630);
        if (cur != 0 && total > 0 && waveFont) {
            char wb[64];
            snprintf(wb, sizeof(wb), "%d / %d WAVES", cur, total);
            SbTextRGBA(g, 679, 589, wb, 224, 187, 98, 255, waveFont, 1, 0);
        }
    }

    /* ---- show slot CD: remaining seed-packet refresh time, one decimal ---- */
    if ((flags & DBG_SLOT_CD) && scene == 3 && font) {
        char* bank = (char*)*(void**)((char*)board + 0x144);
        if (bank && !IsBadReadPtr(bank, 0x30)) {
            int n = *(int*)(bank + 0x24);
            if (n > 0 && n <= 100) {
                *ptx = baseX + (float)*(int*)(bank + 8);
                *pty = baseY + (float)*(int*)(bank + 0xc);
                for (int i = 0; i < n; i++) {
                    char* pkt = bank + 0x28 + (SIZE_T)i * 0x50;
                    int counter = *(int*)(pkt + 0x24);
                    int refresh = *(int*)(pkt + 0x28);
                    if (counter == 0 || refresh <= 0) continue;
                    int rem = refresh - counter;
                    if (rem <= 0) continue;
                    char cd[32];
                    snprintf(cd, sizeof(cd), "%d.%d", rem / 100, (rem % 100) / 10);
                    int px = *(int*)(pkt + 8) + 15;
                    int py = *(int*)(pkt + 0xc) + 30;
                    DbgSetColor(g, 0xff, 0xff, 0xff, 0xff);
                    SbTextRGBA(g, px, py, cd, 255, 255, 255, 255, font, 0, 0);
                }
            }
        }
    }

    *ptx = baseX; *pty = baseY;
    memcpy((char*)g + 0x30, oldColor, sizeof(oldColor));
    *(void**)((char*)g + 0x40) = oldFont;
}

/* clone a Slider, give it our vtable (own Draw) and append it to the dialog's
   child list (last added = drawn last = topmost) */
static void* AddWidgetFromMusic(void* dlg, void** vtSlot, void* drawFn, DWORD id,
                                LONG x, LONG y, LONG w, LONG h) {
    void* music = *(void**)((char*)dlg + kOffMusic);
    if (!music) return NULL;
    NewFn pnew = (NewFn)0x61c130;
    DWORD* sent = *(DWORD**)((char*)dlg + 8);
    if (!sent) return NULL;
    if (!*vtSlot) { *vtSlot = MakeWidgetVt(drawFn); if (!*vtSlot) return NULL; }
    void* mem = pnew(0xB8);
    if (!mem) return NULL;
    memcpy(mem, music, 0xB8);
    *(void**)mem = *vtSlot;
    *(DWORD*)((char*)mem + 0x98) = id;
    DWORD* node = (DWORD*)pnew(12);
    node[0] = (DWORD)(DWORD_PTR)sent;
    node[1] = sent[1];
    node[2] = (DWORD)(DWORD_PTR)mem;
    ((DWORD*)(DWORD_PTR)sent[1])[0] = (DWORD)(DWORD_PTR)node;
    sent[1] = (DWORD)(DWORD_PTR)node;
    *(LONG*)((char*)mem + 0x30) = x;
    *(LONG*)((char*)mem + 0x34) = y;
    *(LONG*)((char*)mem + 0x38) = w;
    *(LONG*)((char*)mem + 0x3C) = h;
    *(unsigned char*)((char*)mem + 0x54) = 1;
    return mem;
}

static void AddExtraWidgets(void* dlg) {
    static const int rowBase[7] = { kRowMouse, kRowRatio, kRowPixel, kRowLayout, kRowCursor, kRowDebugSettings, kRowLanguage };
    if (!g_labelWidgets[0]) {
        for (int k = 0; k < 7; k++) {
            g_labelWidgets[k] = AddWidgetFromMusic(dlg, &g_labelVt, (void*)&LabelDraw, (DWORD)(106 + k),
                                                   kLabelX, rowBase[k] + (int)g_dy - (int)g_scroll + 24, 1, 1);
        }
    }
    if (!g_patchWidget) g_patchWidget = AddWidgetFromMusic(dlg, &g_patchVt, (void*)&PatchDraw, 110, kViewX0 - 4, 0, 1, 1);
    if (!g_listWidget) g_listWidget = AddWidgetFromMusic(dlg, &g_listVt, (void*)&ListDraw, 111, 0, 0, 1, 1);
}

static void AddBarWidget(void* dlg) {
    if (g_barWidget) return;
    void* music = *(void**)((char*)dlg + kOffMusic);
    if (!music) return;
    NewFn pnew = (NewFn)0x61c130;
    DWORD* sent = *(DWORD**)((char*)dlg + 8);
    if (!sent) return;
    if (!g_barVt) {
        g_barVt = VirtualAlloc(NULL, 0x200, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        memcpy(g_barVt, (void*)0x66fd84, 0x140);
        ((void**)g_barVt)[0] = (void*)&DtorStub;
        ((void**)g_barVt)[26] = (void*)&BarDraw;
    }
    void* mem = pnew(0xB8);
    if (!mem) return;
    memcpy(mem, music, 0xB8);
    *(void**)mem = g_barVt;
    *(DWORD*)((char*)mem + 0x98) = 105;
    DWORD* node = (DWORD*)pnew(12);
    node[0] = (DWORD)(DWORD_PTR)sent;
    node[1] = sent[1];
    node[2] = (DWORD)(DWORD_PTR)mem;
    ((DWORD*)(DWORD_PTR)sent[1])[0] = (DWORD)(DWORD_PTR)node;
    sent[1] = (DWORD)(DWORD_PTR)node;
    *(LONG*)((char*)mem + 0x30) = kBarX;
    *(LONG*)((char*)mem + 0x34) = kViewY0;
    *(LONG*)((char*)mem + 0x38) = kBarW;
    *(LONG*)((char*)mem + 0x3C) = ViewBottom() - kViewY0;
    *(unsigned char*)((char*)mem + 0x54) = ScrollMax() > 0 ? 1 : 0;
    g_barWidget = mem;
}

static void AddComboWidgets(void* dlg) {
    if (g_comboWidgets[0]) return;
    void* music = *(void**)((char*)dlg + kOffMusic);
    if (!music) return;
    NewFn pnew = (NewFn)0x61c130;
    DWORD* sent = *(DWORD**)((char*)dlg + 8);
    if (!sent) return;
    if (!g_comboVt) {
        g_comboVt = VirtualAlloc(NULL, 0x200, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        memcpy(g_comboVt, (void*)0x66fd84, 0x140);
        ((void**)g_comboVt)[0] = (void*)&DtorStub;
        ((void**)g_comboVt)[26] = (void*)&ComboDraw;
    }
    static const int rowBase[4] = { kRowRatio, kRowPixel, kRowLayout, kRowLanguage };
    for (int k = 0; k < 4; k++) {
        void* mem = pnew(0xB8);
        if (!mem) return;
        memcpy(mem, music, 0xB8);
        *(void**)mem = g_comboVt;
        *(DWORD*)((char*)mem + 0x98) = (k == 3) ? 113 : (DWORD)(102 + k);
        DWORD* node = (DWORD*)pnew(12);
        node[0] = (DWORD)(DWORD_PTR)sent;
        node[1] = sent[1];
        node[2] = (DWORD)(DWORD_PTR)mem;
        ((DWORD*)(DWORD_PTR)sent[1])[0] = (DWORD)(DWORD_PTR)node;
        sent[1] = (DWORD)(DWORD_PTR)node;
        int yy = rowBase[k] + (int)g_dy - (int)g_scroll + 4;
        *(LONG*)((char*)mem + 0x30) = kComboX;
        *(LONG*)((char*)mem + 0x34) = yy;
        *(LONG*)((char*)mem + 0x38) = kComboW;
        *(LONG*)((char*)mem + 0x3C) = kComboH;
        *(unsigned char*)((char*)mem + 0x54) = 1;
        g_comboWidgets[k] = mem;
    }
}

static void AddBoxWidget(void* dlg) {
    if (g_boxWidget) return;
    void* music = *(void**)((char*)dlg + kOffMusic);
    if (!music) return;
    NewFn pnew = (NewFn)0x61c130;
    void* mem = pnew(0xB8);
    if (!mem) return;
    memcpy(mem, music, 0xB8);
    if (!g_boxVt) {
        g_boxVt = VirtualAlloc(NULL, 0x200, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        memcpy(g_boxVt, (void*)0x66fd84, 0x140);
        ((void**)g_boxVt)[0] = (void*)&DtorStub;
        ((void**)g_boxVt)[26] = (void*)&BoxDraw;
    }
    if (g_boxVt) ((void**)g_boxVt)[0] = (void*)&DtorStub;
    *(void**)mem = g_boxVt;
    *(DWORD*)((char*)mem + 0x98) = 101;
    DWORD* sent = *(DWORD**)((char*)dlg + 8);
    if (!sent) return;
    DWORD* node = (DWORD*)pnew(12);
    node[0] = (DWORD)(DWORD_PTR)sent;
    node[1] = sent[1];
    node[2] = (DWORD)(DWORD_PTR)mem;
    ((DWORD*)(DWORD_PTR)sent[1])[0] = (DWORD)(DWORD_PTR)node;
    sent[1] = (DWORD)(DWORD_PTR)node;
    int bx = kBoxX, by = kRowMouse + (int)g_dy - (int)g_scroll + 3;
    *(LONG*)((char*)mem + 0x30) = bx;
    *(LONG*)((char*)mem + 0x34) = by;
    *(LONG*)((char*)mem + 0x38) = kBoxW;
    *(LONG*)((char*)mem + 0x3C) = kBoxH;
    *(unsigned char*)((char*)mem + 0x54) = 1;
    g_boxWidget = mem;
}

extern "C" void OnDialogDraw(void* self, void* g) {
    if (!self) return;
    if (g_testSlider && g_dlgSelf == (LONG_PTR)self) {
        int my = kRowMouse + (int)g_dy - (int)g_scroll;
        *(unsigned char*)((char*)g_testSlider + 0x54) = (my + kSliderH > kViewY0 && my < ViewBottom()) ? 1 : 0;
        if (my + kSliderH <= kViewY0 || my >= ViewBottom()) {
            if (g_dragging) InterlockedExchange(&g_dragging, 0);
        }
        double v = *(double*)((char*)g_testSlider + 0x90);
        double want = SensPos(g_sensC / 100.0);
        if (v < 0) v = 0; if (v > 1) v = 1;
        if (v > want + 0.002 || v < want - 0.002) SetSensitivity(SensFromPos(v));
    }
    if (g) {
        void* surf = *(void**)((char*)g + 0x04);
        if (surf && !IsBadReadPtr(surf, 0x30)) {
            int cw = *(int*)((char*)surf + 0x24);
            int ch = *(int*)((char*)surf + 0x28);
            if (cw > 100 && cw < 8192 && ch > 100 && ch < 8192) {
                bool ch_ = (cw != g_canvasW || ch != g_canvasH);
                InterlockedExchange(&g_canvasW, cw);
                InterlockedExchange(&g_canvasH, ch);
                if (ch_) LOG("canvas %dx%d", cw, ch);
            }
        }
    }
    /* the variant offset (g_dy) must be known BEFORE the widgets are (re)placed
       below, otherwise the first dialog open used the stale offset and the
       native MOUSE row sat 20px too high */
    bool sel = (*(unsigned char*)((char*)self + kOffSelector)) != 0;
    if (g_sel < 0 && g_game && IsWindow(g_game)) {
        RECT cr;
        if (GetClientRect(g_game, &cr)) InterlockedExchange(&g_sel, FindPixelIndex(cr.bottom));
    }
    {
        LONG newDy = sel ? 20 : 0;
        InterlockedExchange(&g_dy, newDy);
    }
    DWORD now = GetTickCount();
    {
        DWORD prev = (DWORD)InterlockedCompareExchange(&g_lastDrawTick, 0, 0);
        if (prev == 0 || (now - prev) > 300 || (void*)(DWORD_PTR)g_dlgSelf != self) {
            /* the dialog just (re)opened: reset transient UI state, then take a
               fresh coverage-probe base sample exactly once */
            InterlockedExchange(&g_scroll, 0);
            InterlockedExchange(&g_listOpen, 0);
            InterlockedExchange(&g_editing, 0);
            InterlockedExchange(&g_dragging, 0);
            InterlockedExchange(&g_forceRender, 1);
            InterlockedExchange(&g_probeOk, 0);
            InterlockedExchange(&g_probeArmTick, (LONG)now);
            InterlockedExchange(&g_probeArm, 1);
            { static void* lastDlg = NULL; if (lastDlg != self) lastDlg = self;
                bool had = g_testSlider && WidgetInChildren(self, g_testSlider);
                if (g_testSlider && !had) g_testSlider = NULL;
                if (!g_testSlider) AddTestSlider(self);
                if (g_testSlider) *(LONG*)((char*)g_testSlider + 0x34) = kRowMouse + (int)g_dy - (int)g_scroll;
                bool hadb = g_boxWidget && WidgetInChildren(self, g_boxWidget);
                if (g_boxWidget && !hadb) g_boxWidget = NULL;
                if (!g_boxWidget) AddBoxWidget(self);
                if (g_boxWidget) *(LONG*)((char*)g_boxWidget + 0x34) = kRowMouse + (int)g_dy - (int)g_scroll + 3;
                bool hadc = g_comboWidgets[0] && WidgetInChildren(self, g_comboWidgets[0]);
                if (g_comboWidgets[0] && !hadc) { g_comboWidgets[0] = g_comboWidgets[1] = g_comboWidgets[2] = g_comboWidgets[3] = NULL; }
                if (!g_comboWidgets[0]) AddComboWidgets(self);
                LayoutOptionCombos(self);
                bool hadr = g_barWidget && WidgetInChildren(self, g_barWidget);
                if (g_barWidget && !hadr) g_barWidget = NULL;
                if (!g_barWidget) AddBarWidget(self);
                if (g_barWidget) *(unsigned char*)((char*)g_barWidget + 0x54) = ScrollMax() > 0 ? 1 : 0;
                bool hadl = g_listWidget && WidgetInChildren(self, g_listWidget);
                if (!hadl) {
                    g_labelWidgets[0] = g_labelWidgets[1] = g_labelWidgets[2] = g_labelWidgets[3] = g_labelWidgets[4] = g_labelWidgets[5] = g_labelWidgets[6] = NULL;
                    g_patchWidget = NULL; g_listWidget = NULL;
                    AddExtraWidgets(self);
                }
                if (g_listWidget) MoveWidgetToTail(self, g_listWidget);    /* list on top of everything */
            }
        }
    }
    InterlockedExchange(&g_dlgSelf, (LONG)(DWORD)(DWORD_PTR)self);
    { static int dumped = 1; if (!dumped) { dumped = 1; LOG("DIAG dlg=%p vtable=%p app=%p sel=%d", self, *(void**)self, *(void**)((char*)self + kOffApp), sel ? 1 : 0);
        void** dvt = *(void***)self; for (int i = 0; i < 32; i++) LOG("  dvt[%d]=%p", i, dvt[i]);
        static const int offs[8] = { kOffMusic, kOffSfx, kOffFull, kOffHw, kOffAlmanac, kOffMainMenu, kOffRestart, kOffBackGame };
        for (int j = 0; j < 8; j++) {
            void* w = *(void**)((char*)self + offs[j]);
            if (!w) { LOG("  w%d null", j); continue; }
            void** wv = *(void***)w;
            LOG("  w%d=%p vt=%p", j, w, wv);
            for (int i = 0; i < 40; i++) LOG("     w%d.vt[%d]=%p", j, i, wv[i]);
        } } }
    { static int d13 = 0; if (!d13) { d13 = 1; void* w0 = *(void**)((char*)self + kOffMusic); DWORD a = *(DWORD*)((char*)self + 8); DWORD b = *(DWORD*)((char*)w0 + 8); LOG("WMD13 dlg+8=%08lx w0+8=%08lx", (unsigned long)a, (unsigned long)b); if (!IsBadReadPtr((void*)a, 0x40)) { for (int i = 0; i < 0x40; i += 4) LOG("  A+%02x=%08lx", i, (unsigned long)((DWORD*)(void*)a)[i/4]); } if (!IsBadReadPtr((void*)b, 0x40)) { for (int i = 0; i < 0x40; i += 4) LOG("  B+%02x=%08lx", i, (unsigned long)((DWORD*)(void*)b)[i/4]); } } }
    { static int d12 = 0; if (!d12) { d12 = 1; void* ws12[8]; static const int o12[8] = { kOffMusic, kOffSfx, kOffFull, kOffHw, kOffAlmanac, kOffMainMenu, kOffRestart, kOffBackGame }; for (int j = 0; j < 8; j++) ws12[j] = *(void**)((char*)self + o12[j]); for (int i = 0; i < 0x400; i += 4) { DWORD v = *(DWORD*)((char*)self + i); if (v < 0x01000000UL || v >= 0x40000000UL || IsBadReadPtr((void*)v, 0x10)) continue; DWORD* q = (DWORD*)(void*)v; LOG("  DLGQ +%03x -> %08lx: %08lx %08lx %08lx %08lx", i, (unsigned long)v, (unsigned long)q[0], (unsigned long)q[1], (unsigned long)q[2], (unsigned long)q[3]); } } }
    { static int d11 = 0; if (!d11) { d11 = 1; void* ws11[8]; static const int o11[8] = { kOffMusic, kOffSfx, kOffFull, kOffHw, kOffAlmanac, kOffMainMenu, kOffRestart, kOffBackGame }; for (int j = 0; j < 8; j++) ws11[j] = *(void**)((char*)self + o11[j]); for (int i = 0; i < 0x400; i += 4) { DWORD v = *(DWORD*)((char*)self + i); if (v < 0x01000000UL || v >= 0x40000000UL || IsBadReadPtr((void*)v, 0x80)) continue; int hits = 0; for (int k = 0; k < 0x80; k += 4) { DWORD q = *(DWORD*)((char*)v + k); for (int j = 0; j < 8; j++) if (q == (DWORD)(DWORD_PTR)ws11[j]) hits++; } if (hits) LOG("  DLGP dlg+%03x -> %08lx hits=%d", i, (unsigned long)v, hits); } } }
    { static int d10 = 0; if (!d10) { d10 = 1; void* wmq = *(void**)((char*)self + 0x10); void* o = *(void**)((char*)wmq + 0xb4); LOG("WMD10 b4=%p", o); if (o && !IsBadReadPtr(o, 0x40)) { DWORD vt = *(DWORD*)o; LOG("  vt=%08lx", (unsigned long)vt); for (int i = 0; i < 0x40; i += 4) { DWORD v = *(DWORD*)((char*)o + i); if (v) LOG("  b4+%02x=%08lx", i, (unsigned long)v); } } } }
    { static int d9 = 0; if (!d9) { d9 = 1; void* wmq = *(void**)((char*)self + 0x10); void* ws9[8]; static const int o9[8] = { kOffMusic, kOffSfx, kOffFull, kOffHw, kOffAlmanac, kOffMainMenu, kOffRestart, kOffBackGame }; for (int j = 0; j < 8; j++) ws9[j] = *(void**)((char*)self + o9[j]); for (int i = 0; i < 0x500; i += 4) { DWORD v = *(DWORD*)((char*)wmq + i); if (v < 0x01000000UL || v >= 0x40000000UL || IsBadReadPtr((void*)v, 0x80)) continue; int hits = 0; for (int k = 0; k < 0x80; k += 4) { DWORD q = *(DWORD*)((char*)v + k); for (int j = 0; j < 8; j++) if (q == (DWORD)(DWORD_PTR)ws9[j]) hits++; } if (hits) LOG("  WMP wm+%03x -> %08lx hits=%d", i, (unsigned long)v, hits); } } }
    InterlockedExchange(&g_lastDrawTick, (LONG)now);
    InterlockedExchange(&g_dlgX, *(LONG*)((char*)self + kOffWX));
    { static int once = 0; if (!once) { once = 1; LOG("dialog draw: x=%ld y=%ld sel=%d", g_dlgX, *(LONG*)((char*)self + kOffWY), sel ? 1 : 0); } }
    InterlockedExchange(&g_dlgY, *(LONG*)((char*)self + kOffWY));
}

extern "C" void OnDialogResize(void* self) {
    if (!self) return;
    if (!DlgAlive(self)) return;
    if (g_disableLayout) return;
    if ((void*)(DWORD_PTR)g_dlgSelf != self) {
        /* a new dialog object: reopen -- start at the top before the rows are laid out */
        InterlockedExchange(&g_scroll, 0);
        InterlockedExchange(&g_listOpen, 0);
        InterlockedExchange(&g_editing, 0);
        InterlockedExchange(&g_dragging, 0);
    }
    ApplyGameLayout(self);
}

/* our rows are drawn right after the game's own NewOptionsDialog::Draw, into the
   same canvas: they appear and disappear together with the dialog */
static HDC g_lastHdc = NULL;
static DWORD g_lastHdcTick = 0;

extern "C" void OnDialogDrawPost(void* self, void* g) {
    if (!g) return;
    /* the Graphics object only holds the DC during Draw; capture it here so the
       DrawAll post-hook can paint after the dialog's children */
    { static int inPost = 0; if (!inPost) { inPost = 1;
    /* draw into the very DC the game is drawing this frame into (the Graphics
       object holds it): the double-buffered surfaces alternate, using the cached
       present surface made the rows land in the other buffer -> scrolling flicker */
    HDC gdc = NULL;
    for (int off = 0; off <= 0x80; off += 4) {
        DWORD_PTR v = *(DWORD_PTR*)((char*)g + off);
        if (v > 0x10000 && GetObjectType((HGDIOBJ)v) == OBJ_DC) { gdc = (HDC)v; break; }
    }
    if (gdc) { g_lastHdc = gdc; g_lastHdcTick = GetTickCount(); }
    if (gdc && g_uiVisible && 0) {
        {
            Graphics gr(gdc);
            gr.SetSmoothingMode(SmoothingModeAntiAlias);
            gr.SetTextRenderingHint(TextRenderingHintAntiAlias);
            Matrix m(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
            gr.SetTransform(&m);
            bool windowed = g_game && (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION) != 0;
            DrawContent(gr, g_scroll, windowed, (int)g_listOpen, g_sel);
        }
    }
    if (0 && !gdc && g_uiVisible && g_presentSrc) {
        void** vt = *(void***)g_presentSrc;
        if (vt) {
            HDC hdc = NULL;
            if (SUCCEEDED(((SurfGetDCFn)vt[17])(g_presentSrc, &hdc)) && hdc) {
                Graphics gr(hdc);
                gr.SetSmoothingMode(SmoothingModeAntiAlias);
                gr.SetTextRenderingHint(TextRenderingHintAntiAlias);
                Matrix m(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
                gr.SetTransform(&m);
                bool windowed = g_game && (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION) != 0;
                DrawContent(gr, g_scroll, windowed, (int)g_listOpen, g_sel);
                ((SurfReleaseDCFn)vt[26])(g_presentSrc, hdc);
            }
        }
    }
    inPost = 0; } }
}

/* WidgetContainer::DrawAll post-hook: called for the dialog AFTER its children
   (sliders / checkboxes / buttons) have been drawn -- rows and the open dropdown
   list therefore sit on top of them, like a native widget would be */
extern "C" void OnDrawAllPost(void* self, void* g) {
    /* everything is a native widget now: nothing is drawn from this hook */
    {
        DWORD ret = (DWORD)(DWORD_PTR)g_daRet;
        static DWORD lastTop = 0;
        if ((ret < 0x538240 || ret > 0x538430) && ret != lastTop) {
            lastTop = ret;
            LOG("drawall top caller=%p self=%p", (void*)ret, self);
        }
    }
    (void)self; (void)g; return;
    if (!self || !g) return;
    static int inPost2 = 0;
    if (inPost2) return;
    if ((void*)(DWORD_PTR)g_dlgSelf != self) return;
    if (!g_uiVisible) return;
    inPost2 = 1;
    HDC gdc = NULL;
    for (int off = 0; off <= 0x80; off += 4) {
        DWORD_PTR v = *(DWORD_PTR*)((char*)g + off);
        if (v > 0x10000 && GetObjectType((HGDIOBJ)v) == OBJ_DC) { gdc = (HDC)v; break; }
    }
    if (gdc) {
        Graphics gr(gdc);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);
        gr.SetTextRenderingHint(TextRenderingHintAntiAlias);
        Matrix m(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
        gr.SetTransform(&m);
        bool windowed = g_game && (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION) != 0;
        DrawContent(gr, g_scroll, windowed, (int)g_listOpen, g_sel);
    } else if (g_presentSrc) {
        void** vt = *(void***)g_presentSrc;
        if (vt) {
            HDC hdc = NULL;
            if (SUCCEEDED(((SurfGetDCFn)vt[17])(g_presentSrc, &hdc)) && hdc) {
                Graphics gr(hdc);
                gr.SetSmoothingMode(SmoothingModeAntiAlias);
                gr.SetTextRenderingHint(TextRenderingHintAntiAlias);
                Matrix m(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
                gr.SetTransform(&m);
                bool windowed = g_game && (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION) != 0;
                DrawContent(gr, g_scroll, windowed, (int)g_listOpen, g_sel);
                ((SurfReleaseDCFn)vt[26])(g_presentSrc, hdc);
            }
        }
    }
    inPost2 = 0;
}

// ---------------------------------------------------------------------------
//  update loop
// ---------------------------------------------------------------------------
/* black splash frame (PopCap logo): the logo is centred in the full canvas, so
   for 16:10 / 4:3 centre the visible slice instead of right-cropping. Sampled
   continuously (the dialog is not open during the splash). */
static void TickSplash() {
    if (!g_game || !IsWindow(g_game)) return;
    if (g_ratio <= 0) { if (g_centerCrop) InterlockedExchange(&g_centerCrop, 0); return; }
    static DWORD lastSplash = 0;
    DWORD now = GetTickCount();
    if (now - lastSplash < 120) return;
    lastSplash = now;
    RECT cr; POINT tl;
    if (!GetClientRect(g_game, &cr) || cr.right <= 16 || cr.bottom <= 16) return;
    CanvasOrigin(&tl);
    RECT box; CanvasBox(g_game, &box);
    int bw = box.right - box.left, bh = box.bottom - box.top;
    if (bw <= 16 || bh <= 16) return;
    int ox = tl.x, oy = tl.y;
    bool black = true;
    HDC dc = GetDC(NULL);
    if (dc) {
        int xs[2] = { bw / 16, bw - bw / 16 };
        int ys[2] = { bh / 16, bh - bh / 16 };
        for (int i = 0; i < 2 && black; i++)
            for (int j = 0; j < 2 && black; j++) {
                COLORREF c = GetPixel(dc, ox + xs[i], oy + ys[j]);
                if (c != CLR_INVALID && (GetRValue(c) + GetGValue(c) + GetBValue(c)) > 30) black = false;
            }
        ReleaseDC(NULL, dc);
    }
    LONG want = black ? 1 : 0;
    if (InterlockedExchange(&g_centerCrop, want) != want) LOG("splash frame -> %s crop", black ? "centre" : "left");
}

static void TickMoon();   /* fwd */
static void UpdateOverlay() {    if (!g_overlay || g_noOverlay) return;
    TickMoon();
    if (g_game && IsWindow(g_game)) EnsureSubclass();
    if (!g_game || !IsWindow(g_game)) {
        HWND w = FindGameWindow();
        if (w) {
            g_game = w;
            { static HWND lastW = NULL; if (lastW != w) { lastW = w; LOG("game window %p", (void*)w); } }
        }
    }
    TickSplash();
    DWORD now = GetTickCount();
    DWORD since = now - (DWORD)g_lastDrawTick;
    bool open = (g_lastDrawTick != 0) && (since < 150);
    if (!open) {
        InterlockedExchange(&g_uiVisible, 0);
        if (g_dlgSelf) {
            void* d = (void*)(DWORD_PTR)g_dlgSelf;
            if (!DlgAlive(d)) {
                /* the dialog was destroyed: drop our leaked clones from the
                   globals so no late Resize can touch the dead parent */
                g_testSlider = NULL;
                g_boxWidget = NULL;
                InterlockedExchange(&g_dlgSelf, 0);
            }
        }
        return;
    }
    if (g_probeArm && (now - (DWORD)g_probeArmTick) > 60) {
        DWORD c;
        if (!SampleFace(&c)) {
            InterlockedExchange(&g_probeArmTick, (LONG)now);
        } else {
            static DWORD lastS = 0xFFFFFFFF;
            int dr = lastS == 0xFFFFFFFF ? 999 : abs((int)((c & 0xFF) - (lastS & 0xFF)));
            int dg = lastS == 0xFFFFFFFF ? 999 : abs((int)(((c >> 8) & 0xFF) - ((lastS >> 8) & 0xFF)));
            int db = lastS == 0xFFFFFFFF ? 999 : abs((int)(((c >> 16) & 0xFF) - ((lastS >> 16) & 0xFF)));
            if (dr + dg + db <= 24) {
                /* two agreeing samples: the dialog has settled, remember its face colour */
                g_probeBase = c;
                InterlockedExchange(&g_probeOk, 1);
                InterlockedExchange(&g_probeArm, 0);
                lastS = 0xFFFFFFFF;
                LOG("probe base=%06X", (unsigned)c);
            } else {
                lastS = c;
                InterlockedExchange(&g_probeArmTick, (LONG)now);
            }
        }
    }
    RECT cr0; POINT tl0;
    if (!g_game || !GetClientRect(g_game, &cr0)) return;
    double sx0, sy0;
    GetScales(&sx0, &sy0);
    CanvasOrigin(&tl0);
    int x0 = tl0.x + (int)((g_dlgX) * sx0);
    int y0 = tl0.y + (int)((g_dlgY) * sy0);
    int w0 = (int)(kDlgW * sx0);
    int h0 = (int)(kDlgH * sy0);
    if (w0 < 64 || h0 < 64) return;
    /* the game bumps / re-lays out its dialog: re-baseline the probe and do not
       hide on a single mismatching frame */
    { static RECT pg = { -1, -1, -1, -1 }; static int pdy = -1;
      if (pg.left != x0 || pg.top != y0 || pg.right != x0 + w0 || pg.bottom != y0 + h0 || pdy != (int)g_dy) {
          pg = { x0, y0, x0 + w0, y0 + h0 }; pdy = (int)g_dy;
          InterlockedExchange(&g_probeArmTick, (LONG)now);
          InterlockedExchange(&g_probeArm, 1);
          InterlockedExchange(&g_probeOk, 0);
      }
    }
    static int covTicks = 0;
    if (FaceCovered()) covTicks++; else covTicks = 0;
    if (!g_game || !IsWindow(g_game) || covTicks >= 3) {
        { static LONG lastReason = -2; LONG why = (!g_game || !IsWindow(g_game)) ? 0 : (IsIconic(g_game) ? 1 : (GetAncestor(GetForegroundWindow(), GA_ROOT) != g_game ? 2 : 3)); if (why != lastReason) { lastReason = why; DWORD s = 0; SampleFace(&s); POINT qt; CanvasOrigin(&qt); double qsx, qsy; GetScales(&qsx, &qsy); LOG("overlay hide reason=%ld sample=%06X base=%06X dlg=%d,%d tl=%ld,%ld scale=%.4f,%.4f scroll=%ld drag=%ld", (long)why, (unsigned)s, (unsigned)g_probeBase, (int)g_dlgX, (int)g_dlgY, qt.x, qt.y, qsx, qsy, (long)g_scroll, (long)g_dragging); } }
        InterlockedExchange(&g_uiVisible, 0);
        return;
    }
    RECT cr; POINT tl;
    if (!GetClientRect(g_game, &cr)) return;
    double sx, sy;
    GetScales(&sx, &sy);
    CanvasOrigin(&tl);

    int x = tl.x + (int)((g_dlgX) * sx);
    int y = tl.y + (int)((g_dlgY) * sy);
    int w = (int)(kDlgW * sx);
    int h = (int)(kDlgH * sy);
    if (w < 64 || h < 64) return;
    g_scale = sx; g_scaleX = sx; g_scaleY = sy;
    { static int vis = 0; if (!vis) { vis = 1; LOG("rows shown at %d,%d %dx%d scale=%.3f,%.3f", x, y, w, h, sx, sy); } }
    InterlockedExchange(&g_uiVisible, 1);
}

// ---------------------------------------------------------------------------
//  GetCursorPos redirection for the game
//  PvZ reads the cursor through user32!GetCursorPos somewhere (its held-seed
//  visibility test compares against mWidth/mHeight = 1068x600).  After we
//  stretch the window the message coordinates are in canvas space, but the
//  real cursor is in window space.  Give the game the same canvas-space point
//  so both paths agree; other callers (our own DLL, other modules) are not
//  touched.
// ---------------------------------------------------------------------------
typedef BOOL (WINAPI *GetCursorPosFn)(LPPOINT);
static GetCursorPosFn g_gcpTramp = NULL;
static volatile LONG g_gcpPatched = 0;
static BOOL WINAPI HookGetCursorPos(LPPOINT pt) {
    if (!g_gcpTramp) return FALSE;
    BOOL r = g_gcpTramp(pt);
    if (!r || !pt || g_closing) return r;
    void* caller = __builtin_return_address(0);
    unsigned c = (unsigned)(DWORD_PTR)caller;
    if (c < 0x400000u || c >= 0x700000u) return r;   /* only the game exe */
    if (!g_game || !IsWindow(g_game)) return r;
    RECT cr, box;
    if (!GetClientRect(g_game, &cr) || cr.right <= 0 || cr.bottom <= 0) return r;
    CanvasBox(g_game, &box);
    double sx, sy;
    GetScales(&sx, &sy);
    if (sx <= 0.0 || sy <= 0.0) return r;
    POINT q = *pt;
    if (!ScreenToClient(g_game, &q)) return r;
    if (q.x < box.left || q.y < box.top || q.x >= box.right || q.y >= box.bottom) return r;
    q.x = (LONG)((q.x - box.left) / sx);
    q.y = (LONG)((q.y - box.top) / sy);
    if (!ClientToScreen(g_game, &q)) return r;
    *pt = q;
    return r;
}

static void InstallMousePosHook() {
    if (g_gcpPatched) return;
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (!u32) return;
    unsigned char* fn = (unsigned char*)GetProcAddress(u32, "GetCursorPos");
    if (!fn) return;
    int len = 0;
    if (fn[0] == 0xFF && fn[1] == 0x25) len = 6;                       /* jmp [abs] */
    else if (fn[0] == 0x8B && fn[1] == 0xFF && fn[2] == 0x55 &&
             fn[3] == 0x8B && fn[4] == 0xEC) len = 5;                  /* mov edi,edi; push ebp; mov ebp,esp */
    else if (fn[0] == 0x55 && fn[1] == 0x8B && fn[2] == 0xEC) len = 3; /* push ebp; mov ebp,esp */
    if (len < 5) { LOG("GetCursorPos prologue unknown: %02X %02X %02X %02X %02X", fn[0], fn[1], fn[2], fn[3], fn[4]); return; }
    unsigned char* tramp = (unsigned char*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) return;
    memcpy(tramp, fn, len);
    tramp[len] = 0xE9;
    *(DWORD*)(tramp + len + 1) = (DWORD)((DWORD_PTR)fn + len) - (DWORD)((DWORD_PTR)tramp + len + 5);
    g_gcpTramp = (GetCursorPosFn)tramp;
    DWORD old = 0;
    if (!VirtualProtect(fn, 16, PAGE_EXECUTE_READWRITE, &old)) return;
    fn[0] = 0xE9;
    *(DWORD*)(fn + 1) = (DWORD)(DWORD_PTR)&HookGetCursorPos - (DWORD)((DWORD_PTR)fn + 5);
    for (int i = 5; i < len; i++) fn[i] = 0x90;
    VirtualProtect(fn, 16, old, &old);
    FlushInstructionCache(GetCurrentProcess(), fn, len);
    InterlockedExchange(&g_gcpPatched, 1);
    LOG("GetCursorPos hooked (len=%d)", len);
}

static void MaybeApplySavedSize() {
    static HWND seen = NULL;
    static DWORD lastTry = 0;
    static int tries = 0;
    if (!g_game || !IsWindow(g_game)) return;
    if (seen != g_game) { seen = g_game; tries = 0; lastTry = 0; }
    if (!(GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION)) return;   /* fullscreen */
    RECT cr;
    if (!GetClientRect(g_game, &cr) || cr.right < 64) return;
    int w = (int)RegGetDword(L"WindowW", 0), h = (int)RegGetDword(L"WindowH", 0);
    if (w < 320 || h < 240 || w > 8000 || h > 8000) return;
    if (cr.right == w && cr.bottom == h) { tries = 0; return; }
    /* apply immediately (no startup delay); if the game resets the size while
       it is still initialising, keep re-applying for a few seconds */
    if (tries >= 40) return;
    DWORD now = GetTickCount();
    if (now - lastTry < 120) return;
    lastTry = now; tries++;
    ApplyWindowSize(w, h);
    LOG("applied saved window size %dx%d (try %d)", w, h, tries);
}
// ---- window-proc subclass: translate mouse coordinates into the game's canvas
//      space after we stretched the presentation to a different client size ----
static WNDPROC g_origProc = NULL;


static void EnsureSubclass() {
    if (!g_game || !IsWindow(g_game)) return;
    if (g_subclassed == g_game && g_origProc) return;
    WNDPROC old = (WNDPROC)SetWindowLongPtrW(g_game, GWLP_WNDPROC, (LONG_PTR)HookWndProc);
    if (old) { g_origProc = old; g_subclassed = g_game; LOG("subclassed %p", (void*)g_game); }
}


// Only the game window adjusts motion. Never make desktop input wait for
// the overlay, rendering, disk I/O or game shutdown.
struct ClientMotion {
    HWND window;
    POINT previous;
    LONG remainderX, remainderY;

    static LONG scale(LONG delta, LONG sensitivity, LONG& remainder) {
        LONG value = delta * sensitivity + remainder;
        remainder = value % 100;
        return value / 100;
    }

    void adjust(HWND h, LPARAM& lp) {
        LONG sensitivity = g_sensC;
        if (sensitivity == 100 || g_dragging || g_editing || g_esOpen ||
            GetForegroundWindow() != h || !IsWindowEnabled(h) || IsIconic(h)) {
            window = nullptr;
            return;
        }
        POINT point = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        RECT client;
        if (!GetClientRect(h, &client) || !PtInRect(&client, point)) {
            window = nullptr;
            return;
        }
        // Never pull the pointer back to a queued or posted mouse message.
        POINT actual;
        if (!GetCursorPos(&actual) || !ScreenToClient(h, &actual) ||
            actual.x != point.x || actual.y != point.y) return;
        if (window != h) {
            TRACKMOUSEEVENT leave = {sizeof leave, TME_LEAVE, h, 0};
            if (!TrackMouseEvent(&leave)) return;
            window = h;
            previous = point;
            remainderX = remainderY = 0;
            return;
        }
        // A move generated by our own correction has zero displacement.
        if (point.x == previous.x && point.y == previous.y) return;
        POINT target = {
            previous.x + scale(point.x - previous.x, sensitivity, remainderX),
            previous.y + scale(point.y - previous.y, sensitivity, remainderY)
        };
        previous = point;
        if ((target.x == point.x && target.y == point.y) || !PtInRect(&client, target)) return;
        POINT screen = target;
        if (ClientToScreen(h, &screen) && !g_closing && GetForegroundWindow() == h &&
            SetCursorPos(screen.x, screen.y)) {
            previous = target;
            lp = MAKELPARAM(target.x, target.y);
        }
    }
};

static LRESULT CALLBACK HookWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    static ClientMotion motion{};
    if (msg == WM_CLOSE || (msg == WM_ENDSESSION && wp)) {
        // Both the window close button and confirmed menu Quit arrive here.
        // Leave the process-local GetCursorPos trampoline allocated for
        // in-flight callers. It passes through unchanged once closing is set.
        if (!InterlockedExchange(&g_closing, 1)) {
            motion.window = nullptr;
            UiUp();
#if defined(LEAFVZ_QA) && defined(LEAFVZ_QA_SLOW_CLOSE)
            LOG("qa: input disabled, simulating slow shutdown");
            Sleep(1200);
#endif
            MenuMusic::Update(true);
            RememberPlayer();
            LOG("closing: window input disabled");
        }
    }
    if (g_closing) return CallWindowProcW(g_origProc, h, msg, wp, lp);
    if (msg == WM_TIMER && wp == WakeDisplay::timer) {
        WakeDisplay::OnTimer(h);
        return 0;
    }
    WakeDisplay::OnMessage(h, msg, wp);
    if (msg == WM_MOUSELEAVE || msg == WM_KILLFOCUS || msg == WM_CAPTURECHANGED ||
        msg == WM_MOVE || msg == WM_SIZE || msg == WM_DESTROY || msg == WM_ACTIVATEAPP)
        motion.window = nullptr;
    if (msg == WM_KILLFOCUS) {
        UiUp();
        EditFinish(true);
    }
    if (msg == WM_MOUSEMOVE) motion.adjust(h, lp);
    if (g_sbNameEditor && (g_sbDialogMode == 1 || g_sbDialogMode == 4) &&
        SbEditNameMessage(h, msg, wp, lp)) return msg == WM_UNICHAR ? TRUE : 0;
    if (msg == WM_APP + 0x59) {
        auto app = (BYTE*)g_esApp;
        if (!app || g_closing || g_sbScreen || g_esOpen || *(void**)(app + 0x768) ||
            *(void**)(app + 0x780) != (void*)wp) return 0;
        g_lawnApp = app;
        g_esScreen = (void*)(wp + 0x88);
        EsOpenManager();
        SbOpenScreen();
        if (g_sbScreen) SbRunManagerModal();
        else g_esOpen = 0;
        return 0;
    }
    if (msg == WM_TIMER && wp == 0x5B57) {
        /* Start the challenge a few frames after removing the manager screen,
           so the screen/widget manager can finish its pending cleanup first. */
        KillTimer(h, 0x5B57);
        if (InterlockedExchange(&g_sbStartDelayed, 0)) {
            int isNew = g_sbDelayedStartNew;
            EsStartChallengeNow(isNew);
        }
        return 0;
    }
    if (msg == WM_TIMER && wp == 0x5B58) {
        /* Deferred ChallengeScreen restore after the modal manager CLOSE.
           Let the normal app loop run a few frames with no manager screen so
           the widget manager settles before the new screen is built. */
        KillTimer(h, 0x5B58);
        SbRecreateChallengeScreen();
        LOG("sb: manager closed (ChallengeScreen focus restored, timer)");
        return 0;
    }
    if (msg == CURSOR_WM_OPEN) {
        InterlockedExchange(&g_cursorOpenPosted, 0);
        CursorOpenModalFromOptions();
        return 0;
    }
    if (msg == DEBUGSET_WM_OPEN) {
        InterlockedExchange(&g_debugOpenPosted, 0);
        DebugOpenModalFromOptions();
        return 0;
    }
    if (msg == WM_APP + 0x54) {
        /* validation box queued by the NameDialog OK callback; shown after the
           dialog's result/button frames have fully unwound */
        SbShowQueuedDialog();
        return 0;
    }
    if (msg == WM_APP + 0x52) {
        /* Free-save manager: close the manager outside its own MouseUp handler,
           restore the focus saved before it opened (5077 New_SelectBoard), then
           start the board a few frames later so the screen/widget manager can
           finish its pending cleanup. */
        if (InterlockedExchange(&g_esStartReq, 0)) {
            if (g_sbScreen) SbCloseManager(g_sbScreen, 0);
            int isNew = g_esStartNew;
            InterlockedExchange(&g_sbStartDelayed, 1);
            g_sbDelayedStartNew = isNew;
            if (!g_game || !IsWindow(g_game) || !SetTimer(g_game, 0x5B57, 120, NULL)) {
                InterlockedExchange(&g_sbStartDelayed, 0);
                EsStartChallengeNow(isNew);
            }
        }
        return 0;
    }
    if (msg == WM_APP + 0x55) {
        /* deferred CLOSE result: the modal manager's WaitForResult will do the
           screen removal and our post-wait handler rebuilds the ChallengeScreen */
        InterlockedExchange(&g_sbClosePending, 0);
        if (g_sbScreen) SbSetScreenResult(g_sbScreen, 1000);
        return 0;
    }
    if (msg == WM_APP + 0x56) {
        /* Native manager: run 5077's Screen::WaitForResult modal loop after the
           StartChallenge interception that opened the manager has unwound. */
        if (g_sbScreen && g_esOpen) SbRunManagerModal();
        return 0;
    }
    if (msg == WM_APP + 0x57) {
        /* deferred ChallengeScreen restore after the modal manager CLOSE */
        SbRecreateChallengeScreen();
        LOG("sb: manager closed (ChallengeScreen focus restored, deferred)");
        return 0;
    }
    if (msg == WM_APP + 0x58) {
        /* Roof board safety: R6E uses a six-row Roof board, stock RE uses five.
           If a board carried R6E's row5 into a stock-RE presentation (or the
           mode was switched in place), remove that invalid row on the game
           thread.  Conversely restore row5=NORMAL when R6E is active again. */
        InterlockedExchange(&g_roofRowFixPending, 0);
        RoofRowFixOnGameThread();
        return 0;
    }
    if (msg == WM_APP + 0x53) {
        /* deferred focus restore after the manager's button handler unwinds */
        void* target = g_sbRestoreFocus;
        g_sbRestoreFocus = NULL;
        void* app = g_lawnApp ? g_lawnApp : g_esApp;
        void* wm = (app && !IsBadReadPtr(app, 0x800)) ? *(void**)((char*)app + 0x320) : NULL;
        if (wm && target && !IsBadReadPtr(target, 4)) {
            __asm__ __volatile__(
                "pushl %1\n\t"
                "movl %0, %%ecx\n\t"
                "movl (%%ecx), %%eax\n\t"
                "call *0x20(%%eax)\n\t"
                :: "r"(wm), "r"(target) : "eax", "ecx", "edx", "memory");
            if (!IsBadWritePtr((char*)target + 0x2C, 1)) *(unsigned char*)((char*)target + 0x2C) = 1;
            LOG("sb: deferred focus target=%p vt=%p focus now=%p", target, *(void**)target, *(void**)((char*)wm + 0x88));
        }
        return 0;
    }
    if (g_debugUiOpen && msg == WM_MOUSEWHEEL) return 0;
    if (g_cursorUiOpen && msg == WM_MOUSEWHEEL) {
        int delta = (short)HIWORD(wp);
        if (delta != 0) CursorScrollBy(delta > 0 ? -1 : 1);
        return 0;
    }
    if (msg == WM_MOUSEWHEEL && !g_esOpen && g_uiVisible && g_dlgSelf &&
        GetTickCount() - (DWORD)g_lastDrawTick < 150 && DlgAlive((void*)(DWORD_PTR)g_dlgSelf)) {
        POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        RECT box;
        CanvasBox(h, &box);
        if (ScreenToClient(h, &pt) && PtInRect(&box, pt)) {
            int x = (pt.x - box.left) * ViewCanvasW() / (box.right - box.left) - g_dlgX;
            int y = (pt.y - box.top) * g_canvasH / (box.bottom - box.top) - g_dlgY;
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (delta && x >= kViewX0 && x < kViewX1 && y >= kViewY0 && y < ViewBottom()) {
                ScrollTo(g_scroll + (delta > 0 ? -12 : 12));
                return 0;
            }
        }
    }
    if (g_cursorUiOpen && (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && !(lp & 0x40000000)) {
        if (wp == VK_ESCAPE) { CursorCloseDialog(); return 0; }
        if (wp == VK_UP) { CursorScrollBy(-1); return 0; }
        if (wp == VK_DOWN) { CursorScrollBy(1); return 0; }
        if (wp == VK_PRIOR) { CursorScrollBy(-10); return 0; }
        if (wp == VK_NEXT) { CursorScrollBy(10); return 0; }
    }
    if (g_debugUiOpen && (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && !(lp & 0x40000000)) {
        if (wp == VK_ESCAPE) { DebugCloseDialog(); return 0; }
    }
    if (g_editing && (msg == WM_CHAR || msg == WM_KEYDOWN || msg == WM_KEYUP)) {
        if (msg == WM_CHAR) return 0;   /* digits are handled on WM_KEYDOWN (the game loop may not translate) */
        if (msg == WM_KEYDOWN) {
            if (wp >= '0' && wp <= '9') EditAppend((char)(wp & 0xFF));
            else if (wp >= VK_NUMPAD0 && wp <= VK_NUMPAD9) EditAppend((char)('0' + (wp - VK_NUMPAD0)));
            else if (wp == VK_OEM_PERIOD || wp == VK_DECIMAL) EditAppend('.');
            else if (wp == VK_BACK) EditBackspace();
            else if (wp == VK_RETURN) EditFinish(true);
            else if (wp == VK_ESCAPE) EditFinish(false);
        }
        return 0;
    }
    if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && g_tecPause && !g_cursorUiOpen && !g_debugUiOpen && !(lp & 0x40000000)) {
        if (wp == VK_SPACE) { TecHotkeyToggle(0); return 0; }
        if (wp == VK_CONTROL) { TecHotkeyToggle(1); return 0; }
    }
    if (msg == WM_SHOWWINDOW && wp) {
        /* the game changes the window style right before showing it: make sure
           it appears at the saved size, not at the canvas size */
        if (g_savedW >= 320 && g_savedW <= 8000 && g_savedH >= 240 && g_savedH <= 8000 &&
            !(GetWindowLongPtrW(h, GWL_STYLE) & WS_POPUP) && RegGetDword(L"ScreenMode", 0) == 0)
            ApplyWindowSize((int)g_savedW, (int)g_savedH);
    }
    if (msg == WM_MOUSEMOVE || msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP ||
        msg == WM_LBUTTONDBLCLK || msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP) {
        RECT cr, box;
        int vw = ViewCanvasW(), vh = (int)g_canvasH;
        if (GetClientRect(h, &cr) && vw > 0 && vh > 0) {
            CanvasBox(h, &box);
            int bw = box.right - box.left, bh = box.bottom - box.top;
            bool windowed = (GetWindowLongPtrW(h, GWL_STYLE) & WS_CAPTION) != 0;
            if (bw > 0 && bh > 0) {
                /* canvas point under the cursor */
                double cx = ((short)LOWORD(lp) - box.left) * (double)vw / bw;
                double cy = ((short)HIWORD(lp) - box.top) * (double)vh / bh;
                /* our rows live in the game frame: take their input here, exactly
                   like the game's own controls, and swallow it when handled */
                if (!g_cursorUiOpen && !g_debugUiOpen && g_uiVisible && g_dlgSelf && DlgAlive((void*)(DWORD_PTR)g_dlgSelf) && (GetTickCount() - (DWORD)g_lastDrawTick) < 150) {
                    int lx = (int)(cx - (double)g_dlgX);
                    int ly = (int)(cy - (double)g_dlgY);
                    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) {
                        int editY = kRowMouse + g_dy - g_scroll + 3;
                        if (g_editing && !SbInRect(lx, ly, kBoxX, editY, kBoxW, kBoxH))
                            EditFinish(true);
                        if (g_dragging || UiDown(lx, ly)) return 0;
                        if (HitScrollWidget(lx, ly)) return 0;   /* scrolled-out row: not clickable */
                    } else if (msg == WM_MOUSEMOVE) {
                        if (g_dragging) { UiMove(lx, ly); return 0; }
                    } else if (msg == WM_LBUTTONUP) {
                        if (g_dragging) { UiUp(); return 0; }
                    }
                }
                if (windowed) {
                    lp = MAKELPARAM((int)cx, (int)cy);
                } else {
                    /* fullscreen: the game scales lParam by mWidth/clientW itself, so
                       hand it a value that maps back to the canvas point */
                    double gx = cx * (double)cr.right / (double)g_canvasW;
                    double gy = cy * (double)cr.bottom / (double)g_canvasH;
                    lp = MAKELPARAM((int)gx, (int)gy);
                }
            }
        }
    }
    return CallWindowProcW(g_origProc, h, msg, wp, lp);
}
static LRESULT CALLBACK LoopProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_TIMER && !g_closing) { MaybeApplySavedSize(); UpdateOverlay(); return 0; }
    return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
//  hooks install
// ---------------------------------------------------------------------------
static void InstallHooks() {
    unsigned char* p = (unsigned char*)kDrawAddr;
    static const unsigned char pr[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 };
    if (memcmp(p, pr, 6) != 0) { LOG("draw prologue mismatch"); return; }
    static const BYTE header[] = {0x33,0xdb,0x38,0x9f,0x7c,0x01,0x00,0x00};
    if (memcmp((void*)0x45cb8a, header, sizeof header)) {
        LOG("options header signature mismatch");
        return;
    }
    SbPatchJmp(0x45cb8a, (void*)OptionsBeforeLabels, sizeof header);
    unsigned char* tr = (unsigned char*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(tr, pr, 6);
    tr[6] = 0xE9;
    *(DWORD*)(tr + 7) = (DWORD)(kDrawAddr + 6) - (DWORD)(tr + 11);
    g_trampoline = tr;
    DWORD old;
    VirtualProtect(p, 32, PAGE_EXECUTE_READWRITE, &old);
    p[0] = 0xE9;
    *(DWORD*)(p + 1) = (DWORD)&DrawHook - (DWORD)(p + 5);
    p[5] = 0x90;
    VirtualProtect(p, 32, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 32);

    unsigned char* q = (unsigned char*)kResizeAddr;
    static const unsigned char pr2[8] = { 0x8B, 0x44, 0x24, 0x10, 0x8B, 0x54, 0x24, 0x08 };
    if (memcmp(q, pr2, 8) != 0) { LOG("resize prologue mismatch"); return; }
    unsigned char* tr2 = (unsigned char*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(tr2, pr2, 8);
    tr2[8] = 0xE9;
    *(DWORD*)(tr2 + 9) = (DWORD)(kResizeAddr + 8) - (DWORD)(tr2 + 13);
    g_trampoline2 = tr2;
    VirtualProtect(q, 32, PAGE_EXECUTE_READWRITE, &old);
    q[0] = 0xE9;
    *(DWORD*)(q + 1) = (DWORD)&ResizeHook - (DWORD)(q + 5);
    q[5] = 0x90; q[6] = 0x90; q[7] = 0x90;
    VirtualProtect(q, 32, old, &old);
    FlushInstructionCache(GetCurrentProcess(), q, 32);
    {
        unsigned char* r = (unsigned char*)0x538240;
        static const unsigned char pr3[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 };
        if (memcmp(r, pr3, 6) == 0) {
            unsigned char* tr3 = (unsigned char*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            memcpy(tr3, pr3, 6);
            tr3[6] = 0xE9;
            *(DWORD*)(tr3 + 7) = (DWORD)(0x538240 + 6) - (DWORD)(tr3 + 11);
            g_daTrampoline = tr3;
            VirtualProtect(r, 32, PAGE_EXECUTE_READWRITE, &old);
            r[0] = 0xE9;
            *(DWORD*)(r + 1) = (DWORD)&DrawAllHook - (DWORD)(r + 5);
            r[5] = 0x90;
            VirtualProtect(r, 32, old, &old);
            FlushInstructionCache(GetCurrentProcess(), r, 32);
            LOG("drawall hooked");
        } else {
            LOG("drawall prologue mismatch");
        }
    }
    InstallMousePosHook();
    LOG("hooks installed");
}

/* ---------------- ME (Survival: Moon (Endless)) / MGE (Survival: MushGarden (Endless)) ---------------- */
static const char kMoonName[] = "Survival: Moon (Endless)";
static const char kMgeName[] = "Survival: MushGarden (Endless)";
/* tile label on the limbo page: same text, but with a space inside "Mush Garden" so the game's own
   two-line splitter breaks at that (invisible) space -> "Survival: Mush" / "Garden (Endless)" */
static const char kMgeTileName[] = "Survival: Mush Garden (Endless)";
static const char kAqeName[] = "Survival: Aqua (Endless)";
static const char kZgeName[] = "Survival: Zen Garden (Endless)";
static const char kD6eName[] = "Survival Day-6Rows (Endless)";
static const char kN6eName[] = "Survival Night-6Rows (Endless)";
/* R6E is a separate Roof-6Rows mode (record 77 / seq 78), based on RE's Roof Endless wave data
   but with the R6E background image and R6E's six-row geometry applied only while g_moonMode==7.
   The tile name has a wrap-only space after the hyphen so the Limbo Page splitter breaks it as
   "Survival: Roof-" / "6Rows (Endless)"; the in-game title is the exact kR6eName. */
static const char kR6eName[] = "Survival: Roof-6Rows (Endless)";
static const char kR6eTileName[] = "Survival: Roof- 6Rows (Endless)";
/* M6E is a separate Moon-6Rows mode (record 78 / seq 79 / g_moonMode==8).  It keeps its own
   record, save and 4th background image; base seq15 + background 5 gives it ME's night-roof
   wave/day-night rules, while mode-8-only geometry hooks give it R6E's six-row grid.  ME itself
   (mode 1 / record 70 / seq 71) is not repurposed or modified.  The tile name has the same
   wrap-only space after the hyphen as R6E. */
static const char kM6eName[] = "Survival: Moon-6Rows (Endless)";
static const char kM6eTileName[] = "Survival: Moon- 6Rows (Endless)";
/* FLE is a six-row Flood mode (record 79 / seq 80 / g_moonMode==9) based on
   PE's base seq13 and stock Pool background (2) for daytime Pool wave/enemy
   rules.  Mode 9 only replaces the stock Pool image and row types: rows 0..4
   are water (PLANTROW_POOL=2) and row 5 is normal land (PLANTROW_NORMAL=1).
   The record's card name uses the natural spaces in the full title; the
   page-2 splitter breaks it as "Survival: Flood" / "(Endless)".  PE itself
   (record 12 / seq 13 / mode 0) is never modified. */
static const char kFleName[] = "Survival: Flood (Endless)";
/* PRE (Pool-Reversed Endless) is the next direct mode (record 80 / seq 81 / mode 10).
   It uses the same PE base seq13 + stock Pool background 2 as FLE, but reverses the water
   rows to rows 0,1,4,5 water and rows 2,3 land, with its own user-supplied image.
   The in-game title (kPreName) is the exact requested title.  The card label is shortened
   to "Pool-Reversed / (Endless)" because the full 33-character title cannot fit the stock
   two-line plaque in any stock font; all stock fonts measure the second line at ~115px. */
static const char kPreName[] = "Survival: Pool-Reversed (Endless)";
static const char kPreTileName[] = "Pool-Reversed (Endless)";
/* MG6E (Mush Garden-6Rows Endless) is the next direct mode (record 81 / seq 82 / mode 11).
   It keeps MGE's base seq12 + background 6 (Mushroom Garden) so the enemy pool and
   night/day-night rules stay identical to MGE; mode 11 only replaces the background
   image, makes all six rows NORMAL and gives the board the D6E/N6E six-row grid
   geometry.  The in-game title is the exact user-requested string.  The page-2 card
   splitter would otherwise produce the 17-character line "Mush Garden-6Rows", which
   overflows the stock plaque (verified in-game).  Two wrap-only spaces after the hyphen
   make it break as "Mush Garden-" / "6Rows (Endless)" like R6E/M6E while keeping all
   words; the real mode title (record seq12 in-game title / manager title) is unaffected. */
static const char kMg6eName[] = "Mush Garden-6Rows (Endless)";
static const char kMg6eTileName[] = "Mush Garden-  6Rows (Endless)";
/* page-0 cards use the game's two-line splitter.  The inserted space after the hyphen is only a
   wrap opportunity; D6E/N6E titles must stay byte-exact in-game.  With the page-0 long-name hook
   (split starts at 10) this renders "Survival Day-" / "6Rows (Endless)" and likewise for Night. */
static const char kD6eTileName[] = "Survival Day- 6Rows (Endless)";
static const char kN6eTileName[] = "Survival Night- 6Rows (Endless)";
static const char kAdvName[] = "Advanced...";   /* placeholder tile (page 0, row 3, col 4) - hook for endless free-save */
static const char kSquirrelName[] = "Squirrel"; /* hidden CHALLENGE_SQUIRREL tile, shown on the Zen Garden cell */

static void WriteNamePtr(void* addr, const char* p) {
    DWORD op;
    if (VirtualProtect(addr, 4, PAGE_READWRITE, &op)) {
        *(const char**)addr = p;
        VirtualProtect(addr, 4, op, &op);
    }
}

// Extra cards have no LawnStrings keys. Keep their names separate from
// the original record identities and the names loaned to running levels.
static void RefreshChallengeNames() {
    static struct Tile {
        DWORD slot;
        const char* en;
        const wchar_t* zh;
        char encoded[64];
    } tiles[] = {
        {0x6a3244, kMoonName,    L"生存模式： 月夜(无尽版)", {}},
        {0x6a325c, kMgeTileName, L"生存模式： 蘑菇园(无尽版)", {}},
        {0x6a3274, kAqeName,     L"生存模式： 水族馆(无尽版)", {}},
        {0x6a328c, kAdvName,     L"高级选项", {}},
        {0x6a32a4, kZgeName,     L"生存模式： 花园(无尽版)", {}},
        {0x6a2bb4 + 48 * 24, kSquirrelName, L"松鼠", {}},
        {0x6a32bc, kD6eTileName, L"白天6行 (无尽版)", {}},
        {0x6a32d4, kN6eTileName, L"黑夜6行 (无尽版)", {}},
        {0x6a32ec, kR6eTileName, L"屋顶6行 (无尽版)", {}},
        {0x6a3304, kM6eTileName, L"月夜6行 (无尽版)", {}},
        {0x6a331c, kFleName, L"洪水 (无尽版)", {}},
        {0x6a3334, kPreTileName, L"反转泳池 (无尽版)", {}},
        {0x6a334c, kMg6eTileName, L"蘑菇园6行 (无尽版)", {}},
    };
    for (auto& tile : tiles) {
        auto old = *(const char**)tile.slot;
        if (old != tile.en && old != tile.encoded) continue;
        if (!tile.encoded[0] && !WideCharToMultiByte(936, 0, tile.zh, -1,
                tile.encoded, sizeof tile.encoded, nullptr, nullptr)) continue;
        WriteNamePtr((void*)tile.slot, LangIsZh() ? tile.encoded : tile.en);
    }
}

/* g_moonMode: 0 = none, 1 = ME, 2 = MGE, 3 = AQE, 4 = ZGE, 5 = D6E, 6 = N6E, 7 = R6E, 8 = M6E, 9 = FLE, 10 = PRE, 11 = MG6E.  Lend the
   mode's title to the base level's def record while playing (this is where the in-game title comes
   from), restore otherwise.  D6E/N6E derive from the same base as the 5077 manager's D6E/N6E saves
   (StartChallenge 13), so they borrow the seq13 (Pool Endless) def title and use backgrounds 10/11
   for their own stage data.  R6E/ME both use base seq15 (Roof Endless) and borrow its title; R6E is
   the separate record 77 / seq 78 mode (its own save/flags mapping) and uses background 4. */
static void ApplyModeTitles() {
    if (g_adv6xActive) return;  // 6-x also borrows g_moonMode for its backgrounds.
    // ChallengeDef keeps a pointer. Use permanent buffers, without the
    // spaces that guide the line breaks on a two-line challenge tile.
    static struct LevelTitle {
        int seq;
        const char* en;
        const wchar_t* zh;
        char gbk[64];
    } levels[] = {
        {},
        {15, kMoonName, L"生存模式：月夜(无尽版)", {}},
        {12, kMgeName,  L"生存模式：蘑菇园(无尽版)", {}},
        {11, kAqeName,  L"生存模式：水族馆(无尽版)", {}},
        {11, kZgeName,  L"生存模式：花园(无尽版)", {}},
        {13, kD6eName,  L"生存模式：白天6行(无尽版)", {}},
        {13, kN6eName,  L"生存模式：黑夜6行(无尽版)", {}},
        {15, kR6eName,  L"生存模式：屋顶6行(无尽版)", {}},
        {15, kM6eName,  L"生存模式：月夜6行(无尽版)", {}},
        {13, kFleName,  L"生存模式：洪水(无尽版)", {}},
        {13, kPreName,  L"生存模式：反转泳池(无尽版)", {}},
        {12, kMg6eName, L"生存模式：蘑菇园6行(无尽版)", {}},
    };
    bool zh = LangIsZh() && g_langTextReady;
    int mode = g_moonMode;
    if (g_esFreeOn) {
        // Keep 5077's generic English caption except for FLE, PRE and MG6E.
        if (zh) mode = g_esTitleMode;
        else if (mode < 9) mode = 0;
    }
    if (mode < 0 || mode >= (int)(sizeof levels / sizeof *levels)) mode = 0;
    auto& level = levels[mode];
    int seq = mode && g_esFreeOn ? 13 : level.seq;
    const char* title = level.en;
    if (mode && zh && (level.gbk[0] || WideCharToMultiByte(936, 0, level.zh, -1,
            level.gbk, sizeof level.gbk, nullptr, nullptr))) title = level.gbk;
    if (g_origSeq15Name) WriteNamePtr((void*)0x6A2D04, seq == 15 ? title : g_origSeq15Name);
    if (g_origSeq12Name) WriteNamePtr((void*)0x6A2CBC, seq == 12 ? title : g_origSeq12Name);
    if (g_origSeq11Name) WriteNamePtr((void*)0x6A2CA4, seq == 11 ? title : g_origSeq11Name);
    if (g_origSeq13Name) WriteNamePtr((void*)0x6A2CD4, seq == 13 ? title : g_origSeq13Name);
    if (mode) LOG("mode: title mode=%d seq=%d lang=%s name=%s", mode, seq, zh ? "zh" : "en", title);
}

/* Back to menu: LawnApp::ReturnToMenu-ish at 0x44FEB0 (exactly what ChallengeScreen::ButtonPress(id 100)
   "Back to Menu" ends up calling).  Its "this" arrives in EAX (PvZ usercall), so use a tiny asm thunk. */
static void ReturnToMainMenu(void* app) {
    __asm__ __volatile__("movl %0, %%eax\n\tmovl $0x44feb0, %%edx\n\tcall *%%edx" :: "r"(app) : "eax", "ecx", "edx", "memory");
}

/* cdecl: called from the StartChallenge stub with (screen, seq); returns the seq to actually start */
extern "C" int ModeNote(void* screen, int seq) {
    if (screen && !IsBadReadPtr(screen, 0x40)) {
        void* a = NULL;
        void* a1 = *(void**)((char*)screen + 0x138);
        void* a2 = *(void**)((char*)screen + 0x1c0);
        if (a1 && !IsBadReadPtr(a1, 0x830)) a = a1;
        else if (a2 && !IsBadReadPtr(a2, 0x830)) a = a2;
        if (a) g_lawnApp = a;
    }
    if (seq >= 70) LOG("mode: ModeNote seq=%d screen=%p app=%p", seq, screen, g_lawnApp);
    g_esTitleMode = 0;
    if (seq != 74) {
        if (InterlockedExchange(&g_esKeepFree, 0)) { /* our own free-save start: keep g_esFreeOn */ }
        else { g_esFreeOn = 0; InterlockedExchange(&g_esCreateBgActive, 0); }   /* normal challenge start */
    }
    if (seq == 74) {
        /* "Advanced..." tile: open the in-game Endless Saves manager right over the challenge screen;
           the screen stays alive so that a later choice can start the challenge exactly like a
           normal tile click (ChallengeScreen::ButtonPress(212) on the game thread). */
        g_moonMode = 0;
        ApplyModeTitles();
        if (g_lawnApp) g_esApp = g_lawnApp;
        g_esScreen = screen;
        EsOpenManager();
        SbOpenScreen();
        if (g_sbScreen && g_game && IsWindow(g_game)) PostMessageW(g_game, WM_APP + 0x56, 0, 0);
        return 0;
    }
    if (seq == 71) { g_moonMode = 1; LOG("mode: ME start app=%p", g_lawnApp); }
    else if (seq == 72) { g_moonMode = 2; LOG("mode: MGE start app=%p", g_lawnApp); }
    else if (seq == 73) { g_moonMode = 3; LOG("mode: AQE start app=%p", g_lawnApp); }
    else if (seq == 75) { g_moonMode = 4; LOG("mode: ZGE start app=%p", g_lawnApp); }
    else if (seq == 76) { g_moonMode = 5; LOG("mode: D6E start app=%p", g_lawnApp); }
    else if (seq == 77) { g_moonMode = 6; LOG("mode: N6E start app=%p", g_lawnApp); }
    else if (seq == 78) { g_moonMode = 7; LOG("mode: R6E start app=%p", g_lawnApp); }
    else if (seq == 79) { g_moonMode = 8; LOG("mode: M6E start app=%p", g_lawnApp); }
    else if (seq == 80) { g_moonMode = 9; LOG("mode: FLE start app=%p", g_lawnApp); }
    else if (seq == 81) { g_moonMode = 10; LOG("mode: PRE start app=%p", g_lawnApp); }
    else if (seq == 82) { g_moonMode = 11; LOG("mode: MG6E start app=%p", g_lawnApp); }
    else g_moonMode = 0;
    if (seq == 49) LOG("mode: Squirrel start app=%p", g_lawnApp);
    ApplyModeTitles();
    if (seq == 71) return 15;   /* [SURVIVAL_ROOF_ENDLESS] */
    if (seq == 72) return 12;   /* [SURVIVAL_NIGHT_ENDLESS] */
    if (seq == 73) return 11;   /* [SURVIVAL_DAY_ENDLESS] (neutral endless; background9 decides the rest) */
    if (seq == 75) return 11;   /* ZGE: Day Endless base, background7 chooses the Garden wave logic */
    if (seq == 76 || seq == 77) return 13;   /* D6E/N6E: same base as the 5077 manager D6E/N6E saves; background 10/11 decides stage/wave data */
    if (seq == 78) return 15;   /* R6E: Roof Endless base; background 4 + R6E six-row patches decide only the geometry */
    if (seq == 79) return 15;   /* M6E: same Roof Endless base as ME; background 5 supplies ME night/day-night waves, mode 8 adds the R6E six-row grid */
    if (seq == 80) return 13;   /* FLE: PE base13 (daytime Pool enemy/day-night rules); background 2 + mode 9 override only FLE image/rows */
    if (seq == 81) return 13;   /* PRE: same PE base13 + background 2; mode 10 overrides only PRE image, reversed rows and water effect */
    if (seq == 82) return 12;   /* MG6E: same Night Endless base as MGE; background 6 supplies MGE waves/day-night, mode 11 adds six rows + image */
    return seq;
}

/* the per-challenge flags array lives at *(int*)(*(void**)(app+0x82c) + 0x30 + (seq-1)*4).
   ME (runs seq15) must count flags at its own index 70 (seq71), MGE (seq12) at index 71 (seq72). */
extern "C" int FixFlagsSeq(void* app) {
    int seq = *(int*)((char*)app + 0x7f8);
    if (g_moonMode == 1 && seq == 15) return 71;
    if (g_moonMode == 2 && seq == 12) return 72;
    if (g_moonMode == 3 && seq == 11) return 73;
    if (g_moonMode == 4 && seq == 11) return 75;
    if (g_moonMode == 5 && seq == 13) return 76;
    if (g_moonMode == 6 && seq == 13) return 77;
    if (g_moonMode == 7 && seq == 15) return 78;
    if (g_moonMode == 8 && seq == 15) return 79;
    if (g_moonMode == 9 && seq == 13) return 80;
    if (g_moonMode == 10 && seq == 13) return 81;
    if (g_moonMode == 11 && (seq == 12 || seq == 13)) return 82;
    return seq;
}

/* save file name: ME -> seq 71 (game1_71.dat), MGE -> seq 72 (game1_72.dat), AQE -> 73, ZGE -> 75,
   D6E -> 76, N6E -> 77, R6E (base seq15) -> 78, M6E (base seq15) -> 79, FLE (base seq13) -> 80,
   PRE (base seq13) -> 81, MG6E (direct base seq12 / manager base seq13) -> 82 */
extern "C" int FixSaveSeq(int seq) {
    if (g_moonMode == 1 && seq == 15) return 71;
    if (g_moonMode == 2 && seq == 12) return 72;
    if (g_moonMode == 3 && seq == 11) return 73;
    if (g_moonMode == 4 && seq == 11) return 75;
    if (g_moonMode == 5 && seq == 13) return 76;
    if (g_moonMode == 6 && seq == 13) return 77;
    if (g_moonMode == 7 && seq == 15) return 78;
    if (g_moonMode == 8 && seq == 15) return 79;
    if (g_moonMode == 9 && seq == 13) return 80;
    if (g_moonMode == 10 && seq == 13) return 81;
    if (g_moonMode == 11 && (seq == 12 || seq == 13)) return 82;
    return seq;
}

/* board background: ME -> 5 (IMAGE_BACKGROUND6BOSS), MGE -> 6 (IMAGE_BACKGROUND_MUSHROOMGARDEN).
   MGE uses a 5-lane lawn like night/roof: set mRowType = {1,1,1,1,1,0} (the bg==6 branch of the original
   init matches none, which left all 6 lanes active and spawned zombies in the phantom 6th lane). */
extern "C" int FixBgForMode(void* b) {
    // Zen/Tree can start without StartChallenge or a board-less polling
    // interval. Never let a previous save's roof install rows or flower pots.
    BYTE* app = *(BYTE**)((BYTE*)b + 0x8c);
    const int mode = *(int*)(app + 0x7f8);
    if (mode == 43 || mode == 50) {
        // The arrow shortcut can skip the Tree cutscene that requests Zen.
        // Re-enter native StartGameMusic once, only for a carried garden tune.
        BYTE* music = *(BYTE**)(app + 0x83c);
        if (mode == 50 && music && (*(int*)(music + 8) == 9 || *(int*)(music + 8) == 11))
            __asm__ __volatile__("call *%1" : "+a"(music) : "r"(0x45b770)
                                 : "ecx", "edx", "memory", "cc");
        if (g_moonMode || g_esFreeOn || g_esTitleMode) {
            LOG("garden: mode=%d keeping bg=%d, clearing field=%d free=%ld", mode,
                *(int*)((BYTE*)b + 0x554c), g_moonMode, g_esFreeOn);
            g_moonMode = g_esTitleMode = g_esUnlim = 0;
            g_esFreeOn = 0;
            ApplyModeTitles();
        }
        InterlockedExchange(&g_esCreateBgActive, 0);
        return 0;
    }
    const bool manager = mode == 13 && g_esFreeOn;
    if (!manager && !(mode == 0 && g_adv6xActive) &&
        !(mode >= 11 && mode <= 15 && FixFlagsSeq(app) != mode)) return 0;
    if (manager && InterlockedCompareExchange(&g_esCreateBgActive, 0, 0)) return 0;
    if (b && !IsBadReadPtr((char*)b + 0x554c, 4)) {
        int cur = *(int*)((char*)b + 0x554c);
        if (cur == 10 || cur == 11) return 0;   /* preserve 5077 A/B background */
    }
    if (manager) {
        int c = g_esBgChoice;
        if (c == 10) return 0;
        if (c == 11) return 1;
        if (c == 12) return 4;   /* Roof-6Rows: stock Roof background 4 */
        if (c == 13) return 5;   /* Moon-6Rows: stock Moon/Roof background 5 */
        if (c == 14) return 2;   /* Flood: stock Pool background 2; mode 9 supplies image/rows */
        if (c == 15) return 2;   /* Pool-Reversed: stock Pool background 2; mode 10 supplies image/reversed rows */
        if (c == 16) return 6;   /* MG6E: stock Mushroom Garden background 6; mode 11 supplies image/six grass rows */
        if (c >= 0 && c <= 9) return c;
    }
    if (g_adv6xActive && g_moonMode == 0 && g_adv6xMap >= 0 && g_adv6xMap <= 4) {
        /* Stock fields selected by 6-x.  DE (0) is already the Adventure default for
           level > 50; NE/PE/FE/RE need an explicit override. */
        return g_adv6xMap;
    }
    if (g_moonMode == 1) return 5;
    if (g_moonMode == 2) {
        int rt[6] = { 1, 1, 1, 1, 1, 0 };
        memcpy((char*)b + 0x5d8, rt, sizeof(rt));
        return 6;
    }
    if (g_moonMode == 3) {
        /* AQE: six lanes; rows 3 and 4 (0-based 2/3) are the pool rows. */
        int rt[6] = { 1, 1, 2, 2, 1, 1 };
        memcpy((char*)b + 0x5d8, rt, sizeof(rt));
        return 8;   /* IMAGE_AQUARIUM1 */
    }
    if (g_moonMode == 4) {
        /* ZGE: the Zen Garden greenhouse background (bg 7).  The stock bg 7 branch installs the
           five normal lanes + dirt sixth row and the day/night/roof/pool/graveyard properties that
           drive InitZombieWavesSurvival, so no manual row override is needed. */
        return 7;   /* IMAGE_BACKGROUND_GREENHOUSE */
    }
    if (g_moonMode == 5) return 10;   /* D6E: Day-6Rows background; Bg6 hooks install six rows + Day stage rules */
    if (g_moonMode == 6) return 11;   /* N6E: Night-6Rows background; Bg6 hooks install six rows + Night stage rules */
    if (g_moonMode == 7) return 4;    /* R6E: stock Roof background 4; mode-7 hooks give it six rows and the R6E image */
    if (g_moonMode == 8) return 5;    /* M6E: Moon/Roof background 5 for ME night waves; mode-8 hooks give it six rows and the M6E image */
    if (g_moonMode == 9) return 2;    /* FLE: PE/stock Pool background 2 for daytime Pool waves; mode-9 hooks replace image/rows */
    if (g_moonMode == 10) return 2;   /* PRE: same PE/stock Pool background 2; mode-10 hooks replace image and reverse water rows */
    if (g_moonMode == 11) {
        int rt[6] = { 1, 1, 1, 1, 1, 1 };
        if (b) memcpy((char*)b + 0x5d8, rt, sizeof(rt));
        return 6;   /* MG6E: MGE's Mushroom Garden background with all six grass rows */
    }
    return 0;
}

/* -------- Stock RE / R6E sixth-row consistency --------------------------
   R6E's Board has row 5 active (six rows).  If that same Board is later
   presented as stock RE (background 4 with g_moonMode != 7, e.g. a PvZ Tools
   scene switch), the old R6E fifth-row plants remain visible in a lawn that
   stock RE only draws as five rows.  TickMoon checks the live Board and posts
   WM_APP+0x58 to the game window; the window proc calls Plant::Die for those
   invalid row-5 plants on the game thread.  Conversely, an in-place switch
   back to R6E restores row5=NORMAL.  The row-5 plant list is read only here
   (the UI thread message owns the mutation). */
static int RoofRowLivePlantCount(void* b)
{
    if (!b || IsBadReadPtr(b, 0x600)) return -1;
    char* da = (char*)b + 0xAC;
    char* block = *(char**)da;
    unsigned int maxUsed = *(unsigned int*)(da + 4);
    unsigned int maxSize = *(unsigned int*)(da + 8);
    if (!block) return 0;
    if (maxSize > 2048U || maxUsed > maxSize) return -1;
    if (maxUsed == 0) return 0;
    if (IsBadReadPtr(block, (size_t)maxUsed * 0x14CU)) return -1;
    int count = 0;
    for (unsigned int i = 0; i < maxUsed; i++) {
        char* p = block + (size_t)i * 0x14CU;
        unsigned int id = *(unsigned int*)(p + 0x148);
        if ((id & 0xFFFF0000U) == 0) continue;          /* free DataArray slot */
        if (*(void**)(p + 0x04) != b) continue;          /* mBoard */
        if (*(int*)(p + 0x1C) != 5) continue;            /* mRow 5 */
        if (*(unsigned char*)(p + 0x141)) continue;      /* already dead */
        count++;
    }
    return count;
}

static bool RoofRowsNeedFix(void* b)
{
    if (InterlockedCompareExchange(&g_esLoadProbe, 0, 0)) return false;
    if (!b || IsBadReadPtr(b, 0x600)) return false;
    if (*(int*)((char*)b + 0x554C) != 4) return false;
    int* rr = (int*)((char*)b + 0x5D8);
    /* Ignore the pre-level/seed-chooser board, whose active rows are still zero. */
    if (rr[0] != 1 || rr[1] != 1 || rr[2] != 1 || rr[3] != 1 || rr[4] != 1) return false;
    if (g_moonMode == 7) return rr[5] != 1;             /* R6E: sixth row must be NORMAL */
    if (rr[5] != 0) return true;                         /* stock RE: sixth row must be DIRT */
    return RoofRowLivePlantCount(b) > 0;                 /* orphan row-5 plants left behind */
}

static void RequestRoofRowFix(void)
{
    if (InterlockedCompareExchange(&g_roofRowFixPending, 1, 0) != 0) return;
    if (!g_game || !IsWindow(g_game) || !PostMessageW(g_game, WM_APP + 0x58, 0, 0))
        InterlockedExchange(&g_roofRowFixPending, 0);
}

static void RoofRowFixOnGameThread()
{
    typedef void (__stdcall *PlantDieFn)(void*);
    if (InterlockedCompareExchange(&g_esLoadProbe, 0, 0)) return;
    void* b = g_board;
    if (!b || IsBadReadPtr(b, 0x600)) return;
    if (*(void**)((char*)b + 0x8C) != g_lawnApp) return;
    if (*(int*)((char*)b + 0x554C) != 4) return;
    int* rr = (int*)((char*)b + 0x5D8);
    if (rr[0] != 1 || rr[1] != 1 || rr[2] != 1 || rr[3] != 1 || rr[4] != 1) return;

    if (g_moonMode == 7) {
        if (rr[5] != 1) {
            rr[5] = 1;
            LOG("r6e: restored row5 NORMAL after stock-RE cleanup");
        }
        return;
    }

    int killed = 0;
    char* da = (char*)b + 0xAC;
    char* block = *(char**)da;
    unsigned int maxUsed = *(unsigned int*)(da + 4);
    unsigned int maxSize = *(unsigned int*)(da + 8);
    if (block && maxSize <= 2048U && maxUsed <= maxSize && maxUsed > 0 &&
        !IsBadReadPtr(block, (size_t)maxUsed * 0x14CU)) {
        for (unsigned int i = 0; i < maxUsed; i++) {
            char* p = block + (size_t)i * 0x14CU;
            unsigned int id = *(unsigned int*)(p + 0x148);
            if ((id & 0xFFFF0000U) == 0) continue;
            if (*(void**)(p + 0x04) != b) continue;
            if (*(int*)(p + 0x1C) != 5) continue;
            if (*(unsigned char*)(p + 0x141)) continue;
            int seed = *(int*)(p + 0x24);
            if (seed < 0 || seed >= 64) continue;
            ((PlantDieFn)0x4679B0)(p);
            killed++;
        }
    }
    if (rr[5] != 0) rr[5] = 0;
    if (killed > 0) LOG("roof: stock RE removed %d invalid sixth-row plant(s)", killed);
}

static void TickMoon() {
    static DWORD last = 0;
    static int extraLogged = 0;
    DWORD now = GetTickCount();
    if (now - last < 150) return;
    last = now;
    if (!extraLogged && (g_sbBgExtraImages[0] || g_sbBgExtraImages[1] || g_sbBgExtraImages[2] || g_sbBgExtraImages[3] || g_sbBgExtraImages[4] || g_sbBgExtraImages[5] || g_sbBgExtraImages[6])) {
        LOG("bg6: extra background images loaded: %p %p %p %p %p %p %p", g_sbBgExtraImages[0], g_sbBgExtraImages[1], g_sbBgExtraImages[2], g_sbBgExtraImages[3], g_sbBgExtraImages[4], g_sbBgExtraImages[5], g_sbBgExtraImages[6]);
        extraLogged = 1;
    }
    if (!g_lawnApp) return;
    void* b = NULL;
    for (int off = 0; off < 0x2000; off += 4) {
        void* v = *(void**)((char*)g_lawnApp + off);
        if (!v || IsBadReadPtr(v, 0x5560)) continue;
        if (*(void**)((char*)v + 0x8c) != g_lawnApp) continue;
        int bg = *(int*)((char*)v + 0x554c);
        if (bg >= 0 && bg <= 11) { b = v; break; }
    }
    if (b) {
        if (b != g_board) {
            g_board = b;
            {
                int am = (g_lawnApp && !IsBadReadPtr((char*)g_lawnApp + 0x7f8, 4)) ? *(int*)((char*)g_lawnApp + 0x7f8) : -1;
                int* rr = (int*)((char*)b + 0x5d8);
                LOG("mode: board=%p bg=%ld mode=%d appmode=%d rows=%d,%d,%d,%d,%d,%d",
                    b, (long)*(int*)((char*)b + 0x554c), g_moonMode, am,
                    rr[0], rr[1], rr[2], rr[3], rr[4], rr[5]);
            }
            if (*(int*)((char*)b + 0x554c) == 10 || *(int*)((char*)b + 0x554c) == 11) {
                LOG("bg6: six-row board bg=%ld extra images=%p/%p/%p/%p/%p/%p/%p", (long)*(int*)((char*)b + 0x554c), g_sbBgExtraImages[0], g_sbBgExtraImages[1], g_sbBgExtraImages[2], g_sbBgExtraImages[3], g_sbBgExtraImages[4], g_sbBgExtraImages[5], g_sbBgExtraImages[6]);
            }
            if (*(int*)((char*)b + 0x554c) == 4 && g_moonMode == 7) {
                LOG("r6e: roof board active (bg=4 mode=7), extra image=%p", g_sbBgExtraImages[2]);
            }
            if (*(int*)((char*)b + 0x554c) == 5 && g_moonMode == 8) {
                LOG("r6e: moon board active (bg=5 mode=8), extra image=%p", g_sbBgExtraImages[3]);
            }
            if (*(int*)((char*)b + 0x554c) == 2 && g_moonMode == 9) {
                LOG("flood: board active (bg=2 mode=9), extra image=%p", g_sbBgExtraImages[4]);
            }
            if (*(int*)((char*)b + 0x554c) == 2 && g_moonMode == 10) {
                LOG("pre: board active (bg=2 mode=10), extra image=%p", g_sbBgExtraImages[5]);
            }
            if (*(int*)((char*)b + 0x554c) == 6 && g_moonMode == 11) {
                int* mr = (int*)((char*)b + 0x5d8);
                LOG("mg6e: board active (bg=6 mode=11), rows=%d,%d,%d,%d,%d,%d extra image=%p",
                    mr[0], mr[1], mr[2], mr[3], mr[4], mr[5], g_sbBgExtraImages[6]);
            }
        }
        if (RoofRowsNeedFix(b)) RequestRoofRowFix();
    } else if (g_board) {
        LOG("mode: board gone (%p)", g_board);
        g_board = NULL;
        if (!g_adv6xActive) {
            g_moonMode = 0;
            g_esTitleMode = 0;
            ApplyModeTitles();
        }
    }
}

static void PatchMoonGame() {
    DWORD oldp;
    g_origSeq15Name = *(const char**)0x6A2D04;   /* record 14 / seq15 [SURVIVAL_ROOF_ENDLESS] */
    g_origSeq12Name = *(const char**)0x6A2CBC;   /* record 11 / seq12 [SURVIVAL_NIGHT_ENDLESS] */
    g_origSeq11Name = *(const char**)0x6A2CA4;   /* record 10 / seq11 [SURVIVAL_DAY_ENDLESS] */
    g_origSeq13Name = *(const char**)0x6A2CD4;   /* record 12 / seq13 [SURVIVAL_POOL_ENDLESS] */
    WriteNamePtr((void*)0x6A3244, kMoonName);    /* record 70 / seq71 (Upsell tile) -> ME title */
    WriteNamePtr((void*)0x6A325C, kMgeTileName); /* record 71 / seq72 (Intro tile)  -> MGE tile label (long, space-split) */
    LOG("mode: entry names patched (ME seq71, MGE seq72)");
    /* ChallengeScreen::ButtonPress call StartChallenge(seq) at 0x42F7B7:
       stub reads seq ([esp+4]), calls ModeNote(edi=screen, seq) -> new seq, then jumps to 0x44F560 */
    unsigned char* stub = (unsigned char*)VirtualAlloc(NULL, 0x80, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!stub) return;
    int n = 0;
    stub[n++] = 0x8B; stub[n++] = 0x44; stub[n++] = 0x24; stub[n++] = 0x04;      /* mov eax,[esp+4] */
    stub[n++] = 0x50;                                                           /* push eax (seq) */
    stub[n++] = 0x57;                                                           /* push edi */
    stub[n++] = 0xE8; { DWORD rel = (DWORD)(DWORD_PTR)&ModeNote - (DWORD)(DWORD_PTR)(stub + n + 4); memcpy(stub + n, &rel, 4); n += 4; }
    stub[n++] = 0x83; stub[n++] = 0xC4; stub[n++] = 0x08;                        /* add esp,8 */
    stub[n++] = 0x85; stub[n++] = 0xC0;                                         /* test eax,eax */
    stub[n++] = 0x74; stub[n++] = 0x0B;                                         /* je .block (n=29) */
    stub[n++] = 0x89; stub[n++] = 0x44; stub[n++] = 0x24; stub[n++] = 0x04;      /* mov [esp+4],eax */
    stub[n++] = 0xB8; { DWORD t = 0x44F560; memcpy(stub + n, &t, 4); n += 4; }  /* mov eax,0x44F560 */
    stub[n++] = 0xFF; stub[n++] = 0xE0;                                         /* jmp eax */
    stub[n++] = 0x58;                                                           /* .block: pop eax (return addr) */
    stub[n++] = 0x83; stub[n++] = 0xC4; stub[n++] = 0x08;                        /* add esp,8 (drop seq + arg2) */
    stub[n++] = 0xFF; stub[n++] = 0xE0;                                         /* jmp eax -> 0x42F7BC */
    if (VirtualProtect((void*)0x42F7B7, 5, PAGE_EXECUTE_READWRITE, &oldp)) {
        unsigned char* c = (unsigned char*)0x42F7B7;
        c[0] = 0xE8;
        DWORD rel = (DWORD)(DWORD_PTR)stub - (0x42F7B7 + 5);
        memcpy(c + 1, &rel, 4);
        VirtualProtect((void*)0x42F7B7, 5, oldp, &oldp);
        FlushInstructionCache(GetCurrentProcess(), (void*)0x42F7B7, 5);
        LOG("mode: start-challenge hook installed, stub=%p", stub);
    }
    /* The old early intercept at 0x42F7A0 compared EBX (the record index = id-200) against 74, but
       the Advanced record is index 73, so it never intercepted Advanced.  It would however have
       misrouted the new ZGE record index 74 straight into the Advanced manager.  Leave 0x42F7A0
       untouched: all records, including Advanced and ZGE, go through the normal teardown +
       StartChallenge path above (the verified Advanced flow). */
}

/* chosen from the per-button draw loop: every tile uses the stock label font.
   The full PRE title is too wide for the stock two-line plaque in every available
   stock font (TINYBOLD, PICO129 and BRIANNETOD12 are all ~115px for the second line),
   and creating a scaled ImageFont copy for it made the game crash in nvd3dum as soon
   as seed packets were selected in the new-game seed chooser.  The tile label is
   therefore shortened (kPreTileName) while the actual mode title remains kPreName. */
extern "C" void SetLabelIdx(int idx) {
    (void)idx;
    g_bigLabelFont = *(void**)0x6A77F8;         /* read every call: the fonts are loaded after our DLL starts */
    g_smallLabelFont = g_bigLabelFont;
    g_labelFont = g_bigLabelFont;
}

static void PatchMoonGame2() {
    DWORD oldp;
    /* save filename builder 0x4568D0(out String*, seq): 2nd stack arg = seq; stub rewrites it via FixSaveSeq */
    unsigned char* ss = (unsigned char*)VirtualAlloc(NULL, 0x80, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (ss) {
        int k = 0;
        ss[k++] = 0x8B; ss[k++] = 0x44; ss[k++] = 0x24; ss[k++] = 0x08;                       /* mov eax,[esp+8] */
        ss[k++] = 0x51;                                                                      /* push ecx  (user/player index, must survive!) */
        ss[k++] = 0x52;                                                                      /* push edx */
        ss[k++] = 0x50;                                                                      /* push eax */
        ss[k++] = 0xE8; { DWORD rel = (DWORD)(DWORD_PTR)&FixSaveSeq - (DWORD)(DWORD_PTR)(ss + k + 4); memcpy(ss + k, &rel, 4); k += 4; }
        ss[k++] = 0x83; ss[k++] = 0xC4; ss[k++] = 0x04;                                      /* add esp,4 */
        ss[k++] = 0x5A;                                                                      /* pop edx */
        ss[k++] = 0x59;                                                                      /* pop ecx */
        ss[k++] = 0x89; ss[k++] = 0x44; ss[k++] = 0x24; ss[k++] = 0x08;                      /* mov [esp+8],eax */
        ss[k++] = 0x6A; ss[k++] = 0xFF;                                                      /* push -1 */
        ss[k++] = 0x68; { DWORD t = 0x646020; memcpy(ss + k, &t, 4); k += 4; }               /* push 0x646020 */
        ss[k++] = 0xE9; { DWORD rel = 0x4568D7 - (DWORD)(DWORD_PTR)(ss + k + 4); memcpy(ss + k, &rel, 4); k += 4; }
        if (VirtualProtect((void*)0x4568D0, 7, PAGE_EXECUTE_READWRITE, &oldp)) {
            unsigned char* c = (unsigned char*)0x4568D0;
            c[0] = 0xE9; DWORD rel = (DWORD)(DWORD_PTR)ss - (0x4568D0 + 5); memcpy(c + 1, &rel, 4);
            c[5] = 0x90; c[6] = 0x90;
            VirtualProtect((void*)0x4568D0, 7, oldp, &oldp);
            FlushInstructionCache(GetCurrentProcess(), (void*)0x4568D0, 7);
            LOG("mode: save-name hook installed, stub=%p", ss);
        }
    }
    /* board init: 0x40A635 was `call 0x40a160` (0x40a160 reads Board+0x554c to build the backdrop).
       Stub: eax=FixBgForMode(); if (eax) [esi+0x554c]=eax; call 0x40a160; jmp 0x40a63a */
    unsigned char* bs = (unsigned char*)VirtualAlloc(NULL, 0x80, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (bs) {
        int k = 0;
        bs[k++] = 0x56;                                                                      /* push esi (board) */
        bs[k++] = 0xE8; { DWORD rel = (DWORD)(DWORD_PTR)&FixBgForMode - (DWORD)(DWORD_PTR)(bs + k + 4); memcpy(bs + k, &rel, 4); k += 4; }
        bs[k++] = 0x83; bs[k++] = 0xC4; bs[k++] = 0x04;                                      /* add esp,4 */
        bs[k++] = 0x85; bs[k++] = 0xC0;
        bs[k++] = 0x74; bs[k++] = 0x06;                                                      /* jz +6 */
        bs[k++] = 0x89; bs[k++] = 0x86; bs[k++] = 0x4C; bs[k++] = 0x55; bs[k++] = 0x00; bs[k++] = 0x00;  /* mov [esi+0x554c],eax */
        bs[k++] = 0xE8; { DWORD rel = 0x40A160 - (DWORD)(DWORD_PTR)(bs + k + 4); memcpy(bs + k, &rel, 4); k += 4; }
        bs[k++] = 0xE9; { DWORD rel = 0x40A63A - (DWORD)(DWORD_PTR)(bs + k + 4); memcpy(bs + k, &rel, 4); k += 4; }
        if (VirtualProtect((void*)0x40A635, 5, PAGE_EXECUTE_READWRITE, &oldp)) {
            unsigned char* c = (unsigned char*)0x40A635;
            c[0] = 0xE9; DWORD rel = (DWORD)(DWORD_PTR)bs - (0x40A635 + 5); memcpy(c + 1, &rel, 4);
            VirtualProtect((void*)0x40A635, 5, oldp, &oldp);
            FlushInstructionCache(GetCurrentProcess(), (void*)0x40A635, 5);
            LOG("mode: board-init background hook installed, stub=%p", bs);
        }
    }
    /* Long-title support on the Limbo page: the per-button draw routine 0x42e920 loads the
       label font from 0x6a77f8 at 3 sites; redirect those loads to g_labelFont and hook the
       button loop call (0x42f4d7) so a per-record label font can be chosen.  SetLabelIdx
       currently always selects the stock BRIANNETOD12; scaling a font copy for the long
       PRE title proved unsafe (seed-chooser D3D crash), so the PRE card becomes a normal tile. */
    g_bigLabelFont = *(void**)0x6A77F8;
    g_smallLabelFont = g_bigLabelFont;
    g_labelFont = g_bigLabelFont;
    {
        unsigned char* sites[3] = { (unsigned char*)0x42EB90, (unsigned char*)0x42EC76, (unsigned char*)0x42ECD9 };
        for (int s = 0; s < 3; s++) {
            unsigned char* c = sites[s];
            if (c[0] == 0x8B && c[1] == 0x1D) {
                DWORD op;
                if (VirtualProtect(c + 2, 4, PAGE_EXECUTE_READWRITE, &op)) {
                    DWORD t = (DWORD)(DWORD_PTR)&g_labelFont;
                    memcpy(c + 2, &t, 4);
                    VirtualProtect(c + 2, 4, op, &op);
                    FlushInstructionCache(GetCurrentProcess(), c, 6);
                }
            } else {
                LOG("mode: label font site %p unexpected (%02x %02x)", c, c[0], c[1]);
            }
        }
        unsigned char* fs = (unsigned char*)VirtualAlloc(NULL, 0x80, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (fs) {
            int k = 0;
            fs[k++] = 0x8B; fs[k++] = 0x44; fs[k++] = 0x24; fs[k++] = 0x0C;                  /* mov eax,[esp+0xc] (index) */
            fs[k++] = 0x50;                                                                 /* push eax */
            fs[k++] = 0xE8; { DWORD rel = (DWORD)(DWORD_PTR)&SetLabelIdx - (DWORD)(DWORD_PTR)(fs + k + 4); memcpy(fs + k, &rel, 4); k += 4; }
            fs[k++] = 0x83; fs[k++] = 0xC4; fs[k++] = 0x04;                                 /* add esp,4 */
            fs[k++] = 0x8B; fs[k++] = 0x44; fs[k++] = 0x24; fs[k++] = 0x0C;                  /* mov eax,[esp+0xc] (arg3) */
            fs[k++] = 0x8B; fs[k++] = 0x4C; fs[k++] = 0x24; fs[k++] = 0x08;                  /* mov ecx,[esp+0x8] (arg2) */
            fs[k++] = 0x8B; fs[k++] = 0x54; fs[k++] = 0x24; fs[k++] = 0x04;                  /* mov edx,[esp+0x4] (arg1) */
            fs[k++] = 0x50;                                                                 /* push arg3 */
            fs[k++] = 0x51;                                                                 /* push arg2 */
            fs[k++] = 0x52;                                                                 /* push arg1 */
            fs[k++] = 0xE8; { DWORD rel = 0x42E920 - (DWORD)(DWORD_PTR)(fs + k + 4); memcpy(fs + k, &rel, 4); k += 4; }  /* call draw */
            fs[k++] = 0xC2; fs[k++] = 0x0C; fs[k++] = 0x00;                                 /* ret 0xC */
            if (VirtualProtect((void*)0x42F4D7, 5, PAGE_EXECUTE_READWRITE, &oldp)) {
                unsigned char* c = (unsigned char*)0x42F4D7;
                c[0] = 0xE8; DWORD rel = (DWORD)(DWORD_PTR)fs - (0x42F4D7 + 5); memcpy(c + 1, &rel, 4);
                VirtualProtect((void*)0x42F4D7, 5, oldp, &oldp);
                FlushInstructionCache(GetCurrentProcess(), (void*)0x42F4D7, 5);
                LOG("mode: label font hook installed, stub=%p", fs);
            }
        }
    }
    /* flags bookkeeping: increment site 0x42D207 and best-flag store 0x413344 derive the array index
       from app+0x7F8; map seq 15->71 (ME) / 12->72 (MGE) so ME/MGE flags live in their own entries
       instead of RE/NE. Also extend the flags-label seq range (0x42EEB5: 0x0e -> 0x47). */
    {
        unsigned char* f1 = (unsigned char*)VirtualAlloc(NULL, 0x80, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (f1) {
            int k = 0;
            f1[k++] = 0x51; f1[k++] = 0x52; f1[k++] = 0x51;                                  /* push ecx; push edx; push ecx (app) */
            f1[k++] = 0xE8; { DWORD rel = (DWORD)(DWORD_PTR)&FixFlagsSeq - (DWORD)(DWORD_PTR)(f1 + k + 4); memcpy(f1 + k, &rel, 4); k += 4; }
            f1[k++] = 0x83; f1[k++] = 0xC4; f1[k++] = 0x04;                                  /* add esp,4 */
            f1[k++] = 0x5A; f1[k++] = 0x59;                                                  /* pop edx; pop ecx */
            f1[k++] = 0xE9; { DWORD rel = 0x42D20D - (DWORD)(DWORD_PTR)(f1 + k + 4); memcpy(f1 + k, &rel, 4); k += 4; }
            if (VirtualProtect((void*)0x42D207, 6, PAGE_EXECUTE_READWRITE, &oldp)) {
                unsigned char* c = (unsigned char*)0x42D207;
                c[0] = 0xE9; DWORD rel = (DWORD)(DWORD_PTR)f1 - (0x42D207 + 5); memcpy(c + 1, &rel, 4);
                c[5] = 0x90;
                VirtualProtect((void*)0x42D207, 6, oldp, &oldp);
                FlushInstructionCache(GetCurrentProcess(), (void*)0x42D207, 6);
                LOG("mode: flags increment hook installed, stub=%p", f1);
            }
        }
        unsigned char* f2 = (unsigned char*)VirtualAlloc(NULL, 0x80, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (f2) {
            int k = 0;
            f2[k++] = 0x50;                                                                  /* push eax (computed flag count!) */
            f2[k++] = 0x52; f2[k++] = 0x52;                                                  /* push edx; push edx (app) */
            f2[k++] = 0xE8; { DWORD rel = (DWORD)(DWORD_PTR)&FixFlagsSeq - (DWORD)(DWORD_PTR)(f2 + k + 4); memcpy(f2 + k, &rel, 4); k += 4; }
            f2[k++] = 0x83; f2[k++] = 0xC4; f2[k++] = 0x04;                                  /* add esp,4 */
            f2[k++] = 0x89; f2[k++] = 0xC1;                                                  /* mov ecx,eax (seq) */
            f2[k++] = 0x5A;                                                                  /* pop edx */
            f2[k++] = 0x58;                                                                  /* pop eax (restore computed flag count) */
            f2[k++] = 0xE9; { DWORD rel = 0x41334A - (DWORD)(DWORD_PTR)(f2 + k + 4); memcpy(f2 + k, &rel, 4); k += 4; }
            if (VirtualProtect((void*)0x413344, 6, PAGE_EXECUTE_READWRITE, &oldp)) {
                unsigned char* c = (unsigned char*)0x413344;
                c[0] = 0xE9; DWORD rel = (DWORD)(DWORD_PTR)f2 - (0x413344 + 5); memcpy(c + 1, &rel, 4);
                c[5] = 0x90;
                VirtualProtect((void*)0x413344, 6, oldp, &oldp);
                FlushInstructionCache(GetCurrentProcess(), (void*)0x413344, 6);
                LOG("mode: flags store hook installed, stub=%p", f2);
            }
        }
        /* 0x454120(app, seq) returns "challenge completed/unlocked" and makes the tile draw the trophy
           instead of the flags label. Force false for seq 71 (ME) / 72 (MGE) / 73 (AQE) / 75 (ZGE) /
           76 (D6E) / 77 (N6E) / 78 (R6E) / 79 (M6E) / 80 (FLE) / 81 (PRE) / 82 (MG6E) so they look like
           the other Survival tiles (flags label). Entry bytes 8B 89 2C 08 00 00 are replaced by a jmp
           to a stub. False label is at offset 0x42 (66), so the eleven je rel8 values are
           0x3D/0x38/0x33/0x2E/0x29/0x24/0x1F/0x1A/0x15/0x10/0x0B. */
        unsigned char* f3 = (unsigned char*)VirtualAlloc(NULL, 0x80, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (f3) {
            int k = 0;
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 71;                   /* cmp eax,71 */
            f3[k++] = 0x74; f3[k++] = 0x3D;                                 /* je false */
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 72;                   /* cmp eax,72 */
            f3[k++] = 0x74; f3[k++] = 0x38;                                 /* je false */
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 73;                   /* cmp eax,73 */
            f3[k++] = 0x74; f3[k++] = 0x33;                                 /* je false */
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 75;                   /* cmp eax,75 */
            f3[k++] = 0x74; f3[k++] = 0x2E;                                 /* je false */
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 76;                   /* cmp eax,76 (D6E) */
            f3[k++] = 0x74; f3[k++] = 0x29;                                 /* je false */
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 77;                   /* cmp eax,77 (N6E) */
            f3[k++] = 0x74; f3[k++] = 0x24;                                 /* je false */
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 78;                   /* cmp eax,78 (R6E) */
            f3[k++] = 0x74; f3[k++] = 0x1F;                                 /* je false */
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 79;                   /* cmp eax,79 (M6E) */
            f3[k++] = 0x74; f3[k++] = 0x1A;                                 /* je false */
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 80;                   /* cmp eax,80 (FLE) */
            f3[k++] = 0x74; f3[k++] = 0x15;                                 /* je false */
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 81;                   /* cmp eax,81 (PRE) */
            f3[k++] = 0x74; f3[k++] = 0x10;                                 /* je false */
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 82;                   /* cmp eax,82 (MG6E) */
            f3[k++] = 0x74; f3[k++] = 0x0B;                                 /* je false */
            f3[k++] = 0x8B; f3[k++] = 0x89; f3[k++] = 0x2C; f3[k++] = 0x08; f3[k++] = 0x00; f3[k++] = 0x00;  /* mov ecx,[ecx+0x82c] */
            f3[k++] = 0xE9; { DWORD rel = 0x454126 - (DWORD)(DWORD_PTR)(f3 + k + 4); memcpy(f3 + k, &rel, 4); k += 4; }
            f3[k++] = 0x32; f3[k++] = 0xC0;                                 /* xor al,al */
            f3[k++] = 0xC3;                                                 /* ret */
            if (VirtualProtect((void*)0x454120, 6, PAGE_EXECUTE_READWRITE, &oldp)) {
                unsigned char* c = (unsigned char*)0x454120;
                c[0] = 0xE9; DWORD rel = (DWORD)(DWORD_PTR)f3 - (0x454120 + 5); memcpy(c + 1, &rel, 4);
                c[5] = 0x90;
                VirtualProtect((void*)0x454120, 6, oldp, &oldp);
                FlushInstructionCache(GetCurrentProcess(), (void*)0x454120, 6);
                LOG("mode: challenge-done check hook installed, stub=%p", f3);
            }
        }
        if (VirtualProtect((void*)0x42EEB5, 1, PAGE_EXECUTE_READWRITE, &oldp)) {
            unsigned char* c = (unsigned char*)0x42EEB5;
            LOG("mode: flags display range byte was %02x", c[0]);
            c[0] = 0x51;   /* after dec, allow custom seq up to 82 (MG6E) */
            VirtualProtect((void*)0x42EEB5, 1, oldp, &oldp);
            FlushInstructionCache(GetCurrentProcess(), (void*)0x42EEB5, 1);
            LOG("mode: flags display range extended");
        }
    }
}
/* ---- challenge table limit 72 -> 73 + AQE entry (Survival: Aqua (Endless)) ----
   Key facts (see skill notes): the definition table sits at 0x6A2BA0 (72*0x18) and other code compares
   loop pointers with the immediates 0x6A3260 / 0x6A3268. ChallengeScreen keeps the 72 button pointers
   inline at +0xA0 right before mApp (+0x1C0), object size 0x1E4, so the array is relocated to g_btnArr73
   (73 slots; a few extra slots are dummies for the 6-at-a-time visibility loop, which we extend by one
   group and which then reads 5 non-existent "records"). IMPORTANT: stubs must load the ADDRESS of
   g_btnArr73 with B8 imm32 (a previous attempt used A1 = load from memory -> edi=0 -> crash 0x42DFC6). */
static void* g_btnArr73[96];
static unsigned char g_dummyBtn[0x200 * 6];

static void MakeBtnBaseStub(DWORD site, int destReg, int add4)
{
    DWORD op;
    unsigned char* st = (unsigned char*)VirtualAlloc(NULL, 0x40, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!st) { LOG("limit74: alloc fail %08lx", site); return; }
    int k = 0;
    st[k++] = 0xB8; { DWORD a = (DWORD)(DWORD_PTR)&g_btnArr73; memcpy(st + k, &a, 4); k += 4; }  /* mov eax, imm32 */
    if (add4) { st[k++] = 0x83; st[k++] = 0xC0; st[k++] = 0x04; }                                 /* add eax,4 */
    st[k++] = 0x89; st[k++] = (unsigned char)(0xC0 + destReg);                                    /* mov dest,eax */
    st[k++] = 0xC3;
    if (VirtualProtect((void*)site, 6, PAGE_EXECUTE_READWRITE, &op)) {
        unsigned char* c = (unsigned char*)site;
        c[0] = 0xE8; DWORD rel = (DWORD)(DWORD_PTR)st - (site + 5); memcpy(c + 1, &rel, 4);
        c[5] = 0x90;
        VirtualProtect((void*)site, 6, op, &op);
        FlushInstructionCache(GetCurrentProcess(), (void*)site, 6);
    }
}

/* Records whose lock state must equal Pool Endless (PE, record index 12 / seq 13):
   - Survival endless records 10/11/12/13/14 (DE/NE/PE/FE/RE; page 0 row 2 after the mode-home
     layout), page-2 mini-games 35..49 (48 Squirrel under the Zen Garden cell; 49 Tree of Wisdom
     stays hidden under N6E), custom modes 70/71/72/73/74 (ME/AQE/MGE/ZGE/Advanced, all page 0
     row 3), D6E/N6E at 75/76 (now page 2 row 2 col 3/4), the separate R6E mode at 77
     (page 2 row 3 col 0), M6E at 78 (page 2 row 3 col 1), FLE at 79 (page 2 row 3 col 2),
     and PRE at 80 (page 2 row 3 col 3), MG6E at 81 (page 2 row 3 col 4);
   - Return record 12 makes the original 0x42E440 logic evaluate PE's native unlock rule
   (10 minus the number of completed non-endless Survival modes) for that tile. */
static __attribute__((noinline)) int MapUnlockIndex(int idx)
{
    if ((idx >= 35 && idx <= 49) || (idx >= 70 && idx <= 81) ||
        idx == 10 || idx == 11 || idx == 13 || idx == 14)
        return 12;
    return idx;
}

/* Rewrite only the page/row/col triple of an existing challenge-definition record. */
static void SetChallengeCell(int idx, int page, int row, int col)
{
    unsigned char* rec = (unsigned char*)0x6A2BA0 + (size_t)idx * 24;
    DWORD op;
    if (!VirtualProtect(rec, 24, PAGE_READWRITE, &op)) {
        LOG("layout: VirtualProtect challenge record %d failed", idx);
        return;
    }
    *(int*)(rec + 8) = page;
    *(int*)(rec + 12) = row;
    *(int*)(rec + 16) = col;
    VirtualProtect(rec, 24, op, &op);
}

/* 0x455ba0(page) counts completed challenges on a page and feeds both the Survival page's trophy
   counter and the unlock helper's "10 - completed non-endless survival" calculation.  Its generic
   loop also counts any non-excluded challenge with progress > 0, so the moved custom ME/AQE/MGE
   records (all have nonzero flag counts in this profile) would raise the page-0 count from 10 to
   13; the official endless helper would then return 10-13 (nonzero => locked) and the title would
   show 13/10.  For page-0 calls only, reproduce the stock Survival count from the 10 normal/hard
   slots (seq 1..10: 5 flags for normal, 10 for hard).  Other pages keep the original routine. */
static __attribute__((noinline)) int CountStockSurvivalTrophies(void* app)
{
    if (!app) return 0;
    unsigned char* p = *(unsigned char**)((char*)app + 0x82c);
    if (!p) return 0;
    int n = 0;
    for (int i = 0; i < 5; i++) if (*(int*)(p + 0x30 + i * 4) >= 5) n++;
    for (int i = 5; i < 10; i++) if (*(int*)(p + 0x30 + i * 4) >= 10) n++;
    return n;
}

static void PatchChallengeTrophyCount()
{
    DWORD op;
    static const unsigned char kOrig[16] = {
        0x55, 0x56, 0x57, 0x33, 0xC0, 0xBF, 0xA0, 0x2B, 0x6A, 0x00,
        0x8D, 0x9B, 0x00, 0x00, 0x00, 0x00
    };
    if (memcmp((void*)0x455BA0, kOrig, sizeof(kOrig)) != 0) {
        LOG("count: unexpected prologue at 0x455ba0, Survival trophy count not patched");
        return;
    }
    unsigned char* st = (unsigned char*)VirtualAlloc(NULL, 0x60, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!st) return;
    int k = 0;
    st[k++] = 0x83; st[k++] = 0x7C; st[k++] = 0x24; st[k++] = 0x04; st[k++] = 0x00; /* cmp dword [esp+4],0 (page) */
    int jPage = k; st[k++] = 0x75; st[k++] = 0;                                           /* jne orig */
    st[k++] = 0x53;                                                                       /* push ebx (app) */
    st[k++] = 0xB8; { DWORD f = (DWORD)(DWORD_PTR)&CountStockSurvivalTrophies; memcpy(st + k, &f, 4); k += 4; }
    st[k++] = 0xFF; st[k++] = 0xD0;                                                       /* call eax */
    st[k++] = 0x83; st[k++] = 0xC4; st[k++] = 0x04;                                       /* add esp,4 */
    st[k++] = 0xC2; st[k++] = 0x04; st[k++] = 0x00;                                       /* ret 4 */
    int orig = k;
    st[jPage + 1] = (unsigned char)(orig - (jPage + 2));
    st[k++] = 0x55; st[k++] = 0x56; st[k++] = 0x57; st[k++] = 0x33; st[k++] = 0xC0;
    st[k++] = 0xBF; { DWORD v = 0x6A2BA0; memcpy(st + k, &v, 4); k += 4; }
    st[k++] = 0xE9; { DWORD rel = 0x455BB0 - (DWORD)(DWORD_PTR)(st + k + 4); memcpy(st + k, &rel, 4); k += 4; }
    if (VirtualProtect((void*)0x455BA0, 16, PAGE_EXECUTE_READWRITE, &op)) {
        unsigned char* c = (unsigned char*)0x455BA0;
        c[0] = 0xE9;
        DWORD rel = (DWORD)(DWORD_PTR)st - (0x455BA0 + 5);
        memcpy(c + 1, &rel, 4);
        for (int i = 5; i < 16; i++) c[i] = 0x90;
        VirtualProtect((void*)0x455BA0, 16, op, &op);
        FlushInstructionCache(GetCurrentProcess(), (void*)0x455BA0, 16);
        LOG("count: page-0 calls use stock 10-mode Survival trophy count, stub=%p", st);
    }
}

/* gArtChallengeWallnut[6][9] (SeedType) lives at 0x6A3260 in the stock .data, immediately
   after the 72 stock challenge definitions.  Extending the definition table past 72 overwrites
   its first bytes, so keep a private relocated copy and redirect the three array-load sites.
   (Those three immediates were once mistaken for table-end pointers and set to 0x6A3290; that
   shifted the Art Challenge Wall-nut board.  Copy before record writes, then redirect them.) */
static int* g_artWallnutSeeds = NULL;
/* gArtChallengeSunFlower[6][9] also lives immediately after the definition table
   (0x6A3338).  MG6E's record 81 is written at that address, so relocate this
   second array too before overwriting its first 24 bytes. */
static int* g_artSunFlowerSeeds = NULL;

static void PatchChallengeLimit74()
{
    DWORD op;
    /* relocate gArtChallengeWallnut before we overwrite 0x6A3260.. with challenge records */
    if (!g_artWallnutSeeds) {
        int* seeds = (int*)VirtualAlloc(NULL, 0x200, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (seeds) {
            memcpy(seeds, (const void*)0x6A3260, 6 * 9 * sizeof(int));
            g_artWallnutSeeds = seeds;
        } else {
            LOG("limit75: alloc gArtChallengeWallnut copy failed");
        }
    }
    if (g_artWallnutSeeds) {
        struct ArtBaseSite { DWORD site; unsigned char op[3]; } bases[3] = {
            { 0x424A0A, { 0x8B, 0x04, 0x95 } },   /* mov eax,[edx*4+0x6A3260] */
            { 0x424CEE, { 0x8B, 0x3C, 0x85 } },   /* mov edi,[eax*4+0x6A3260] */
            { 0x424E46, { 0x8B, 0x2C, 0x95 } },   /* mov ebp,[edx*4+0x6A3260] */
        };
        int patched = 0;
        for (int i = 0; i < 3; i++) {
            unsigned char* p = (unsigned char*)(bases[i].site - 3);
            if (memcmp(p, bases[i].op, 3) != 0) {
                LOG("limit75: gArtChallengeWallnut base site %08lx unexpected opcode %02x %02x %02x",
                    bases[i].site, p[0], p[1], p[2]);
                continue;
            }
            if (VirtualProtect((void*)bases[i].site, 4, PAGE_EXECUTE_READWRITE, &op)) {
                DWORD v = (DWORD)(DWORD_PTR)g_artWallnutSeeds;
                memcpy((void*)bases[i].site, &v, 4);
                VirtualProtect((void*)bases[i].site, 4, op, &op);
                FlushInstructionCache(GetCurrentProcess(), (void*)bases[i].site, 4);
                patched++;
            }
        }
        LOG("limit75: gArtChallengeWallnut relocated to %p (%d/3 refs patched)", g_artWallnutSeeds, patched);
    }
    /* relocate gArtChallengeSunFlower before record 81 overwrites its first 24 bytes */
    if (!g_artSunFlowerSeeds) {
        int* seeds = (int*)VirtualAlloc(NULL, 0x200, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (seeds) {
            memcpy(seeds, (const void*)0x6A3338, 6 * 9 * sizeof(int));
            g_artSunFlowerSeeds = seeds;
        } else {
            LOG("limit82: alloc gArtChallengeSunFlower copy failed");
        }
    }
    if (g_artSunFlowerSeeds) {
        struct ArtBaseSite { DWORD site; unsigned char op[3]; } bases[3] = {
            { 0x424A1C, { 0x8B, 0x04, 0x8D } },   /* mov eax,[ecx*4+0x6A3338] */
            { 0x424CFF, { 0x8B, 0x3C, 0x85 } },   /* mov edi,[eax*4+0x6A3338] */
            { 0x424E57, { 0x8B, 0x2C, 0x85 } },   /* mov ebp,[eax*4+0x6A3338] */
        };
        int patched = 0;
        for (int i = 0; i < 3; i++) {
            unsigned char* p = (unsigned char*)(bases[i].site - 3);
            if (memcmp(p, bases[i].op, 3) != 0) {
                LOG("limit82: gArtChallengeSunFlower base site %08lx unexpected opcode %02x %02x %02x",
                    bases[i].site, p[0], p[1], p[2]);
                continue;
            }
            if (VirtualProtect((void*)bases[i].site, 4, PAGE_EXECUTE_READWRITE, &op)) {
                DWORD v = (DWORD)(DWORD_PTR)g_artSunFlowerSeeds;
                memcpy((void*)bases[i].site, &v, 4);
                VirtualProtect((void*)bases[i].site, 4, op, &op);
                FlushInstructionCache(GetCurrentProcess(), (void*)bases[i].site, 4);
                patched++;
            }
        }
        LOG("limit82: gArtChallengeSunFlower relocated to %p (%d/3 refs patched)", g_artSunFlowerSeeds, patched);
    }
    for (int i = 73; i < 96; i++) g_btnArr73[i] = g_dummyBtn;
    MakeBtnBaseStub(0x42DF73, 7, 0);   /* ctor fills:   lea 0xa0(%ebp),%edi */
    MakeBtnBaseStub(0x42E2E9, 6, 0);   /* dtor loop:    lea 0xa0(%ebx),%esi */
    MakeBtnBaseStub(0x42F65F, 7, 0);   /* draw loop 1:  lea 0xa0(%esi),%edi */
    MakeBtnBaseStub(0x42F6CF, 7, 0);   /* draw loop 2:  lea 0xa0(%esi),%edi */
    MakeBtnBaseStub(0x42F824, 2, 0);   /* update walk:  lea 0xa0(%ebp),%edx */
    MakeBtnBaseStub(0x42E724, 0, 4);   /* visible loop: lea 0xa4(%edx),%eax (= buttons[1]) */
    /* per-button lookup at 0x42E954: mov ebx,[edi+esi*4+0xa0] (7 bytes) -> call stub */
    {
        unsigned char* st = (unsigned char*)VirtualAlloc(NULL, 0x40, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (st) {
            int k = 0;
            st[k++] = 0x50;                                                                            /* push eax */
            st[k++] = 0xB8; { DWORD a = (DWORD)(DWORD_PTR)&g_btnArr73; memcpy(st + k, &a, 4); k += 4; }
            st[k++] = 0x8B; st[k++] = 0x1C; st[k++] = 0xB0;                                             /* mov ebx,[eax+esi*4] */
            st[k++] = 0x58;                                                                            /* pop eax */
            st[k++] = 0xC3;
            if (VirtualProtect((void*)0x42E954, 7, PAGE_EXECUTE_READWRITE, &op)) {
                unsigned char* c = (unsigned char*)0x42E954;
                c[0] = 0xE8; DWORD rel = (DWORD)(DWORD_PTR)st - (0x42E954 + 5); memcpy(c + 1, &rel, 4);
                c[5] = 0x90; c[6] = 0x90;
                VirtualProtect((void*)0x42E954, 7, op, &op);
                FlushInstructionCache(GetCurrentProcess(), (void*)0x42E954, 7);
                LOG("limit74: lookup stub=%p", st);
            }
        }
    }
    /* The five real challenge-definition table-end immediates.  (The old list also contained
       0x424A0A/0x424CEE/0x424E46, which are gArtChallengeWallnut array-base loads, not loop ends;
       those are redirected to the relocated copy above.) */
    {
        DWORD ends[5] = { 0x42E425, 0x42E541, 0x42E5D1, 0x42F963, 0x455C08 };
        for (int i = 0; i < 5; i++) {
            if (VirtualProtect((void*)ends[i], 4, PAGE_EXECUTE_READWRITE, &op)) {
                DWORD v = 0x6A3350; memcpy((void*)ends[i], &v, 4);   /* 82 records * 0x18 */
                VirtualProtect((void*)ends[i], 4, op, &op);
                FlushInstructionCache(GetCurrentProcess(), (void*)ends[i], 4);
            }
        }
        if (VirtualProtect((void*)0x42E066, 4, PAGE_EXECUTE_READWRITE, &op)) {   /* ctor loop end (starts at 0x6A2BA8) */
            DWORD v = 0x6A3358; memcpy((void*)0x42E066, &v, 4);
            VirtualProtect((void*)0x42E066, 4, op, &op);
            FlushInstructionCache(GetCurrentProcess(), (void*)0x42E066, 4);
        }
        if (VirtualProtect((void*)0x42E7C9, 4, PAGE_EXECUTE_READWRITE, &op)) {   /* 6-record visibility loop end: 14 groups */
            DWORD v = 0x6A33A0; memcpy((void*)0x42E7C9, &v, 4);   /* 14 groups cover records 0..83; extra buttons are dummies */
            VirtualProtect((void*)0x42E7C9, 4, op, &op);
            FlushInstructionCache(GetCurrentProcess(), (void*)0x42E7C9, 4);
        }
    }
    /* loop counts / bounds */
    {
        struct { DWORD a; unsigned char v; } bytes[] = {
            { 0x42E2F0, 0x52 },   /* dtor / loops: 82 records */
            { 0x42F666, 0x52 },
            { 0x42F6D6, 0x52 },
            { 0x42F4E1, 0x52 },   /* draw loop cmp ebx,79 -> 81 */
            { 0x42F79D, 0x51 },   /* ButtonPress id bound: id-200 <= 0x51 (allows 200..281) */
            { 0x42EEB5, 0x51 },   /* flags label seq range: after dec <= 0x51 (allows seq 82) */
        };
        for (int i = 0; i < 6; i++) {
            if (VirtualProtect((void*)bytes[i].a, 1, PAGE_EXECUTE_READWRITE, &op)) {
                unsigned char old = *(unsigned char*)bytes[i].a;
                *(unsigned char*)bytes[i].a = bytes[i].v;
                VirtualProtect((void*)bytes[i].a, 1, op, &op);
                LOG("limit74: byte %08lx %02x -> %02x", bytes[i].a, old, bytes[i].v);
            }
        }
    }
    /* 73rd definition record (index 72) at 0x6A3260: AQE now lives on the Survival page row 3
       (page 0, row 3, col 1).  Its old Limbo cell (page 2, row 2, col 4) is reused by N6E; the
       hidden Tree of Wisdom record (49) underneath stays covered by N6E. */
    {
        if (VirtualProtect((void*)0x6A3260, 24, PAGE_READWRITE, &op)) {
            int rec[5] = { 73, 10, 0, 3, 1 };          /* seq, unlock, page, row, col */
            memcpy((void*)0x6A3260, rec, 20);
            DWORD np = (DWORD)(DWORD_PTR)kAqeName;
            memcpy((void*)0x6A3274, &np, 4);
            VirtualProtect((void*)0x6A3260, 24, op, &op);
            LOG("limit74: AQE record written (seq=73 page=0 row=3 col=1 name=%s)", kAqeName);
        }
    }
    /* Squirrel (record 48) stays visible on its own record, on the Zen Garden cell
       (record 42, page 2 row 1 col 2).  Squirrel is later in the draw/button order than Zen
       Garden, so it overlays that cell; leave record 42 intact (Zen Garden is still reachable
       from the main menu). */
    {
        unsigned char* sq = (unsigned char*)0x6A2BA0 + 48 * 24;   /* record index 48 */
        if (VirtualProtect(sq, 24, PAGE_READWRITE, &op)) {
            *(int*)(sq + 8)  = 2;   /* page: Limbo */
            *(int*)(sq + 12) = 1;   /* row: Zen Garden row */
            *(int*)(sq + 16) = 2;   /* col: Zen Garden col */
            DWORD np = (DWORD)(DWORD_PTR)kSquirrelName;
            memcpy(sq + 20, &np, 4);
            VirtualProtect(sq, 24, op, &op);
            LOG("limit74: Squirrel record moved to page=2 row=1 col=2 (Zen Garden cell), name=%s", kSquirrelName);
        }
    }
    /* 74th definition record (index 73) at 0x6A3278: "Advanced..." stays at the bottom-right
       cell of the Survival page's compact 5x4 grid (page 0, row 3, col 4).  unlock (= thumbnail
       frame) = 10, same as PE seq13, so it reuses the "Survival: Endless" tile picture & font.
       Its StartChallenge is skipped by ModeNote returning 0 (see PatchMoonGame stub). */
    {
        if (VirtualProtect((void*)0x6A3278, 24, PAGE_READWRITE, &op)) {
            int rec[5] = { 74, 10, 0, 3, 4 };          /* seq, frame(unlock), page, row, col */
            memcpy((void*)0x6A3278, rec, 20);
            DWORD np = (DWORD)(DWORD_PTR)kAdvName;
            memcpy((void*)0x6A328C, &np, 4);
            VirtualProtect((void*)0x6A3278, 24, op, &op);
            LOG("limit74: Advanced record written (seq=74 page=0 row=3 col=4 name=%s)", kAdvName);
        }
    }
    /* 75th definition record (index 74) at 0x6A3290: ZGE now sits on the Survival page row 3
       (page 0, row 3, col 3).  seq=75 maps through ModeNote to Day Endless (11); Frame 10 reuses
       PE's "Survival: Endless" thumbnail, matching AQE/MGE. */
    {
        if (VirtualProtect((void*)0x6A3290, 24, PAGE_READWRITE, &op)) {
            int rec[5] = { 75, 10, 0, 3, 3 };          /* seq, frame(unlock), page, row, col */
            memcpy((void*)0x6A3290, rec, 20);
            DWORD np = (DWORD)(DWORD_PTR)kZgeName;
            memcpy((void*)0x6A32A4, &np, 4);
            VirtualProtect((void*)0x6A3290, 24, op, &op);
            LOG("limit75: ZGE record written (seq=75 page=0 row=3 col=3 name=%s)", kZgeName);
        }
    }
    /* 76th definition record (index 75) at 0x6A32A8: D6E moved to the Limbo(mini-games) page,
       page 2 row 2 col 3 (the old MGE cell).  seq=76 maps through ModeNote to base 13 + background
       10 (same D6E rules as 5077 manager).  Frame 10 reuses PE's "Survival: Endless" thumbnail.
       kD6eTileName adds a wrap-only space after the hyphen; the in-game title uses the exact
       kD6eName via the seq13 def record. */
    {
        if (VirtualProtect((void*)0x6A32A8, 24, PAGE_READWRITE, &op)) {
            int rec[5] = { 76, 10, 2, 2, 3 };          /* seq, frame(unlock), page, row, col */
            memcpy((void*)0x6A32A8, rec, 20);
            DWORD np = (DWORD)(DWORD_PTR)kD6eTileName;
            memcpy((void*)0x6A32BC, &np, 4);
            VirtualProtect((void*)0x6A32A8, 24, op, &op);
            LOG("limit77: D6E record written (seq=76 page=2 row=2 col=3 name=%s)", kD6eTileName);
        }
    }
    /* 77th definition record (index 76) at 0x6A32C0: N6E moved to the Limbo page, page 2 row 2
       col 4 (old AQE/Tree-of-Wisdom cell).  It is later in draw order than Tree of Wisdom record
       49, so Tree of Wisdom stays hidden.  seq=77 maps to base 13 + background 11. */
    {
        if (VirtualProtect((void*)0x6A32C0, 24, PAGE_READWRITE, &op)) {
            int rec[5] = { 77, 10, 2, 2, 4 };          /* seq, frame(unlock), page, row, col */
            memcpy((void*)0x6A32C0, rec, 20);
            DWORD np = (DWORD)(DWORD_PTR)kN6eTileName;
            memcpy((void*)0x6A32D4, &np, 4);
            VirtualProtect((void*)0x6A32C0, 24, op, &op);
            LOG("limit77: N6E record written (seq=77 page=2 row=2 col=4 name=%s)", kN6eTileName);
        }
    }
    /* 78th definition record (index 77) at 0x6A32D8: R6E is a separate new mode at the first cell
       of the Limbo Page's fourth row (page 2 row 3 col 0).  It reuses PE's frame 10 thumbnail and
       locks like Advanced (MapUnlockIndex 77 -> record 12).  seq=78 maps through ModeNote to the
       Roof Endless base (15), with R6E's background image and conditional six-row geometry; its
       save/flags mapping lives at seq 78 so RE's own record 14 stays completely untouched. */
    {
        if (VirtualProtect((void*)0x6A32D8, 24, PAGE_READWRITE, &op)) {
            int rec[5] = { 78, 10, 2, 3, 0 };          /* seq, frame(unlock), page, row, col */
            memcpy((void*)0x6A32D8, rec, 20);
            DWORD np = (DWORD)(DWORD_PTR)kR6eTileName;
            memcpy((void*)0x6A32EC, &np, 4);
            VirtualProtect((void*)0x6A32D8, 24, op, &op);
            LOG("limit78: R6E record written (seq=78 page=2 row=3 col=0 name=%s)", kR6eTileName);
        }
    }
    /* 79th definition record (index 78) at 0x6A32F0: M6E, immediately right of R6E at the
       Limbo Page's fourth row (page 2 row 3 col 1).  It has its own record/seq/mode/save and
       the same PE frame 10 + unlock mapping.  seq=79 maps through ModeNote to base 15 with
       background 5 (ME's night-roof wave/day-night rules); mode-8-only hooks add R6E's six-row
       grid and the M6E background image.  ME's record 70 / mode 1 remain completely untouched. */
    {
        if (VirtualProtect((void*)0x6A32F0, 24, PAGE_READWRITE, &op)) {
            int rec[5] = { 79, 10, 2, 3, 1 };          /* seq, frame(unlock), page, row, col */
            memcpy((void*)0x6A32F0, rec, 20);
            DWORD np = (DWORD)(DWORD_PTR)kM6eTileName;
            memcpy((void*)0x6A3304, &np, 4);
            VirtualProtect((void*)0x6A32F0, 24, op, &op);
            LOG("limit79: M6E record written (seq=79 page=2 row=3 col=1 name=%s)", kM6eTileName);
        }
    }
    /* 80th definition record (index 79) at 0x6A3308: FLE, immediately right of M6E at the
       Limbo Page's fourth row (page 2 row 3 col 2).  It uses frame 10 and the same unlock
       mapping as M6E/Advanced (MapUnlockIndex 79 -> record 12).  seq=80 maps through ModeNote
       to PE's base 13 with mode 9; FixFlagsSeq/FixSaveSeq send its flags/save to seq 80 so
       PE's own record 12 / seq 13 / game1_13.dat are never touched.  Mode 9 inherits PE's
       daytime Pool wave/enemy rules via base13+background2 and replaces only the Pool image
       and row types (rows 0..4 water, row 5 normal land). */
    {
        if (VirtualProtect((void*)0x6A3308, 24, PAGE_READWRITE, &op)) {
            int rec[5] = { 80, 10, 2, 3, 2 };          /* seq, frame(unlock), page, row, col */
            memcpy((void*)0x6A3308, rec, 20);
            DWORD np = (DWORD)(DWORD_PTR)kFleName;
            memcpy((void*)0x6A331C, &np, 4);
            VirtualProtect((void*)0x6A3308, 24, op, &op);
            LOG("limit80: FLE record written (seq=80 page=2 row=3 col=2 name=%s)", kFleName);
        }
    }
    /* 81st definition record (index 80) at 0x6A3320: PRE, immediately right of FLE at the
       Limbo Page's fourth row (page 2 row 3 col 3).  It uses frame 10 and the same PE
       unlock mapping as FLE (MapUnlockIndex 80 -> record 12).  seq=81 maps through ModeNote
       to PE's base 13 with mode 10; FixFlagsSeq/FixSaveSeq send its flags/save to seq 81
       so PE's own record 12 / seq 13 / game1_13.dat are never touched.  Mode 10 inherits PE's
       daytime Pool wave/enemy rules via base13+background2 and replaces the image, row types
       (rows 0,1,4,5 water; rows 2,3 normal land) and water-overlay placement. */
    {
        if (VirtualProtect((void*)0x6A3320, 24, PAGE_READWRITE, &op)) {
            int rec[5] = { 81, 10, 2, 3, 3 };          /* seq, frame(unlock), page, row, col */
            memcpy((void*)0x6A3320, rec, 20);
            DWORD np = (DWORD)(DWORD_PTR)kPreTileName;
            memcpy((void*)0x6A3334, &np, 4);
            VirtualProtect((void*)0x6A3320, 24, op, &op);
            LOG("limit81: PRE record written (seq=81 page=2 row=3 col=3 name=%s)", kPreTileName);
        }
    }
    /* 82nd definition record (index 81) at 0x6A3338: MG6E, immediately right of PRE at the
       Limbo Page's fourth row (page 2 row 3 col 4).  It has its own record/seq/mode/save and
       the same PE frame 10 + unlock mapping.  seq=82 maps through ModeNote to base 12 with
       background 6 (MGE's Mushroom Garden wave/day-night rules); mode-11-only hooks add the
       custom background image, all-six-row grass lawn and D6E/N6E six-row grid geometry.
       MGE's own base-12 record/title/mode2 path and PRE/PRE-like records remain untouched. */
    {
        if (VirtualProtect((void*)0x6A3338, 24, PAGE_READWRITE, &op)) {
            int rec[5] = { 82, 10, 2, 3, 4 };          /* seq, frame(unlock), page, row, col */
            memcpy((void*)0x6A3338, rec, 20);
            DWORD np = (DWORD)(DWORD_PTR)kMg6eTileName;
            memcpy((void*)0x6A334C, &np, 4);
            VirtualProtect((void*)0x6A3338, 24, op, &op);
            LOG("limit82: MG6E record written (seq=82 page=2 row=3 col=4 name=%s)", kMg6eTileName);
        }
    }
    /* Mode-home redistribution:
       - Page 0 (Survival) row 2: DE/NE/PE/FE/RE = records 10/11/12/13/14 (records 10,11,13,14
         come from the old Limbo Page; PE record 12 was already on page 0).
       - Page 0 row 3: ME(70), AQE(72), MGE(71), ZGE(74), Advanced(73).  AQE/ZGE/Advanced rows are
         written in their own blocks above; ME/MGE are repurposed stock records 70/71 and only
         need their page/row/col changed here.
       - D6E/N6E are already written to page 2 row 2 cols 3/4 above and take the old MGE/AQE cells.
       The record name pointers, save sequences and mode dispatch all stay with their record indices. */
    {
        static const struct { int idx, page, row, col; } cells[] = {
            { 10, 0, 2, 0 }, { 11, 0, 2, 1 }, { 12, 0, 2, 2 },
            { 13, 0, 2, 3 }, { 14, 0, 2, 4 },
            { 70, 0, 3, 0 }, { 71, 0, 3, 2 },
        };
        for (unsigned i = 0; i < sizeof(cells) / sizeof(cells[0]); i++)
            SetChallengeCell(cells[i].idx, cells[i].page, cells[i].row, cells[i].col);
        LOG("layout: page0 row2=DE/NE/PE/FE/RE, row3=ME/AQE/MGE/ZGE/Advanced; D6E/N6E page2 row2 col3/4");
    }
    /* The lock helper 0x42E440 takes the record index in EAX and returns the tile state (0 = unlocked,
       positive = "?" + padlock + remaining survival trophies to earn).  The stock helper does not
       know our extra records, and the Advanced... tile used to be forced to 0 here.  Now route the
       Advanced tile and every Limbo Page game through MapUnlockIndex(), which substitutes PE's
       record index 12 for them; the original helper prologue then evaluates PE's native condition
       (all 10 non-endless Survival modes completed).  Preserve ECX (ChallengeScreen this) and EDX
       around the C call, then run the original prologue at 0x42E440+8. */
    {
        unsigned char* st = (unsigned char*)VirtualAlloc(NULL, 0x40, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (st) {
            int k = 0;
            st[k++] = 0x51;                                                        /* push ecx (this) */
            st[k++] = 0x52;                                                        /* push edx */
            st[k++] = 0x50;                                                        /* push eax (record index arg) */
            st[k++] = 0xB8; { DWORD fn = (DWORD)(DWORD_PTR)&MapUnlockIndex; memcpy(st + k, &fn, 4); k += 4; } /* mov eax, fn */
            st[k++] = 0xFF; st[k++] = 0xD0;                                        /* call eax */
            st[k++] = 0x83; st[k++] = 0xC4; st[k++] = 0x04;                        /* add esp,4 */
            st[k++] = 0x5A;                                                        /* pop edx */
            st[k++] = 0x59;                                                        /* pop ecx */
            st[k++] = 0x51; st[k++] = 0x53; st[k++] = 0x55; st[k++] = 0x8B; st[k++] = 0xD9; st[k++] = 0x57;  /* orig 0x42E440+8 */
            st[k++] = 0xE9; { DWORD rel = 0x42E446 - (DWORD)(DWORD_PTR)(st + k + 4); memcpy(st + k, &rel, 4); k += 4; }
            if (VirtualProtect((void*)0x42E440, 6, PAGE_EXECUTE_READWRITE, &op)) {
                unsigned char* c = (unsigned char*)0x42E440;
                c[0] = 0xE9; DWORD rel = (DWORD)(DWORD_PTR)st - (0x42E440 + 5); memcpy(c + 1, &rel, 4);
                c[5] = 0x90;
                VirtualProtect((void*)0x42E440, 6, op, &op);
                FlushInstructionCache(GetCurrentProcess(), (void*)0x42E440, 6);
                LOG("limit74: locked-tile helper hooked: Advanced + Limbo Page records follow PE (12), stub=%p", st);
            }
        }
    }
    /* free-save: GetSavedGameName (0x4568D0) pushes the format "userdata\game%d_%d.dat" at 0x4568F8.
       Replace that push with a jump to a stub: while g_esFreeOn != 0 it pushes our path buffer
       (userdata\endless\<name>.dat) instead, so both save and load of the free-save challenge use it. */
    {
        unsigned char* f = (unsigned char*)VirtualAlloc(NULL, 0x80, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (f) {
            int k = 0;
            /* 6-x (Adventure): all board snapshots go under userdata\adv6x, never the
               normal Adventure file.  The metadata file stores map/cards/level. */
            f[k++] = 0x83; f[k++] = 0x3D; { DWORD a = (DWORD)(DWORD_PTR)&g_adv6xActive; memcpy(f + k, &a, 4); k += 4; } f[k++] = 0x00; /* cmp [g_adv6xActive],0 */
            int j6x = k; f[k++] = 0x74; f[k++] = 0x00;                               /* je no6x */
            f[k++] = 0x68; { DWORD s = (DWORD)(DWORD_PTR)g_adv6xSaveFmt; memcpy(f + k, &s, 4); k += 4; } /* push 6-x format */
            f[k++] = 0xE9; { DWORD rel = 0x4568FD - (DWORD)(DWORD_PTR)(f + k + 4); memcpy(f + k, &rel, 4); k += 4; }
            int no6x = k; f[j6x + 1] = (unsigned char)(no6x - (j6x + 2));
            f[k++] = 0x83; f[k++] = 0x3D; { DWORD a = (DWORD)(DWORD_PTR)&g_esFreeOn; memcpy(f + k, &a, 4); k += 4; } f[k++] = 0x00;  /* cmp dword [g_esFreeOn],0 */
            int jfree = k; f[k++] = 0x75; f[k++] = 0x00;                               /* jne free path */
            f[k++] = 0x68; { DWORD s = 0x667D58; memcpy(f + k, &s, 4); k += 4; }      /* push "userdata\game%d_%d.dat" */
            f[k++] = 0xE9; { DWORD rel = 0x4568FD - (DWORD)(DWORD_PTR)(f + k + 4); memcpy(f + k, &rel, 4); k += 4; }
            int freepath = k; f[jfree + 1] = (unsigned char)(freepath - (jfree + 2));
            f[k++] = 0x68; { DWORD s = (DWORD)(DWORD_PTR)g_esPath; memcpy(f + k, &s, 4); k += 4; }  /* push g_esPath */
            f[k++] = 0xE9; { DWORD rel = 0x4568FD - (DWORD)(DWORD_PTR)(f + k + 4); memcpy(f + k, &rel, 4); k += 4; }
            if (VirtualProtect((void*)0x4568F8, 5, PAGE_EXECUTE_READWRITE, &op)) {
                unsigned char* c = (unsigned char*)0x4568F8;
                c[0] = 0xE9; DWORD rel = (DWORD)(DWORD_PTR)f - (0x4568F8 + 5); memcpy(c + 1, &rel, 4);
                VirtualProtect((void*)0x4568F8, 5, op, &op);
                FlushInstructionCache(GetCurrentProcess(), (void*)0x4568F8, 5);
                LOG("freesave: GetSavedGameName format hook installed, stub=%p", f);
            }
        }
    }
    /* free-save record isolation: SurvivalSaveScore (0x413320) calls
       GetSurvivalFlagsCompleted at 0x413339 and then writes the direct PE record
       at mChallengeRecords[12].  Free saves all start on base seq13; redirect
       that single call through our switch so the record is not touched while
       userdata\endless is being played.  Direct PE (g_esFreeOn == 0) keeps the
       original call path. */
    {
        static const unsigned char kSig[5] = {0xE8, 0x22, 0xFF, 0xFF, 0xFF};
        if (!IsBadReadPtr((const void*)0x413339, 5) && memcmp((const void*)0x413339, kSig, sizeof(kSig)) == 0) {
            SbPatchCall(0x413339, (void*)&EsSurvivalFlagsSwitch);
            LOG("freesave: direct-PE record guard installed at SurvivalSaveScore/GetSurvivalFlagsCompleted, stub=%p", (void*)&EsSurvivalFlagsSwitch);
        } else {
            LOG("freesave: WARNING direct-PE record guard signature mismatch at 0x413339");
        }
    }
    /* DrawButton 0x42E920: once a challenge is locked (button->mDisabled) the original
       UI only draws IMAGE_LOCK when mChallengeRecords[index] == 0; completed records
       keep showing their trophy/flag overlays.  On the Limbo Page (definition page 2)
       all cards are now gated by the survival condition, so force the native lock
       draw for any disabled page-2 card, even when it already has a record.
       At 0x42EE69 the function does: test esi,esi (aRecord); jle lock_draw.  If the
       button is disabled and ChallengeDefinition.mPage (def+8) == 2, jump to the same
       lock_draw branch at 0x42F0C0 before the record icons.  EAX is free here (the
       original record path reloads it at 0x42EE71); ESI must stay untouched. */
    {
        static const unsigned char kSig[8] = {0x85,0xF6,0x0F,0x8E,0x4F,0x02,0x00,0x00};
        if (memcmp((void*)0x42EE69, kSig, 8) == 0) {
            unsigned char* st = (unsigned char*)VirtualAlloc(NULL, 0x40, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (st) {
                int k = 0;
                st[k++] = 0x8B; st[k++] = 0x44; st[k++] = 0x24; st[k++] = 0x18;   /* mov eax,[esp+18h] button */
                st[k++] = 0x80; st[k++] = 0x78; st[k++] = 0x56; st[k++] = 0x00;   /* cmp byte [eax+56h],0 */
                st[k++] = 0x74; st[k++] = 0x0A;                                    /* je check (stub+20) */
                st[k++] = 0x8B; st[k++] = 0x44; st[k++] = 0x24; st[k++] = 0x1C;   /* mov eax,[esp+1Ch] definition */
                st[k++] = 0x83; st[k++] = 0x78; st[k++] = 0x08; st[k++] = 0x02;   /* cmp dword [eax+8],2 (page 2) */
                st[k++] = 0x74; st[k++] = 0x09;                                    /* je lock (stub+29) */
                st[k++] = 0x85; st[k++] = 0xF6;                                    /* test esi,esi */
                st[k++] = 0x7E; st[k++] = 0x05;                                    /* jle lock (stub+29) */
                st[k++] = 0xE9; { DWORD rel = 0x42EE71 - (DWORD)(DWORD_PTR)(st + k + 4); memcpy(st + k, &rel, 4); k += 4; }
                st[k++] = 0xE9; { DWORD rel = 0x42F0C0 - (DWORD)(DWORD_PTR)(st + k + 4); memcpy(st + k, &rel, 4); k += 4; }
                if (VirtualProtect((void*)0x42EE69, 8, PAGE_EXECUTE_READWRITE, &op)) {
                    unsigned char* c = (unsigned char*)0x42EE69;
                    c[0] = 0xE9; DWORD rel = (DWORD)(DWORD_PTR)st - (0x42EE69 + 5); memcpy(c + 1, &rel, 4);
                    c[5] = 0x90; c[6] = 0x90; c[7] = 0x90;
                    VirtualProtect((void*)0x42EE69, 8, op, &op);
                    FlushInstructionCache(GetCurrentProcess(), (void*)0x42EE69, 8);
                    LOG("limit74: disabled Limbo Page cards draw native padlock, stub=%p", st);
                }
            }
        } else {
            LOG("limit74: padlock draw signature mismatch at 0x42EE69");
        }
    }
    LOG("limit82: challenge limit raised to 82 (AQE seq73 + Advanced seq74 + ZGE seq75 + D6E seq76 + N6E seq77 + R6E seq78 + M6E seq79 + FLE seq80 + PRE seq81 + MG6E seq82)");
}

/* ---- Survival page (page 0): compact 5x4 grid, same as the Limbo Page ----
   ChallengeScreen's constructor lays out pages 1/2/3 (including Limbo Page) with
       x = col * 0x9B + 0x26
       y = row * 0x77 + 0x5D
   but page 0 originally had a 3-row-only y formula (row*0x91+0x7D).  With that
   formula a fourth row would start at row 3 -> 0x230 (560) and run off the
   600px canvas; the compact 0x77/0x5D stride is what lets Limbo Page show four
   rows.  Page 0's x formula is already shared with all pages, so we only change
   its two y constants.  This makes page 0 use the identical 5x4 grid geometry
   as Limbo Page.  The current mode-home layout fills all 20 cells (first two rows
   unchanged, row 2 = DE/NE/PE/FE/RE, row 3 = ME/AQE/MGE/ZGE/Advanced); Advanced
   deliberately remains at the bottom-right cell (row 3, col 4). */
static void PatchSurvivalPageLayout()
{
    DWORD op;
    static const unsigned char kImulSig[6] = { 0x69, 0xC0, 0x91, 0x00, 0x00, 0x00 };
    static const unsigned char kAddSig[3]  = { 0x83, 0xC0, 0x7D };
    if (memcmp((void*)0x42DFEB, kImulSig, sizeof(kImulSig)) != 0 ||
        memcmp((void*)0x42DFFB, kAddSig, sizeof(kAddSig)) != 0) {
        LOG("layout: Survival page 5x4 signature mismatch at 0x42DFEB/0x42DFFB");
        return;
    }
    if (VirtualProtect((void*)0x42DFEB, 0x16, PAGE_EXECUTE_READWRITE, &op)) {
        DWORD v = 0x77;                         /* imul eax,eax,0x77 (row stride) */
        memcpy((void*)0x42DFED, &v, 4);
        *(unsigned char*)0x42DFFD = 0x5D;       /* add eax,0x5D (row base) */
        VirtualProtect((void*)0x42DFEB, 0x16, op, &op);
        FlushInstructionCache(GetCurrentProcess(), (void*)0x42DFEB, 0x16);
        LOG("layout: Survival page 5x4 compact grid installed (y=row*0x77+0x5D)");
    } else {
        LOG("layout: Survival page 5x4 VirtualProtect failed");
    }
}

/* ---------- 5077 D6E/N6E (background enum A/B) support ---------- */
enum { BG6_REG_EAX = 0, BG6_REG_ECX = 1, BG6_REG_ESI = 2, BG6_REG_EDX = 3 };
struct Bg6Cmp { DWORD imm; DWORD target; };

static unsigned char* Bg6Cave(int size) {
    unsigned char* p = (unsigned char*)VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!p) LOG("bg6: VirtualAlloc(%d) failed", size);
    return p;
}
static void Bg6B(unsigned char* p, int* n, unsigned char v) { p[(*n)++] = v; }
static void Bg6D(unsigned char* p, int* n, DWORD v) { memcpy(p + *n, &v, 4); *n += 4; }
static void Bg6Call(unsigned char* p, int* n, DWORD t) {
    p[(*n)++] = 0xE8;
    DWORD rel = t - (DWORD)(DWORD_PTR)(p + *n + 4);
    Bg6D(p, n, rel);
}
static void Bg6Jmp(unsigned char* p, int* n, DWORD t) {
    p[(*n)++] = 0xE9;
    DWORD rel = t - (DWORD)(DWORD_PTR)(p + *n + 4);
    Bg6D(p, n, rel);
}
static void Bg6Jcc(unsigned char* p, int* n, unsigned char cc, DWORD t) {
    Bg6B(p, n, 0x0F); Bg6B(p, n, cc);
    DWORD rel = t - (DWORD)(DWORD_PTR)(p + *n + 4);
    Bg6D(p, n, rel);
}
static int Bg6JccLabel(unsigned char* p, int* n, unsigned char cc) {
    Bg6B(p, n, 0x0F); Bg6B(p, n, cc);
    int pos = *n;
    Bg6D(p, n, 0);
    return pos;
}
static int Bg6JmpLabel(unsigned char* p, int* n) {
    Bg6B(p, n, 0xE9);
    int pos = *n;
    Bg6D(p, n, 0);
    return pos;
}
static void Bg6PatchLabel(unsigned char* p, int pos, DWORD target) {
    DWORD rel = target - (DWORD)(DWORD_PTR)(p + pos + 4);
    memcpy(p + pos, &rel, 4);
}
static void Bg6CmpReg(unsigned char* p, int* n, int reg, DWORD imm) {
    if (reg == BG6_REG_EAX) { Bg6B(p, n, 0x3D); Bg6D(p, n, imm); }
    else if (reg == BG6_REG_ECX) { Bg6B(p, n, 0x81); Bg6B(p, n, 0xF9); Bg6D(p, n, imm); }
    else if (reg == BG6_REG_ESI) { Bg6B(p, n, 0x81); Bg6B(p, n, 0xFE); Bg6D(p, n, imm); }
    else if (reg == BG6_REG_EDX) { Bg6B(p, n, 0x81); Bg6B(p, n, 0xFA); Bg6D(p, n, imm); }
}
static void Bg6CmpMemImm(unsigned char* p, int* n, int base, DWORD disp, DWORD imm) {
    Bg6B(p, n, 0x81);
    Bg6B(p, n, base == BG6_REG_EDX ? 0xBA : 0xBE);
    Bg6D(p, n, disp);
    Bg6D(p, n, imm);
}
static void Bg6CmpEspImm(unsigned char* p, int* n, DWORD imm) {
    Bg6B(p, n, 0x81); Bg6B(p, n, 0x3C); Bg6B(p, n, 0x24); Bg6D(p, n, imm);
}
static void Bg6CmpAbsImm(unsigned char* p, int* n, DWORD addr, DWORD imm) {
    Bg6B(p, n, 0x81); Bg6B(p, n, 0x3D); Bg6D(p, n, addr); Bg6D(p, n, imm);
}
static void Bg6CmpEsi554cEbp(unsigned char* p, int* n) {
    static const unsigned char b[] = { 0x39, 0xAE, 0x4C, 0x55, 0x00, 0x00 };
    memcpy(p + *n, b, sizeof(b)); *n += (int)sizeof(b);
}
static void Bg6MovEaxAbs(unsigned char* p, int* n, DWORD addr) { Bg6B(p, n, 0xA1); Bg6D(p, n, addr); }
static void Bg6MovAbsEax(unsigned char* p, int* n, DWORD addr) { Bg6B(p, n, 0xA3); Bg6D(p, n, addr); }
static void Bg6MovMemEsiEax(unsigned char* p, int* n, DWORD disp) { Bg6B(p, n, 0x89); Bg6B(p, n, 0x86); Bg6D(p, n, disp); }
static void Bg6MovMemEsiEbp(unsigned char* p, int* n, DWORD disp) { Bg6B(p, n, 0x89); Bg6B(p, n, 0xAE); Bg6D(p, n, disp); }
static void Bg6MovMemEsiImm32(unsigned char* p, int* n, DWORD disp, DWORD imm) {
    Bg6B(p, n, 0xC7); Bg6B(p, n, 0x86); Bg6D(p, n, disp); Bg6D(p, n, imm);
}
static void Bg6PushImm(unsigned char* p, int* n, DWORD v) { Bg6B(p, n, 0x68); Bg6D(p, n, v); }
static void Bg6LeaEcxEbp(unsigned char* p, int* n, unsigned char disp) { Bg6B(p, n, 0x8D); Bg6B(p, n, 0x4D); Bg6B(p, n, disp); }
static void Bg6LeaEaxEbp(unsigned char* p, int* n, unsigned char disp) { Bg6B(p, n, 0x8D); Bg6B(p, n, 0x45); Bg6B(p, n, disp); }
static void Bg6LeaEsiEbp(unsigned char* p, int* n, unsigned char disp) { Bg6B(p, n, 0x8D); Bg6B(p, n, 0x75); Bg6B(p, n, disp); }

static void Bg6InstallCmp(DWORD site, int len, int reg, const Bg6Cmp* cmps, int count, DWORD falseTarget) {
    unsigned char* p = Bg6Cave(0x100);
    if (!p) return;
    int n = 0;
    for (int i = 0; i < count; i++) {
        Bg6CmpReg(p, &n, reg, cmps[i].imm);
        Bg6Jcc(p, &n, 0x84, cmps[i].target);
    }
    Bg6Jmp(p, &n, falseTarget);
    FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
    SbPatchJmp(site, p, len);
}
/* The two grid-coordinate functions (PixelToGridY / GridToPixelY) normally treat
   backgrounds 2/10/11 as six-row.  MG6E (mode 11) keeps background 6, so add a
   reg==6 && g_moonMode==11 condition for those two sites only.  Every other
   background check keeps its original, non-six-row meaning for MGE/mode2 and
   stock backgrounds. */
static void Bg6InstallCmpMode11Bg6(DWORD site, int len, int reg, const Bg6Cmp* cmps,
                                   int count, DWORD falseTarget, DWORD trueTarget) {
    unsigned char* p = Bg6Cave(0x100);
    if (!p) return;
    int n = 0;
    for (int i = 0; i < count; i++) {
        Bg6CmpReg(p, &n, reg, cmps[i].imm);
        Bg6Jcc(p, &n, 0x84, cmps[i].target);
    }
    Bg6CmpReg(p, &n, reg, 6);
    Bg6Jcc(p, &n, 0x85, falseTarget);
    Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 11);
    Bg6Jcc(p, &n, 0x84, trueTarget);
    Bg6Jmp(p, &n, falseTarget);
    FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
    SbPatchJmp(site, p, len);
}
static void Bg6InstallBackgroundInit(void) {
    unsigned char* p = Bg6Cave(0x100);
    if (!p) return;
    int n = 0;
    Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_esCreateBgActive, 0);
    int posF1 = Bg6JccLabel(p, &n, 0x84);
    Bg6CmpReg(p, &n, BG6_REG_EAX, 0x0D);
    int posF2 = Bg6JccLabel(p, &n, 0x85);
    Bg6MovEaxAbs(p, &n, (DWORD)(DWORD_PTR)&g_esBgChoice);
    Bg6MovMemEsiEax(p, &n, 0x554C);
    Bg6Jmp(p, &n, 0x40A635);
    int lab = n;
    Bg6B(p, &n, 0x0F); Bg6B(p, &n, 0xB6); Bg6B(p, &n, 0x80); Bg6D(p, &n, 0x40AAC0);
    Bg6Jmp(p, &n, 0x40A57D);
    Bg6PatchLabel(p, posF1, (DWORD)(DWORD_PTR)(p + lab));
    Bg6PatchLabel(p, posF2, (DWORD)(DWORD_PTR)(p + lab));
    FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
    SbPatchJmp(0x40A576, p, 7);
}
static void Bg6InstallBackgroundLine(void) {
    unsigned char* p = Bg6Cave(0x100);
    if (!p) return;
    int n = 0;
    Bg6CmpReg(p, &n, BG6_REG_EAX, 9); Bg6Jcc(p, &n, 0x84, 0x40A6C4);
    Bg6CmpReg(p, &n, BG6_REG_EAX, 0x0A); int posA = Bg6JccLabel(p, &n, 0x84);
    Bg6CmpReg(p, &n, BG6_REG_EAX, 0x0B); int posB = Bg6JccLabel(p, &n, 0x84);
    /* Do not short-circuit background 8 to 0x40a667: that target expects
       ECX to have been set to 2 (PLANTROW_POOL) at 0x40a654 first.  Let 8
       fall through to 0x40a650, exactly as the original code did.  Jumping
       directly left the water row types as stale register garbage. */
    Bg6CmpReg(p, &n, BG6_REG_EAX, 6); Bg6Jcc(p, &n, 0x84, 0x40A69E);
    Bg6Jmp(p, &n, 0x40A650);
    int lab = n;
    for (int off = 0x5D8; off <= 0x5EC; off += 4) Bg6MovMemEsiEbp(p, &n, (DWORD)off);
    Bg6Jmp(p, &n, 0x40A73A);
    Bg6PatchLabel(p, posA, (DWORD)(DWORD_PTR)(p + lab));
    Bg6PatchLabel(p, posB, (DWORD)(DWORD_PTR)(p + lab));
    FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
    SbPatchJmp(0x40A64B, p, 5);
}
static void Bg6InstallMoreBackground(void) {
    unsigned char* p = Bg6Cave(0x80);
    if (!p) return;
    int n = 0;
    Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x3D); Bg6D(p, &n, 0x6A7AF0);      /* mov edi,[0x6a7af0] */
    Bg6Jcc(p, &n, 0x8E, 0x4162D4);                                      /* flags from cmp eax,9 */
    Bg6B(p, &n, 0x83); Bg6B(p, &n, 0xE8); Bg6B(p, &n, 0x0A);          /* sub eax,0xa */
    Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x1C); Bg6B(p, &n, 0x85); Bg6D(p, &n, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[0]);
    Bg6Jmp(p, &n, 0x416323);
    FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
    SbPatchJmp(0x4162CC, p, 5);
}
static void Bg6EmitOneImageLoad(unsigned char* p, int* n, DWORD nameAddr, DWORD storeAddr) {
    Bg6PushImm(p, n, nameAddr);
    Bg6LeaEcxEbp(p, n, 0x84);
    Bg6Call(p, n, 0x404450);
    Bg6LeaEaxEbp(p, n, 0x84);
    Bg6B(p, n, 0xC7); Bg6B(p, n, 0x45); Bg6B(p, n, 0xFC); Bg6D(p, n, 0x150);
    Bg6B(p, n, 0x8B); Bg6B(p, n, 0x17);
    Bg6B(p, n, 0x8B); Bg6B(p, n, 0x52); Bg6B(p, n, 0x40);
    Bg6B(p, n, 0x50);
    Bg6LeaEcxEbp(p, n, 0xD8);
    Bg6B(p, n, 0x51);
    Bg6B(p, n, 0x8B); Bg6B(p, n, 0xCF);
    Bg6B(p, n, 0xFF); Bg6B(p, n, 0xD2);
    Bg6B(p, n, 0x8B); Bg6B(p, n, 0xC8);
    Bg6Call(p, n, 0x59A980);
    Bg6LeaEsiEbp(p, n, 0xD8);
    Bg6MovAbsEax(p, n, storeAddr);
    Bg6Call(p, n, 0x59A8C0);
}
static void Bg6InstallImportImages(void) {
    unsigned char* p = Bg6Cave(0x800);
    if (!p) return;
    int n = 0;
    Bg6Call(p, &n, 0x404420);
    Bg6EmitOneImageLoad(p, &n, (DWORD)(DWORD_PTR)g_sbBgName7, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[0]);
    Bg6LeaEcxEbp(p, &n, 0x84);
    Bg6Call(p, &n, 0x404420);
    Bg6EmitOneImageLoad(p, &n, (DWORD)(DWORD_PTR)g_sbBgName8, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[1]);
    Bg6LeaEcxEbp(p, &n, 0x84);
    Bg6Call(p, &n, 0x404420);
    Bg6EmitOneImageLoad(p, &n, (DWORD)(DWORD_PTR)g_r6eBgName, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[2]);
    Bg6LeaEcxEbp(p, &n, 0x84);
    Bg6Call(p, &n, 0x404420);
    Bg6EmitOneImageLoad(p, &n, (DWORD)(DWORD_PTR)g_m6eBgName, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[3]);
    Bg6LeaEcxEbp(p, &n, 0x84);
    Bg6Call(p, &n, 0x404420);
    Bg6EmitOneImageLoad(p, &n, (DWORD)(DWORD_PTR)g_fleBgName, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[4]);
    Bg6LeaEcxEbp(p, &n, 0x84);
    Bg6Call(p, &n, 0x404420);
    Bg6EmitOneImageLoad(p, &n, (DWORD)(DWORD_PTR)g_preBgName, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[5]);
    Bg6LeaEcxEbp(p, &n, 0x84);
    Bg6Call(p, &n, 0x404420);
    Bg6EmitOneImageLoad(p, &n, (DWORD)(DWORD_PTR)g_mg6eBgName, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[6]);
    Bg6LeaEcxEbp(p, &n, 0x84);
    Bg6Call(p, &n, 0x404420);
    Bg6Jmp(p, &n, 0x47D968);
    FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
    SbPatchJmp(0x47D963, p, 5);
}
static void Bg6InstallD6EGraves(void) {
    unsigned char* p = Bg6Cave(0x100);
    if (!p) return;
    int n = 0;
    Bg6CmpMemImm(p, &n, BG6_REG_EDX, 0x554C, 0x0B);
    int posB = Bg6JccLabel(p, &n, 0x84);
    Bg6CmpMemImm(p, &n, BG6_REG_EDX, 0x554C, 1);
    Bg6Jmp(p, &n, 0x41C0A9);
    int lab = n;
    Bg6CmpEspImm(p, &n, 0x416631);
    Bg6Jcc(p, &n, 0x84, 0x41C0C0);
    Bg6Jmp(p, &n, 0x41C0C3);
    Bg6PatchLabel(p, posB, (DWORD)(DWORD_PTR)(p + lab));
    FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
    SbPatchJmp(0x41C0A2, p, 7);
}
static void Bg6InstallInitGrave(void) {
    unsigned char* p = Bg6Cave(0x80);
    if (!p) return;
    int n = 0;
    Bg6CmpMemImm(p, &n, BG6_REG_ESI, 0x554C, 0x0B);
    Bg6Jcc(p, &n, 0x84, 0x40A8AA);
    Bg6CmpEsi554cEbp(p, &n);
    Bg6Jmp(p, &n, 0x40A8A4);
    FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
    SbPatchJmp(0x40A89E, p, 6);
}
static void Bg6InstallHugeWaveGrave(void) {
    unsigned char* p = Bg6Cave(0x80);
    if (!p) return;
    int n = 0;
    Bg6CmpMemImm(p, &n, BG6_REG_EDX, 0x554C, 0x0B);
    Bg6Jcc(p, &n, 0x84, 0x42694C);
    Bg6CmpMemImm(p, &n, BG6_REG_EDX, 0x554C, 1);
    Bg6Jmp(p, &n, 0x42694A);
    FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
    SbPatchJmp(0x426943, p, 7);
}
static void PatchSixRowBackgrounds(void) {
    static int installed = 0;
    if (installed) return;
    installed = 1;
    Bg6InstallImportImages();
    Bg6InstallBackgroundInit();
    Bg6InstallBackgroundLine();
    Bg6InstallMoreBackground();
    Bg6InstallD6EGraves();
    Bg6InstallInitGrave();
    Bg6InstallHugeWaveGrave();
    static const Bg6Cmp cRow1[] = { {2,0x41C600}, {10,0x41C600}, {11,0x41C600} };
    Bg6InstallCmpMode11Bg6(0x41C5F6, 5, BG6_REG_ESI, cRow1, 3, 0x41C5FB, 0x41C600);
    static const Bg6Cmp cRow2[] = { {2,0x41C7C7}, {10,0x41C7C7}, {11,0x41C7C7} };
    Bg6InstallCmpMode11Bg6(0x41C7BD, 5, BG6_REG_EAX, cRow2, 3, 0x41C7C2, 0x41C7C7);
    static const Bg6Cmp cSee[] = { {2,0x439449}, {10,0x439449}, {11,0x439449} };
    Bg6InstallCmp(0x439424, 5, BG6_REG_EAX, cSee, 3, 0x439429);
    static const Bg6Cmp cDeath[] = { {2,0x417D30}, {10,0x417D30}, {11,0x417D4C} };
    Bg6InstallCmp(0x417D2B, 5, BG6_REG_ECX, cDeath, 3, 0x417D47);
    static const Bg6Cmp cDeath2[] = { {2,0x417CBD}, {10,0x417CBD}, {11,0x417CD9} };
    Bg6InstallCmp(0x417CB8, 5, BG6_REG_ECX, cDeath2, 3, 0x417CD4);
    static const Bg6Cmp cNight1[] = { {1,0x41C032}, {11,0x41C032} };
    Bg6InstallCmp(0x41C016, 5, BG6_REG_EAX, cNight1, 2, 0x41C01B);
    static const Bg6Cmp cNight2[] = { {1,0x41CCB9}, {11,0x41CCB9} };
    Bg6InstallCmp(0x41CC9B, 5, BG6_REG_EAX, cNight2, 2, 0x41CCA0);
    static const Bg6Cmp cNight3[] = { {3,0x413BF1}, {11,0x413BF1} };
    Bg6InstallCmp(0x413A81, 9, BG6_REG_EAX, cNight3, 2, 0x413A8A);
    static const Bg6Cmp cNight4[] = { {1,0x45DEAD}, {3,0x45DEAD}, {11,0x45DEAD} };
    Bg6InstallCmp(0x45DE90, 5, BG6_REG_EAX, cNight4, 3, 0x45DE95);
    static const Bg6Cmp cNight5[] = { {1,0x41CCDD}, {11,0x41CCDD} };
    Bg6InstallCmp(0x41CCC4, 5, BG6_REG_EAX, cNight5, 2, 0x41CCC9);
    static const Bg6Cmp cResource[] = { {10,0x40A32B}, {11,0x40A383}, {5,0x40A3FA} };
    Bg6InstallCmp(0x40A3F5, 5, BG6_REG_EAX, cResource, 3, 0x40A423);
    static const Bg6Cmp cEnter[] = { {2,0x53489C}, {10,0x53489C}, {11,0x53489C} };
    Bg6InstallCmp(0x5347D7, 9, BG6_REG_EAX, cEnter, 3, 0x5347E0);
    static const Bg6Cmp cEnter2[] = { {2,0x5348F2}, {10,0x5348F2}, {11,0x5348F2} };
    Bg6InstallCmp(0x5348E8, 5, BG6_REG_EAX, cEnter2, 3, 0x5348ED);
    static const Bg6Cmp cClip[] = { {2,0x53408E}, {10,0x53408E}, {11,0x53408E} };
    Bg6InstallCmp(0x53406E, 5, BG6_REG_EAX, cClip, 3, 0x534073);
    LOG("bg6: 5077 D6E/N6E background hooks installed (Background_Init 0x40A576, ImportImages 0x47D963)");
}

/* ---------- R6E: separate Roof-6Rows mode ----------
   R6E v0.3 makes the stock Roof backgrounds 4/5 six rows and globally replaces their artwork.
   LeafVZ must keep RE (background 4) and ME (background 5) intact, so this is a new mode
   (record 77 / seq 78, background 4) and the three R6E engine changes are applied only when
   g_moonMode == 7:
     - row slot 6 is NORMAL instead of DIRT (0x40A6BC),
     - Board::GridToPixelY roof pitch 0x55 -> 0x45 (0x41C780),
     - Board::PixelToGridY roof offsets and clamp 4 -> 5 (0x41C5AB).
   The R6E background image is loaded as a third extra image and substituted only for
   Board::DrawBackdrop()'s background-4 case; IMAGE_BACKGROUND5 itself stays stock.

   The current R6E background is the user-supplied 1400x600 image (PNG) with the full
   lower roof eave.  Its brick rows are lower than the previous 1915x821 image: the top row
   starts below the seed bank, so the stock early y<80 guard in PixelToGridY can remain untouched.

   Second grid pass (from the user's video): aligning GridToPixelY to the per-cell brick tops
   put the flower-pot sprites on row boundaries and the sixth row outside the roof.  The R6E
   roof grid is now a regular 9x6 grid with one constant row pitch (71 px) and the roof slope
   carried by the measured per-column eave-top offsets.  The sixth row is the anchor: its cells
   start at g_r6eEaveTops and are 71 px tall.  Every higher row is one 71 px pitch above it, so
   all six rows are inside the roof and every row/column is spaced regularly.  Columns stay at
   their fixed 80 px positions; the eave-top profile supplies the roof slope.

   GridToPixelY returns the *plant anchor* y, not the visible hit-cell top.  The live Flower Pot
   sprite's visual center is about 67 px below its mY, so the anchor is rowCellTop - 31; that
   makes the pot body center sit at rowCellTop + 35.5, the center of its new uniform cell.
   PixelToGridY deliberately uses independent hit-row boundaries at rowCellTop (71 px bands),
   not the visual anchor table.  Thus the mouse preview, planting/point-selection, shovel
   hit-test and the visible uniform pot grid all refer to the same roof cells.  The old measured
   per-cell top table remains in the handoff/archive only for comparison. */
/* Third-pass alignment fix: the eave measurements at columns 3 and 4 were 8px
   and 6px lower than the straight line through columns 1, 2, 5 and 6.  In the
   live R6E board this made those two columns' pot rows sag below the otherwise
   straight roof line (most visible at the top row).  Raise those two whole
   columns by 8/6px so the top-row pot centres lie on the same line; the row
   pitch and all other columns are unchanged. */
static const int g_r6eEaveTops[9] = { 534, 514, 498, 480, 460, 444, 442, 441, 442 };
static const int kR6eRowPitch = 71;
static const int kR6eVisualShift = 31;
static const int g_r6eRowAnchorY[9][6] = {
    /* col 1 */ { 148, 219, 290, 361, 432, 503 },
    /* col 2 */ { 128, 199, 270, 341, 412, 483 },
    /* col 3 */ { 112, 183, 254, 325, 396, 467 },
    /* col 4 */ {  94, 165, 236, 307, 378, 449 },
    /* col 5 */ {  74, 145, 216, 287, 358, 429 },
    /* col 6 */ {  58, 129, 200, 271, 342, 413 },
    /* col 7 */ {  56, 127, 198, 269, 340, 411 },
    /* col 8 */ {  55, 126, 197, 268, 339, 410 },
    /* col 9 */ {  56, 127, 198, 269, 340, 411 }
};
/* Row hit-test for the uniform R6E roof grid.  Mouse/planting/shovel calls use the row-cell
   tops (eaveTop - (5-row)*71), one pitch apart, independent of the visual anchor above.
   Returns -1 above the first row, otherwise 0..5 (row 5 extends to the eave/bottom like stock).

   Projectile motion code calls the same PixelToGridY from its own address range (directly for
   Starfruit and through PixelToGridYKeepOnBoard for Starfruit/Cattail row updates).  Those
   ship y coordinates relative to the shifted entity anchor (eaveTop - (5-row)*71 - 31), so
   their row bands must use the shifted anchor; otherwise a projectile spawned above the
   visual cell would be assigned to the previous row and Starfruit/Cattail would damage the
   wrong lane.  KeepOnBoard's first internal call (return address 0x41C668) is given the lane
   mapping too.  Cob-cannon target selection calls KeepOnBoard from Plant code at 0x467415;
   its first test uses the lane mapping but its final tail call (return address in Plant code)
   uses the centred roof-cell mapping, so the target row still matches the mouse cursor. */
extern "C" int __attribute__((force_align_arg_pointer)) R6ERowFromY(int theGridX, int theY, unsigned int theCallerReturn)
{
    if (theGridX < 0 || theGridX > 8) return -1;
    const bool aLaneBands = (theCallerReturn == 0x41C668u) ||
                            (theCallerReturn >= 0x46D000u && theCallerReturn < 0x46E000u);
    const int aTop0 = g_r6eEaveTops[theGridX] - 5 * kR6eRowPitch - (aLaneBands ? kR6eVisualShift : 0);
    if (theY < aTop0) return -1;
    int aRow = (theY - aTop0) / kR6eRowPitch;
    if (aRow > 5) aRow = 5;
    return aRow;
}
/* R6E / M6E / MG6E mower visual lift.  The original roof mower is drawn 8 px lower relative to
   the plant rows in R6E than in stock RE: GetPosYBasedOnRow() adds stock column-8
   - column-0 delta 100, while the R6E table's col-8/col-0 delta is 92.  M6E reuses the
   same six-row grid, so it receives the same draw-only correction while mode 8 is active
   on background 5.  MG6E uses the MGE background 6 with the six-row grid, and its mowers
   sit visibly low relative to the supplied artwork/grid, so mode 11 / background 6 gets the
   same 8 px draw-only lift.  Mode-1 ME, MGE (mode 2), and every stock path keep their
   original draw.  Board::Draw calls LawnMower::Draw once at 0x41708F with the Graphics
   pointer in ECX and the LawnMower pointer in EDX (the binary uses EDX as the mower "this").
   This hook receives the same two registers, gives the untouched original Draw a temporary
   LawnMower copy with mPosY lowered by 8 px, and does not modify the live mower.
   Thus mPosY, mRow, the 50x80 attack rect and every mower gameplay check remain
   exactly as before; only its shadow/sprite presentation moves up. */
static const float kR6eMowerVisualLift = 8.0f;
typedef void (__fastcall *R6eLawnMowerDrawFn)(void* theGraphics, void* theMower);
static R6eLawnMowerDrawFn g_r6eLawnMowerDrawOrig = (R6eLawnMowerDrawFn)0x458A80;
static void __fastcall R6eLawnMowerDrawVisual(void* theGraphics, void* theMower)
{
    if (theMower) {
        int aMode = g_moonMode;
        if (aMode == 7 || aMode == 8 || aMode == 11) {
            void* aBoard = *(void**)((char*)theMower + 4);
            if (aBoard) {
                int aBg = *(int*)((char*)aBoard + 0x554C);
                if ((aMode == 7 && aBg == 4) || (aMode == 8 && aBg == 5) ||
                    (aMode == 11 && aBg == 6)) {
                    unsigned char aCopy[0x44];
                    memcpy(aCopy, theMower, sizeof(aCopy));
                    *(float*)(aCopy + 0x0C) -= kR6eMowerVisualLift;
                    g_r6eLawnMowerDrawOrig(theGraphics, aCopy);
                    return;
                }
            }
        }
    }
    g_r6eLawnMowerDrawOrig(theGraphics, theMower);
}
static void PatchR6E()
{
    /* 1. Six-row row type: stock writes EDX (=0 DIRT) to row 5 at 0x40A6BC.
          Modes 7 (R6E, bg4), 8 (M6E, bg5) and 11 (MG6E, bg6) write EBP (=1 NORMAL); ME (mode 1),
          MGE (mode 2) and every other mode keep the stock bytes. */
    {
        static const unsigned char kSig[6] = { 0x89, 0x96, 0xEC, 0x05, 0x00, 0x00 };
        if (memcmp((void*)0x40A6BC, kSig, sizeof(kSig)) == 0) {
            unsigned char* p = Bg6Cave(0x90);
            if (p) {
                int n = 0;
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 7);
                int jSeven = Bg6JccLabel(p, &n, 0x84);                 /* mode 7 -> normal */
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 8);
                int jEight = Bg6JccLabel(p, &n, 0x84);                 /* mode 8 -> normal */
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 11);
                int jStock = Bg6JccLabel(p, &n, 0x85);                 /* other modes -> stock */
                int normal = n;
                Bg6PatchLabel(p, jSeven, (DWORD)(DWORD_PTR)(p + normal));
                Bg6PatchLabel(p, jEight, (DWORD)(DWORD_PTR)(p + normal));
                Bg6MovMemEsiEbp(p, &n, 0x5EC);
                Bg6Jmp(p, &n, 0x40A6C2);
                int stock = n;
                Bg6B(p, &n, 0x89); Bg6B(p, &n, 0x96); Bg6D(p, &n, 0x5EC);
                Bg6Jmp(p, &n, 0x40A6C2);
                Bg6PatchLabel(p, jStock, (DWORD)(DWORD_PTR)(p + stock));
                SbPatchJmp(0x40A6BC, p, 6);
                LOG("r6e: row-5 NORMAL patch installed (modes 7/8/11), stub=%p", p);
            }
        } else {
            LOG("r6e: row-init signature mismatch at 0x40a6bc");
        }
    }
    /* 2. Board::DrawBackdrop background-4 image selection (case code at 0x4162FB).
          Stock loads IMAGE_BACKGROUND5 from [0x6A7724]; mode 7 loads the third extra image
          (IMAGE_R6E_BACKGROUND) instead. Other modes keep IMAGE_BACKGROUND5 untouched. */
    {
        static const unsigned char kSig[6] = { 0x8B, 0x1D, 0x24, 0x77, 0x6A, 0x00 };
        if (memcmp((void*)0x4162FB, kSig, sizeof(kSig)) == 0) {
            unsigned char* p = Bg6Cave(0x80);
            if (p) {
                int n = 0;
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 7);
                int jMode = Bg6JccLabel(p, &n, 0x85);
                Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x1D);
                Bg6D(p, &n, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[2]);   /* mov ebx,[g_sbBgExtraImages+8] */
                Bg6B(p, &n, 0x85); Bg6B(p, &n, 0xDB);                  /* test ebx,ebx */
                int jNull = Bg6JccLabel(p, &n, 0x84);
                Bg6Jmp(p, &n, 0x416323);
                int stock = n;
                Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x1D); Bg6D(p, &n, 0x6A7724);
                Bg6Jmp(p, &n, 0x416323);
                Bg6PatchLabel(p, jMode, (DWORD)(DWORD_PTR)(p + stock));
                Bg6PatchLabel(p, jNull, (DWORD)(DWORD_PTR)(p + stock));
                SbPatchJmp(0x4162FB, p, 6);
                LOG("r6e: background-4 R6E image selection installed (mode 7 only), stub=%p", p);
            }
        } else {
            LOG("r6e: DrawBackdrop background-4 signature mismatch at 0x4162fb");
        }
    }
    /* 2b. Board::DrawBackdrop background-5 image selection (ME's night-roof case at 0x416303).
           Stock loads IMAGE_BACKGROUND6BOSS from [0x6A7680]; only mode 8 (M6E) replaces it with
           the fourth extra image (IMAGE_M6E_BACKGROUND).  ME (mode 1) and all other background-5
           users keep the stock image untouched. */
    {
        static const unsigned char kSig[8] = { 0x8B, 0x1D, 0x80, 0x76, 0x6A, 0x00, 0xEB, 0x18 };
        if (memcmp((void*)0x416303, kSig, sizeof(kSig)) == 0) {
            unsigned char* p = Bg6Cave(0x80);
            if (p) {
                int n = 0;
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 8);
                int jMode = Bg6JccLabel(p, &n, 0x85);
                Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x1D);
                Bg6D(p, &n, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[3]);   /* mov ebx,[g_sbBgExtraImages+12] */
                Bg6B(p, &n, 0x85); Bg6B(p, &n, 0xDB);                  /* test ebx,ebx */
                int jNull = Bg6JccLabel(p, &n, 0x84);
                Bg6Jmp(p, &n, 0x416323);
                int stock = n;
                Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x1D); Bg6D(p, &n, 0x6A7680);
                Bg6Jmp(p, &n, 0x416323);
                Bg6PatchLabel(p, jMode, (DWORD)(DWORD_PTR)(p + stock));
                Bg6PatchLabel(p, jNull, (DWORD)(DWORD_PTR)(p + stock));
                SbPatchJmp(0x416303, p, 6);
                LOG("r6e: background-5 M6E image selection installed (mode 8 only), stub=%p", p);
            }
        } else {
            LOG("r6e: DrawBackdrop background-5 signature mismatch at 0x416303");
        }
    }
    /* 3. Board::GridToPixelY (0x41C780) roof case.  Replaces the stock cmp/je/cmp/jne dispatch
          with a mode-7/background-4 (R6E) or mode-8/background-5 (M6E) branch that returns the
          uniform-row visual anchor table; stock dispatch is reproduced verbatim for every other
          mode, including the untouched ME (mode 1, background 5) path. */
    {
        static const unsigned char kSig[10] = {
            0x83, 0xF8, 0x04, 0x74, 0x05, 0x83, 0xF8, 0x05, 0x75, 0x33
        };
        if (memcmp((void*)0x41C780, kSig, sizeof(kSig)) == 0) {
            unsigned char* p = Bg6Cave(0x180);
            if (p) {
                int n = 0;
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 7);
                int jNot7 = Bg6JccLabel(p, &n, 0x85);
                Bg6CmpReg(p, &n, BG6_REG_EAX, 4);
                int jUseFrom7 = Bg6JccLabel(p, &n, 0x84);
                int check8 = n;
                Bg6PatchLabel(p, jNot7, (DWORD)(DWORD_PTR)(p + check8));
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 8);
                int jStock1 = Bg6JccLabel(p, &n, 0x85);
                Bg6CmpReg(p, &n, BG6_REG_EAX, 5);
                int jStock2 = Bg6JccLabel(p, &n, 0x85);
                int useTable = n;
                Bg6PatchLabel(p, jUseFrom7, (DWORD)(DWORD_PTR)(p + useTable));
                /* y = g_r6eRowAnchorY[gridX][gridY]; EAX currently holds the background id,
                   EDI=gridX, ESI=gridY.  EAX is free after the guards. */
                Bg6B(p, &n, 0x6B); Bg6B(p, &n, 0xC7); Bg6B(p, &n, 0x06);   /* imul eax,edi,6 */
                Bg6B(p, &n, 0x01); Bg6B(p, &n, 0xF0);                   /* add eax,esi */
                Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x04); Bg6B(p, &n, 0x85);   /* mov eax,[eax*4+table] */
                Bg6D(p, &n, (DWORD)(DWORD_PTR)&g_r6eRowAnchorY[0][0]);
                Bg6Jmp(p, &n, 0x41C7D6);                              /* common high-ground/epilogue */
                int stock = n;
                Bg6CmpReg(p, &n, BG6_REG_EAX, 4);
                Bg6Jcc(p, &n, 0x84, 0x41C78A);
                Bg6CmpReg(p, &n, BG6_REG_EAX, 5);
                Bg6Jcc(p, &n, 0x85, 0x41C7BD);
                Bg6Jmp(p, &n, 0x41C78A);
                Bg6PatchLabel(p, jStock1, (DWORD)(DWORD_PTR)(p + stock));
                Bg6PatchLabel(p, jStock2, (DWORD)(DWORD_PTR)(p + stock));
                SbPatchJmp(0x41C780, p, 10);
                LOG("r6e: GridToPixelY uniform roof-grid visual anchors installed (modes 7/8, bg 4/5), stub=%p", p);
            }
        } else {
            LOG("r6e: GridToPixelY signature mismatch at 0x41c780");
        }
    }
    /* 4. Board::PixelToGridY (0x41C5AB) roof case.  Same mode-7/background-4 (R6E) and
          mode-8/background-5 (M6E) gates; uses uniform 71 px hit-row bands (cell tops
          eaveTop-(5-row)*71) independent of the visual anchor table.  ME (mode 1, background 5)
          and every other mode keep the stock dispatch untouched.  The top hit-row starts at
          y=86..179, so the stock y<80 guard can stay untouched.  The original caller return
          address is passed so projectile row updates, which ship coordinates relative to the
          shifted entity anchor, use the lane bands instead. */
    {
        static const unsigned char kSig[10] = {
            0x83, 0xFE, 0x04, 0x74, 0x05, 0x83, 0xFE, 0x05, 0x75, 0x41
        };
        if (memcmp((void*)0x41C5AB, kSig, sizeof(kSig)) == 0) {
            unsigned char* p = Bg6Cave(0x180);
            if (p) {
                int n = 0;
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 7);
                int jNot7 = Bg6JccLabel(p, &n, 0x85);
                Bg6CmpReg(p, &n, BG6_REG_ESI, 4);
                int jUseFrom7 = Bg6JccLabel(p, &n, 0x84);
                int check8 = n;
                Bg6PatchLabel(p, jNot7, (DWORD)(DWORD_PTR)(p + check8));
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 8);
                int jStock1 = Bg6JccLabel(p, &n, 0x85);
                Bg6CmpReg(p, &n, BG6_REG_ESI, 5);
                int jStock2 = Bg6JccLabel(p, &n, 0x85);
                int useTable = n;
                Bg6PatchLabel(p, jUseFrom7, (DWORD)(DWORD_PTR)(p + useTable));
                /* Find the uniform hit row containing theY.  EAX=gridX, EDI=theY,
                   ESI=background.  At this point the function prologue has pushed EDI and ESI,
                   so [esp+8] is the return address of the caller.  Pass it to the helper so
                   projectile motion code can use the shifted entity-lane row bands. */
                Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x4C); Bg6B(p, &n, 0x24); Bg6B(p, &n, 0x08); /* mov ecx,[esp+8] */
                Bg6B(p, &n, 0x51);                                     /* push ecx (caller return) */
                Bg6B(p, &n, 0x57);                                     /* push edi (theY) */
                Bg6B(p, &n, 0x50);                                     /* push eax (gridX) */
                Bg6Call(p, &n, (DWORD)(DWORD_PTR)&R6ERowFromY);
                Bg6B(p, &n, 0x83); Bg6B(p, &n, 0xC4); Bg6B(p, &n, 0x0C); /* add esp,12 */
                Bg6B(p, &n, 0x5F);                                     /* pop edi */
                Bg6B(p, &n, 0x5E);                                     /* pop esi */
                Bg6B(p, &n, 0xC3);                                     /* ret */
                int stock = n;
                Bg6CmpReg(p, &n, BG6_REG_ESI, 4);
                Bg6Jcc(p, &n, 0x84, 0x41C5B5);
                Bg6CmpReg(p, &n, BG6_REG_ESI, 5);
                Bg6Jcc(p, &n, 0x85, 0x41C5F6);
                Bg6Jmp(p, &n, 0x41C5B5);
                Bg6PatchLabel(p, jStock1, (DWORD)(DWORD_PTR)(p + stock));
                Bg6PatchLabel(p, jStock2, (DWORD)(DWORD_PTR)(p + stock));
                SbPatchJmp(0x41C5AB, p, 10);
                LOG("r6e: PixelToGridY uniform roof-row hit-test + projectile lane bands installed (modes 7/8, bg 4/5), stub=%p", p);
            }
        } else {
            LOG("r6e: PixelToGridY signature mismatch at 0x41c5ab");
        }
    }
    /* 5. Mower visual lift (draw only).  Board::Draw's single LawnMower::Draw call is
          redirected through a __fastcall bridge; R6E (mode7/bg4), M6E (mode8/bg5) and
          MG6E (mode11/bg6) receive a temporary copy of the mower with mPosY 8 px higher.
          The live mower object (and hence mRow, attack rect and trigger logic) is never
          changed.  Every other mode (including ME and MGE) calls original Draw with the
          untouched pointer. */
    {
        static const unsigned char kSig[5] = { 0xE8, 0xEC, 0x19, 0x04, 0x00 };
        if (memcmp((void*)0x41708F, kSig, sizeof(kSig)) == 0) {
            SbPatchCall(0x41708F, (void*)&R6eLawnMowerDrawVisual);
            LOG("r6e: mower draw visual lift installed (modes 7/8/11, bg 4/5/6, %.0f px; mower logic untouched)", kR6eMowerVisualLift);
        } else {
            LOG("r6e: LawnMower draw call signature mismatch at 0x41708f");
        }
    }
    LOG("r6e: modes 7/8 use the uniform roof grid (pitch 71, eave-anchored, 31px visual anchor): RE/ME keep background 4/5 stock behavior");
}

/* ---------- FLE (record 79 / seq 80 / mode 9) and PRE (record 80 / seq 81 / mode 10) ----------
   FLE and PRE deliberately reuse PE's exact gameplay data path: base seq13 plus the stock
   Pool background id 2 (stage/day/night/wave data) and only redirect the image and
   row types while their mode is active.  This keeps the enemy pool and day/night rules
   identical to PE (the original Day Pool Endless) without touching mode 0 / seq13:
     - FLE rows 0..4 = PLANTROW_POOL (2), row 5 = PLANTROW_NORMAL (1); PRE rows 0,1,4,5
       = PLANTROW_POOL and rows 2,3 = PLANTROW_NORMAL, set after stock pool row init
       at 0x40A68B.
     - DrawBackdrop background-2 (image moved at 0x4162EB) uses the fifth extra image
       IMAGE_FLE_BACKGROUND for mode 9 and the sixth IMAGE_PRE_BACKGROUND for mode 10.
     - the stock Pool water surface effect (PoolEffectDraw at 0x469DE0, called from
       DrawBackdrop at 0x416585 for backgrounds 2/3) is drawn for FLE (mode 9) as one
       vertically stretched copy of the stock mesh: the temporary IMAGE_POOL height is
       405 so its 15x5 grid covers the FLE image's single large pool (y=108..513), the
       caustic y constants are scaled by 405/159, the clip is expanded for the local
       vertex-size check, and mTransY is shifted -171.  All modified values are restored
       immediately.  PRE (mode 10) keeps the exact stock effect but calls it twice with
       graphics mTransY shifted over its two water bands, so both pools get PE-like
       waves/caustics.
   All hooks fall back to the original stock bytes for every other mode. */
static void __stdcall FlePoolEffectDrawDetour(void* self, void* g, int night);
typedef void (__stdcall *PoolEffectDrawFn)(void*, void*, int);
static PoolEffectDrawFn g_flePoolEffectOrig = (PoolEffectDrawFn)0x469DE0;

/* The stock PoolEffectDraw is built for a two-lane stock pool: its base/shading mesh is
   y=279 + iy*(IMAGE_POOL->GetHeight()/5), while the caustic layer uses y=288 + iy*30.
   For FLE's single five-row pool we temporarily enlarge IMAGE_POOL's height metadata
   from 159 to 405, scale the caustic y constants by 405/159, widen the Graphics clip so
   the local-coordinate vertex culling accepts the taller mesh, shift mTransY by -171 so
   the mesh covers screen y=108..513, and restore every modified value immediately after
   the draw.  The image pixels and the stock two-lane PE/PRE paths are untouched. */
static bool FlePoolEffectDrawStretched(void* self, void* g, int night)
{
    void* poolImage = *(void**)0x6a71b0;
    if (IsBadReadPtr(poolImage, 0x30) || IsBadReadPtr((void*)0x679318, 8) ||
        IsBadReadPtr((void*)0x679838, 8)) {
        return false;
    }
    int savedHeight = *(int*)((char*)poolImage + 0x28);
    double savedStep = *(double*)0x679318;
    double savedBase = *(double*)0x679838;
    if (savedHeight < 150 || savedHeight > 170 ||
        savedStep < 29.0 || savedStep > 31.0 ||
        savedBase < 287.0 || savedBase > 289.0) {
        return false;
    }
    static const int kFleWaterHeight = 405;
    const double stretch = (double)kFleWaterHeight / (double)savedHeight;
    const double newStep = savedStep * stretch;
    const double newBase = 279.0 + (savedBase - 279.0) * stretch;
    float* transY = (float*)((char*)g + 0x0c);
    int* clip = (int*)((char*)g + 0x20);   /* Rect: x, y, width, height */
    int savedClip[4];
    memcpy(savedClip, clip, sizeof(savedClip));
    float savedTrans = *transY;
    DWORD oldProtect = 0;
    if (!VirtualProtect((void*)0x679000, 0x1000, PAGE_READWRITE, &oldProtect)) {
        return false;
    }
    static bool s_logged = false;
    if (!s_logged) {
        LOG("flood: FLE water stretch active: imageH=%d->%d shift=-171 causticStep/Base %.3f/%.3f->%.3f/%.3f clip=%d,%d,%d,%d",
            savedHeight, kFleWaterHeight, savedStep, savedBase, newStep, newBase,
            savedClip[0], savedClip[1], savedClip[2], savedClip[3]);
        s_logged = true;
    }
    *(double*)0x679318 = newStep;
    *(double*)0x679838 = newBase;
    *(int*)((char*)poolImage + 0x28) = kFleWaterHeight;
    clip[1] = 0;
    clip[3] = 700;
    *transY = savedTrans - 171.0f;
    g_flePoolEffectOrig(self, g, night);
    *transY = savedTrans;
    memcpy(clip, savedClip, sizeof(savedClip));
    *(int*)((char*)poolImage + 0x28) = savedHeight;
    *(double*)0x679318 = savedStep;
    *(double*)0x679838 = savedBase;
    VirtualProtect((void*)0x679000, 0x1000, oldProtect, &oldProtect);
    return true;
}

static void __stdcall FlePoolEffectDrawDetour(void* self, void* g, int night)
{
    if (g_moonMode == 9) {
        if (FlePoolEffectDrawStretched(self, g, night)) return;
        /* Fallback if the known IMAGE_POOL/caustic constants are not found (keeps FLE
           usable on a mismatched executable): three vertically tiled stock meshes. */
        static const float kFleWaterShifts[3] = { 75.0f, -30.0f, -171.0f };
        float* transY = (float*)((char*)g + 0x0c);
        float saved = *transY;
        for (int i = 0; i < 3; ++i) {
            *transY = saved + kFleWaterShifts[i];
            g_flePoolEffectOrig(self, g, night);
        }
        *transY = saved;
        return;
    }
    if (g_moonMode == 10) {
        /* PRE: draw the exact PE water surface/caustic effect twice, vertically
           shifted over the two water bands.  Graphics keeps its translation at
           +0x0c (mTransX is +0x08; mClipRect is +0x20); the stock function uses
           mTransY in its DrawTrianglesTex calls.  The stock function itself is
           not modified, so PE mode 0 still calls it once at the original place. */
        float* transY = (float*)((char*)g + 0x0c);
        float saved = *transY;
        *transY = saved - 163.0f;
        g_flePoolEffectOrig(self, g, night);
        *transY = saved + 160.0f;
        g_flePoolEffectOrig(self, g, night);
        *transY = saved;
        return;
    }
    g_flePoolEffectOrig(self, g, night);
}
static void PatchFlood()
{
    /* 1. Background-2 image selection (stock Pool image at 0x6A71C0).  Mode 9
          (FLE) uses the FLE image; mode 10 (PRE) uses the PRE image; every
          other mode, including PE mode 0, keeps the stock Pool image. */
    {
        static const unsigned char kSig[6] = { 0x8B, 0x1D, 0xC0, 0x71, 0x6A, 0x00 };
        if (memcmp((void*)0x4162EB, kSig, sizeof(kSig)) == 0) {
            unsigned char* p = Bg6Cave(0xB0);
            if (p) {
                int n = 0;
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 9);
                int jNine = Bg6JccLabel(p, &n, 0x84);
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 10);
                int jTen = Bg6JccLabel(p, &n, 0x84);
                int jDefault = Bg6JmpLabel(p, &n);

                int code9 = n;
                Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x1D);
                Bg6D(p, &n, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[4]);
                Bg6B(p, &n, 0x85); Bg6B(p, &n, 0xDB);   /* test ebx,ebx */
                int jNineNull = Bg6JccLabel(p, &n, 0x84);
                int jNineMerge = Bg6JmpLabel(p, &n);

                int code10 = n;
                Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x1D);
                Bg6D(p, &n, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[5]);
                Bg6B(p, &n, 0x85); Bg6B(p, &n, 0xDB);
                int jTenNull = Bg6JccLabel(p, &n, 0x84);
                int jTenMerge = Bg6JmpLabel(p, &n);

                int stock = n;
                Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x1D); Bg6D(p, &n, 0x6A71C0);
                int merge = n;
                Bg6Jmp(p, &n, 0x416323);

                Bg6PatchLabel(p, jNine, (DWORD)(DWORD_PTR)(p + code9));
                Bg6PatchLabel(p, jTen, (DWORD)(DWORD_PTR)(p + code10));
                Bg6PatchLabel(p, jDefault, (DWORD)(DWORD_PTR)(p + stock));
                Bg6PatchLabel(p, jNineNull, (DWORD)(DWORD_PTR)(p + stock));
                Bg6PatchLabel(p, jTenNull, (DWORD)(DWORD_PTR)(p + stock));
                Bg6PatchLabel(p, jNineMerge, (DWORD)(DWORD_PTR)(p + merge));
                Bg6PatchLabel(p, jTenMerge, (DWORD)(DWORD_PTR)(p + merge));
                FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
                SbPatchJmp(0x4162EB, p, 6);
                LOG("flood: background-2 FLE/PRE image selection installed (modes 9/10 only), stub=%p", p);
            }
        } else {
            LOG("flood: DrawBackdrop background-2 signature mismatch at 0x4162eb");
        }
    }
    /* 2. Replace the stock Pool row pattern.
          The original bg 2/3/8 branch jumps from 0x40A68B to 0x40A73A after setting
          {1,1,2,2,1,1}; our stub writes:
            mode 9 (FLE): {2,2,2,2,2,1}
            mode 10 (PRE): {2,2,1,1,2,2}
          Every other mode jumps to the stock target unchanged. */
    {
        static const unsigned char kSig[5] = { 0xE9, 0xAA, 0x00, 0x00, 0x00 };
        if (memcmp((void*)0x40A68B, kSig, sizeof(kSig)) == 0) {
            unsigned char* p = Bg6Cave(0x120);
            if (p) {
                int n = 0;
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 9);
                int jNine = Bg6JccLabel(p, &n, 0x84);
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 10);
                int jTen = Bg6JccLabel(p, &n, 0x84);
                int jDefault = Bg6JmpLabel(p, &n);

                int code9 = n;
                Bg6MovMemEsiImm32(p, &n, 0x5D8, 2);
                Bg6MovMemEsiImm32(p, &n, 0x5DC, 2);
                Bg6MovMemEsiImm32(p, &n, 0x5E0, 2);
                Bg6MovMemEsiImm32(p, &n, 0x5E4, 2);
                Bg6MovMemEsiImm32(p, &n, 0x5E8, 2);
                Bg6MovMemEsiImm32(p, &n, 0x5EC, 1);
                Bg6Jmp(p, &n, 0x40A73A);

                int code10 = n;
                Bg6MovMemEsiImm32(p, &n, 0x5D8, 2);
                Bg6MovMemEsiImm32(p, &n, 0x5DC, 2);
                Bg6MovMemEsiImm32(p, &n, 0x5E0, 1);
                Bg6MovMemEsiImm32(p, &n, 0x5E4, 1);
                Bg6MovMemEsiImm32(p, &n, 0x5E8, 2);
                Bg6MovMemEsiImm32(p, &n, 0x5EC, 2);
                Bg6Jmp(p, &n, 0x40A73A);

                Bg6PatchLabel(p, jNine, (DWORD)(DWORD_PTR)(p + code9));
                Bg6PatchLabel(p, jTen, (DWORD)(DWORD_PTR)(p + code10));
                Bg6PatchLabel(p, jDefault, 0x40A73A);
                FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
                SbPatchJmp(0x40A68B, p, 5);
                LOG("flood: FLE/PRE row patterns installed (modes 9/10 only), stub=%p", p);
            }
        } else {
            LOG("flood: row-type jump signature mismatch at 0x40a68b");
        }
    }
    /* 3. Redirect the stock PoolEffectDraw call: FLE receives three tiled copies of the
          stock water surface mesh over its large pool; PRE receives the original two
          vertically shifted copies over its two water bands.  Hard-coding the stock
          call target check, then redirecting its rel32 to our detour, leaves PE's own
          mode-0 call untouched.  The original function takes (poolEffect, graphics,
          night) with ret 12. */
    {
        static const unsigned char kSig[5] = { 0xE8, 0x56, 0x38, 0x05, 0x00 };
        if (memcmp((void*)0x416585, kSig, sizeof(kSig)) == 0) {
            DWORD op = 0;
            if (VirtualProtect((void*)0x416586, 4, PAGE_EXECUTE_READWRITE, &op)) {
                DWORD rel = (DWORD)(DWORD_PTR)&FlePoolEffectDrawDetour - (0x416585 + 5);
                memcpy((void*)0x416586, &rel, 4);
                VirtualProtect((void*)0x416586, 4, op, &op);
                FlushInstructionCache(GetCurrentProcess(), (void*)0x416585, 5);
                LOG("flood: PoolEffectDraw FLE stretched water surface / PRE shifted water surface installed (modes 9/10, detour=%p)", &FlePoolEffectDrawDetour);
            }
        } else {
            LOG("flood: PoolEffectDraw call signature mismatch at 0x416585");
        }
    }
    /* 4. PRE light dots.  Stock PE creates one PoolSparkly particle system at
          (450,295); its two emitters span 135 pixels down from the origin, so in
          stock PE the moving sparkles sit on rows 3/4.  In PRE those become land
          while the water is on rows 1/2 and 5/6.  The single direct AddTodParticle
          call for PARTICLE_POOL_SPARKLY is at 0x416000.  For mode 10, replace it
          with two calls at the same x, y=132 and y=455 (the same -163/+160 shifts
          as the shifted PoolEffectDraw above), returning the top system to the
          stock caller (which still stores its ID into Board::mPoolSparklyParticleID).
          Every other mode branches to the original call untouched.
          Baked white flowers in PRE_background.png are background art and are not
          part of this particle effect. */
    {
        static const unsigned char kSig[5] = { 0xE8, 0x7B, 0xDC, 0x03, 0x00 };
        if (memcmp((void*)0x416000, kSig, sizeof(kSig)) == 0) {
            unsigned char* p = Bg6Cave(0x120);
            if (p) {
                int n = 0;
                Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 10);
                int jNormal = Bg6JccLabel(p, &n, 0x85); /* jne normal */
                Bg6B(p, &n, 0x53); Bg6B(p, &n, 0x56); Bg6B(p, &n, 0x57); /* push ebx/esi/edi */
                Bg6B(p, &n, 0x89); Bg6B(p, &n, 0xD3);                   /* mov ebx,edx : app */
                Bg6B(p, &n, 0x89); Bg6B(p, &n, 0xCE);                   /* mov esi,ecx : render order */
                /* top water band: y = 295 - 163 = 132 */
                Bg6B(p, &n, 0x68); Bg6D(p, &n, 0x43040000);             /* push 132.0f */
                Bg6B(p, &n, 0x68); Bg6D(p, &n, 0x43E10000);             /* push 450.0f */
                Bg6B(p, &n, 0xB8); Bg6D(p, &n, 0x22);                   /* mov eax,34 (PARTICLE_POOL_SPARKLY) */
                Bg6B(p, &n, 0x89); Bg6B(p, &n, 0xF1);                   /* mov ecx,esi */
                Bg6B(p, &n, 0x89); Bg6B(p, &n, 0xDA);                   /* mov edx,ebx */
                Bg6Call(p, &n, 0x453C80);
                Bg6B(p, &n, 0x89); Bg6B(p, &n, 0xC7);                   /* mov edi,eax : keep top system */
                /* bottom water band: y = 295 + 160 = 455 */
                Bg6B(p, &n, 0x68); Bg6D(p, &n, 0x43E38000);             /* push 455.0f */
                Bg6B(p, &n, 0x68); Bg6D(p, &n, 0x43E10000);             /* push 450.0f */
                Bg6B(p, &n, 0xB8); Bg6D(p, &n, 0x22);
                Bg6B(p, &n, 0x89); Bg6B(p, &n, 0xF1);
                Bg6B(p, &n, 0x89); Bg6B(p, &n, 0xDA);
                Bg6Call(p, &n, 0x453C80);
                Bg6B(p, &n, 0x89); Bg6B(p, &n, 0xF8);                   /* mov eax,edi */
                Bg6B(p, &n, 0x5F); Bg6B(p, &n, 0x5E); Bg6B(p, &n, 0x5B); /* pop edi/esi/ebx */
                Bg6B(p, &n, 0xC2); Bg6B(p, &n, 0x08); Bg6B(p, &n, 0x00); /* ret 8 */
                int normal = n;
                Bg6Jmp(p, &n, 0x453C80);
                Bg6PatchLabel(p, jNormal, (DWORD)(DWORD_PTR)(p + normal));
                FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
                DWORD op = 0;
                if (VirtualProtect((void*)0x416000, 5, PAGE_EXECUTE_READWRITE, &op)) {
                    unsigned char* c = (unsigned char*)0x416000;
                    c[0] = 0xE8;
                    DWORD rel = (DWORD)(DWORD_PTR)p - (0x416000 + 5);
                    memcpy(c + 1, &rel, 4);
                    VirtualProtect((void*)0x416000, 5, op, &op);
                    FlushInstructionCache(GetCurrentProcess(), (void*)0x416000, 5);
                    LOG("flood: PRE PoolSparkly particles relocated to y=132/455 (modes 10 only, stub=%p)", p);
                }
            }
        } else {
            LOG("flood: PRE PoolSparkly call signature mismatch at 0x416000");
        }
    }
}

/* MG6E uses MGE's stock Mushroom Garden background (6) so its wave pool and day/night
   rules match MGE, but selects the seventh extra image (IMAGE_MG6E_BACKGROUND) while
   mode 11 is active.  Board::DrawBackdrop dispatches background 6 through the small jump
   table entry at 0x41667C (case code 0x41630B: mov ebx,edx; edx holds MGE's stock image).
   Redirect that entry to a stub that chooses the MG6E image only for mode 11 and falls
   back to edx for MGE (mode 2), MGE free-save (mode 0), Zen Garden and every other path.
   The custom image does not equal the stock MGE/greenhouse/Aquarium pointers, so it goes
   through the standard 1400x600 x=-220 draw path used by the other endless scenes. */
static void PatchMG6E()
{
    DWORD op;
    /* Background jump-table entry 6 (background enum 6 == BACKGROUND_MUSHROOM_GARDEN). */
    if (IsBadReadPtr((void*)0x41667C, 4) || *(DWORD*)0x41667C != 0x0041630B) {
        LOG("mg6e: DrawBackdrop background-6 jump-table entry mismatch at 0x41667c (value=%08lx)",
            IsBadReadPtr((void*)0x41667C, 4) ? 0UL : (unsigned long)*(DWORD*)0x41667C);
        return;
    }
    unsigned char* p = (unsigned char*)VirtualAlloc(NULL, 0x80, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!p) { LOG("mg6e: VirtualAlloc failed"); return; }
    int n = 0;
    Bg6CmpAbsImm(p, &n, (DWORD)(DWORD_PTR)&g_moonMode, 11);
    int jStock = Bg6JccLabel(p, &n, 0x85);                  /* not mode 11 -> stock image */
    Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x1D);
    Bg6D(p, &n, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[6]);     /* mov ebx,[g_sbBgExtraImages+24] */
    Bg6B(p, &n, 0x85); Bg6B(p, &n, 0xDB);                    /* test ebx,ebx */
    int jNull = Bg6JccLabel(p, &n, 0x84);                    /* null -> stock */
    Bg6Jmp(p, &n, 0x416323);
    int stock = n;
    Bg6PatchLabel(p, jStock, (DWORD)(DWORD_PTR)(p + stock));
    Bg6PatchLabel(p, jNull, (DWORD)(DWORD_PTR)(p + stock));
    Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0xDA);                    /* mov ebx,edx (stock MGE image) */
    Bg6Jmp(p, &n, 0x416323);
    FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
    if (VirtualProtect((void*)0x41667C, 4, PAGE_EXECUTE_READWRITE, &op)) {
        *(DWORD*)0x41667C = (DWORD)(DWORD_PTR)p;
        VirtualProtect((void*)0x41667C, 4, op, &op);
        FlushInstructionCache(GetCurrentProcess(), (void*)0x41667C, 4);
        LOG("mg6e: background-6 MG6E image selection installed (mode 11 only), stub=%p", p);
    } else {
        LOG("mg6e: VirtualProtect failed at 0x41667c");
    }
}

/* The redrawn Aquarium, Mushroom Garden and greenhouse assets are 1400x600.
   AQE/MGE, any future endless scene using the Garden background, and the Zen
   Garden's greenhouse scene use Board::DrawBackdrop's normal 1400x600 path
   (x=-220 via 0x41648b).  The new greenhouse art's original 800x600 planter
   grid aligns at source x=220, so its pots keep matching the game's hitboxes
   with the standard path.  Only Zen Garden's Aquarium/Mushroom Garden scenes
   keep the earlier 334th-pixel crop (x=-333); the greenhouse's old x=0 draw
   is no longer used.
   Board::DrawBackdrop's special branch at 0x41649e is redirected to a small
   dispatcher; the 1068x600 canvas and existing Blt crop still derive the
   visible width from the window aspect ratio (ViewCanvasW). */
static void PatchAquariumMushroomBackgroundPresentation(void) {
    static int installed = 0;
    if (installed) return;
    installed = 1;
    const unsigned char expect[5] = { 0x6A, 0x00, 0x6A, 0x00, 0x8B };
    if (IsBadReadPtr((const void*)0x41649E, 5) || memcmp((const void*)0x41649E, expect, 5) != 0) {
        LOG("bgcrop: Board::DrawBackdrop special branch mismatch at 0x41649e; skipped");
        return;
    }
    unsigned char* p = (unsigned char*)VirtualAlloc(NULL, 0x80, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!p) { LOG("bgcrop: VirtualAlloc failed"); return; }
    int n = 0;
    /* cmp ebx, [0x6a7af0] (IMAGE_BACKGROUND_GREENHOUSE); je standard */
    p[n++] = 0x3B; p[n++] = 0x1D;
    { DWORD a = 0x6A7AF0; memcpy(p + n, &a, 4); n += 4; }
    p[n++] = 0x0F; p[n++] = 0x84;
    int jeGh = n; { DWORD z = 0; memcpy(p + n, &z, 4); n += 4; }
    /* mov eax,[esi+0x8c] (Board::mApp); cmp dword ptr [eax+0x7f8],0x2b
       (GAMEMODE_CHALLENGE_ZEN_GARDEN); je zengarden */
    p[n++] = 0x8B; p[n++] = 0x86;
    { DWORD d = 0x8C; memcpy(p + n, &d, 4); n += 4; }
    p[n++] = 0x83; p[n++] = 0xB8;
    { DWORD d = 0x7F8; memcpy(p + n, &d, 4); n += 4; }
    p[n++] = 0x2B;
    p[n++] = 0x0F; p[n++] = 0x84;
    int jeZen = n; { DWORD z = 0; memcpy(p + n, &z, 4); n += 4; }
    /* AQE/MGE, greenhouse and every other non-(Zen Garden aquarium/mushroom)
       context reuse the normal 1400x600 background draw at -220. */
    int stdPos = n;
    p[n++] = 0xE9; { DWORD r = 0x41648B - (DWORD)(DWORD_PTR)(p + n + 4); memcpy(p + n, &r, 4); n += 4; }
    int zenPos = n;
    /* Zen Garden Aquarium/Mushroom Garden: draw at x=-333, y=0. */
    p[n++] = 0x6A; p[n++] = 0x00;
    p[n++] = 0x68; { DWORD v = (DWORD)(-333); memcpy(p + n, &v, 4); n += 4; }
    p[n++] = 0x8B; p[n++] = 0xC5;                       /* mov eax,ebp */
    p[n++] = 0xE8; { DWORD r = 0x587150 - (DWORD)(DWORD_PTR)(p + n + 4); memcpy(p + n, &r, 4); n += 4; }
    p[n++] = 0xE9; { DWORD r = 0x416527 - (DWORD)(DWORD_PTR)(p + n + 4); memcpy(p + n, &r, 4); n += 4; }
    { DWORD r = (DWORD)(DWORD_PTR)(p + stdPos) - (DWORD)(DWORD_PTR)(p + jeGh + 4); memcpy(p + jeGh, &r, 4); }
    { DWORD r = (DWORD)(DWORD_PTR)(p + zenPos) - (DWORD)(DWORD_PTR)(p + jeZen + 4); memcpy(p + jeZen, &r, 4); }
    FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
    DWORD oldp = 0;
    if (!VirtualProtect((void*)0x41649E, 5, PAGE_EXECUTE_READWRITE, &oldp)) {
        LOG("bgcrop: VirtualProtect failed at 0x41649e");
        return;
    }
    unsigned char* c = (unsigned char*)0x41649E;
    c[0] = 0xE9;
    { DWORD r = (DWORD)(DWORD_PTR)p - (DWORD)(DWORD_PTR)(0x41649E + 5); memcpy(c + 1, &r, 4); }
    VirtualProtect((void*)0x41649E, 5, oldp, &oldp);
    FlushInstructionCache(GetCurrentProcess(), (void*)0x41649E, 5);
    LOG("bgcrop: AQE/MGE and Zen Garden greenhouse use standard 1400 draw; Zen Garden aquarium/mushroom start at x=333, stub=%p", p);
}

/* AQE = background 8 (Aquarium) used as a real six-lane survival field with
   pool rows 3/4.  The engine's StageHasPool() (0x41c0d0) only recognizes
   backgrounds 3/4; Plant.cpp and Music.cpp originally called a separate
   StageHas6Rows() but the compiler folded those calls onto StageHasPool, so
   this single hook also restores the 6-row logic.  Only AQE (bg=8 with game
   mode 11, Survival Endless stage 1) is redirected; Zombiquarium (mode 23)
   and Zen Garden Aquarium (mode 43) keep their original behavior.
   Board is passed in EAX and callers may keep Board in ECX/EDX across the
   call, so preserve both. */
static void PatchAqePoolRowLogic(void) {
    static int installed = 0;
    if (installed) return;
    installed = 1;
    const unsigned char expect[5] = { 0x8B, 0x80, 0x4C, 0x55, 0x00 };
    if (IsBadReadPtr((const void*)0x41C0D0, 6) || memcmp((const void*)0x41C0D0, expect, 5) != 0) {
        LOG("aqe: StageHasPool prologue mismatch at 0x41c0d0; skipped");
        return;
    }
    unsigned char* p = (unsigned char*)VirtualAlloc(NULL, 0x100, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!p) { LOG("aqe: VirtualAlloc failed"); return; }
    int n = 0;
    Bg6B(p, &n, 0x51); Bg6B(p, &n, 0x52);                                  /* push ecx; push edx */
    Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x88); Bg6D(p, &n, 0x554C);             /* mov ecx,[eax+0x554c] */
    Bg6B(p, &n, 0x83); Bg6B(p, &n, 0xF9); Bg6B(p, &n, 0x02);               /* cmp ecx,2 */
    int j1 = Bg6JccLabel(p, &n, 0x84);                                     /* je pool */
    Bg6B(p, &n, 0x83); Bg6B(p, &n, 0xF9); Bg6B(p, &n, 0x03);               /* cmp ecx,3 */
    int j2 = Bg6JccLabel(p, &n, 0x84);                                     /* je pool */
    Bg6B(p, &n, 0x83); Bg6B(p, &n, 0xF9); Bg6B(p, &n, 0x08);               /* cmp ecx,8 */
    int j3 = Bg6JccLabel(p, &n, 0x85);                                     /* jne notpool */
    Bg6B(p, &n, 0x8B); Bg6B(p, &n, 0x90); Bg6D(p, &n, 0x8C);               /* mov edx,[eax+0x8c] (app) */
    Bg6B(p, &n, 0x83); Bg6B(p, &n, 0xBA); Bg6D(p, &n, 0x7F8); Bg6B(p, &n, 0x0B); /* cmp [edx+0x7f8],11 */
    int j4 = Bg6JccLabel(p, &n, 0x84);                                     /* je pool (AQE mode11) */
    /* 6-x: the selected field can be AQE while GameMode stays Adventure. */
    Bg6B(p, &n, 0x83); Bg6B(p, &n, 0x3D); Bg6D(p, &n, (DWORD)(DWORD_PTR)&g_adv6xActive); Bg6B(p, &n, 0x00);
    int j5 = Bg6JccLabel(p, &n, 0x84);                                     /* je notpool (not in 6-x) */
    Bg6B(p, &n, 0x83); Bg6B(p, &n, 0x3D); Bg6D(p, &n, (DWORD)(DWORD_PTR)&g_moonMode); Bg6B(p, &n, 0x03);
    int j6 = Bg6JccLabel(p, &n, 0x85);                                     /* jne notpool (not AQE) */
    int ret1 = n;
    Bg6B(p, &n, 0xB0); Bg6B(p, &n, 0x01); Bg6B(p, &n, 0x5A); Bg6B(p, &n, 0x59); Bg6B(p, &n, 0xC3); /* mov al,1; pop edx; pop ecx; ret */
    int ret0 = n;
    Bg6B(p, &n, 0x32); Bg6B(p, &n, 0xC0); Bg6B(p, &n, 0x5A); Bg6B(p, &n, 0x59); Bg6B(p, &n, 0xC3); /* xor al,al; pop edx; pop ecx; ret */
    Bg6PatchLabel(p, j1, (DWORD)(DWORD_PTR)(p + ret1));
    Bg6PatchLabel(p, j2, (DWORD)(DWORD_PTR)(p + ret1));
    Bg6PatchLabel(p, j3, (DWORD)(DWORD_PTR)(p + ret0));
    Bg6PatchLabel(p, j4, (DWORD)(DWORD_PTR)(p + ret1));
    Bg6PatchLabel(p, j5, (DWORD)(DWORD_PTR)(p + ret0));
    Bg6PatchLabel(p, j6, (DWORD)(DWORD_PTR)(p + ret0));
    FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
    DWORD oldp = 0;
    if (!VirtualProtect((void*)0x41C0D0, 5, PAGE_EXECUTE_READWRITE, &oldp)) {
        LOG("aqe: VirtualProtect failed at 0x41c0d0");
        return;
    }
    unsigned char* c = (unsigned char*)0x41C0D0;
    c[0] = 0xE9;
    { DWORD r = (DWORD)(DWORD_PTR)p - (DWORD)(DWORD_PTR)(0x41C0D0 + 5); memcpy(c + 1, &r, 4); }
    VirtualProtect((void*)0x41C0D0, 5, oldp, &oldp);
    FlushInstructionCache(GetCurrentProcess(), (void*)0x41C0D0, 5);
    LOG("aqe: StageHasPool/StageHas6Rows now true for AQE (bg=8, game mode=11), stub=%p", p);
}

/* Card-label splitter at 0x42EBD9.  The stock page-0 ("Survival") path forces a start offset of 7
   for enabled labels.  That is what gives the short official labels their "Survival:" / "Day" split,
   but it breaks longer Survival names.  The rule now needs three bands:
     - <= 22 chars: keep stock offset 7 (the unchanged first two rows: Day..Roof / Day(Hard)..Roof(Hard))
     - 23..25 chars: keep the engine's computed (len/2 - 1) offset so official endless labels and
       ME/AQE split before the parenthesized suffix ("Survival: Day" / "(Endless)", "Survival: Aqua" /
       "(Endless)")
     - > 25 chars: start at offset 10, as before, so ZGE => "Survival: Zen" / "Garden (Endless)" and
       MGE => "Survival: Mush" / "Garden (Endless)".
   Other pages and disabled labels already keep the computed half-length value. */
static void PatchLongSurvivalTitleSplit() {
    DWORD op;
    static const unsigned char kOrig[20] = {
        0x83,0xBF,0xC8,0x01,0x00,0x00,0x00,  /* cmpl $0,0x1c8(%edi)  (page == Survival) */
        0x75,0x0B,                            /* jne  0x42ebed */
        0x80,0x7B,0x56,0x00,                  /* cmpb $0,0x56(%ebx)  (not disabled) */
        0x75,0x05,                            /* jne  0x42ebed */
        0xB8,0x07,0x00,0x00,0x00              /* mov  eax,7 */
    };
    if (memcmp((void*)0x42EBD9, kOrig, 20) != 0) {
        LOG("title: unexpected bytes at 0x42ebd9, label split not installed");
        return;
    }
    unsigned char* st = (unsigned char*)VirtualAlloc(NULL, 0x40, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!st) return;
    int k = 0;
    st[k++] = 0x83; st[k++] = 0xBF; { DWORD v = 0x1c8; memcpy(st + k, &v, 4); k += 4; } st[k++] = 0x00; /* cmp dword [edi+1c8h],0 */
    int jPage = k; st[k++] = 0x75; st[k++] = 0;                                             /* jne skip */
    st[k++] = 0x80; st[k++] = 0x7B; st[k++] = 0x56; st[k++] = 0x00;                       /* cmp byte [ebx+56h],0 */
    int jDis = k; st[k++] = 0x75; st[k++] = 0;                                              /* jne skip */
    st[k++] = 0x83; st[k++] = 0xFE; st[k++] = 22;                                         /* cmp esi,22 (name length) */
    int jShort = k; st[k++] = 0x7E; st[k++] = 0;                                           /* jle set7 */
    st[k++] = 0x83; st[k++] = 0xFE; st[k++] = 25;                                         /* cmp esi,25 */
    int jMid = k; st[k++] = 0x7E; st[k++] = 0;                                             /* jle skip (23..25 keep len/2-1) */
    st[k++] = 0xB8; { DWORD v = 10; memcpy(st + k, &v, 4); k += 4; }                      /* mov eax,10 (>25) */
    int jDone = k; st[k++] = 0xEB; st[k++] = 0;                                            /* jmp skip */
    int set7 = k;
    st[k++] = 0xB8; { DWORD v = 7; memcpy(st + k, &v, 4); k += 4; }                       /* mov eax,7 (<=22) */
    int skip = k;
    st[jPage + 1] = (unsigned char)(skip - (jPage + 2));
    st[jDis + 1] = (unsigned char)(skip - (jDis + 2));
    st[jShort + 1] = (unsigned char)(set7 - (jShort + 2));
    st[jMid + 1] = (unsigned char)(skip - (jMid + 2));
    st[jDone + 1] = (unsigned char)(skip - (jDone + 2));
    st[k++] = 0xE9; { DWORD rel = 0x42EBED - (DWORD)(DWORD_PTR)(st + k + 4); memcpy(st + k, &rel, 4); k += 4; }
    if (VirtualProtect((void*)0x42EBD9, 20, PAGE_EXECUTE_READWRITE, &op)) {
        unsigned char* c = (unsigned char*)0x42EBD9;
        c[0] = 0xE9;
        DWORD rel = (DWORD)(DWORD_PTR)st - (0x42EBD9 + 5);
        memcpy(c + 1, &rel, 4);
        for (int i = 5; i < 20; i++) c[i] = 0x90;
        VirtualProtect((void*)0x42EBD9, 20, op, &op);
        FlushInstructionCache(GetCurrentProcess(), (void*)0x42EBD9, 20);
        LOG("title: page-0 label split (stock <=22, half 23..25, offset10 >25) installed, stub=%p", st);
    }
}

/* ===========================================================================
   LeafVZ 6-x Adventure
   - native Almanac Index reused as an Amateur/Advanced chooser
   - Adventure GameMode 0, field visuals/terrain selected per run
   - independent save under userdata\adv6x (profile level left untouched)
   - Dave's three cards cached for the whole run; native card UI/locking kept
   - 6-1 opening reuses the native n-round CRAZY_DAVE_1601 dialogue
   - native 40-wave Adventure generator; field-specific endless zombie pool
   =========================================================================== */

struct Adv6xMeta {
    char magic[8];
    int  version;
    int  userId;
    int  mapId;
    int  level;
    int  cards[3];
};

struct Adv6xFieldInfo {
    const char* name;
    int legacyMode;
    int bg;
    int spawnPool;  /* endless spawn range contains pool-only types (AQE does NOT) */
    int hasRoof;
    int hasGrave;
};

static const Adv6xFieldInfo kAdv6xFields[16] = {
    { "DE",  0,  0, 0, 0, 0 },
    { "NE",  0,  1, 0, 0, 1 },
    { "PE",  0,  2, 1, 0, 0 },
    { "FE",  0,  3, 1, 0, 0 },
    { "RE",  0,  4, 0, 1, 0 },
    { "ME",  1,  5, 0, 1, 0 },
    /* AQE's terrain has water rows 3/4, but the original Aquarium field uses
       non-pool endless spawn rules: no Snorkel/Dolphin, land Dancer only on
       lanes 2/5, and everything else like DE. */
    { "AQE", 3,  8, 0, 0, 0 },
    { "MGE", 2,  6, 0, 0, 0 },
    { "ZGE", 4,  7, 0, 0, 0 },
    { "D6E", 5, 10, 0, 0, 0 },
    { "N6E", 6, 11, 0, 0, 1 },
    { "R6E", 7,  4, 0, 1, 0 },
    { "M6E", 8,  5, 0, 1, 0 },
    { "FLE", 9,  2, 1, 0, 0 },
    { "PRE", 10, 2, 1, 0, 0 },
    { "MG6E",11, 6, 0, 0, 0 },
};

/* The field's Endless-mode legal regular-zombie range, i.e. the union of types
   which InitZombieWavesSurvival can install under that board's rules.  The
   stage-limited 9-type random subset is deliberately not used; the 40-wave
   adventure generator selects randomly from this range every level. */
static const int kAdv6xZombieTypes[] = {
    0, 2, 3, 4, 5, 6, 7, 8, 11, 12, 14, 15, 16, 17, 18, 20, 21, 22, 23, 32
};
#define ADV6X_CS_OFF 0xA4
#define ADV6X_CS_SIZE 0x3C
#define ADV6X_CS_COUNT 53
#define ADV6X_CS_BYTES (ADV6X_CS_SIZE * ADV6X_CS_COUNT)
#define ADV6X_SC_BOARD 0xD14
#define ADV6X_SC_SEED_BANK 0xD24

static int g_adv6xRngInit = 0;
static unsigned long long g_adv6xRngState = 0;

static void* Adv6xApp(void) {
    void* a = *(void**)0x6A9EC0;
    if (!a) a = g_lawnApp;
    if (!a || IsBadReadPtr(a, 0x830)) return NULL;
    return a;
}

static void* Adv6xPlayerInfo(void) {
    void* a = Adv6xApp();
    if (!a) return NULL;
    void* pi = *(void**)((char*)a + 0x82C);
    if (!pi || IsBadReadPtr(pi, 0x30)) return NULL;
    return pi;
}

static int Adv6xUserId(void) {
    void* pi = Adv6xPlayerInfo();
    return pi ? *(int*)((char*)pi + 0x20) : 0;
}

static int Adv6xEnsureDir(void) {
    const char* base = EsDataDir();
    if (!base || !base[0]) return 0;
    char dir[400];
    snprintf(dir, sizeof(dir), "%s\\adv6x", base);
    CreateDirectoryA(base, NULL);
    CreateDirectoryA(dir, NULL);
    return GetFileAttributesA(dir) != INVALID_FILE_ATTRIBUTES;
}

static void Adv6xMetaPath(int userId, char* out, int cap) {
    snprintf(out, cap, "%s\\adv6x\\user%d_6x.dat", EsDataDir(), userId);
}

static void Adv6xBoardPath(int userId, char* out, int cap) {
    snprintf(out, cap, "%s\\adv6x\\game%d_6x.dat", EsDataDir(), userId);
}

static int Adv6xWriteMetaEx(int level) {
    void* pi = Adv6xPlayerInfo();
    if (!pi) return 0;
    if (!Adv6xEnsureDir()) return 0;
    Adv6xMeta m;
    memset(&m, 0, sizeof(m));
    memcpy(m.magic, "LVZ6XM1", 7);
    m.version = 1;
    m.userId = *(int*)((char*)pi + 0x20);
    m.mapId = g_adv6xMap;
    m.level = level;
    for (int i = 0; i < 3; i++) m.cards[i] = g_adv6xCards[i];
    char path[450];
    Adv6xMetaPath(m.userId, path, sizeof(path));
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        LOG("adv6x: meta write failed path=%s err=%lu", path, (unsigned long)GetLastError());
        return 0;
    }
    DWORD wrote = 0;
    BOOL ok = WriteFile(h, &m, sizeof(m), &wrote, NULL);
    CloseHandle(h);
    if (!ok || wrote != sizeof(m)) {
        LOG("adv6x: meta short write path=%s", path);
        return 0;
    }
    LOG("adv6x: meta saved level=%d map=%s cards=%d,%d,%d",
        m.level, (m.mapId >= 0 && m.mapId < 16) ? kAdv6xFields[m.mapId].name : "?",
        m.cards[0], m.cards[1], m.cards[2]);
    return 1;
}

static int Adv6xReadMeta(Adv6xMeta* out) {
    if (!out) return 0;
    void* pi = Adv6xPlayerInfo();
    if (!pi) return 0;
    int uid = *(int*)((char*)pi + 0x20);
    char path[450];
    Adv6xMetaPath(uid, path, sizeof(path));
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    Adv6xMeta m;
    memset(&m, 0, sizeof(m));
    DWORD got = 0;
    BOOL ok = ReadFile(h, &m, sizeof(m), &got, NULL);
    CloseHandle(h);
    if (!ok || got != sizeof(m)) return 0;
    if (memcmp(m.magic, "LVZ6XM1", 7) != 0 || m.version != 1 || m.userId != uid) return 0;
    if (m.mapId < 0 || m.mapId >= 16 || m.level < 51 || m.level > 1000000) return 0;
    for (int i = 0; i < 3; i++) {
        if (m.cards[i] != -1 && (m.cards[i] < 0 || m.cards[i] >= 49)) return 0;
    }
    *out = m;
    return 1;
}

static void Adv6xSeedRng(void) {
    if (g_adv6xRngInit) return;
    g_adv6xRngInit = 1;
    LARGE_INTEGER q;
    q.QuadPart = 0;
    QueryPerformanceCounter(&q);
    unsigned long long s = (unsigned long long)GetTickCount();
    s ^= ((unsigned long long)GetCurrentProcessId() << 17);
    s ^= ((unsigned long long)(unsigned int)(q.QuadPart) << 31);
    s ^= (unsigned long long)(unsigned int)(DWORD_PTR)&g_adv6xRngState;
    s ^= ((unsigned long long)Adv6xUserId() << 9);
    if (!s) s = 0x9E3779B97F4A7C15ULL;
    g_adv6xRngState = s;
}

static unsigned int Adv6xRand(void) {
    Adv6xSeedRng();
    unsigned long long x = g_adv6xRngState;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    g_adv6xRngState = x;
    return (unsigned int)(x >> 32);
}

static int Adv6xBuildPool(int mapId) {
    if (mapId < 0 || mapId >= 16) return 0;
    const Adv6xFieldInfo* f = &kAdv6xFields[mapId];
    memset(g_adv6xPool, 0, sizeof(g_adv6xPool));
    int count = 0;
    int total = sizeof(kAdv6xZombieTypes) / sizeof(kAdv6xZombieTypes[0]);
    for (int i = 0; i < total; i++) {
        int z = kAdv6xZombieTypes[i];
        if (z < 0 || z >= (int)sizeof(g_adv6xPool)) continue;
        if ((z == 11 || z == 14) && !f->spawnPool) continue;      /* Snorkel / Dolphin */
        if ((z == 17 || z == 8) && f->hasRoof) continue;          /* Digger / Dancer */
        if (z == 12 && f->hasGrave) continue;                     /* Zomboni */
        g_adv6xPool[z] = 1;
        count++;
    }
    g_adv6xPoolPtr = g_adv6xPool;
    LOG("adv6x: field=%s map=%d mode=%d pool=%d types", f->name, mapId, f->legacyMode, count);
    return count;
}

static int Adv6xGoldUnlocked(void) {
    void* a = Adv6xApp();
    if (!a) return 0;
    return Adv6xEarnedGoldTrophy(a) ? 1 : 0;
}

/* The AQE field has real water rows, but its original endless spawn logic is
   the non-pool one: Dancer is only legal on rows 2 and 5 (the two land rows
   with both neighbours), Snorkel/Dolphin are not in its allowed list, and the
   other types follow DE.  RowCanHaveZombieType() checks StageHasPool() for
   Dancer; our AQE StageHasPool extension must not change that spawn rule.
   This predicate is used only by the patched Dancer-branch call site. */
extern "C" int Adv6xAqeSpawnNoPool(void) {
    int aqe = 0;
    if (g_adv6xActive) {
        aqe = (g_adv6xMap == 6);
    } else {
        void* app = Adv6xApp();
        if (app) {
            void* b = *(void**)((char*)app + 0x768);
            if (b && !IsBadReadPtr((char*)b + 0x554C, 4)) {
                int mode = *(int*)((char*)app + 0x7F8);
                int bg = *(int*)((char*)b + 0x554C);
                aqe = (mode == 11 /* Survival Endless Day / AQE base */ && bg == 8);
            }
        }
    }
    if (aqe) {
        static int logged = 0;
        if (!logged) {
            logged = 1;
            LOG("adv6x: AQE Dancer legal rows forced to non-pool rules (lanes 2/5)");
        }
    }
    return aqe;
}

/* FE (Fog) in 6-x runs in Adventure GameMode at level > 50, where the original
   LeftFogColumn() level switch has no case and falls through with EAX still
   holding the level (51), which makes the fog layer disappear.  The original
   Survival Fog Endless path returns 5; use that value for 6-x FE. */
extern "C" int Adv6xFogLeftColumnForced(void) {
    if (!g_adv6xActive || g_adv6xMap != 3) return 0;
    static int logged = 0;
    if (!logged) {
        logged = 1;
        LOG("adv6x: FE fog LeftFogColumn forced to 5");
    }
    return 1;
}

/* Native Almanac Index UI strings.  The title and both buttons are read from the
   game's own string table, so the actual Almanac screen is reused unchanged. */
static const char kAdv6xUiMain[] =
    "[SUBURBAN_ALMANAC_INDEX]\nSelect your adventure\n"
    "[VIEW_PLANTS]\nAmateur\n"
    "[VIEW_ZOMBIES]\nAdvanced\n";
static const char kAdv6xUiRestore[] =
    "[SUBURBAN_ALMANAC_INDEX]\nSuburban Almanac - Index\n"
    "[VIEW_PLANTS]\nView Plants\n"
    "[VIEW_ZOMBIES]\nView Zombies\n";

static void Adv6xInjectUiStrings(int mode) {
    const char* s = (mode == 1) ? kAdv6xUiMain : kAdv6xUiRestore;
    if (LangIsZh()) s = LangWideToGbk(mode == 1 ?
        L"[SUBURBAN_ALMANAC_INDEX]\n选择你的冒险\n[VIEW_PLANTS]\n普通模式\n[VIEW_ZOMBIES]\n高级模式\n" :
        L"[SUBURBAN_ALMANAC_INDEX]\n图鉴——索引\n[VIEW_PLANTS]\n查看植物\n[VIEW_ZOMBIES]\n查看僵尸\n");
    typedef bool (*ReadItemsFn)(const char*);
    bool ok = ((ReadItemsFn)0x519080)(s);
    if (!ok) LOG("adv6x: string table injection failed mode=%d", mode);
}

static void Adv6xLockedMessage(void) {
    void* a = Adv6xApp();
    if (!a) return;
    /* Dialog::BUTTONS_FOOTER == 3 in this build; the message uses one OK button. */
    if (LangIsZh()) {
        Adv6xCallLawnMessageBox(a, 0x30, LangWideToGbk(L"需要金向日葵奖杯"),
            LangWideToGbk(L"获得金向日葵奖杯才能解锁高级模式。"), LangWideToGbk(L"确定"), "", 3);
        return;
    }
    Adv6xCallLawnMessageBox(a, 0x30,
        "Gold Sunflower Required",
        "Earn the Gold Sunflower trophy to unlock Advanced.",
        "OK", "", 3);
}

static int Adv6xShowMenu(int mode) {
    void* selector = g_adv6xMenuSelector;
    if (!selector) return 0;
    Adv6xInjectUiStrings(mode);
    g_adv6xMenuAction = 0;
    g_adv6xMenuOpen = 1;
    /* GameSelector's ButtonListener subobject is at +0x88; GameSelector_Almanac=108.
       This enters the native Almanac branch (DoAlmanacDialog + WaitForResult) so the
       dialog, input and title music are handled entirely by the base game. */
    Adv6xCallButtonDepress((char*)selector + 0x88, 108);
    g_adv6xMenuOpen = 0;
    int act = g_adv6xMenuAction;
    Adv6xInjectUiStrings(0);
    LOG("adv6x: menu mode=%d action=%d", mode, act);
    return act;
}

static int Adv6xBlockProfileSave(void) {
    if (g_adv6xSaveSkipPatched) return 1;
    if (IsBadReadPtr((const void*)0x4695F0, 5)) return 0;
    memcpy(g_adv6xSaveDetailsOrig, (const void*)0x4695F0, 5);
    DWORD op = 0;
    if (!VirtualProtect((void*)0x4695F0, 5, PAGE_EXECUTE_READWRITE, &op)) return 0;
    unsigned char* c = (unsigned char*)0x4695F0;
    c[0] = 0xE9;
    DWORD rel = (DWORD)(DWORD_PTR)&Adv6xSaveDetailsSkip - (0x4695F0 + 5);
    memcpy(c + 1, &rel, 4);
    VirtualProtect((void*)0x4695F0, 5, op, &op);
    FlushInstructionCache(GetCurrentProcess(), (void*)0x4695F0, 5);
    g_adv6xSaveSkipPatched = 1;
    LOG("adv6x: normal profile SaveDetails blocked while 6-x is active");
    return 1;
}

static void Adv6xRestoreProfileSave(void) {
    if (!g_adv6xSaveSkipPatched) return;
    DWORD op = 0;
    if (VirtualProtect((void*)0x4695F0, 5, PAGE_EXECUTE_READWRITE, &op)) {
        memcpy((void*)0x4695F0, g_adv6xSaveDetailsOrig, 5);
        VirtualProtect((void*)0x4695F0, 5, op, &op);
        FlushInstructionCache(GetCurrentProcess(), (void*)0x4695F0, 5);
    }
    g_adv6xSaveSkipPatched = 0;
    LOG("adv6x: normal profile SaveDetails restored");
}

static int Adv6xActivate(int mapId, int level, const int cards[3]) {
    if (g_adv6xActive) return 0;
    void* app = Adv6xApp();
    void* pi = Adv6xPlayerInfo();
    if (!app || !pi) return 0;
    if (mapId < 0 || mapId >= 16 || level < 51 || level > 1000000) return 0;
    if (!Adv6xEnsureDir()) {
        LOG("adv6x: cannot create userdata\\adv6x");
        return 0;
    }
    if (!Adv6xBlockProfileSave()) {
        LOG("adv6x: could not guard normal profile save");
        return 0;
    }
    int normal = *(int*)((char*)pi + 0x24);
    g_adv6xNormalLevel = normal;
    g_adv6xPrevMoon = g_moonMode;
    g_adv6xMap = mapId;
    for (int i = 0; i < 3; i++)
        g_adv6xCards[i] = (cards && cards[i] >= 0 && cards[i] < 49) ? cards[i] : -1;
    *(int*)((char*)pi + 0x24) = level;
    g_moonMode = kAdv6xFields[mapId].legacyMode;
    g_adv6xActive = 1;
    Adv6xBuildPool(mapId);
    Adv6xWriteMetaEx(level);
    LOG("adv6x: activate map=%s(%d) level=%d normalLevel=%d mode=%d",
        kAdv6xFields[mapId].name, mapId, level, normal, g_moonMode);
    return 1;
}

static int Adv6xBeginNewRun(void) {
    void* pi = Adv6xPlayerInfo();
    if (!pi) return 0;
    int uid = *(int*)((char*)pi + 0x20);
    char boardPath[450];
    Adv6xBoardPath(uid, boardPath, sizeof(boardPath));
    if (GetFileAttributesA(boardPath) != INVALID_FILE_ATTRIBUTES) {
        if (!DeleteFileA(boardPath)) LOG("adv6x: old board delete failed path=%s err=%lu", boardPath, (unsigned long)GetLastError());
    }
    int mapId = (int)(Adv6xRand() % 16);
    int cards[3] = { -1, -1, -1 };
    LOG("adv6x: new run roll map=%s(%d)", kAdv6xFields[mapId].name, mapId);
    return Adv6xActivate(mapId, 51, cards);
}

/* Called from the PreNewGame call site in CheckForGameEnd, i.e. only after a
   6-x level has actually been completed.  The game has already incremented the
   player level to the next one.  Roll a fresh map from the full 16-field set
   before PreNewGame builds the next Board.  Consecutive levels may roll the
   same field; that is intentional. */
extern "C" void Adv6xRotateLevelMap(void) {
    if (!g_adv6xActive) return;
    int oldMap = g_adv6xMap;
    if (oldMap < 0 || oldMap >= 16) return;
    int newMap = (int)(Adv6xRand() % 16);
    g_adv6xMap = newMap;
    g_moonMode = kAdv6xFields[newMap].legacyMode;
    Adv6xBuildPool(newMap);
    void* pi = Adv6xPlayerInfo();
    int nextLevel = pi ? *(int*)((char*)pi + 0x24) : 0;
    Adv6xWriteMetaEx(nextLevel);
    LOG("adv6x: level complete, map %s(%d) -> %s(%d); nextLevel=%d cards=%d,%d,%d",
        kAdv6xFields[oldMap].name, oldMap, kAdv6xFields[newMap].name, newMap,
        nextLevel, g_adv6xCards[0], g_adv6xCards[1], g_adv6xCards[2]);
}

static void Adv6xSaveGameSelectorCleanup(void) {
    if (!g_adv6xActive) return;
    void* pi = Adv6xPlayerInfo();
    if (pi) {
        int curLevel = *(int*)((char*)pi + 0x24);
        Adv6xWriteMetaEx(curLevel);
        *(int*)((char*)pi + 0x24) = g_adv6xNormalLevel;
    }
    g_moonMode = g_adv6xPrevMoon;
    g_adv6xActive = 0;
    Adv6xRestoreProfileSave();
    LOG("adv6x: left mode; normal profile level restored");
}

static void Adv6xLogWaveSummary(void* seedChooser) {
    if (!seedChooser || !g_adv6xActive) return;
    void* b = *(void**)((char*)seedChooser + ADV6X_SC_BOARD);
    if (!b || IsBadReadPtr(b, 0x5600)) return;
    int waves = *(int*)((char*)b + 0x5564);
    int distinct = 0;
    unsigned char seen[64] = {0};
    int total = 0;
    if (waves < 0) waves = 0;
    if (waves > 100) waves = 100;
    for (int w = 0; w < waves; w++) {
        int* arr = (int*)((char*)b + 0x6B4 + (size_t)w * 50 * 4);
        for (int j = 0; j < 50; j++) {
            int z = arr[j];
            if (z < 0) break;
            total++;
            if (z < 64 && !seen[z]) { seen[z] = 1; distinct++; }
        }
    }
    LOG("adv6x: waves=%d zombies=%d distinctTypes=%d (native Adventure generator)", waves, total, distinct);
}

/* Run the native n-th-adventure Dave pick on every 6-x level's seed chooser.
   The three locked slots are therefore rolled again for each level, and the
   current level's result is written back into the 6-x save metadata. */
static void Adv6xDavesSeedsC_impl(void* sc) {
    if (!sc || !g_adv6xActive) return;
    unsigned char* base = (unsigned char*)sc + ADV6X_CS_OFF;
    Adv6xCallNativeDavesSeeds(sc);
    int got[3] = { -1, -1, -1 };
    int picked = 0;
    for (int i = 0; i < ADV6X_CS_COUNT; i++) {
        unsigned char* cs = base + (size_t)i * ADV6X_CS_SIZE;
        if (!cs[0x38]) continue;
        int idx = *(int*)(cs + 0x28);
        int type = *(int*)(cs + 0x20);
        picked++;
        if (idx >= 0 && idx < 3) got[idx] = type;
    }
    if (picked == 3 && got[0] >= 0 && got[1] >= 0 && got[2] >= 0) {
        memcpy(g_adv6xCards, got, sizeof(got));
        void* pi = Adv6xPlayerInfo();
        int level = pi ? *(int*)((char*)pi + 0x24) : 0;
        if (pi) Adv6xWriteMetaEx(level);
        LOG("adv6x: Dave cards rolled %d,%d,%d for level=%d",
            g_adv6xCards[0], g_adv6xCards[1], g_adv6xCards[2], level);
    } else {
        LOG("adv6x: native Dave pick did not yield 3 cards (picked=%d)", picked);
    }
    Adv6xLogWaveSummary(sc);
}

static void Adv6xPrepareCutSceneC_impl(void* cs) {
    if (!cs || !g_adv6xActive) return;
    void* b = *(void**)((char*)cs + 0x4);
    if (!b || IsBadReadPtr(b, 0x5560)) return;
    int level = *(int*)((char*)b + 0x5550);
    *(int*)((char*)cs + 0x28) = (level == 51) ? 1601 : -1;
    LOG("adv6x: cutscene level=%d DaveDialogStart=%d", level, (level == 51) ? 1601 : -1);
}

extern "C" void Adv6xPrepareCutSceneC(void* cutScene) {
    Adv6xPrepareCutSceneC_impl(cutScene);
}

extern "C" void Adv6xOnShowGameSelectorC(void) {
    Adv6xSaveGameSelectorCleanup();
}

extern "C" void Adv6xAutoContinueC(void) {
    void* app = Adv6xApp();
    if (!app) return;
    /* Use the native dialog machinery so its close path restores board focus,
       calls Board::Pause(false) and balances the modal pause count.  It is removed
       in the same call, before the widget manager can draw it. */
    Adv6xCallDoContinueDialog(app);
    int killed = Adv6xCallKillDialog(app, 37 /* Dialogs::DIALOG_CONTINUE */);
    void* pi = Adv6xPlayerInfo();
    if (pi) {
        char boardPath[450];
        Adv6xBoardPath(*(int*)((char*)pi + 0x20), boardPath, sizeof(boardPath));
        DeleteFileA(boardPath);   /* matches ContinueDialog_Continue's EraseFile */
    }
    LOG("adv6x: native ContinueDialog auto-closed (killed=%d)", killed);
}

extern "C" void Adv6xDavesSeedsC(void* seedChooser) {
    Adv6xDavesSeedsC_impl(seedChooser);
}

extern "C" void Adv6xAlmanacMouseUpC(void* self, int x, int y, int clickCount) {
    (void)clickCount;
    if (!g_adv6xMenuOpen) return;
    int action = -1;
    if (x >= 130 && x < 286 && y >= 345 && y < 387) {
        action = 1;
    } else if (x >= 487 && x < 697 && y >= 345 && y < 393) {
        action = 2;
    } else if (x >= 676 && x < 765 && y >= 567 && y < 593) {
        action = 0;
    }
    if (action < 0) return;
    g_adv6xMenuAction = action;
    void* app = (self && !IsBadReadPtr((char*)self + 0x16C, 4)) ? *(void**)((char*)self + 0x16C) : Adv6xApp();
    if (app) Adv6xKillAlmanacDialog(app);
}

extern "C" void Adv6xAdventureClickC(void* selector) {
    if (!selector) return;
    if (g_adv6xOpening) return;
    g_adv6xOpening = 1;
    g_adv6xMenuSelector = selector;
    int action = Adv6xShowMenu(1);
    if (action == 1) {
        Adv6xCallClickedAdventure(selector);
        g_adv6xOpening = 0;
        return;
    }
    if (action != 2) {
        g_adv6xOpening = 0;
        return;
    }
    if (!Adv6xGoldUnlocked()) {
        LOG("adv6x: Advanced locked (Gold Sunflower not earned)");
        Adv6xLockedMessage();
        g_adv6xOpening = 0;
        return;
    }
    Adv6xMeta meta;
    if (Adv6xReadMeta(&meta)) {
        if (Adv6xActivate(meta.mapId, meta.level, meta.cards))
            Adv6xCallClickedAdventure(selector);
    } else {
        if (Adv6xBeginNewRun())
            Adv6xCallClickedAdventure(selector);
    }
    g_adv6xOpening = 0;
}

static void Adv6xPatchCall(DWORD site, void* target) {
    if (!site || !target) return;
    if (*(unsigned char*)site != 0xE8) {
        LOG("adv6x: call patch skipped at %08lX (not E8)", (unsigned long)site);
        return;
    }
    DWORD op = 0;
    if (!VirtualProtect((void*)site, 5, PAGE_EXECUTE_READWRITE, &op)) {
        LOG("adv6x: VirtualProtect failed at %08lX", (unsigned long)site);
        return;
    }
    unsigned char* c = (unsigned char*)site;
    c[0] = 0xE8;
    DWORD rel = (DWORD)(DWORD_PTR)target - (site + 5);
    memcpy(c + 1, &rel, 4);
    VirtualProtect((void*)site, 5, op, &op);
    FlushInstructionCache(GetCurrentProcess(), (void*)site, 5);
    LOG("adv6x: patched call %08lX -> %p", (unsigned long)site, target);
}

static void Adv6xInstallHooks(void) {
    Adv6xPatchCall(0x44C976, (void*)&Adv6xAdventureClickStub);
    Adv6xPatchCall(0x40ADBB, (void*)&Adv6xStartIntroStub);
    Adv6xPatchCall(0x44F8D3, (void*)&Adv6xStartIntroStub);
    Adv6xPatchCall(0x483F2D, (void*)&Adv6xDavesSeedsStub);
    Adv6xPatchCall(0x40AB92, (void*)&Adv6xCanSpawnStub);
    Adv6xPatchCall(0x4092B2, (void*)&Adv6xCanSpawnStub);
    /* Adventure levels above 50 have no LeftFogColumn() case; make the two
       fog call sites return 5 for 6-x FE instead of the literal level value. */
    Adv6xPatchCall(0x4159A6, (void*)&Adv6xFogLeftColumnSwitch);
    Adv6xPatchCall(0x41A656, (void*)&Adv6xFogLeftColumnSwitch);
    /* CheckForGameEnd() -> PreNewGame() for an ordinary Adventure transition. */
    Adv6xPatchCall(0x452597, (void*)&Adv6xPreNewGameSwitch);
    /* RowCanHaveZombieType's Dancer branch calls StageHasPool.  AQE (existing
       and 6-x) must use the other-field (non-pool) Dancer legality despite its
       actual water rows, so route that single call through our switch. */
    Adv6xPatchCall(0x40DC14, (void*)&Adv6xAqeSpawnPoolSwitch);
    Adv6xPatchCall(0x44F81F, (void*)&Adv6xSuppressContinueStub);
    {
        static const DWORD showSites[] = {
            0x4077DC, 0x4078E5, 0x407AC8, 0x433A00,
            0x44FEE9, 0x452D5C, 0x453259, 0x457EC2
        };
        for (unsigned i = 0; i < sizeof(showSites) / sizeof(showSites[0]); i++)
            Adv6xPatchCall(showSites[i], (void*)&Adv6xShowGameSelectorStub);
    }
    {
        static const unsigned char expect[6] = { 0x8B, 0x81, 0x78, 0x01, 0x00, 0x00 };
        if (IsBadReadPtr((const void*)0x403C60, 6) || memcmp((const void*)0x403C60, expect, 6) != 0) {
            LOG("adv6x: AlmanacDialog::MouseUp prologue mismatch; menu click hook skipped");
        } else {
            DWORD op = 0;
            if (VirtualProtect((void*)0x403C60, 6, PAGE_EXECUTE_READWRITE, &op)) {
                unsigned char* c = (unsigned char*)0x403C60;
                c[0] = 0xE9;
                DWORD rel = (DWORD)(DWORD_PTR)&Adv6xAlmanacMouseUpStub - (0x403C60 + 5);
                memcpy(c + 1, &rel, 4);
                c[5] = 0x90;
                VirtualProtect((void*)0x403C60, 6, op, &op);
                FlushInstructionCache(GetCurrentProcess(), (void*)0x403C60, 6);
                LOG("adv6x: AlmanacDialog::MouseUp hook installed");
            }
        }
    }
    LOG("adv6x: hooks installed (menu, cards, intro, save path, waves, cleanup)");
}

// 1051 draws the English Survival: Endless plaque with BrianneTod12.
// Redirect only DrawSeedPacket's width, ascent, normal and scaled draws
// and SeedBank's total. PICO129 also draws debug labels, so leave its
// resource slot untouched. The engine still measures the original price
// string, including upgrade '+' and the live in-game price.
static void InstallSunFonts() {
    const DWORD brianne12 = kBrianne12Slot;
    static const struct { DWORD operand, stock; } sites[] = {
        {0x488062,0x6a7498}, {0x488074,0x6a7498},
        {0x4880cf,0x6a7498}, {0x4881bd,0x6a7498},
        {0x4898b3,0x6a7384}
    };
    for (auto& site : sites) {
        if (memcmp((void*)site.operand, &site.stock, sizeof site.stock)) {
            LOG("sun: unexpected font operand at %08lx", site.operand);
            return;
        }
    }
    if (memcmp((void*)0x488083, "\xb9\x20\x00\x00\x00", 5) ||
        memcmp((void*)0x488096, "\x83\xc0\x36", 3)) {
        LOG("sun: unexpected seed price layout");
        return;
    }
    BYTE* begin = (BYTE*)sites[0].operand;
    size_t size = sites[std::size(sites)-1].operand + sizeof brianne12 - sites[0].operand;
    DWORD old, unused;
    if (!VirtualProtect(begin, size, PAGE_EXECUTE_READWRITE, &old)) {
        LOG("sun: could not update price and total fonts");
        return;
    }
    for (auto& site : sites) memcpy((void*)site.operand, &brianne12, sizeof brianne12);
    // Center the taller figures in the price strip. Leave one extra
    // pixel of clearance on the left for wide prices such as 250+.
    *(BYTE*)0x488084 = 33; // right edge, before the sun sprite
    *(BYTE*)0x488098 = 52; // baseline before ascent
    VirtualProtect(begin, size, old, &unused);
    FlushInstructionCache(GetCurrentProcess(), begin, size);
    LOG("sun: packet cost and bank total use BrianneTod12");
}

#include "achievement_assets.h"
#include "achievement_rules.h"
#include "achievement_ui.h"
#ifdef LEAFVZ_QA_SUITE
#include "qa_achievements.h"
#endif

static DWORD WINAPI Worker(void*) {
    LOG("LeafVZ %s worker start, sens=%ld", LEAFVZ_VERSION, g_sensC);
    LOG("language: %s", LangIsZh() ? "zh-CN" : "en");
    LangApplyStartup();
    InstallSunFonts();
    PatchSixRowBackgrounds();
    PatchR6E();
    PatchFlood();
    PatchMG6E();
    PatchAquariumMushroomBackgroundPresentation();
    PatchAqePoolRowLogic();
    { char v[8] = {0}; if (GetEnvironmentVariableA("PVZ_NO_TITLE", v, 8)) g_noTitleHook = 1; }
    InstallBattleHooks();
    PatchMoonGame();
    PatchMoonGame2();
    InstallChallengeFont6();
    InstallSeedTooltip();
    InstallAlmanacInfoFont();
    PatchChallengeLimit74();
    RefreshChallengeNames();
    PatchChallengeTrophyCount();
    PatchSurvivalPageLayout();
    PatchLongSurvivalTitleSplit();
    InstallHooks();
    Adv6xInstallHooks();
    Ach::install();
    CursorInit();
    DebugInit();
    if (g_tecPause) TecPatchBlob(1);
    for (int i = 0; i < 300; i++) {
        if (GetModuleHandleA("ddraw.dll")) break;
        Sleep(30);
    }
    Sleep(50);
    {
        char v[8] = {0};
        if (GetEnvironmentVariableA("PVZ_NO_BLT", v, 8)) g_noBlt = 1;
        if (GetEnvironmentVariableA("PVZ_NO_OVERLAY", v, 8)) g_noOverlay = 1;
        if (GetEnvironmentVariableA("PVZ_NO_TITLE", v, 8)) g_noTitleHook = 1;
    }
    if (!g_noBlt) TryHookDirectDraw();
    EnsureGdiplus();
    if (!g_noOverlay) CreateOverlay();
    WNDCLASSEXW wc = { 0 };
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = LoopProc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"PvZOptLoop";
    RegisterClassExW(&wc);
    HWND loop = CreateWindowExW(0, L"PvZOptLoop", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, wc.hInstance, NULL);
    SetTimer(loop, 1, 25, NULL);
    LOG("overlay=%p loop=%p input=window-local", g_overlay, loop);
    MSG msg;
    while (!g_closing && GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_TIMER) { if (g_closing) break; MaybeApplySavedSize(); UpdateOverlay(); continue; }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
#ifdef LEAFVZ_QA
        if (!QaIsolate()) return FALSE;
#endif
        // The engine frees BASS before destroying its window. The subclass
        // and other process-wide callbacks must remain valid through teardown.
        HMODULE pinned = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_PIN,
                                reinterpret_cast<LPCWSTR>(h), &pinned))
            return FALSE;
        DWORD s = RegGetDword(L"MouseSensitivity", 100);
        if (s >= 10 && s <= 400) g_sensC = (LONG)s;
        g_savedW = RegGetDword(L"WindowW", 0);
        g_savedH = RegGetDword(L"WindowH", 0);
        g_stretch = (RegGetDword(L"Layout", 0) & 1) ? 1 : 0;
        g_tecPause = (RegGetDword(L"TecPause", 0) & 1) ? 1 : 0;
        g_language = (RegGetDword(L"LeafVZLanguage", 0) == 1) ? 1 : 0;
        SelectorArt::Install();
        LangInstallFileRedirect();
        DebugLoadSaved();
        InstallCreateWindowDetour("SetWindowPos", (void*)&HookSetWindowPos, (void**)&g_swpTramp);
        {
            HWND w0 = FindGameWindowAny();
            LOG("at dll load: gamewindow=%p", (void*)w0);
            if (w0) {
                g_game = w0;
                if (g_savedW >= 320 && g_savedW <= 8000 && g_savedH >= 240 && g_savedH <= 8000 &&
                    RegGetDword(L"ScreenMode", 0) == 0) {
                    ApplyWindowSize((int)g_savedW, (int)g_savedH);
                    LOG("early window %p resized before it is shown", (void*)w0);
                }
                EnsureSubclass();
            }
        }
        {
            DWORD r = RegGetDword(L"WindowRatio", 0xFFFFFFFF);
            DWORD ww = RegGetDword(L"WindowW", 0), wh = RegGetDword(L"WindowH", 0);
            if (r == 0xFFFFFFFF) {
                if (ww >= 320 && wh >= 240) r = (DWORD)RatioFromSize((int)ww, (int)wh);
                else r = 0;
            }
            if (r >= (DWORD)kNumRatios) r = 0;
            g_ratio = (LONG)r;
            if (wh >= 240) g_sel = (LONG)FindPixelIndex((int)wh);
        }
        CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    }
    return TRUE;
}
