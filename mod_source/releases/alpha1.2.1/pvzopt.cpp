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

#define LEAFVZ_VERSION "alpha1.2.1"

extern "C" {
    extern unsigned char g_font18Atlas[];
    extern unsigned char g_font15Atlas[];
    extern unsigned char g_slotImg[];
    extern unsigned char g_knobImg[];
    extern void* g_trampoline;
    extern void* g_trampoline2;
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
#include "embedded/font18-data.h"
#include "embedded/font15-data.h"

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

static LRESULT CALLBACK MouseProc(int code, WPARAM wp, LPARAM lp) {
    if (code != HC_ACTION) return CallNextHookEx(g_llMouse, code, wp, lp);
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
    if (msg == WM_APP + 0x51) {
        /* pending wheel scroll, applied from the game thread between frames */
        LONG ps = InterlockedExchange(&g_pendingScroll, -1);
        if (ps >= 0) ScrollTo((int)ps);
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
    DWORD now = GetTickCount();
    if (now - last < 150) return;
    last = now;
    if (!g_lawnApp) return;
    void* b = NULL;
    for (int off = 0; off < 0x2000; off += 4) {
        void* v = *(void**)((char*)g_lawnApp + off);
        if (!v || IsBadReadPtr(v, 0x5560)) continue;
        if (*(void**)((char*)v + 0x8c) != g_lawnApp) continue;
        int bg = *(int*)((char*)v + 0x554c);
        if (bg >= 0 && bg <= 9) { b = v; break; }
    }
    if (b) {
        if (b != g_board) { g_board = b; LOG("mode: board=%p bg=%ld mode=%d", b, (long)*(int*)((char*)b + 0x554c), g_moonMode); }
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
    stub[n++] = 0x89; stub[n++] = 0x44; stub[n++] = 0x24; stub[n++] = 0x04;      /* mov [esp+4],eax */
    stub[n++] = 0xB8; { DWORD t = 0x44F560; memcpy(stub + n, &t, 4); n += 4; }  /* mov eax,0x44F560 */
    stub[n++] = 0xFF; stub[n++] = 0xE0;                                         /* jmp eax */
    if (VirtualProtect((void*)0x42F7B7, 5, PAGE_EXECUTE_READWRITE, &oldp)) {
        unsigned char* c = (unsigned char*)0x42F7B7;
        c[0] = 0xE8;
        DWORD rel = (DWORD)(DWORD_PTR)stub - (0x42F7B7 + 5);
        memcpy(c + 1, &rel, 4);
        VirtualProtect((void*)0x42F7B7, 5, oldp, &oldp);
        FlushInstructionCache(GetCurrentProcess(), (void*)0x42F7B7, 5);
        LOG("mode: start-challenge hook installed, stub=%p", stub);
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
    if (!st) { LOG("limit73: alloc fail %08lx", site); return; }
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

static void PatchChallengeLimit73()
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
                LOG("limit73: lookup stub=%p", st);
            }
        }
    }
    /* table-end immediates 0x6A3260 -> 0x6A3278 */
    {
        DWORD ends[8] = { 0x424A0A, 0x424CEE, 0x424E46, 0x42E425, 0x42E541, 0x42E5D1, 0x42F963, 0x455C08 };
        for (int i = 0; i < 8; i++) {
            if (VirtualProtect((void*)ends[i], 4, PAGE_EXECUTE_READWRITE, &op)) {
                DWORD v = 0x6A3278; memcpy((void*)ends[i], &v, 4);
                VirtualProtect((void*)ends[i], 4, op, &op);
                FlushInstructionCache(GetCurrentProcess(), (void*)ends[i], 4);
            }
        }
        if (VirtualProtect((void*)0x42E066, 4, PAGE_EXECUTE_READWRITE, &op)) {   /* ctor page-pointer end */
            DWORD v = 0x6A3280; memcpy((void*)0x42E066, &v, 4);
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
            { 0x42E2F0, 0x49 },   /* dtor 72 -> 73 */
            { 0x42F666, 0x49 },
            { 0x42F6D6, 0x49 },
            { 0x42F4E1, 0x49 },   /* draw loop cmp ebx,72 -> 73 */
            { 0x42F79D, 0x48 },   /* ButtonPress id bound: id-200 <= 0x48 (allows 200..272) */
            { 0x42EEB5, 0x48 },   /* flags label seq range: after dec <= 0x48 (allows seq 73) */
        };
        for (int i = 0; i < 6; i++) {
            if (VirtualProtect((void*)bytes[i].a, 1, PAGE_EXECUTE_READWRITE, &op)) {
                unsigned char old = *(unsigned char*)bytes[i].a;
                *(unsigned char*)bytes[i].a = bytes[i].v;
                VirtualProtect((void*)bytes[i].a, 1, op, &op);
                LOG("limit73: byte %08lx %02x -> %02x", bytes[i].a, old, bytes[i].v);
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
            LOG("limit73: AQE record written (seq=73 page=2 row=2 col=4 name=%s)", kAqeName);
        }
    }
    LOG("limit73: challenge limit raised to 73 (AQE)");
}

static DWORD WINAPI Worker(void*) {
    LOG("LeafVZ %s worker start, sens=%ld", LEAFVZ_VERSION, g_sensC);
    { char v[8] = {0}; if (GetEnvironmentVariableA("PVZ_NO_TITLE", v, 8)) g_noTitleHook = 1; }
    PatchMoonGame();
    PatchMoonGame2();
    PatchChallengeLimit73();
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
