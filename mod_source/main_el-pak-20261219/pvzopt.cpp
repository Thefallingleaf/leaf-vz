// PvZ 1.0.0.1051 options-dialog mod:
//   * mouse sensitivity row (slider + numeric box)
//   * window size dropdown (windowed only)
//   * scrollable settings list
// Injected as bass.dll proxy.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <windowsx.h>
#include <ddraw.h>
#include <objidl.h>
#include <propidl.h>
#include <gdiplus.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <shlobj.h>

#define LEAFVZ_VERSION "alpha2.0.0.2-dev"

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
}
void* g_trampoline = NULL;
void* g_trampoline2 = NULL;
void* g_daTrampoline = NULL;

using namespace Gdiplus;
#include "embedded/font24-data.h"
#include "embedded/font18-data.h"
#include "embedded/font15-data.h"
#include "embedded/sbstrings.h"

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
static const int kRowTecPause = 304;                        // our TEC PAUSE checkbox row

static const int kViewX0 = 92, kViewX1 = 340;
static const int kViewY0 = 96, kViewY1 = 254;
static const int kContentH = 9 * kRowPitch + 8;            // 242 (extra 8 so the last checkbox box fits fully)
static const int kScrollMax = kContentH - (kViewY1 - kViewY0);

static const int kSliderX = 199, kSliderW = 73,  kSliderH = 32;   // same length as the original 12/2 layout
static const int kLabelX = 186;
static const int kBoxW = 52, kBoxH = 26, kBoxX = 278;
static const int kComboX = 199, kComboW = 135, kComboH = 24;
static const int kTecCheckX = 284, kTecCheckW = 46, kTecCheckH = 45;   // native Checkbox image size
static const int kTecCheckDy = 0;       // no shift; kContentH carries the extra 8 for a full box fit
static const int kTecBoxTop = 1, kTecBoxBottom = 33;   // visible box inside the 46x45 image (measured)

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
static volatile LONG g_tecPause = 0;      // TEC PAUSE option (checkbox checked)
static volatile LONG g_ownResize = 0;      // our own SetWindowPos: the size hook must not override it
static volatile LONG g_disableLayout = 0;
static int g_noBlt = 0, g_noOverlay = 0;
static volatile LONG g_uiVisible = 0;
static volatile LONG g_pendingScroll = -1; /* wheel scroll requested by the hook thread, applied in Draw */      /* our rows are painted into the game's own frame */

static volatile LONG g_canvasW = 1068, g_canvasH = 600;
static double g_scaleX = 1.0, g_scaleY = 1.0;
static LRESULT CALLBACK HookWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp);
static void EnsureSubclass();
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
static volatile LONG g_closing = 0;          // window got WM_CLOSE; ignore the mouse while it shuts down
static void* g_boxWidget = NULL;      /* native widget drawing the sensitivity number box */
static void* g_boxVt = NULL;          /* our copied vtable (Slider table + own Draw) */
static void* g_sliderVt = NULL;       /* copied Slider vtable with a no-op deleting dtor */
static void* g_comboWidgets[3] = { NULL, NULL, NULL };   /* ratio / pixel / layout dropdown boxes */
static void* g_comboVt = NULL;        /* copied Slider vtable with our ComboDraw */
static void* g_lawnApp = NULL;        /* LawnApp* (from global 0x6a73d4) */
static void* g_board = NULL;          /* current Board* (found via app scan) */
static int g_moonMode = 0;            /* set by the StartChallenge stub for the Moon entry */
static int g_noTitleHook = 0;         /* PVZ_NO_TITLE=1 diagnostic */

static DWORD g_lastMoonDraw = 0;      /* tick of the last forced night-roof background draw */
static const char* g_origSeq15Name = NULL;   /* original name pointer of def record 14 (seq15) */
static const char* g_origSeq12Name = NULL;   /* original name pointer of def record 11 (seq12) */
static const char* g_origSeq11Name = NULL;   /* original name pointer of def record 10 (seq11) */
static void* g_labelFont = NULL;      /* font used for the challenge tile labels (big or small per tile) */
static void* g_bigLabelFont = NULL;   /* FONT_BRIANNETOD12 (original label font) */
static void* g_smallLabelFont = NULL; /* FONT_TINYBOLD (used only for the long MGE title) */
static void* g_barWidget = NULL;      /* native scrollbar widget */
static void* g_barVt = NULL;          /* copied Slider vtable with our BarDraw */
static void* g_labelWidgets[5] = { NULL, NULL, NULL, NULL, NULL };   /* MOUSE / WIN RATIO / PIXEL / LAYOUT / TEC PAUSE labels */
static void* g_tecCheck = NULL;       /* native Sexy::Checkbox widget of the TEC PAUSE row */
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
        LOG("TEC PAUSE: unexpected code at 0x4526D2 (%02X %02X %02X %02X %02X)", op[0], op[1], op[2], op[3], op[4]);
        return;
    }
    unsigned char* imm = op + 1;
    DWORD old;
    if (VirtualProtect(imm, 1, PAGE_EXECUTE_READWRITE, &old)) {
        unsigned char want = on ? 0x00 : 0x14;
        if (*imm != want) { *imm = want; LOG("TEC PAUSE: 0x4526D3 = %02X", want); }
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
    if (g_tecCheck) *(unsigned char*)((char*)g_tecCheck + 0x90) = (unsigned char)(nv ? 1 : 0);
    InterlockedExchange(&g_forceRender, 1);
    LOG("TEC PAUSE: option %s (slow=%d pause=%d)", nv ? "ON" : "OFF",
        (int)*(unsigned char*)0x6A9EAA, (int)*(unsigned char*)0x6A9EAB);
}
static void TecHotkeyToggle(int which) {               /* 0 = space, 1 = ctrl */
    void* app = *(void**)0x6A9EC0;                     /* gLawnApp */
    if (!app || IsBadReadPtr(app, 0x800)) return;
    if (!*(void**)((char*)app + 0x768)) return;        /* only while a level (Board) is active */
    unsigned char* f = (unsigned char*)(which ? 0x6A9EAA : 0x6A9EAB);
    *f ^= 1;
    LOG("TEC PAUSE: %s -> %d", which ? "slow(ctrl)" : "pause(space)", (int)*f);
}
/* the native Checkbox draws itself outside our viewport clip, so it must be hidden
   unless its visible box lies completely inside the list viewport (same rule for
   the row label / click area). */
static bool TecRowVisible(void) {
    int wy = kRowTecPause + (int)g_dy - (int)g_scroll + kTecCheckDy;
    return (wy + kTecBoxTop >= kViewY0) && (wy + kTecBoxBottom <= ViewBottom());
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
    void* ws[6] = { g_testSlider, g_boxWidget, g_comboWidgets[0], g_comboWidgets[1], g_comboWidgets[2], g_tecCheck };
    for (int i = 0; i < 6; i++) {
        void* w = ws[i];
        if (!w || IsBadReadPtr(w, 0x40)) continue;
        LONG x = *(LONG*)((char*)w + 0x30), y = *(LONG*)((char*)w + 0x34);
        LONG ww = *(LONG*)((char*)w + 0x38), hh = *(LONG*)((char*)w + 0x3C);
        if (lx >= x && lx < x + ww && ly >= y && ly < y + hh) return true;
    }
    return false;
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
        { static const int rowBase[3] = { kRowRatio, kRowPixel, kRowLayout };
          for (int k = 0; k < 3; k++) {
              void* w = g_comboWidgets[k];
              if (!w || !WidgetInChildren(self, w)) continue;
              int yy = rowBase[k] + (int)g_dy - (int)g_scroll + 4;
              SafeResize(w, kComboX, yy, kComboW, kComboH);
              *(unsigned char*)((char*)w + 0x54) = (yy + kComboH > kViewY0 && yy < ViewBottom()) ? 1 : 0;
          } }
        if (g_barWidget && WidgetInChildren(self, g_barWidget)) {
            SafeResize(g_barWidget, kBarX, kViewY0, kBarW, ViewBottom() - kViewY0);
            *(unsigned char*)((char*)g_barWidget + 0x54) = ScrollMax() > 0 ? 1 : 0;
        }
        { static const int rowBase[5] = { kRowMouse, kRowRatio, kRowPixel, kRowLayout, kRowTecPause };
          for (int k = 0; k < 5; k++) {
              void* w = g_labelWidgets[k];
              if (!w || !WidgetInChildren(self, w)) continue;
              *(LONG*)((char*)w + 0x34) = rowBase[k] + (int)g_dy - (int)g_scroll + 24;
          } }
        if (g_tecCheck && WidgetInChildren(self, g_tecCheck)) {
            int ty = kRowTecPause + (int)g_dy - (int)g_scroll + kTecCheckDy;
            SafeResize(g_tecCheck, kTecCheckX, ty, kTecCheckW, kTecCheckH);
            *(unsigned char*)((char*)g_tecCheck + 0x54) = TecRowVisible() ? 1 : 0;
        }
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
static void CanvasBox(HWND h, RECT* out) {
    out->left = out->top = out->right = out->bottom = 0;
    RECT cr;
    if (!GetClientRect(h, &cr) || cr.right <= 0 || cr.bottom <= 0) return;
    out->right = cr.right; out->bottom = cr.bottom;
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
static int  g_esBgChoice = 0;       /* 0..9 public backgrounds, 10 Day-6Rows, 11 Night-6Rows */
static volatile LONG g_esCreateBgActive = 0;  /* 1 while a manager-created board is initializing */
static void* g_sbBgExtraImages[2] = { 0, 0 }; /* 5077 IMAGE_BACKGROUND7/8 handles */
static char g_sbBgName7[] = "IMAGE_BACKGROUND7";
static char g_sbBgName8[] = "IMAGE_BACKGROUND8";
/* The 5077 resource manifest registers IMAGE_BACKGROUND7/8 and ships
   images/background7.jpg + background8.jpg. The base main.pak manifest does not
   contain those two entries; the base engine only reads loose resources when
   main.pak is absent. The 6-row Create backgrounds therefore require the loose
   resource tree/manifest in the game directory (plus these two images). */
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
static HRESULT STDMETHODCALLTYPE BltHook(void* self, LPRECT dst, void* src, LPRECT srcRect, DWORD flags, LPDDBLTFX fx) {
    if (g_bltOrig && src && srcRect && g_game && IsWindow(g_game)) {
        /* the game recreates its DirectDraw surfaces when toggling fullscreen /
           windowed: identify the present by the full-canvas source rect, not by
           a cached surface pointer */
        if (srcRect->left == 0 && srcRect->top == 0 &&
            srcRect->right == g_canvasW && srcRect->bottom == g_canvasH) {
            if (g_presentSrc != src) { g_presentSrc = src; LOG("present surface -> %p", src); }
            RECT cr;
            POINT tl;
            if (GetClientRect(g_game, &cr)) {
                ClientOrigin(g_game, &tl);
                RECT box; CanvasBox(g_game, &box);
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
                if (d.left != tl.x || d.top != tl.y || d.right != tl.x + cr.right || d.bottom != tl.y + cr.bottom) {
                    /* letterbox: clear the bars so the previous frame does not stay there */
                    DDBLTFX cf;
                    ZeroMemory(&cf, sizeof(cf));
                    cf.dwSize = sizeof(cf);
                    cf.dwFillColor = 0;
                    RECT fr = { tl.x, tl.y, tl.x + cr.right, tl.y + cr.bottom };
                    g_bltOrig(self, &fr, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &cf);
                }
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
                return g_bltOrig(self, &d, src, &sr, flags, fx);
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
static Bitmap* g_patch = NULL;
static HBITMAP g_patchHbm = NULL;                      /* plain GDI bitmap: usable from any thread */
static int g_patchW = 0, g_patchH = 0;
static int g_patchX = 0, g_patchY = 0;
static double g_patchScale = 0.0;
static double g_patchSX = 0.0, g_patchSY = 0.0;
static volatile LONG g_patchStale = 0;   // dialog (re)opened or variant changed -> recapture top strip
static volatile LONG g_patchWaitTick = 0;  // when the patch was invalidated (wait for a stable frame)

static void EnsureGdiplus() {
    if (g_gdiReady) return;
    GdiplusStartupInput in;
    if (GdiplusStartup(&g_gdiToken, &in, NULL) == Ok) g_gdiReady = true;
}

static void DropPatch() {
    if (g_patch) { delete g_patch; g_patch = NULL; }
    if (g_patchHbm) { DeleteObject(g_patchHbm); g_patchHbm = NULL; }
    g_patchW = g_patchH = 0; g_patchScale = 0.0; g_patchSX = 0.0; g_patchSY = 0.0;
}

static void CapturePatch(double sx, double sy) {
    if (!g_game || !IsWindow(g_game)) return;
    int wpx = (int)(kDlgW * sx);
    int hpx = (int)(kViewY0 * sy) + 2;
    if (wpx < 8 || hpx < 8) return;
    RECT cr; POINT tl;
    if (!GetClientRect(g_game, &cr)) return;
    CanvasOrigin(&tl);
    int px = tl.x + (int)((g_dlgX) * sx);
    int py = tl.y + (int)((g_dlgY) * sy);
    int sx2 = px, sy2 = py;
    HDC screen = GetDC(NULL);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, wpx, hpx);
    HGDIOBJ old = SelectObject(mem, bmp);
    BitBlt(mem, 0, 0, wpx, hpx, screen, px, py, SRCCOPY);
    SelectObject(mem, old);
    if (g_patch) { delete g_patch; g_patch = NULL; }
    if (g_patchHbm) { DeleteObject(g_patchHbm); g_patchHbm = NULL; }
    g_patchHbm = bmp;
    g_patchW = wpx; g_patchH = hpx; g_patchSX = sx; g_patchSY = sy; g_patchX = sx2; g_patchY = sy2; LOG("patch captured at %d,%d %dx%d scroll=%ld", sx2, sy2, wpx, hpx, (long)g_scroll);
    DeleteDC(mem);
    ReleaseDC(NULL, screen);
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

static float GameTextWidth(const wchar_t* s, const unsigned char* adv) {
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

static void __thiscall LabelDraw(void* self, void* g) {
    (void)g;
    if (!g_presentSrc) return;
    void** svt = *(void***)g_presentSrc;
    if (!svt) return;
    HDC hdc = NULL;
    if (FAILED(((SurfGetDCFn)svt[17])(g_presentSrc, &hdc)) || !hdc) return;
    int kind = (int)*(DWORD*)((char*)self + 0x98);   /* 106..109 */
    {
        Graphics gr(hdc);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);
        gr.SetTextRenderingHint(TextRenderingHintAntiAlias);
        Matrix m(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
        gr.SetTransform(&m);
        { Region vc(RectF((REAL)kViewX0, (REAL)kViewY0, (REAL)(kViewX1 - kViewX0), (REAL)(ViewBottom() - kViewY0))); gr.SetClip(&vc); }
        float rx = (float)*(LONG*)((char*)self + 0x30);
        float by = (float)*(LONG*)((char*)self + 0x34);
        bool windowed = g_game && (GetWindowLongPtrW(g_game, GWL_STYLE) & WS_CAPTION) != 0;
        if (kind == 106) DrawLabel(gr, L"MOUSE", rx, by, 18.0f, true);
        else if (kind == 107) DrawLabel(gr, L"WIN RATIO", rx, by, 18.0f, true, 0.75f);
        else if (kind == 108) DrawLabel(gr, L"PIXEL", rx, by, 18.0f, windowed);
        else if (kind == 109) DrawLabel(gr, L"LAYOUT", rx, by, 18.0f, true);
        else { if (TecRowVisible()) DrawLabel(gr, L"TEC PAUSE", rx, by, 18.0f, true, 0.75f); }
    }
    ((SurfReleaseDCFn)svt[26])(g_presentSrc, hdc);
}

static void __thiscall PatchDraw(void* self, void* g) {
    (void)self; (void)g;
    if (!g_patchHbm || g_scroll <= 0) return;
    if (!g_presentSrc) return;
    void** svt = *(void***)g_presentSrc;
    if (!svt) return;
    HDC hdc = NULL;
    if (FAILED(((SurfGetDCFn)svt[17])(g_presentSrc, &hdc)) || !hdc) return;
    {
        Graphics gr(hdc);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);
        Matrix m(1.0f, 0.0f, 0.0f, 1.0f, (REAL)g_dlgX, (REAL)g_dlgY);
        gr.SetTransform(&m);
        Bitmap pb(g_patchHbm, NULL);
        gr.DrawImage(&pb, RectF(0.0f, 0.0f, (REAL)kDlgW, (REAL)kViewY0),
                     0, 0, g_patchW, g_patchH, UnitPixel);
    }
    ((SurfReleaseDCFn)svt[26])(g_presentSrc, hdc);
}

static void __thiscall ListDraw(void* self, void* g) {
    (void)self; (void)g;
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
    if (listOpen != 1 && listOpen != 2 && listOpen != 3) return;
    int baseRow, count, cur, gx, gy, gw, gh, gc;
    if (listOpen == 1) { baseRow = kRowRatio; count = kNumRatios; cur = (int)g_ratio; }
    else if (listOpen == 2) { baseRow = kRowPixel; count = kNumPixels; cur = sel; }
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
        FontFamily fam(L"Georgia");
        Font f(&fam, 14.5f, FontStyleBold, UnitPixel);
        StringFormat sf;
        sf.SetAlignment(StringAlignmentCenter);
        sf.SetLineAlignment(StringAlignmentCenter);
        SolidBrush fg(Color(255, 226, 214, 140));
        const wchar_t* txt = (listOpen == 1) ? kRatios[i].label
                            : (listOpen == 2) ? PixelLabel((int)g_ratio, kPixelH[i])
                            : kLayoutLabels[i];
        g.DrawString(txt, -1, &f, RectF(lx, iy, lw, (REAL)kListH), &sf, &fg);
    }
}

static void DrawContent(Graphics& g, int scroll, bool windowed, int listOpen, int sel) {
    // opaque patch hiding rows scrolled above the viewport
    if (scroll > 0 && g_patchHbm) {
        Bitmap pb(g_patchHbm, NULL);
        g.DrawImage(&pb, RectF((REAL)(kViewX0 - 4), 0.0f, (REAL)(kViewX1 - kViewX0 + 24), (REAL)kViewY0),
                    0, 0, g_patchW, g_patchH, UnitPixel);
    }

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

    // ---- TEC PAUSE row (label + native Checkbox widget)
    int ty = kRowTecPause + dy - scroll;
    if (ty > kViewY0 - 40 && ty < ViewBottom()) {
        DrawLabel(g, L"TEC PAUSE", (float)kLabelX, (float)(ty + 24), 18.0f, true, 0.75f);
    }

    g.ResetClip();

    /* the scrollbar is a native widget now (BarDraw) */

    // ---- dropdown list (WIN RATIO / PIXEL / LAYOUT)
    if (listOpen == 1 || listOpen == 2 || listOpen == 3) DrawList(g, listOpen, sel, scroll);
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
static RECT g_overlayScreen = { 0, 0, 0, 0 };

static void ScrollTo(int s) {
    /* keep the viewport clean: do not scroll until the top-strip patch has
       been captured again (otherwise the game rows scrolled out stay visible) */
    if (!g_patchHbm && s != 0) return;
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
    }
    // TEC PAUSE checkbox?
    {
        int ty = kRowTecPause + g_dy - scroll + kTecCheckDy;
        if (TecRowVisible() && x >= kTecCheckX && x < kTecCheckX + kTecCheckW && y >= ty && y < ty + kTecCheckH) {
            ToggleTecPauseOption();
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
        }
        // TEC PAUSE checkbox?
        {
            int ty = kRowTecPause + g_dy - scroll + kTecCheckDy;
            if (TecRowVisible() && x >= kTecCheckX && x < kTecCheckX + kTecCheckW && y >= ty && y < ty + kTecCheckH) {
                ToggleTecPauseOption();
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
    const unsigned char* adv = (sz == 24) ? kfont24Adv : (sz == 18 ? kfont18Adv : kfont15Adv);
    float w = 0;
    for (const wchar_t* p = s; *p; ++p) {
        int c = *p;
        if (c < 0 || c > 255) continue;
        int a = adv[c];
        if (a > 0) w += a; else if (c == 32) w += 8;
    }
    return w;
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
            int ln = n - 4; if (ln > 60) ln = 60;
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

/* runs on the game thread (from HookWndProc, WM_APP+0x52): starts the free-save challenge (seq 13).
   g_esPath is the file GetSavedGameName will return while g_esFreeOn is set. */
static void EsStartChallengeNow(int isNew) {
    if (!isNew) InterlockedExchange(&g_esCreateBgActive, 0);
    if (!g_esApp) g_esApp = g_lawnApp;
    if (!g_esApp) { EsMsgSet("no app pointer"); return; }
    void* app = g_esApp;
    LOG("freesave: start %s via StartChallenge(13) file=%s", isNew ? "new" : "load", g_esPath);
    /* 5077 New_SelectBoard after its wait: call 0x44FD00 to clear the challenge
       screen, then StartChallenge(0x0D, arg2) with arg2=0 for create / 1 for
       load.  Calling ChallengeScreen::ButtonPress(212) on a recreated screen
       entered a modal wait that never pumped/drew the board; the direct call is
       what the 5077 manager does. */
    ModeNote(NULL, 13);   /* resets g_moonMode/titles; g_esKeepFree preserves g_esFreeOn */
    __asm__ __volatile__(
        "movl %0, %%esi\n\t"
        "movl $0x44fd00, %%eax\n\t"
        "call *%%eax\n\t"
        :: "r"(app) : "eax", "ecx", "edx", "esi", "memory");
    int loadArg = isNew ? 0 : 1;   /* StartChallenge arg2: 0=new, 1=load */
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
    if (isNew && b && !IsBadReadPtr(b, 0x5600)) {
        EsApplyToBoard(b);
    }
}
/* request helper: callable from the low-level input hooks (NOT the game thread) - it only posts */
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
        EsText(g, kEsZombNames[i], (float)x + 30.0f, (float)y + 2.0f, false, 0.9f, white, false);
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
//  mouse / keyboard hooks
// ---------------------------------------------------------------------------
static HHOOK g_llMouse = NULL;
static HHOOK g_llKb = NULL;
static POINT g_lastPos;
static bool g_haveLast = false;
static POINT g_virtual;
static double g_accX = 0.0, g_accY = 0.0;

static bool PointerOverOverlay(POINT p) {
    return g_overlay && g_overlayScreen.right > g_overlayScreen.left &&
           p.x >= g_overlayScreen.left && p.x < g_overlayScreen.right &&
           p.y >= g_overlayScreen.top && p.y < g_overlayScreen.bottom;
}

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
        if (strcmp(key, kSbTrTable[i].key) == 0) return kSbTrTable[i].val;
    return key;
}
extern "C" void SbTranslateKeyC(const char* key, void* dest) {
    if (!dest) return;
    if (!key) { SbSetString(dest, ""); return; }
    for (int i = 0; i < kSbTrTableCount; i++) {
        if (strcmp(key, kSbTrTable[i].key) == 0) {
            SbSetString(dest, kSbTrTable[i].val);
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

static int g_sbBgSel[12] = { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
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
    if (s && s[0]) SbTextWhite(g, x + 10, y + 30, s, font, 0, 0);
}
static int SbBgSelected(void) {
    for (int i = 0; i < 12; i++) if (g_sbBgSel[i]) return i;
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
static int SbGridCount(int id) { return id == 0 ? 12 : 33; }
static int* SbGridState(int id, int i) { return id == 0 ? &g_sbBgSel[i] : &g_sbZombSel[i]; }
static const char* SbGridLabel(int id, int i) { return id == 0 ? kSbBgKeys[i] : kSbZombNames[i]; }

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
            SbTextWhite(g, 70, ty, g_esNames[idx], listFont, 0, 0);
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
static void SbOpenNameDialog(void* app, int mode, const char* initial, const char* prompt, const char* title, int limit) {
    if (!app) return;
    LOG("sb: open NameDialog mode=%d prevMode=%d init='%s' limit=%d", mode, g_sbDialogMode, initial ? initial : "", limit);
    if (g_sbDialogInitialValid) { SbDestroySexyString(g_sbDialogInitial); g_sbDialogInitialValid = 0; }
    SbSetString(g_sbDialogInitial, initial ? initial : "");
    g_sbDialogInitialValid = 1;
    g_sbDialogPrompt = prompt;
    g_sbDialogTitle = title;
    g_sbDialogLimit = limit;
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
    for (int i = 0; i < 12; i++) if (g_sbBgSel[i]) return i;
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
    if (mode == 1) {
        char path[400];
        EsMakeFullPath(text, path, sizeof(path));
        if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
            LOG("sb: name conflict '%s'", text);
            return SbQueueNameDialogError(SbResolveKey("[ELSELECT_RENAME_AGAIN_TITLE]"), SbResolveKey("[ELSELECT_RENAME_AGAIN_BODY]"));
        }
        int n = (int)strlen(text); if (n > 15) n = 15;
        memcpy(g_sbName, text, n); g_sbName[n] = 0;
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
                for (int i = 0; i < 12; i++) if (i != h.cell) g_sbBgSel[i] = 0;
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
        int n = (int)strlen(cur); if (n > limit) n = limit;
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
    __asm__ __volatile__(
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
static LRESULT CALLBACK MouseProc(int code, WPARAM wp, LPARAM lp) {
    if (code != HC_ACTION) return CallNextHookEx(g_llMouse, code, wp, lp);
    if (g_esOpen) return CallNextHookEx(g_llMouse, code, wp, lp);   /* manager input is handled in HookWndProc (game thread) */
    if (wp == WM_MOUSEWHEEL && g_uiVisible && g_dlgSelf && DlgAlive((void*)(DWORD_PTR)g_dlgSelf) && (GetTickCount() - (DWORD)g_lastDrawTick) < 150) {
        MSLLHOOKSTRUCT* mw = (MSLLHOOKSTRUCT*)lp;
        RECT r = g_overlayScreen;
        int lx = (int)((mw->pt.x - r.left) / (g_scaleX > 0 ? g_scaleX : 1.0));
        int ly = (int)((mw->pt.y - r.top) / (g_scaleY > 0 ? g_scaleY : 1.0));
        if (lx >= kViewX0 && lx < kViewX1 && ly >= kViewY0 && ly < ViewBottom()) {
            int delta = (short)HIWORD(mw->mouseData);
            /* do not touch the widgets from the hook thread (the game is drawing);
               the request is applied at the start of the dialog's next Draw */
            LONG s = g_scroll + (delta > 0 ? -12 : 12);
            if (s < 0) s = 0;
            if (s > ScrollMax()) s = ScrollMax();
            InterlockedExchange(&g_pendingScroll, s);
            if (g_game && IsWindow(g_game)) PostMessageW(g_game, WM_APP + 0x51, 0, 0);
            return 1;
        }
    }
    if (g_editing && wp == WM_LBUTTONDOWN) {
        MSLLHOOKSTRUCT* m = (MSLLHOOKSTRUCT*)lp;
        if (!PointerOverOverlay(m->pt)) EditFinish(true);
    }
    if (wp != WM_MOUSEMOVE) return CallNextHookEx(g_llMouse, code, wp, lp);
    MSLLHOOKSTRUCT* m = (MSLLHOOKSTRUCT*)lp;
    LONG sens = g_sensC;
    if (sens == 100 || !g_game || !IsWindow(g_game) || IsIconic(g_game) ||
        (g_closing && (LONG)(GetTickCount() - (DWORD)g_closing) < 15000) ||
        !IsWindowVisible(g_game) || !IsWindowEnabled(g_game) ||
        g_dragging || g_editing ||
        GetAncestor(GetForegroundWindow(), GA_ROOT) != g_game) {

        g_haveLast = false;
        return CallNextHookEx(g_llMouse, code, wp, lp);
    }
    RECT cr; POINT tl;
    if (!GetClientRect(g_game, &cr)) { g_haveLast = false; return CallNextHookEx(g_llMouse, code, wp, lp); }
    ClientOrigin(g_game, &tl);
    if (m->pt.x < tl.x || m->pt.y < tl.y || m->pt.x >= tl.x + cr.right || m->pt.y >= tl.y + cr.bottom) {
        g_haveLast = false;
        return CallNextHookEx(g_llMouse, code, wp, lp);
    }
    {
        HWND under = WindowFromPoint(m->pt);
        if (under && under != g_overlay) {
            HWND uroot = GetAncestor(under, GA_ROOT);
            if (uroot != g_game && uroot != g_overlay) {
                g_haveLast = false;
                return CallNextHookEx(g_llMouse, code, wp, lp);
            }
        }
    }
    if (!g_haveLast) {
        /* first move after re-entering: let the system apply it once, and use
           the resulting position as the new baseline */
        g_lastPos = m->pt;
        g_virtual = m->pt;
        g_accX = 0.0; g_accY = 0.0;
        g_haveLast = true;
        return CallNextHookEx(g_llMouse, code, wp, lp);
    }
    {
        /* If something else moved the pointer since our last event (the game
           itself warps the cursor, a remote-desktop tool, a failed SetCursorPos,
           ...), re-baseline instead of applying the whole jump * sensitivity as
           a phantom delta - that is what made the cursor fly around wildly
           after the game warped it while shutting down. */
        POINT cur;
        if (GetCursorPos(&cur) && (cur.x != g_lastPos.x || cur.y != g_lastPos.y)) {
            g_virtual = cur;
            g_lastPos = cur;
            g_accX = 0.0; g_accY = 0.0;
        }
        POINT d = { m->pt.x - g_lastPos.x, m->pt.y - g_lastPos.y };
        if (d.x == 0 && d.y == 0) return 1;
        double f = (double)sens / 100.0;
        /* keep the fractional remainder, otherwise slow (1px) moves are rounded
           away and the cursor feels stuck */
        double fx = d.x * f + g_accX;
        double fy = d.y * f + g_accY;
        LONG ix = (LONG)fx;
        LONG iy = (LONG)fy;
        if (fx < 0 && ix > fx) ix--;
        if (fy < 0 && iy > fy) iy--;
        g_accX = fx - (double)ix;
        g_accY = fy - (double)iy;
        g_virtual.x += ix;
        g_virtual.y += iy;
        SetCursorPos(g_virtual.x, g_virtual.y);
        POINT now;
        GetCursorPos(&now);
        g_virtual = now;
        /* the system cursor is now where we put it, so the next relative move
           must be measured from here (previously we kept the raw point, which
           made the effective sensitivity decay to zero -> cursor barely moved) */
        g_lastPos = now;
        return 1;
    }
}

static LRESULT CALLBACK KbProc(int code, WPARAM wp, LPARAM lp) {
    if (g_esOpen) return CallNextHookEx(g_llKb, code, wp, lp);   /* manager input is handled in HookWndProc (game thread) */

    if (code != HC_ACTION || !g_editing) return CallNextHookEx(g_llKb, code, wp, lp);
    KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lp;
    UINT vk = k->vkCode;
    bool down = (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN);
    if (!down) {
        if (vk >= '0' && vk <= '9') return 1;
        if (vk == VK_OEM_PERIOD || vk == VK_DECIMAL || vk == VK_BACK || vk == VK_RETURN || vk == VK_ESCAPE) return 1;
        return CallNextHookEx(g_llKb, code, wp, lp);
    }
    bool isDigit = (vk >= '0' && vk <= '9') || (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9);
    bool isDot = (vk == VK_OEM_PERIOD || vk == VK_DECIMAL);
    bool isBack = (vk == VK_BACK);
    bool isEnter = (vk == VK_RETURN);
    bool isEsc = (vk == VK_ESCAPE);
    if (isDigit) {
        if (vk >= VK_NUMPAD0) EditAppend((char)('0' + (vk - VK_NUMPAD0)));
        else EditAppend((char)vk);
    } else if (isDot) EditAppend('.');
    else if (isBack) EditBackspace();
    else if (isEnter) EditFinish(true);
    else if (isEsc) EditFinish(false);
    if (isDigit || isDot || isBack || isEnter || isEsc) return 1;
    return CallNextHookEx(g_llKb, code, wp, lp);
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
    static const int rowBase[5] = { kRowMouse, kRowRatio, kRowPixel, kRowLayout, kRowTecPause };
    if (!g_labelWidgets[0]) {
        for (int k = 0; k < 5; k++) {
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
    static const int rowBase[3] = { kRowRatio, kRowPixel, kRowLayout };
    for (int k = 0; k < 3; k++) {
        void* mem = pnew(0xB8);
        if (!mem) return;
        memcpy(mem, music, 0xB8);
        *(void**)mem = g_comboVt;
        *(DWORD*)((char*)mem + 0x98) = (DWORD)(102 + k);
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

/* create the TEC PAUSE checkbox through the game's own checkbox factory 0x456860
   (same helper NewOptionsDialog uses: allocates 0xEC, Checkbox ctor, checked flag).
   id is ours, listener NULL (we handle the click ourselves in our window proc). */
static void AddTecCheckbox(void* dlg) {
    if (g_tecCheck || !dlg) return;
    typedef void* (__cdecl *MkCheckboxFn)(int, void*, int);
    MkCheckboxFn mk = (MkCheckboxFn)0x456860;
    void* mem = mk(0x7E, NULL, g_tecPause ? 1 : 0);
    if (!mem) { LOG("TEC PAUSE: checkbox create failed"); return; }
    DWORD* sent = *(DWORD**)((char*)dlg + 8);
    if (!sent) return;
    NewFn pnew = (NewFn)0x61c130;
    DWORD* node = (DWORD*)pnew(12);
    if (!node) return;
    node[0] = (DWORD)(DWORD_PTR)sent;
    node[1] = sent[1];
    node[2] = (DWORD)(DWORD_PTR)mem;
    ((DWORD*)(DWORD_PTR)sent[1])[0] = (DWORD)(DWORD_PTR)node;
    sent[1] = (DWORD)(DWORD_PTR)node;
    {   /* the game's checkbox factory does not run WidgetContainer::AddWidget,
           so take the "manager"/"parent" link fields from the dialog's own
           Fullscreen checkbox (same class, already attached to this dialog) */
        void* tmpl = *(void**)((char*)dlg + kOffFull);
        if (tmpl && !IsBadReadPtr(tmpl, 0x40)) {
            *(void**)((char*)mem + 0x10) = *(void**)((char*)tmpl + 0x10);
            *(void**)((char*)mem + 0x14) = *(void**)((char*)tmpl + 0x14);
        }
    }
    *(LONG*)((char*)mem + 0x30) = kTecCheckX;
    *(LONG*)((char*)mem + 0x34) = kRowTecPause + (int)g_dy - (int)g_scroll + kTecCheckDy;
    *(LONG*)((char*)mem + 0x38) = kTecCheckW;
    *(LONG*)((char*)mem + 0x3C) = kTecCheckH;
    *(unsigned char*)((char*)mem + 0x54) = 1;
    *(unsigned char*)((char*)mem + 0x90) = (unsigned char)(g_tecPause ? 1 : 0);
    g_tecCheck = mem;
    LOG("TEC PAUSE: native checkbox widget %p created (checked=%d)", mem, (int)g_tecPause);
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
        if ((LONG)g_dy != newDy) InterlockedExchange(&g_patchStale, 1);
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
            InterlockedExchange(&g_patchStale, 1);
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
                if (g_comboWidgets[0] && !hadc) { g_comboWidgets[0] = g_comboWidgets[1] = g_comboWidgets[2] = NULL; }
                if (!g_comboWidgets[0]) AddComboWidgets(self);
                { static const int rowBase[3] = { kRowRatio, kRowPixel, kRowLayout };
                  for (int k = 0; k < 3; k++) if (g_comboWidgets[k]) *(LONG*)((char*)g_comboWidgets[k] + 0x34) = rowBase[k] + (int)g_dy - (int)g_scroll + 4; }
                bool hadr = g_barWidget && WidgetInChildren(self, g_barWidget);
                if (g_barWidget && !hadr) g_barWidget = NULL;
                if (!g_barWidget) AddBarWidget(self);
                if (g_barWidget) *(unsigned char*)((char*)g_barWidget + 0x54) = ScrollMax() > 0 ? 1 : 0;
                bool hadl = g_listWidget && WidgetInChildren(self, g_listWidget);
                if (!hadl) {
                    g_labelWidgets[0] = g_labelWidgets[1] = g_labelWidgets[2] = g_labelWidgets[3] = g_labelWidgets[4] = NULL;
                    g_patchWidget = NULL; g_listWidget = NULL;
                    AddExtraWidgets(self);
                }
                bool hadt = g_tecCheck && WidgetInChildren(self, g_tecCheck);
                if (g_tecCheck && !hadt) g_tecCheck = NULL;
                if (!g_tecCheck) AddTecCheckbox(self);
                if (g_tecCheck) { *(LONG*)((char*)g_tecCheck + 0x34) = kRowTecPause + (int)g_dy - (int)g_scroll + kTecCheckDy;
                                  *(unsigned char*)((char*)g_tecCheck + 0x54) = TecRowVisible() ? 1 : 0;
                                  *(unsigned char*)((char*)g_tecCheck + 0x90) = (unsigned char)(g_tecPause ? 1 : 0); }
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
    double sc = sy;
    g_overlayScreen.left = x; g_overlayScreen.top = y;
    g_overlayScreen.right = x + w; g_overlayScreen.bottom = y + h;
    static RECT last = { -1, -1, -1, -1 };
    static int lastScroll = -1, lastSens = -1, lastList = -1, lastEdit = -1, lastSel = -1, lastRatio = -1;
    /* top-strip patch: only capture once the dialog geometry has been stable
       for a moment AND the game has actually redrawn there; capturing during a
       resolution switch grabbed pixels of the wrong frame (the green/blue
       rectangle glitch). While the geometry is moving, scroll back to the top
       so the capture sees a clean background. */
    {
        bool drop = false;
        if (g_patchStale) { InterlockedExchange(&g_patchStale, 0); drop = true; }
        if (g_patchHbm && (g_patchSX != sx || g_patchSY != sy)) drop = true;
        if (g_patchHbm && (g_patchX != tl.x + (int)((g_dlgX) * sx) || g_patchY != tl.y + (int)(g_dlgY * sy))) drop = true;
        if (drop) {
            LOG("patch dropped scroll=%ld", (long)g_scroll);
            DropPatch();
            InterlockedExchange(&g_patchWaitTick, (LONG)now);
            if (g_scroll) ScrollTo(0);
        }
        if (!g_patchHbm && g_scroll == 0 &&
            (now - (DWORD)g_patchWaitTick) > 300 &&
            (now - (DWORD)g_lastDrawTick) < 80) {
            CapturePatch(sx, sy);
        }
    }
    /* the rows are painted straight into the game's own frame (see
       CompositeIntoBackbuffer): there is no separate window to update here */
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
static unsigned char* g_gcpFn = NULL;
static int g_gcpLen = 0;
static unsigned char g_gcpOrig[16];
static volatile LONG g_sawWindow = 0;    /* the game window has existed once */
static volatile LONG g_winGoneTick = 0;  /* tick when it disappeared */
static volatile LONG g_noHooks = 0;      /* hooks dropped after the window died */
static volatile LONG g_restoreGcp = 0;   /* WM_CLOSE seen: put GetCursorPos back now */

static BOOL WINAPI HookGetCursorPos(LPPOINT pt) {
    if (!g_gcpTramp) return FALSE;
    BOOL r = g_gcpTramp(pt);
    if (!r || !pt) return r;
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
    g_gcpFn = fn; g_gcpLen = len;
    memcpy(g_gcpOrig, fn, len);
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

/* put user32!GetCursorPos back before the process goes away: the game's own
   shutdown path would otherwise see our canvas-space value instead of the real
   cursor and can start warping the pointer around */
static void RemoveMousePosHook() {
    if (!InterlockedExchange(&g_gcpPatched, 0)) return;
    if (g_gcpFn && g_gcpLen > 0) {
        DWORD old = 0;
        if (VirtualProtect(g_gcpFn, 16, PAGE_EXECUTE_READWRITE, &old)) {
            memcpy(g_gcpFn, g_gcpOrig, g_gcpLen);
            VirtualProtect(g_gcpFn, 16, old, &old);
            FlushInstructionCache(GetCurrentProcess(), g_gcpFn, g_gcpLen);
            LOG("GetCursorPos restored");
        }
    }
    if (g_gcpTramp) { VirtualFree((void*)g_gcpTramp, 0, MEM_RELEASE); g_gcpTramp = NULL; }
}

/* this repack keeps helper/clone processes alive around shutdown; drop every
   hook as soon as the game window is gone so nothing can keep steering the
   mouse after the game is closed */
/* this repack starts a clone of itself (child PlantsVsZombies*.exe) as soon as
   its shutdown begins - both for the window X and the menu QUIT.  Use that as
   the "game is exiting" signal so the sensitivity hook lets go of the mouse
   instead of staying active through the whole (~4s) teardown. */
static bool HasChildClone() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    bool found = false;
    DWORD me = GetCurrentProcessId();
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID != me && pe.th32ParentProcessID == me) {
                if (wcsstr(pe.szExeFile, L"PlantsVsZombies")) { found = true; break; }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

static void WatchdogHooks() {
    if (InterlockedCompareExchange(&g_noHooks, 0, 0)) return;
    if (InterlockedExchange(&g_restoreGcp, 0)) RemoveMousePosHook();
    /* the moment a close starts (WM_CLOSE, or the shutdown clone), stop
       intercepting the mouse completely: unhook instead of just bailing, so
       nothing in this (lingering) process can hold the pointer back */
    if (g_closing && (LONG)(GetTickCount() - (DWORD)g_closing) < 15000) {
        if (g_llMouse || g_llKb) {
            if (g_llMouse) { UnhookWindowsHookEx(g_llMouse); g_llMouse = NULL; }
            if (g_llKb) { UnhookWindowsHookEx(g_llKb); g_llKb = NULL; }
            LOG("closing: hooks removed");
        }
    } else if (g_game && IsWindow(g_game) && (!g_llMouse || !g_llKb)) {
        if (!g_llMouse) g_llMouse = SetWindowsHookExW(WH_MOUSE_LL, MouseProc, GetModuleHandleW(NULL), 0);
        if (!g_llKb) g_llKb = SetWindowsHookExW(WH_KEYBOARD_LL, KbProc, GetModuleHandleW(NULL), 0);
        LOG("hooks re-installed");
    }
    if (!InterlockedCompareExchange(&g_closing, 0, 0)) {
        static DWORD lastChild = 0;
        DWORD tn = GetTickCount();
        if (tn - lastChild > 250) {
            lastChild = tn;
            if (HasChildClone() && g_game && IsWindow(g_game)) {
                InterlockedExchange(&g_closing, (LONG)tn);
                LOG("child clone seen: treating as shutdown");
            }
        }
    }
    if (g_game && IsWindow(g_game)) {
        InterlockedExchange(&g_sawWindow, 1);
        InterlockedExchange(&g_winGoneTick, 0);

        /* a close that was canceled or a window that was recreated (fullscreen
           toggle): put the cursor-position redirection back */
        if (!g_gcpPatched &&
            !(g_closing && (LONG)(GetTickCount() - (DWORD)g_closing) < 15000)) {
            InstallMousePosHook();
        }
        return;
    }
    if (!InterlockedCompareExchange(&g_sawWindow, 0, 0)) return;
    /* window is gone: restore user32!GetCursorPos *immediately* (no grace
       period) - during shutdown the game warps the pointer around and it must
       get the real cursor position back, otherwise the pointer jumps */
    RemoveMousePosHook();
    LONG t = InterlockedCompareExchange(&g_winGoneTick, 0, 0);
    DWORD now = GetTickCount();
    if (!t) { InterlockedExchange(&g_winGoneTick, (LONG)now); return; }
    if (now - (DWORD)t < 250) return;
    InterlockedExchange(&g_noHooks, 1);
    if (g_llMouse) { UnhookWindowsHookEx(g_llMouse); g_llMouse = NULL; }
    if (g_llKb) { UnhookWindowsHookEx(g_llKb); g_llKb = NULL; }
    LOG("window gone: hooks removed");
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

static LRESULT CALLBACK HookWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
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
    if (msg == WM_APP + 0x54) {
        /* validation box queued by the NameDialog OK callback; shown after the
           dialog's result/button frames have fully unwound */
        SbShowQueuedDialog();
        return 0;
    }
    if (msg == WM_APP + 0x51) {
        /* pending wheel scroll, applied from the game thread between frames */
        LONG ps = InterlockedExchange(&g_pendingScroll, -1);
        if (ps >= 0) ScrollTo((int)ps);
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
    if (g_editing && (msg == WM_CHAR || msg == WM_KEYDOWN || msg == WM_KEYUP || msg == WM_SYSKEYDOWN)) {
        if (msg == WM_CHAR) return 0;   /* digits are handled on WM_KEYDOWN (the game loop may not translate) */
        if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) {
            if (wp >= '0' && wp <= '9') EditAppend((char)(wp & 0xFF));
            else if (wp >= VK_NUMPAD0 && wp <= VK_NUMPAD9) EditAppend((char)('0' + (wp - VK_NUMPAD0)));
            else if (wp == VK_OEM_PERIOD || wp == VK_DECIMAL) EditAppend('.');
            else if (wp == VK_BACK) EditBackspace();
            else if (wp == VK_RETURN) EditFinish(true);
            else if (wp == VK_ESCAPE) EditFinish(false);
        }
        return 0;
    }
    if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && g_tecPause && !(lp & 0x40000000)) {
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
    if (msg == WM_CLOSE || msg == WM_ENDSESSION || msg == WM_QUERYENDSESSION) {
        InterlockedExchange(&g_closing, (LONG)GetTickCount());
        InterlockedExchange(&g_restoreGcp, 1);
    }
    if (msg == WM_MOUSEMOVE || msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP ||
        msg == WM_LBUTTONDBLCLK || msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP ||
        msg == WM_MOUSEWHEEL) {
        RECT cr, box;
        int vw = ViewCanvasW(), vh = (int)g_canvasH;
        if (GetClientRect(h, &cr) && vw > 0 && vh > 0 && msg != WM_MOUSEWHEEL) {
            CanvasBox(h, &box);
            int bw = box.right - box.left, bh = box.bottom - box.top;
            bool windowed = (GetWindowLongPtrW(h, GWL_STYLE) & WS_CAPTION) != 0;
            if (bw > 0 && bh > 0) {
                /* canvas point under the cursor */
                double cx = ((short)LOWORD(lp) - box.left) * (double)vw / bw;
                double cy = ((short)HIWORD(lp) - box.top) * (double)vh / bh;
                /* our rows live in the game frame: take their input here, exactly
                   like the game's own controls, and swallow it when handled */
                if (g_uiVisible && g_dlgSelf && DlgAlive((void*)(DWORD_PTR)g_dlgSelf) && (GetTickCount() - (DWORD)g_lastDrawTick) < 150) {
                    int lx = (int)(cx - (double)g_dlgX);
                    int ly = (int)(cy - (double)g_dlgY);
                    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) {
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
    if (msg == WM_TIMER) { WatchdogHooks(); MaybeApplySavedSize(); UpdateOverlay(); return 0; }
    return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
//  hooks install
// ---------------------------------------------------------------------------
static void InstallHooks() {
    unsigned char* p = (unsigned char*)kDrawAddr;
    static const unsigned char pr[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 };
    if (memcmp(p, pr, 6) != 0) { LOG("draw prologue mismatch"); return; }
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
static const char kAdvName[] = "Advanced...";   /* placeholder tile (page 0, row 2, col 3) - hook for endless free-save */

static void WriteNamePtr(void* addr, const char* p) {
    DWORD op;
    if (VirtualProtect(addr, 4, PAGE_READWRITE, &op)) {
        *(const char**)addr = p;
        VirtualProtect(addr, 4, op, &op);
    }
}

/* g_moonMode: 0 = none, 1 = ME, 2 = MGE.  Lend the mode's title to the base level's def record while
   playing (this is where the in-game title comes from), restore otherwise. */
static void ApplyModeTitles() {
    if (g_origSeq15Name) WriteNamePtr((void*)0x6A2D04, g_moonMode == 1 ? kMoonName : g_origSeq15Name);
    if (g_origSeq12Name) WriteNamePtr((void*)0x6A2CBC, g_moonMode == 2 ? kMgeName : g_origSeq12Name);
    if (g_origSeq11Name) WriteNamePtr((void*)0x6A2CA4, g_moonMode == 3 ? kAqeName : g_origSeq11Name);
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
    else g_moonMode = 0;
    ApplyModeTitles();
    if (seq == 71) return 15;   /* [SURVIVAL_ROOF_ENDLESS] */
    if (seq == 72) return 12;   /* [SURVIVAL_NIGHT_ENDLESS] */
    if (seq == 73) return 11;   /* [SURVIVAL_DAY_ENDLESS] (neutral endless; background9 decides the rest) */
    return seq;
}

/* the per-challenge flags array lives at *(int*)(*(void**)(app+0x82c) + 0x30 + (seq-1)*4).
   ME (runs seq15) must count flags at its own index 70 (seq71), MGE (seq12) at index 71 (seq72). */
extern "C" int FixFlagsSeq(void* app) {
    int seq = *(int*)((char*)app + 0x7f8);
    if (g_moonMode == 1 && seq == 15) return 71;
    if (g_moonMode == 2 && seq == 12) return 72;
    if (g_moonMode == 3 && seq == 11) return 73;
    return seq;
}

/* save file name: ME -> seq 71 (game1_71.dat), MGE -> seq 72 (game1_72.dat) */
extern "C" int FixSaveSeq(int seq) {
    if (g_moonMode == 1 && seq == 15) return 71;
    if (g_moonMode == 2 && seq == 12) return 72;
    if (g_moonMode == 3 && seq == 11) return 73;
    return seq;
}

/* board background: ME -> 5 (IMAGE_BACKGROUND6BOSS), MGE -> 6 (IMAGE_BACKGROUND_MUSHROOMGARDEN).
   MGE uses a 5-lane lawn like night/roof: set mRowType = {1,1,1,1,1,0} (the bg==6 branch of the original
   init matches none, which left all 6 lanes active and spawned zombies in the phantom 6th lane). */
extern "C" int FixBgForMode(void* b) {
    if (InterlockedCompareExchange(&g_esCreateBgActive, 0, 0)) return 0;
    if (b && !IsBadReadPtr((char*)b + 0x554c, 4)) {
        int cur = *(int*)((char*)b + 0x554c);
        if (cur == 10 || cur == 11) return 0;   /* preserve 5077 A/B background */
    }
    if (g_esFreeOn) {
        int c = g_esBgChoice;
        if (c == 10) return 0;
        if (c == 11) return 1;
        if (c >= 0 && c <= 9) return c;
    }
    if (g_moonMode == 1) return 5;
    if (g_moonMode == 2) {
        int rt[6] = { 1, 1, 1, 1, 1, 0 };
        memcpy((char*)b + 0x5d8, rt, sizeof(rt));
        return 6;
    }
    if (g_moonMode == 3) return 8;   /* IMAGE_AQUARIUM1 (pool-style row types are set by the 0x40A63A switch) */
    return 0;
}

static void TickMoon() {
    static DWORD last = 0;
    static int extraLogged = 0;
    DWORD now = GetTickCount();
    if (now - last < 150) return;
    last = now;
    if (!extraLogged && (g_sbBgExtraImages[0] || g_sbBgExtraImages[1])) {
        LOG("bg6: extra background images loaded: %p %p", g_sbBgExtraImages[0], g_sbBgExtraImages[1]);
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
            LOG("mode: board=%p bg=%ld mode=%d", b, (long)*(int*)((char*)b + 0x554c), g_moonMode);
            if (*(int*)((char*)b + 0x554c) == 10 || *(int*)((char*)b + 0x554c) == 11) {
                LOG("bg6: six-row board bg=%ld extra images=%p/%p", (long)*(int*)((char*)b + 0x554c), g_sbBgExtraImages[0], g_sbBgExtraImages[1]);
            }
        }
        if (g_esFreeOn) {
            if (g_esUnlim && !IsBadWritePtr((char*)b + 0x5560, 4)) *(int*)((char*)b + 0x5560) = 9990;
        }
    } else if (g_board) {
        LOG("mode: board gone (%p)", g_board);
        g_board = NULL;
        g_moonMode = 0;
        ApplyModeTitles();
    }
}

static void PatchMoonGame() {
    DWORD oldp;
    g_origSeq15Name = *(const char**)0x6A2D04;   /* record 14 / seq15 [SURVIVAL_ROOF_ENDLESS] */
    g_origSeq12Name = *(const char**)0x6A2CBC;   /* record 11 / seq12 [SURVIVAL_NIGHT_ENDLESS] */
    g_origSeq11Name = *(const char**)0x6A2CA4;   /* record 10 / seq11 [SURVIVAL_DAY_ENDLESS] */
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
    /* 5077's Endless_Next hook sits BEFORE the original start block at
       0x42F7A0, because the original call at 0x42F7A6 (0x44FD00) tears down
       the current ChallengeScreen.  If we open the manager only at 0x42F7B7
       the old focus is already NULL and the ChallengeScreen is gone, so Close
       can never return to it.  Intercept seq74 here, mirroring 5077:
         mov esi,[edi+0x138] / cmp ebx,74 / jne 0x42F7A6
         -> ModeNote(edi,74) -> jmp 0x42F7D9 (function epilogue)
       All other challenge ids fall through to the original code unchanged. */
    unsigned char* stub2 = (unsigned char*)VirtualAlloc(NULL, 0x80, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (stub2) {
        int m = 0;
        stub2[m++] = 0x8B; stub2[m++] = 0xB7; stub2[m++] = 0x38; stub2[m++] = 0x01; stub2[m++] = 0x00; stub2[m++] = 0x00; /* mov esi,[edi+0x138] */
        stub2[m++] = 0x83; stub2[m++] = 0xFB; stub2[m++] = 0x4A;   /* cmp ebx,74 */
        stub2[m++] = 0x75; stub2[m++] = 0x12;                      /* jne -> +0x12 (offset 29) */
        stub2[m++] = 0x6A; stub2[m++] = 0x4A;                      /* push 74 */
        stub2[m++] = 0x57;                                         /* push edi */
        stub2[m++] = 0xE8; { DWORD rel = (DWORD)(DWORD_PTR)&ModeNote - (DWORD)(DWORD_PTR)(stub2 + m + 4); memcpy(stub2 + m, &rel, 4); m += 4; }
        stub2[m++] = 0x83; stub2[m++] = 0xC4; stub2[m++] = 0x08;   /* add esp,8 */
        stub2[m++] = 0xB8; { DWORD t = 0x42F7D9; memcpy(stub2 + m, &t, 4); m += 4; } /* mov eax,0x42F7D9 */
        stub2[m++] = 0xFF; stub2[m++] = 0xE0;                      /* jmp eax */
        stub2[m++] = 0xB8; { DWORD t = 0x42F7A6; memcpy(stub2 + m, &t, 4); m += 4; } /* other: mov eax,0x42F7A6 */
        stub2[m++] = 0xFF; stub2[m++] = 0xE0;                      /* jmp eax */
        if (VirtualProtect((void*)0x42F7A0, 5, PAGE_EXECUTE_READWRITE, &oldp)) {
            unsigned char* c = (unsigned char*)0x42F7A0;
            c[0] = 0xE9;
            DWORD rel = (DWORD)(DWORD_PTR)stub2 - (0x42F7A0 + 5);
            memcpy(c + 1, &rel, 4);
            VirtualProtect((void*)0x42F7A0, 5, oldp, &oldp);
            FlushInstructionCache(GetCurrentProcess(), (void*)0x42F7A0, 5);
            LOG("mode: early start-challenge hook installed at 0x42F7A0, stub=%p", stub2);
        }
    }
}

/* chosen from the per-button draw loop: only record 71 (MGE) gets the smaller font */
extern "C" void SetLabelIdx(int idx) {
    /* use the same font as every other mini-game tile (FONT_BRIANNETOD12); the MGE tile gets a second
       line break via the extra space in kMgeTileName instead of a different font */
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
    /* long title on the limbo page (record 71, MGE): use a smaller font for that tile label only.
       The per-button draw routine 0x42e920 loads the label font from 0x6a77f8 at 3 sites; redirect those
       loads to g_labelFont, and hook the button loop call (0x42f4d7) so g_labelFont is chosen per index. */
    g_bigLabelFont = *(void**)0x6A77F8;
    g_smallLabelFont = *(void**)0x6A72D8;       /* FONT_TINYBOLD (smallest label font) */       /* FONT_TINYBOLD */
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
           instead of the flags label. Force false for seq 71 (ME) / 72 (MGE) so they look like the other
           Survival tiles (flags label). Entry bytes 8B 89 2C 08 00 00 are replaced by a jmp to a stub. */
        unsigned char* f3 = (unsigned char*)VirtualAlloc(NULL, 0x80, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (f3) {
            int k = 0;
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 71;                   /* cmp eax,71 */
            f3[k++] = 0x74; f3[k++] = 0x15;                                 /* je false (offset 0x1A) */
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 72;                   /* cmp eax,72 */
            f3[k++] = 0x74; f3[k++] = 0x10;                                 /* je false */
            f3[k++] = 0x83; f3[k++] = 0xF8; f3[k++] = 73;                   /* cmp eax,73 */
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
            c[0] = 0x48;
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
static void* g_btnArr73[80];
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

static void PatchChallengeLimit74()
{
    DWORD op;
    for (int i = 73; i < 80; i++) g_btnArr73[i] = g_dummyBtn;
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
    /* table-end immediates 0x6A3260 -> 0x6A3278 */
    {
        DWORD ends[8] = { 0x424A0A, 0x424CEE, 0x424E46, 0x42E425, 0x42E541, 0x42E5D1, 0x42F963, 0x455C08 };
        for (int i = 0; i < 8; i++) {
            if (VirtualProtect((void*)ends[i], 4, PAGE_EXECUTE_READWRITE, &op)) {
                DWORD v = 0x6A3290; memcpy((void*)ends[i], &v, 4);
                VirtualProtect((void*)ends[i], 4, op, &op);
                FlushInstructionCache(GetCurrentProcess(), (void*)ends[i], 4);
            }
        }
        if (VirtualProtect((void*)0x42E066, 4, PAGE_EXECUTE_READWRITE, &op)) {   /* ctor page-pointer end */
            DWORD v = 0x6A3298; memcpy((void*)0x42E066, &v, 4);
            VirtualProtect((void*)0x42E066, 4, op, &op);
            FlushInstructionCache(GetCurrentProcess(), (void*)0x42E066, 4);
        }
        if (VirtualProtect((void*)0x42E7C9, 4, PAGE_EXECUTE_READWRITE, &op)) {   /* 6-record visibility loop end: 12 -> 13 groups */
            DWORD v = 0x6A3310; memcpy((void*)0x42E7C9, &v, 4);
            VirtualProtect((void*)0x42E7C9, 4, op, &op);
            FlushInstructionCache(GetCurrentProcess(), (void*)0x42E7C9, 4);
        }
    }
    /* loop counts / bounds */
    {
        struct { DWORD a; unsigned char v; } bytes[] = {
            { 0x42E2F0, 0x4A },   /* dtor 73 -> 74 */
            { 0x42F666, 0x4A },
            { 0x42F6D6, 0x4A },
            { 0x42F4E1, 0x4A },   /* draw loop cmp ebx,73 -> 74 */
            { 0x42F79D, 0x49 },   /* ButtonPress id bound: id-200 <= 0x49 (allows 200..273) */
            { 0x42EEB5, 0x48 },   /* flags label seq range: after dec <= 0x48 (allows seq 73) */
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
    /* 73rd definition record (index 72) at 0x6A3260: AQE on the Tree-of-Wisdom cell (page 2,row 2,col 4) */
    {
        if (VirtualProtect((void*)0x6A3260, 24, PAGE_READWRITE, &op)) {
            int rec[5] = { 73, 10, 2, 2, 4 };          /* seq, unlock, page, row, col */
            memcpy((void*)0x6A3260, rec, 20);
            DWORD np = (DWORD)(DWORD_PTR)kAqeName;
            memcpy((void*)0x6A3274, &np, 4);
            VirtualProtect((void*)0x6A3260, 24, op, &op);
            LOG("limit74: AQE record written (seq=73 page=2 row=2 col=4 name=%s)", kAqeName);
        }
    }
    /* 74th definition record (index 73) at 0x6A3278: "Advanced..." placeholder on the Survival page
       empty cell (page 0, row 2, col 3).  unlock (= thumbnail frame in the page atlas) = 10, same as
       PE seq13, so it reuses the "Survival: Endless" tile picture & font.  Its StartChallenge is
       skipped by ModeNote returning 0 (see PatchMoonGame stub). */
    {
        if (VirtualProtect((void*)0x6A3278, 24, PAGE_READWRITE, &op)) {
            int rec[5] = { 74, 10, 0, 2, 3 };          /* seq, frame(unlock), page, row, col */
            memcpy((void*)0x6A3278, rec, 20);
            DWORD np = (DWORD)(DWORD_PTR)kAdvName;
            memcpy((void*)0x6A328C, &np, 4);
            VirtualProtect((void*)0x6A3278, 24, op, &op);
            LOG("limit74: Advanced record written (seq=74 page=0 row=2 col=3 name=%s)", kAdvName);
        }
    }
    /* record 73 (seq 74) would make the "is this tile still locked/hidden?" helper 0x42E440 return
       non-zero (it only knows records up to seq 73 + the 10 normal cells), which draws the tile as
       "?" with a padlock.  Hook the helper entry: index 73 -> return 0 (normal unlocked tile). */
    {
        unsigned char* st = (unsigned char*)VirtualAlloc(NULL, 0x40, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (st) {
            int k = 0;
            st[k++] = 0x83; st[k++] = 0xF8; st[k++] = 0x49;                        /* cmp eax,73 */
            st[k++] = 0x75; st[k++] = 0x03;                                        /* jne orig (stub+8) */
            st[k++] = 0x31; st[k++] = 0xC0;                                        /* xor eax,eax */
            st[k++] = 0xC3;                                                        /* ret */
            st[k++] = 0x51; st[k++] = 0x53; st[k++] = 0x55; st[k++] = 0x8B; st[k++] = 0xD9; st[k++] = 0x57;  /* orig 0x42E440+8 */
            st[k++] = 0xE9; { DWORD rel = 0x42E446 - (DWORD)(DWORD_PTR)(st + k + 4); memcpy(st + k, &rel, 4); k += 4; }
            if (VirtualProtect((void*)0x42E440, 6, PAGE_EXECUTE_READWRITE, &op)) {
                unsigned char* c = (unsigned char*)0x42E440;
                c[0] = 0xE9; DWORD rel = (DWORD)(DWORD_PTR)st - (0x42E440 + 5); memcpy(c + 1, &rel, 4);
                c[5] = 0x90;
                VirtualProtect((void*)0x42E440, 6, op, &op);
                FlushInstructionCache(GetCurrentProcess(), (void*)0x42E440, 6);
                LOG("limit74: locked-tile helper hooked, stub=%p", st);
            }
        }
    }
    /* free-save: GetSavedGameName (0x4568D0) pushes the format "userdata\game%d_%d.dat" at 0x4568F8.
       Replace that push with a jump to a stub: while g_esFreeOn != 0 it pushes our path buffer
       (userdata\endless\<name>.dat) instead, so both save and load of the free-save challenge use it. */
    {
        unsigned char* f = (unsigned char*)VirtualAlloc(NULL, 0x60, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (f) {
            int k = 0;
            f[k++] = 0x83; f[k++] = 0x3D; { DWORD a = (DWORD)(DWORD_PTR)&g_esFreeOn; memcpy(f + k, &a, 4); k += 4; } f[k++] = 0x00;  /* cmp dword [g_esFreeOn],0 */
            f[k++] = 0x75; f[k++] = 0x0A;                                            /* jne path (stub+19) */
            f[k++] = 0x68; { DWORD s = 0x667D58; memcpy(f + k, &s, 4); k += 4; }      /* push "userdata\game%d_%d.dat" */
            f[k++] = 0xE9; { DWORD rel = 0x4568FD - (DWORD)(DWORD_PTR)(f + k + 4); memcpy(f + k, &rel, 4); k += 4; }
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
    LOG("limit74: challenge limit raised to 74 (AQE seq73 + Advanced seq74 placeholder)");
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
    Bg6CmpReg(p, &n, BG6_REG_EAX, 8); Bg6Jcc(p, &n, 0x84, 0x40A667);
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
    unsigned char* p = Bg6Cave(0x200);
    if (!p) return;
    int n = 0;
    Bg6Call(p, &n, 0x404420);
    Bg6EmitOneImageLoad(p, &n, (DWORD)(DWORD_PTR)g_sbBgName7, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[0]);
    Bg6LeaEcxEbp(p, &n, 0x84);
    Bg6Call(p, &n, 0x404420);
    Bg6EmitOneImageLoad(p, &n, (DWORD)(DWORD_PTR)g_sbBgName8, (DWORD)(DWORD_PTR)&g_sbBgExtraImages[1]);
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
    Bg6InstallCmp(0x41C5F6, 5, BG6_REG_ESI, cRow1, 3, 0x41C5FB);
    static const Bg6Cmp cRow2[] = { {2,0x41C7C7}, {10,0x41C7C7}, {11,0x41C7C7} };
    Bg6InstallCmp(0x41C7BD, 5, BG6_REG_EAX, cRow2, 3, 0x41C7C2);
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

static DWORD WINAPI Worker(void*) {
    LOG("LeafVZ %s worker start, sens=%ld", LEAFVZ_VERSION, g_sensC);
    PatchSixRowBackgrounds();
    { char v[8] = {0}; if (GetEnvironmentVariableA("PVZ_NO_TITLE", v, 8)) g_noTitleHook = 1; }
    PatchMoonGame();
    PatchMoonGame2();
    PatchChallengeLimit74();
    InstallHooks();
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
    g_llMouse = SetWindowsHookExW(WH_MOUSE_LL, MouseProc, GetModuleHandleW(NULL), 0);
    g_llKb = SetWindowsHookExW(WH_KEYBOARD_LL, KbProc, GetModuleHandleW(NULL), 0);
    LOG("overlay=%p loop=%p mouse=%p kb=%p", g_overlay, loop, g_llMouse, g_llKb);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        if (msg.message == WM_TIMER) { WatchdogHooks(); MaybeApplySavedSize(); UpdateOverlay(); continue; }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        DWORD s = RegGetDword(L"MouseSensitivity", 100);
        if (s >= 10 && s <= 400) g_sensC = (LONG)s;
        g_savedW = RegGetDword(L"WindowW", 0);
        g_savedH = RegGetDword(L"WindowH", 0);
        g_stretch = (RegGetDword(L"Layout", 0) & 1) ? 1 : 0;
        g_tecPause = (RegGetDword(L"TecPause", 0) & 1) ? 1 : 0;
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
