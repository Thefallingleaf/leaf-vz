// ============================================================================
//  PvZ Mouse Sensitivity  -  in-game mouse sensitivity for Plants vs. Zombies
// ============================================================================
//  How it works
//  ------------
//  PvZ does not hide the pointer: it uses a normal Win32 cursor and reads the
//  mouse position out of the window messages.  So instead of touching the game
//  at all, this helper installs a WH_MOUSE_LL hook and re-scales the *real*
//  cursor movement while PvZ is focused:
//
//      proposed = current cursor + raw delta        (what Windows wants to do)
//      target   = virtualPos  + raw delta * sens    (what we do instead)
//
//  The raw event is swallowed and SetCursorPos() plants the cursor on target,
//  which in turn makes Windows post a normal WM_MOUSEMOVE to the game.  The
//  game therefore sees an ordinary cursor that simply moves faster or slower,
//  exactly like a sensitivity slider in an FPS.  Nothing in the game files is
//  modified.
//
//  Press F7 in game for the sensitivity panel.
// ============================================================================

#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <objidl.h>
#include <propidl.h>
#include <gdiplus.h>
#include <math.h>
#include <stdio.h>
#include <stdarg.h>
#include <wchar.h>
#include <wctype.h>
#include <string>

using namespace Gdiplus;

// ---------------------------------------------------------------------------
//  constants
// ---------------------------------------------------------------------------
#define APP_TITLE       L"PvZ 鼠标灵敏度"
#define WNDCLASS_HOST   L"PvZSensHostWnd"
#define WNDCLASS_PANEL  L"PvZSensPanelWnd"
#define WNDCLASS_TOAST  L"PvZSensToastWnd"
#define MUTEX_NAME      L"PvZ_MouseSensitivity_SingleInstance_v1"

#define IDT_POLL        1
#define IDT_TOAST       2
#define IDT_SAVE        3

#define IDH_OPEN        1001
#define IDH_DOWN        1002
#define IDH_UP          1003

static const double kSensMin = 0.20;
static const double kSensMax = 4.00;
static const int    kSensStep = 5;          // 0.05 in 1/100 units

// ---------------------------------------------------------------------------
//  global state
// ---------------------------------------------------------------------------
struct Hotkey { UINT mods; UINT vk; };

struct Config {
    int   sens;                 // sensitivity * 100
    int   enabled;
    int   autoLaunch;
    Hotkey hkOpen, hkDown, hkUp;
    int   panelDX, panelDY;     // offset from game client top-left, in DIP
    int   debug;
};

static Config       g_cfg;
static std::wstring g_iniPath;
static bool         g_iniDirty = false;
static bool         g_iniWritable = true;

static HWND         g_host = NULL;
static HWND         g_game = NULL;
static HWND         g_panel = NULL;
static HWND         g_toast = NULL;
static DWORD        g_gamePid = 0;
static int          g_gameSeen = 0;
static int          g_gameGoneTicks = 0;

static int          g_dpi = 96;
static float        g_scale = 1.0f;

static HHOOK        g_hook = NULL;
static HANDLE       g_hookThread = NULL;

// ---- state shared with the hook thread (plain LONGs, atomic enough) -------
static volatile LONG g_sensMilli = 1000;
static volatile LONG g_enabledFlag = 1;
static volatile LONG g_panelOpenFlag = 0;
static volatile LONG g_hasGameFlag = 0;
static volatile LONG g_syncReq = 1;
static volatile LONG g_rectValid = 0;
static volatile LONG g_rect[4] = {0, 0, 0, 0};   // screen coords, client area of game

// ---- hook-thread private state -------------------------------------------
static double g_vx = 0, g_vy = 0;
static POINT  g_lastPos = {0, 0};
static int    g_engineInit = 0;
static int    g_dbgEvents = 0;

// ---- panel ---------------------------------------------------------------
struct PanelLayout {
    int w, h;
    int padL, padR;
    int titleY;
    int trackX0, trackX1, trackY, trackH;
    int knobR;
    int labelY;
    int hintY;
};
static PanelLayout g_lay;
static int  g_panelDrag = 0;        // 0 = none, 1 = slider, 2 = window
static POINT g_dragStart = {0, 0};
static RECT g_dragWndRect = {0, 0, 0, 0};
static int  g_toastVisible = 0;
static int  g_firstRun = 0;
static int  g_hintShown = 0;
static int  g_hintTicks = 0;
static int  g_watchMode = 0;
static RECT g_lastPanelGameRect = {0, 0, 0, 0};

// ---------------------------------------------------------------------------
//  logging
// ---------------------------------------------------------------------------
static void LogA(const char* fmt, ...) {
    if (!g_cfg.debug) return;
    char buf[1024];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    wchar_t path[MAX_PATH];
    wcscpy_s(path, g_iniPath.c_str());
    wchar_t* dot = wcsrchr(path, L'.');
    if (dot) wcscpy_s(dot, 8, L".log");

    HANDLE h = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME st; GetLocalTime(&st);
    char line[1200];
    int n = snprintf(line, sizeof(line), "%02d:%02d:%02d.%03d  %s\r\n",
                     st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, buf);
    DWORD wr = 0;
    WriteFile(h, line, (DWORD)n, &wr, NULL);
    CloseHandle(h);
}

// ---------------------------------------------------------------------------
//  paths / config
// ---------------------------------------------------------------------------
static std::wstring ExeDir() {
    wchar_t p[MAX_PATH];
    GetModuleFileNameW(NULL, p, MAX_PATH);
    wchar_t* s = wcsrchr(p, L'\\');
    if (s) *s = 0;
    return std::wstring(p);
}

static bool DirWritable(const std::wstring& dir) {
    std::wstring t = dir + L"\\.__pvsens_write_test";
    HANDLE h = CreateFileW(t.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    return true;
}

static std::wstring ChooseIniPath() {
    std::wstring dir = ExeDir();
    if (DirWritable(dir)) { g_iniWritable = true; return dir + L"\\PvZ_MouseSensitivity.ini"; }
    g_iniWritable = false;
    wchar_t appdata[MAX_PATH] = {0};
    if (!GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH)) wcscpy_s(appdata, L"C:");
    std::wstring d = std::wstring(appdata) + L"\\PvZMouseSensitivity";
    CreateDirectoryW(d.c_str(), NULL);
    return d + L"\\PvZ_MouseSensitivity.ini";
}

static bool ParseHotkey(const wchar_t* s, UINT* mods, UINT* vk) {
    *mods = 0;
    wchar_t buf[64];
    wcsncpy_s(buf, s, 63);
    wchar_t* ctx = NULL;
    wchar_t* tok = wcstok_s(buf, L"+", &ctx);
    UINT m = 0;
    UINT key = 0;
    while (tok) {
        while (*tok == L' ') ++tok;
        wchar_t* e = tok + wcslen(tok);
        while (e > tok && (e[-1] == L' ')) --e;
        *e = 0;
        if (_wcsicmp(tok, L"ctrl") == 0 || _wcsicmp(tok, L"control") == 0) m |= MOD_CONTROL;
        else if (_wcsicmp(tok, L"alt") == 0)                                m |= MOD_ALT;
        else if (_wcsicmp(tok, L"shift") == 0)                              m |= MOD_SHIFT;
        else {
            if ((tok[0] == L'F' || tok[0] == L'f') && tok[1]) key = VK_F1 + (UINT)_wtoi(tok + 1) - 1;
            else if (wcslen(tok) == 1 && tok[0] >= L'A' && tok[0] <= L'Z') key = (UINT)tok[0];
            else if (wcslen(tok) == 1 && tok[0] >= L'a' && tok[0] <= L'z') key = (UINT)(tok[0] - 32);
            else if (wcslen(tok) == 1 && tok[0] >= L'0' && tok[0] <= L'9') key = (UINT)tok[0];
            else if (wcscmp(tok, L"`") == 0 || wcscmp(tok, L"~") == 0)     key = VK_OEM_3;
            else if (_wcsicmp(tok, L"Space") == 0)   key = VK_SPACE;
            else if (_wcsicmp(tok, L"Tab") == 0)     key = VK_TAB;
            else if (_wcsicmp(tok, L"Escape") == 0)  key = VK_ESCAPE;
            else if (_wcsicmp(tok, L"Insert") == 0)  key = VK_INSERT;
            else if (_wcsicmp(tok, L"Delete") == 0)  key = VK_DELETE;
            else if (_wcsicmp(tok, L"Home") == 0)    key = VK_HOME;
            else if (_wcsicmp(tok, L"End") == 0)     key = VK_END;
            else if (_wcsicmp(tok, L"Up") == 0)      key = VK_UP;
            else if (_wcsicmp(tok, L"Down") == 0)    key = VK_DOWN;
            else if (_wcsicmp(tok, L"Left") == 0)    key = VK_LEFT;
            else if (_wcsicmp(tok, L"Right") == 0)   key = VK_RIGHT;
        }
        tok = wcstok_s(NULL, L"+", &ctx);
    }
    if (!key || m & ~(MOD_CONTROL | MOD_ALT | MOD_SHIFT)) return false;
    *mods = m; *vk = key;
    return true;
}

static std::wstring HotkeyName(const Hotkey& hk) {
    wchar_t buf[64] = {0};
    if (hk.mods & MOD_CONTROL) wcscat_s(buf, L"Ctrl+");
    if (hk.mods & MOD_ALT)     wcscat_s(buf, L"Alt+");
    if (hk.mods & MOD_SHIFT)   wcscat_s(buf, L"Shift+");
    wchar_t key[16] = {0};
    if (hk.vk >= VK_F1 && hk.vk <= VK_F24) swprintf_s(key, 16, L"F%d", hk.vk - VK_F1 + 1);
    else if (hk.vk == VK_OEM_3) wcscpy_s(key, L"`");
    else { key[0] = (wchar_t)hk.vk; key[1] = 0; }
    wcscat_s(buf, key);
    return buf;
}

static void LoadConfig() {
    g_cfg.sens       = GetPrivateProfileIntW(L"Settings", L"Sensitivity", 100, g_iniPath.c_str());
    g_cfg.enabled    = GetPrivateProfileIntW(L"Settings", L"Enabled", 1, g_iniPath.c_str());
    g_cfg.autoLaunch = GetPrivateProfileIntW(L"Settings", L"AutoLaunch", 1, g_iniPath.c_str());
    g_cfg.panelDX    = GetPrivateProfileIntW(L"Settings", L"PanelX", -1, g_iniPath.c_str());
    g_cfg.panelDY    = GetPrivateProfileIntW(L"Settings", L"PanelY", -1, g_iniPath.c_str());
    g_cfg.debug      = GetPrivateProfileIntW(L"Settings", L"Debug", 0, g_iniPath.c_str());

    if (g_cfg.sens < (int)(kSensMin * 100)) g_cfg.sens = (int)(kSensMin * 100);
    if (g_cfg.sens > (int)(kSensMax * 100)) g_cfg.sens = (int)(kSensMax * 100);
    g_cfg.enabled    = g_cfg.enabled ? 1 : 0;
    g_cfg.autoLaunch = g_cfg.autoLaunch ? 1 : 0;

    wchar_t tmp[64];
    GetPrivateProfileStringW(L"Keys", L"Open", L"F7", tmp, 64, g_iniPath.c_str());
    if (!ParseHotkey(tmp, &g_cfg.hkOpen.mods, &g_cfg.hkOpen.vk)) { g_cfg.hkOpen.mods = 0; g_cfg.hkOpen.vk = VK_F7; }
    GetPrivateProfileStringW(L"Keys", L"Down", L"F6", tmp, 64, g_iniPath.c_str());
    if (!ParseHotkey(tmp, &g_cfg.hkDown.mods, &g_cfg.hkDown.vk)) { g_cfg.hkDown.mods = 0; g_cfg.hkDown.vk = VK_F6; }
    GetPrivateProfileStringW(L"Keys", L"Up", L"F8", tmp, 64, g_iniPath.c_str());
    if (!ParseHotkey(tmp, &g_cfg.hkUp.mods, &g_cfg.hkUp.vk)) { g_cfg.hkUp.mods = 0; g_cfg.hkUp.vk = VK_F8; }
}

static void SaveConfigNow() {
    if (!g_iniWritable) return;
    wchar_t v[32];
    swprintf_s(v, L"%d", g_cfg.sens);       WritePrivateProfileStringW(L"Settings", L"Sensitivity", v, g_iniPath.c_str());
    swprintf_s(v, L"%d", g_cfg.enabled);    WritePrivateProfileStringW(L"Settings", L"Enabled", v, g_iniPath.c_str());
    swprintf_s(v, L"%d", g_cfg.autoLaunch); WritePrivateProfileStringW(L"Settings", L"AutoLaunch", v, g_iniPath.c_str());
    swprintf_s(v, L"%d", g_cfg.panelDX);    WritePrivateProfileStringW(L"Settings", L"PanelX", v, g_iniPath.c_str());
    swprintf_s(v, L"%d", g_cfg.panelDY);    WritePrivateProfileStringW(L"Settings", L"PanelY", v, g_iniPath.c_str());
    swprintf_s(v, L"%d", g_cfg.debug);      WritePrivateProfileStringW(L"Settings", L"Debug", v, g_iniPath.c_str());

    std::wstring open = HotkeyName(g_cfg.hkOpen);
    std::wstring down = HotkeyName(g_cfg.hkDown);
    std::wstring up   = HotkeyName(g_cfg.hkUp);
    WritePrivateProfileStringW(L"Keys", L"Open", open.c_str(), g_iniPath.c_str());
    WritePrivateProfileStringW(L"Keys", L"Down", down.c_str(), g_iniPath.c_str());
    WritePrivateProfileStringW(L"Keys", L"Up", up.c_str(), g_iniPath.c_str());
    WritePrivateProfileStringW(L"Info", L"About",
        L"sens = sensitivity x100 (100 = 1.00x, native). Keys accept F1..F24 or a letter, optional Ctrl+/Alt+/Shift+. Debug=1 writes a .log next to the ini.",
        g_iniPath.c_str());
}

static void MarkDirty() {
    g_iniDirty = true;
    if (g_host) SetTimer(g_host, IDT_SAVE, 400, NULL);
}

// ---------------------------------------------------------------------------
//  sensitivity helpers
// ---------------------------------------------------------------------------
static int ClampSens(int s) {
    int lo = (int)(kSensMin * 100), hi = (int)(kSensMax * 100);
    if (s < lo) s = lo;
    if (s > hi) s = hi;
    return s;
}

static double PosFromSens(double s) {
    if (s < kSensMin) s = kSensMin;
    if (s > kSensMax) s = kSensMax;
    return log(s / kSensMin) / log(kSensMax / kSensMin);
}

static double SensFromPos(double t) {
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    double s = kSensMin * pow(kSensMax / kSensMin, t);
    double steps = floor(s * 100.0 / kSensStep + 0.5);
    s = steps * kSensStep / 100.0;
    if (s < kSensMin) s = kSensMin;
    if (s > kSensMax) s = kSensMax;
    return s;
}

// ---------------------------------------------------------------------------
//  game window detection
// ---------------------------------------------------------------------------
static bool IsGameProcess(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return false;
    wchar_t path[MAX_PATH] = {0};
    DWORD size = MAX_PATH;
    bool ok = false;
    if (QueryFullProcessImageNameW(h, 0, path, &size)) {
        const wchar_t* base = wcsrchr(path, L'\\');
        base = base ? base + 1 : path;
        ok = (_wcsicmp(base, L"PlantsVsZombies.exe") == 0);
    }
    CloseHandle(h);
    return ok;
}

static BOOL CALLBACK EnumGameProc(HWND h, LPARAM lp) {
    if (!IsWindowVisible(h)) return TRUE;
    wchar_t cls[64] = {0};
    GetClassNameW(h, cls, 64);
    if (_wcsicmp(cls, L"MainWindow") != 0) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (!pid || !IsGameProcess(pid)) return TRUE;
    *(HWND*)lp = h;
    return FALSE;
}

static HWND FindGameWindow() {
    HWND found = NULL;
    EnumWindows(EnumGameProc, (LPARAM)&found);
    return found;
}

static void PublishGameRect() {
    RECT rc = {0, 0, 0, 0};
    if (!g_game || !IsWindow(g_game) || IsIconic(g_game) || !IsWindowVisible(g_game)) {
        InterlockedExchange(&g_rectValid, 0);
        return;
    }
    POINT tl = {0, 0};
    GetClientRect(g_game, &rc);
    ClientToScreen(g_game, &tl);
    InterlockedExchange(&g_rect[0], tl.x);
    InterlockedExchange(&g_rect[1], tl.y);
    InterlockedExchange(&g_rect[2], tl.x + rc.right);
    InterlockedExchange(&g_rect[3], tl.y + rc.bottom);
    InterlockedExchange(&g_rectValid, 1);
}

// ---------------------------------------------------------------------------
//  the mouse hook  (runs on its own thread)
// ---------------------------------------------------------------------------
static LRESULT CALLBACK MouseHookProc(int code, WPARAM wp, LPARAM lp) {
    if (code < 0 || wp != WM_MOUSEMOVE) return CallNextHookEx(g_hook, code, wp, lp);

#define TRACE3(...) do { if (g_cfg.debug >= 3 && g_dbgEvents < 120) { g_dbgEvents++; LogA(__VA_ARGS__); } } while (0)

    LONG sens = g_sensMilli;
    if (!g_enabledFlag)    { g_engineInit = 0; TRACE3("skip: disabled"); return CallNextHookEx(g_hook, code, wp, lp); }
    if (g_panelOpenFlag)   { g_engineInit = 0; TRACE3("skip: panel open"); return CallNextHookEx(g_hook, code, wp, lp); }
    if (!g_hasGameFlag)    { g_engineInit = 0; TRACE3("skip: no game"); return CallNextHookEx(g_hook, code, wp, lp); }
    if (!g_rectValid)      { g_engineInit = 0; TRACE3("skip: no rect"); return CallNextHookEx(g_hook, code, wp, lp); }
    if (sens == 1000)      { g_engineInit = 0; TRACE3("skip: sens 1.0"); return CallNextHookEx(g_hook, code, wp, lp); }

    MSLLHOOKSTRUCT* m = (MSLLHOOKSTRUCT*)lp;

    // only while the game really has the foreground and the pointer is over it
    HWND fg = GetForegroundWindow();
    if (!fg) { g_engineInit = 0; TRACE3("skip: no foreground"); return CallNextHookEx(g_hook, code, wp, lp); }
    HWND root = GetAncestor(fg, GA_ROOT);
    if (root != g_game) {
        g_engineInit = 0;
        TRACE3("skip: foreground %p root %p != game %p", (void*)fg, (void*)root, (void*)g_game);
        return CallNextHookEx(g_hook, code, wp, lp);
    }

    RECT rc = {g_rect[0], g_rect[1], g_rect[2], g_rect[3]};
    if (m->pt.x < rc.left || m->pt.x >= rc.right || m->pt.y < rc.top || m->pt.y >= rc.bottom) {
        g_engineInit = 0;
        TRACE3("skip: pt %ld,%ld outside %ld,%ld-%ld,%ld", m->pt.x, m->pt.y, rc.left, rc.top, rc.right, rc.bottom);
        return CallNextHookEx(g_hook, code, wp, lp);
    }

    double f = sens / 1000.0;

    POINT cur;
    GetCursorPos(&cur);
    BOOL reanchor = (!g_engineInit || g_syncReq || cur.x != g_lastPos.x || cur.y != g_lastPos.y);
    if (reanchor) {
        g_vx = cur.x;
        g_vy = cur.y;
        g_lastPos = cur;
        g_engineInit = 1;
        InterlockedExchange(&g_syncReq, 0);
        TRACE3("anchor at %ld,%ld (pt %ld,%ld)", cur.x, cur.y, m->pt.x, m->pt.y);
    }

    g_vx += (m->pt.x - g_lastPos.x) * f;
    g_vy += (m->pt.y - g_lastPos.y) * f;

    int vx0 = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int vy0 = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vw  = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int vh  = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (g_vx < vx0) g_vx = vx0;
    if (g_vy < vy0) g_vy = vy0;
    if (g_vx > vx0 + vw - 1) g_vx = vx0 + vw - 1;
    if (g_vy > vy0 + vh - 1) g_vy = vy0 + vh - 1;

    int tx = (int)floor(g_vx + 0.5);
    int ty = (int)floor(g_vy + 0.5);
    BOOL ok = SetCursorPos(tx, ty);

    POINT a; GetCursorPos(&a);
    if (a.x != tx) g_vx = a.x;          // clamped by the desktop -> resync
    if (a.y != ty) g_vy = a.y;
    g_lastPos = a;

    if (g_cfg.debug >= 3 && g_dbgEvents < 120) {
        g_dbgEvents++;
        LogA("apply pt=%ld,%ld last=%ld,%ld tgt=%d,%d ok=%d aft=%ld,%ld",
             m->pt.x, m->pt.y, cur.x, cur.y, tx, ty, ok, a.x, a.y);
    }
#undef TRACE3

    return 1;                            // swallow: Windows must not apply 1:1 too
}

static DWORD WINAPI HookThread(LPVOID) {
    g_hook = SetWindowsHookExW(WH_MOUSE_LL, MouseHookProc, GetModuleHandleW(NULL), 0);
    LogA("hook installed=%p err=%lu", (void*)g_hook, GetLastError());
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    if (g_hook) { UnhookWindowsHookEx(g_hook); g_hook = NULL; }
    return 0;
}

// ---------------------------------------------------------------------------
//  layered-window renderer
// ---------------------------------------------------------------------------
struct Layer {
    HWND      hwnd;
    int       w, h;
    HDC       dc;
    HBITMAP   bmp;
    HGDIOBJ   oldBmp;
    void*     bits;
    Bitmap*   gbmp;
    Graphics* g;
};

static void LayerRelease(Layer& L) {
    if (L.g) { delete L.g; L.g = NULL; }
    if (L.gbmp) { delete L.gbmp; L.gbmp = NULL; }
    if (L.dc) {
        if (L.oldBmp) SelectObject(L.dc, L.oldBmp);
        DeleteDC(L.dc);
    }
    if (L.bmp) DeleteObject(L.bmp);
    ZeroMemory(&L, sizeof(L));
}

static bool LayerEnsure(Layer& L, HWND hwnd, int w, int h) {
    if (L.hwnd == hwnd && L.w == w && L.h == h && L.g) return true;
    LayerRelease(L);
    if (w < 1) w = 1;
    if (h < 1) h = 1;

    HDC screen = GetDC(NULL);
    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth       = w;
    bi.bmiHeader.biHeight      = -h;      // top-down
    bi.bmiHeader.biPlanes      = 1;
    bi.bmiHeader.biBitCount    = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void* bits = NULL;
    HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HDC dc = CreateCompatibleDC(screen);
    ReleaseDC(NULL, screen);
    if (!bmp || !dc) {
        if (bmp) DeleteObject(bmp);
        if (dc) DeleteDC(dc);
        return false;
    }
    HGDIOBJ oldBmp = SelectObject(dc, bmp);

    L.hwnd = hwnd; L.w = w; L.h = h;
    L.dc = dc; L.bmp = bmp; L.oldBmp = oldBmp; L.bits = bits;
    L.gbmp = new Bitmap(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)bits);
    L.g = new Graphics(L.gbmp);
    L.g->SetSmoothingMode(SmoothingModeAntiAlias);
    L.g->SetPixelOffsetMode(PixelOffsetModeHalf);
    L.g->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    L.g->SetCompositingMode(CompositingModeSourceOver);
    L.g->SetCompositingQuality(CompositingQualityGammaCorrected);
    return true;
}

static void LayerCommit(Layer& L, int x, int y) {
    if (!L.g || !L.hwnd) return;
    L.g->Flush(FlushIntentionSync);

    HDC screen = GetDC(NULL);
    POINT dst = {x, y};
    SIZE  sz  = {L.w, L.h};
    POINT src = {0, 0};
    BLENDFUNCTION bf;
    bf.BlendOp = AC_SRC_OVER;
    bf.BlendFlags = 0;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat = AC_SRC_ALPHA;
    UpdateLayeredWindow(L.hwnd, screen, &dst, &sz, L.dc, &src, 0, &bf, ULW_ALPHA);
    ReleaseDC(NULL, screen);
}

// ---------------------------------------------------------------------------
//  drawing helpers
// ---------------------------------------------------------------------------
static const wchar_t* PickFont() {
    static const wchar_t* cands[] = {
        L"Microsoft YaHei UI", L"Microsoft YaHei", L"SimHei", L"SimSun", L"Segoe UI"
    };
    static int chosen = -1;
    if (chosen < 0) {
        chosen = 4;
        for (int i = 0; i < 5; i++) {
            FontFamily ff(cands[i]);
            if (ff.IsAvailable()) { chosen = i; break; }
        }
    }
    return cands[chosen];
}

static void AddRoundRect(GraphicsPath& p, const RectF& r, float rad) {
    if (rad <= 0.01f) { p.AddRectangle(r); return; }
    float d = rad * 2.0f;
    if (d > r.Width)  d = r.Width;
    if (d > r.Height) d = r.Height;
    p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    p.AddArc(r.GetRight() - d, r.Y, d, d, 270.0f, 90.0f);
    p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0.0f, 90.0f);
    p.AddArc(r.X, r.GetBottom() - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
}

static void FillRound(Graphics& g, const RectF& r, float rad, const Color& c) {
    GraphicsPath p;
    AddRoundRect(p, r, rad);
    SolidBrush b(c);
    g.FillPath(&b, &p);
}

static void StrokeRound(Graphics& g, const RectF& r, float rad, const Color& c, float w) {
    GraphicsPath p;
    AddRoundRect(p, r, rad);
    Pen pen(c, w);
    g.DrawPath(&pen, &p);
}

static void DrawStr(Graphics& g, const wchar_t* s, const Font& f,
                    const RectF& r, const Color& c, StringAlignment align,
                    StringAlignment line = StringAlignmentCenter) {
    SolidBrush b(c);
    StringFormat fmt;
    fmt.SetAlignment(align);
    fmt.SetLineAlignment(line);
    fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    fmt.SetTrimming(StringTrimmingNone);
    g.DrawString(s, -1, &f, r, &fmt, &b);
}

// ---------------------------------------------------------------------------
//  panel
// ---------------------------------------------------------------------------
static void ComputeLayout() {
    // DPI scale, shrunk a bit when the game runs in a small window so the panel
    // never dominates the play field.
    float dpiS = g_dpi / 96.0f;
    int cw = 1200;
    if (g_game) {
        RECT rc;
        if (GetClientRect(g_game, &rc)) cw = rc.right - rc.left;
    }
    float fit = (float)cw / 1200.0f;
    if (fit > 1.0f) fit = 1.0f;
    if (fit < 0.70f) fit = 0.70f;
    g_scale = dpiS * fit;

    int W = (int)(540 * g_scale + 0.5f);
    int H = (int)(196 * g_scale + 0.5f);
    PanelLayout& L = g_lay;
    L.w = W; L.h = H;
    L.padL = (int)(34 * g_scale + 0.5f);
    L.padR = L.padL;
    L.titleY = (int)(24 * g_scale + 0.5f);
    L.trackX0 = L.padL + (int)(8 * g_scale);
    L.trackX1 = W - L.padR - (int)(8 * g_scale);
    L.trackY  = (int)(104 * g_scale + 0.5f);
    L.trackH  = (int)(10 * g_scale + 0.5f);
    L.knobR   = (int)(13 * g_scale + 0.5f);
    L.labelY  = (int)(126 * g_scale + 0.5f);
    L.hintY   = (int)(150 * g_scale + 0.5f);
}

static int KnobXForSens(int sens) {
    double t = PosFromSens(sens / 100.0);
    return g_lay.trackX0 + (int)((g_lay.trackX1 - g_lay.trackX0) * t + 0.5);
}

static int SensForKnobX(int x) {
    int span = g_lay.trackX1 - g_lay.trackX0;
    if (span <= 0) return 100;
    double t = (double)(x - g_lay.trackX0) / span;
    return (int)(SensFromPos(t) * 100 + 0.5);
}

static Layer g_panelLayer;
static Layer g_toastLayer;

static void RenderPanel(int x, int y) {
    PanelLayout& L = g_lay;
    if (!LayerEnsure(g_panelLayer, g_panel, L.w, L.h)) return;
    Graphics& g = *g_panelLayer.g;
    g.Clear(Color(0, 0, 0, 0));

    float rad = 18.0f * g_scale;

    // soft drop shadow
    for (int i = 3; i >= 1; i--) {
        RectF sr((float)i * 1.5f, (float)i * 1.5f + 3.0f * g_scale, (float)L.w - i * 3.0f, (float)L.h - i * 3.0f);
        FillRound(g, sr, rad, Color((BYTE)(14 * i), 0, 0, 0));
    }

    RectF body(0, 0, (float)L.w, (float)L.h);
    FillRound(g, body, rad, Color(250, 252, 248, 249));
    StrokeRound(g, RectF(0.5f, 0.5f, (float)L.w - 1.0f, (float)L.h - 1.0f), rad, Color(70, 120, 100, 70), 1.0f);

    // accent bar on the left
    {
        GraphicsPath p;
        AddRoundRect(p, RectF(0, 0, (float)L.w, (float)L.h), rad);
        g.SetClip(&p);
        SolidBrush sb(Color(255, 122, 175, 72));
        g.FillRectangle(&sb, RectF(0, 0, 6.0f * g_scale, (float)L.h));
        SolidBrush sb2(Color(255, 168, 206, 118));
        g.FillRectangle(&sb2, RectF(6.0f * g_scale, 0, 1.5f * g_scale, (float)L.h));
        g.ResetClip();
    }

    wchar_t val[32];
    int whole = g_cfg.sens / 100, frac = g_cfg.sens % 100;
    swprintf_s(val, L"%d.%02d×", whole, frac);

    // title
    {
        Font ft(PickFont(), 21.0f * g_scale, FontStyleRegular, UnitPixel);
        DrawStr(g, L"鼠标灵敏度", ft, RectF(L.padL, (float)L.titleY, 300.0f * g_scale, 34.0f * g_scale),
                Color(255, 58, 62, 48), StringAlignmentNear);
    }
    // value
    {
        Color vc = (g_cfg.sens > 100) ? Color(255, 46, 125, 50)
                 : (g_cfg.sens < 100) ? Color(255, 176, 96, 0)
                                      : Color(255, 110, 112, 100);
        Font fv(PickFont(), 24.0f * g_scale, FontStyleBold, UnitPixel);
        DrawStr(g, val, fv, RectF((float)L.w - L.padR - 260.0f * g_scale, (float)L.titleY - 2.0f * g_scale,
                                  260.0f * g_scale, 36.0f * g_scale), vc, StringAlignmentFar);
    }

    // track
    float ty = (float)L.trackY - L.trackH * 0.5f;
    RectF track((float)L.trackX0, ty, (float)(L.trackX1 - L.trackX0), (float)L.trackH);
    FillRound(g, track, L.trackH * 0.5f, Color(255, 228, 231, 220));

    int kx = KnobXForSens(g_cfg.sens);
    if (kx > L.trackX0) {
        RectF fill((float)L.trackX0, ty, (float)(kx - L.trackX0), (float)L.trackH);
        FillRound(g, fill, L.trackH * 0.5f, Color(255, 122, 175, 72));
    }

    // neutral tick at 1.00x
    {
        int nx = KnobXForSens(100);
        SolidBrush sb(Color(150, 120, 120, 105));
        g.FillRectangle(&sb, (float)nx - 1.0f * g_scale, (float)L.trackY - (float)L.trackH * 0.5f - 3.0f * g_scale,
                        2.0f * g_scale, (float)L.trackH + 6.0f * g_scale);
    }

    // knob
    {
        float ky = (float)L.trackY;
        FillRound(g, RectF((float)kx - L.knobR, ky - L.knobR + 2.0f * g_scale,
                           (float)L.knobR * 2, (float)L.knobR * 2), (float)L.knobR, Color(40, 0, 0, 0));
        SolidBrush kb(Color(255, 255, 255, 255));
        g.FillEllipse(&kb, (float)kx - L.knobR, ky - L.knobR, (float)L.knobR * 2, (float)L.knobR * 2);
        Pen kp(Color(255, 122, 175, 72), 2.6f * g_scale);
        g.DrawEllipse(&kp, (float)kx - L.knobR + 1.0f, ky - L.knobR + 1.0f,
                      (float)L.knobR * 2 - 2.0f, (float)L.knobR * 2 - 2.0f);
    }

    // min / neutral / max labels
    {
        Font fl(PickFont(), 11.5f * g_scale, FontStyleRegular, UnitPixel);
        Color lc(255, 140, 143, 128);
        DrawStr(g, L"0.20×", fl, RectF((float)L.trackX0 - 4.0f * g_scale, (float)L.labelY,
                                      90.0f * g_scale, 18.0f * g_scale), lc, StringAlignmentNear);
        int nx = KnobXForSens(100);
        DrawStr(g, L"1.00×", fl, RectF((float)nx - 60.0f * g_scale, (float)L.labelY,
                                       120.0f * g_scale, 18.0f * g_scale), lc, StringAlignmentCenter);
        DrawStr(g, L"4.00×", fl, RectF((float)L.trackX1 - 86.0f * g_scale, (float)L.labelY,
                                       90.0f * g_scale, 18.0f * g_scale), lc, StringAlignmentFar);
    }

    // hint line
    {
        Font fh(PickFont(), 12.5f * g_scale, FontStyleRegular, UnitPixel);
        std::wstring hint = L"拖动滑块 · 滚轮微调 · 双击恢复 1.00× · ";
        hint += HotkeyName(g_cfg.hkOpen);
        hint += L" 关闭";
        DrawStr(g, hint.c_str(), fh, RectF((float)L.padL, (float)L.hintY,
                                           (float)(L.w - L.padL - L.padR), 20.0f * g_scale),
                Color(255, 146, 150, 136), StringAlignmentNear);
    }

    LayerCommit(g_panelLayer, x, y);
}

static void ComputePanelPos(POINT* out) {
    RECT rc;
    GetClientRect(g_game, &rc);
    POINT tl = {0, 0};
    ClientToScreen(g_game, &tl);
    int cw = rc.right - rc.left;
    int ch = rc.bottom - rc.top;
    int x, y;
    if (g_cfg.panelDX >= 0 && g_cfg.panelDY >= 0) {
        x = tl.x + (int)(g_cfg.panelDX * g_scale);
        y = tl.y + (int)(g_cfg.panelDY * g_scale);
    } else {
        x = tl.x + (cw - g_lay.w) / 2;
        y = tl.y + (int)(56 * g_scale);
    }
    // keep the whole panel on screen
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    if (x + g_lay.w > sw) x = sw - g_lay.w;
    if (y + g_lay.h > sh) y = sh - g_lay.h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    (void)ch;
    out->x = x; out->y = y;
}

static void ShowPanel() {
    if (!g_game) return;
    if (IsIconic(g_game) || !IsWindowVisible(g_game)) return;
    RECT grc;
    if (!GetClientRect(g_game, &grc)) return;
    if (grc.right - grc.left < 220 || grc.bottom - grc.top < 160) return;

    ComputeLayout();
    GetClientRect(g_game, &g_lastPanelGameRect);
    POINT p; ComputePanelPos(&p);

    if (!g_panel) {
        g_panel = CreateWindowExW(
            WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            WNDCLASS_PANEL, APP_TITLE, WS_POPUP,
            p.x, p.y, g_lay.w, g_lay.h, NULL, NULL, GetModuleHandleW(NULL), NULL);
    }
    RenderPanel(p.x, p.y);
    SetWindowPos(g_panel, HWND_TOPMOST, p.x, p.y, g_lay.w, g_lay.h,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOREDRAW);
    InterlockedExchange(&g_panelOpenFlag, 1);
    InterlockedExchange(&g_syncReq, 1);
    g_panelDrag = 0;
    LogA("panel shown at %d,%d size %dx%d", p.x, p.y, g_lay.w, g_lay.h);
}

static void HidePanel() {
    if (g_panel) ShowWindow(g_panel, SW_HIDE);
    InterlockedExchange(&g_panelOpenFlag, 0);
    InterlockedExchange(&g_syncReq, 1);
    g_panelDrag = 0;
    LogA("panel hidden");
    if (g_iniDirty) { g_iniDirty = false; SaveConfigNow(); }
}

// ---------------------------------------------------------------------------
//  toast
// ---------------------------------------------------------------------------
static Layer& ToastLayerRef() { return g_toastLayer; }

static void ShowToast(const wchar_t* text, int durationMs = 1100) {
    if (!g_game) return;
    if (g_panelOpenFlag) return;

    int w = (int)(300 * g_scale + 0.5f);
    int h = (int)(62 * g_scale + 0.5f);
    if (!g_toast) {
        g_toast = CreateWindowExW(
            WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
            WNDCLASS_TOAST, APP_TITLE, WS_POPUP,
            0, 0, w, h, NULL, NULL, GetModuleHandleW(NULL), NULL);
    }
    if (!LayerEnsure(g_toastLayer, g_toast, w, h)) return;
    Graphics& g = *g_toastLayer.g;
    g.Clear(Color(0, 0, 0, 0));

    float rad = (float)h * 0.5f;
    for (int i = 3; i >= 1; i--)
        FillRound(g, RectF((float)i, (float)i + 2.0f, (float)w - i * 2, (float)h - i * 2), rad, Color((BYTE)(12 * i), 0, 0, 0));
    FillRound(g, RectF(0, 0, (float)w, (float)h), rad, Color(238, 32, 34, 30));
    StrokeRound(g, RectF(0.5f, 0.5f, (float)w - 1, (float)h - 1), rad, Color(60, 255, 255, 255), 1.0f);

    Font f(PickFont(), 17.0f * g_scale, FontStyleRegular, UnitPixel);
    DrawStr(g, text, f, RectF(0, 0, (float)w, (float)h), Color(255, 250, 250, 245), StringAlignmentCenter);

    RECT rc;
    GetClientRect(g_game, &rc);
    POINT tl = {0, 0};
    ClientToScreen(g_game, &tl);
    int x = tl.x + ((rc.right - rc.left) - w) / 2;
    int y = tl.y + (int)(g_scale * 64);
    LayerCommit(g_toastLayer, x, y);
    SetWindowPos(g_toast, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOREDRAW);
    g_toastVisible = 1;
    SetTimer(g_host, IDT_TOAST, durationMs, NULL);
}

static void HideToast() {
    if (g_toast) ShowWindow(g_toast, SW_HIDE);
    g_toastVisible = 0;
}

// ---------------------------------------------------------------------------
//  sensitivity setter
// ---------------------------------------------------------------------------
static void SetSensitivity(int sens, bool fromSlider) {
    int s = ClampSens(sens);
    if (s == g_cfg.sens) {
        if (g_panel && g_panelOpenFlag) {
            POINT p; ComputePanelPos(&p);
            RenderPanel(p.x, p.y);
        }
        return;
    }
    g_cfg.sens = s;
    InterlockedExchange(&g_sensMilli, s * 10);      // config is x100, engine is x1000
    MarkDirty();

    if (g_panel && g_panelOpenFlag) {
        POINT p; ComputePanelPos(&p);
        RenderPanel(p.x, p.y);
    } else if (!fromSlider) {
        wchar_t t[64];
        swprintf_s(t, L"鼠标灵敏度  %d.%02d×", s / 100, s % 100);
        ShowToast(t);
    }
    LogA("sensitivity -> %d", s);
}

static void NudgeSensitivity(int delta) {
    SetSensitivity(g_cfg.sens + delta, false);
}

// ---------------------------------------------------------------------------
//  panel window proc
// ---------------------------------------------------------------------------
static LRESULT CALLBACK PanelProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_LBUTTONDOWN: {
        int mx = GET_X_LPARAM(lp), my = GET_Y_LPARAM(lp);
        int ky = g_lay.trackY;
        bool onSlider = (mx >= g_lay.trackX0 - 24 && mx <= g_lay.trackX1 + 24 &&
                         my >= ky - 26 && my <= ky + 26);
        if (onSlider) {
            g_panelDrag = 1;
            SetSensitivity(SensForKnobX(mx), true);
        } else {
            g_panelDrag = 2;
            POINT pt; GetCursorPos(&pt);
            GetWindowRect(g_panel, &g_dragWndRect);
            g_dragStart.x = pt.x - g_dragWndRect.left;
            g_dragStart.y = pt.y - g_dragWndRect.top;
        }
        SetCapture(h);
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (g_panelDrag == 1) {
            SetSensitivity(SensForKnobX(GET_X_LPARAM(lp)), true);
        } else if (g_panelDrag == 2) {
            POINT pt; GetCursorPos(&pt);
            int nx = pt.x - g_dragStart.x;
            int ny = pt.y - g_dragStart.y;
            SetWindowPos(g_panel, HWND_TOPMOST, nx, ny, 0, 0,
                         SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOREDRAW);
            POINT p = {nx, ny};
            if (g_panelLayer.g) LayerCommit(g_panelLayer, nx, ny);
            // remember offset relative to the game client
            RECT rc; GetClientRect(g_game, &rc);
            POINT tl = {0, 0}; ClientToScreen(g_game, &tl);
            g_cfg.panelDX = (int)((nx - tl.x) / g_scale);
            g_cfg.panelDY = (int)((ny - tl.y) / g_scale);
            MarkDirty();
        }
        return 0;
    }
    case WM_LBUTTONUP:
        if (g_panelDrag) {
            g_panelDrag = 0;
            ReleaseCapture();
        }
        return 0;
    case WM_LBUTTONDBLCLK:
        SetSensitivity(100, true);
        return 0;
    case WM_MOUSEWHEEL: {
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        int step = (delta > 0) ? kSensStep * 2 : -kSensStep * 2;
        SetSensitivity(g_cfg.sens + step, true);
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
            return TRUE;
        }
        break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
//  host window proc: timers + hotkeys
// ---------------------------------------------------------------------------
static void RegisterHotkeys() {
    UnregisterHotKey(g_host, IDH_OPEN);
    UnregisterHotKey(g_host, IDH_DOWN);
    UnregisterHotKey(g_host, IDH_UP);
    if (!RegisterHotKey(g_host, IDH_OPEN, g_cfg.hkOpen.mods | MOD_NOREPEAT, g_cfg.hkOpen.vk))
        LogA("hotkey open failed: %ls", HotkeyName(g_cfg.hkOpen).c_str());
    if (!RegisterHotKey(g_host, IDH_DOWN, g_cfg.hkDown.mods | MOD_NOREPEAT, g_cfg.hkDown.vk))
        LogA("hotkey down failed: %ls", HotkeyName(g_cfg.hkDown).c_str());
    if (!RegisterHotKey(g_host, IDH_UP, g_cfg.hkUp.mods | MOD_NOREPEAT, g_cfg.hkUp.vk))
        LogA("hotkey up failed: %ls", HotkeyName(g_cfg.hkUp).c_str());
}

static bool GameIsForeground() {
    if (!g_game || !IsWindow(g_game)) return false;
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    return GetAncestor(fg, GA_ROOT) == g_game;
}

static void PollWatch() {
    // find the game (or notice that it is gone)
    HWND w = FindGameWindow();
    if (w) {
        if (!g_gameSeen) {
            g_gameSeen = 1;
            LogA("game window found hwnd=%p", (void*)w);
        }
        g_game = w;
        g_gameGoneTicks = 0;
        GetWindowThreadProcessId(w, &g_gamePid);
        InterlockedExchange(&g_hasGameFlag, 1);
        PublishGameRect();
    } else {
        InterlockedExchange(&g_hasGameFlag, 0);
        if (g_gameSeen) {
            if (++g_gameGoneTicks > 10) {      // ~2.5 s
                if (g_watchMode) {
                    // stay resident: the player may start the game again later
                    LogA("game gone, waiting in watch mode");
                    g_game = NULL;
                    g_gameSeen = 0;
                    g_gameGoneTicks = 0;
                } else {
                    LogA("game gone, exiting");
                    PostMessageW(g_host, WM_CLOSE, 0, 0);
                    return;
                }
            }
        }
    }

    // first run: tell the player how to open the panel
    if (g_firstRun && !g_hintShown && g_game && GameIsForeground()) {
        if (++g_hintTicks > 6) {
            g_hintShown = 1;
            ShowToast(L"鼠标灵敏度已启用 · 按 F7 调节", 4200);
            MarkDirty();
        }
    }

    // panel should only be visible while the game is focused
    if (g_panel && g_panelOpenFlag) {
        if (!GameIsForeground()) {
            HidePanel();
        } else {
            RECT rc;
            if (GetClientRect(g_game, &rc) &&
                (rc.right != g_lastPanelGameRect.right || rc.bottom != g_lastPanelGameRect.bottom)) {
                g_lastPanelGameRect = rc;
                ShowPanel();           // re-layout for the new window size
            }
        }
    }
    if (g_toast && g_toastVisible && !GameIsForeground()) HideToast();
}

static LRESULT CALLBACK HostProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_TIMER:
        if (wp == IDT_POLL) {
            PollWatch();
        } else if (wp == IDT_TOAST) {
            KillTimer(h, IDT_TOAST);
            HideToast();
        } else if (wp == IDT_SAVE) {
            KillTimer(h, IDT_SAVE);
            if (g_iniDirty) { g_iniDirty = false; SaveConfigNow(); }
        }
        return 0;

    case WM_HOTKEY:
        if (wp == IDH_OPEN) {
            if (!g_game) { PollWatch(); if (!g_game) return 0; }
            if (g_panelOpenFlag) HidePanel();
            else ShowPanel();
        } else if (wp == IDH_DOWN) {
            NudgeSensitivity(-kSensStep * 2);
        } else if (wp == IDH_UP) {
            NudgeSensitivity(+kSensStep * 2);
        }
        return 0;

    case WM_CLOSE:
        KillTimer(h, IDT_POLL);
        if (g_iniDirty) { g_iniDirty = false; SaveConfigNow(); }
        DestroyWindow(h);
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
//  entry
// ---------------------------------------------------------------------------
static void EnableDpiAwareness() {
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    typedef BOOL (WINAPI *PFN_SetCtx)(HANDLE);
    PFN_SetCtx p = u32 ? (PFN_SetCtx)GetProcAddress(u32, "SetProcessDpiAwarenessContext") : NULL;
    if (p) {
        // -4 = DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        if (p((HANDLE)-4)) return;
        if (p((HANDLE)-3)) return;   // per monitor v1
    }
    typedef BOOL (WINAPI *PFN_SetAware)(void);
    PFN_SetAware a = u32 ? (PFN_SetAware)GetProcAddress(u32, "SetProcessDPIAware") : NULL;
    if (a) a();
}

static void InitGdiplus() {
    GdiplusStartupInput si;
    ULONG_PTR token = 0;
    GdiplusStartup(&token, &si, NULL);
}

static void RegisterClasses() {
    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.hInstance = GetModuleHandleW(NULL);

    wc.lpfnWndProc = HostProc;
    wc.lpszClassName = WNDCLASS_HOST;
    RegisterClassExW(&wc);

    wc.lpfnWndProc = PanelProc;
    wc.lpszClassName = WNDCLASS_PANEL;
    wc.style = CS_DBLCLKS;
    wc.hCursor = LoadCursorW(NULL, IDC_HAND);
    RegisterClassExW(&wc);

    wc.lpfnWndProc = PanelProc;
    wc.lpszClassName = WNDCLASS_TOAST;
    wc.style = 0;
    wc.hCursor = NULL;
    RegisterClassExW(&wc);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR lpCmdLine, int) {
    HANDLE mutex = CreateMutexW(NULL, TRUE, MUTEX_NAME);
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    if (lpCmdLine && *lpCmdLine) {
        std::wstring args = lpCmdLine;
        for (size_t i = 0; i < args.size(); i++) args[i] = (wchar_t)towlower(args[i]);
        if (args.find(L"-watch") != std::wstring::npos) g_watchMode = 1;
    }

    EnableDpiAwareness();
    InitGdiplus();

    g_iniPath = ChooseIniPath();
    bool firstRun = (GetFileAttributesW(g_iniPath.c_str()) == INVALID_FILE_ATTRIBUTES);
    g_firstRun = firstRun ? 1 : 0;
    LoadConfig();
    // -watch never touches the saved config, it only suppresses auto-launch for
    // this session (it is meant to sit in the Startup folder and wait).

    HDC screen = GetDC(NULL);
    g_dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(NULL, screen);
    if (g_dpi < 96) g_dpi = 96;
    g_scale = g_dpi / 96.0f;

    InterlockedExchange(&g_sensMilli, g_cfg.sens * 10);   // config is x100, engine is x1000
    InterlockedExchange(&g_enabledFlag, g_cfg.enabled);

    RegisterClasses();

    g_host = CreateWindowExW(0, WNDCLASS_HOST, APP_TITLE, 0, 0, 0, 0, 0,
                             HWND_MESSAGE, NULL, hInst, NULL);
    if (!g_host) return 0;

    LogA("---- start ---- ini=%ls dpi=%d scale=%.2f sens=%d enabled=%d auto=%d",
         g_iniPath.c_str(), g_dpi, g_scale, g_cfg.sens, g_cfg.enabled,
         g_watchMode ? 0 : g_cfg.autoLaunch);
    if (firstRun) SaveConfigNow();

    g_hookThread = CreateThread(NULL, 0, HookThread, NULL, 0, NULL);
    Sleep(60);

    RegisterHotkeys();

    g_game = FindGameWindow();
    if (g_game) {
        g_gameSeen = 1;
        GetWindowThreadProcessId(g_game, &g_gamePid);
        InterlockedExchange(&g_hasGameFlag, 1);
        PublishGameRect();
        LogA("attached to running game");
    } else if (g_cfg.autoLaunch && !g_watchMode) {
        std::wstring exe = ExeDir() + L"\\PlantsVsZombies.exe";
        if (GetFileAttributesW(exe.c_str()) != INVALID_FILE_ATTRIBUTES) {
            STARTUPINFOW si; ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
            PROCESS_INFORMATION pi; ZeroMemory(&pi, sizeof(pi));
            std::wstring dir = ExeDir();
            if (CreateProcessW(exe.c_str(), NULL, NULL, NULL, FALSE, 0, NULL,
                               dir.c_str(), &si, &pi)) {
                LogA("launched game pid=%lu", pi.dwProcessId);
                CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
            } else {
                LogA("launch failed err=%lu", GetLastError());
            }
        }
    }

    SetTimer(g_host, IDT_POLL, 250, NULL);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_iniDirty) SaveConfigNow();
    if (g_hookThread) {
        PostThreadMessageW(GetThreadId(g_hookThread), WM_QUIT, 0, 0);
        WaitForSingleObject(g_hookThread, 500);
        CloseHandle(g_hookThread);
    }
    if (g_panel) DestroyWindow(g_panel);
    if (g_toast) DestroyWindow(g_toast);
    if (g_host) DestroyWindow(g_host);
    LayerRelease(g_panelLayer);
    LayerRelease(g_toastLayer);
    if (mutex) CloseHandle(mutex);
    LogA("---- exit ----");
    return 0;
}
