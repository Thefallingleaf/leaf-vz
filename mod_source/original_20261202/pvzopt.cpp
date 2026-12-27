// ============================================================================
//  PvZ Options: Mouse Speed  --  adds a native-looking slider + numeric box
//  to the in-game Options tombstone.
//
//  Loaded automatically by the game (bass.dll proxy) so nothing extra has to
//  be launched.  A 6-byte trampoline hook on NewOptionsDialog::Draw tells us
//  when the dialog is on screen and where it is; a small layered overlay window
//  draws the row (game font + game slider art) exactly over the tombstone.
// ============================================================================

#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <propidl.h>
#include <gdiplus.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "embedded/fontdata.h"
#include "embedded/fontdata15.h"

using namespace Gdiplus;

// ---------------------------------------------------------------------------
//  linked from hookstub.S
// ---------------------------------------------------------------------------
extern "C" {
    extern unsigned char g_fontStrip[];
    extern unsigned char g_slotImg[];
    extern unsigned char g_knobImg[];
    extern unsigned char g_font15Strip[];
    extern void* g_trampoline;
    extern void* g_trampoline2;
    void DrawHook();
    void ResizeHook();
    void CallWidgetResize(void* widget, int x, int y, int w, int h);
}

void* g_trampoline = NULL;
void* g_trampoline2 = NULL;

// ---------------------------------------------------------------------------
//  game addresses (PvZ 1.0.0.1051 EN)
// ---------------------------------------------------------------------------
static const DWORD kDrawAddr = 0x45CB50;
static const unsigned char kDrawPrologue[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 };
static const DWORD kResizeAddr = 0x45C9D0;
static const int kOffFromSelector = 0x17c;
static const int kOffWidgetX = 0x30;
static const int kOffWidgetY = 0x34;

static const double kCanvasH = 600.0;

// ---------------------------------------------------------------------------
//  layout, in dialog (canvas) coordinates
//  usable stone face is roughly x 96..332, y 245..327
// ---------------------------------------------------------------------------
static const int ROW_L      = 30;    // overlay left
static const int ROW_T      = 216;   // overlay top
static const int ROW_W      = 304;   // overlay width  (30..334)
static const int ROW_H      = 42;    // overlay height (216..258)

static const int SLIDER_X   = 199;
static const int SLIDER_Y   = 220;
static const int SLIDER_W   = 73;
static const int SLIDER_H   = 32;
static const int SLOT_H     = 10;    // options_sliderslot.png
static const int KNOB_W     = 22;    // options_sliderknob2.png
static const int KNOB_H     = 29;

static const int LABEL_X    = 186;   // right aligned, like "Music"
static const int LABEL_BASE = 240;   // baseline
static const char* LABEL_TEXT = "MOUSE";

static const int BOX_W      = 52;
static const int BOX_H      = 26;
static const int BOX_X      = 278;
static const int BOX_Y      = 223;
static const int BOX_BASE   = 241;   // text baseline inside the box

static const double kSensMin = 0.20;
static const double kSensMax = 4.00;
static const int    kSensStep = 5;   // 0.05 in hundredths

// ---------------------------------------------------------------------------
//  state
// ---------------------------------------------------------------------------
static HMODULE      g_self = NULL;
static HWND         g_game = NULL;
static HWND         g_msg = NULL;
static HWND         g_overlay = NULL;
static bool         g_hooked = false;

static volatile LONG g_lastDrawTick = 0;
static volatile LONG g_dlgX = 0;
static volatile LONG g_dlgY = 0;
static volatile LONG g_sensC = 100;      // sensitivity * 100
static volatile LONG g_dragging = 0;
static volatile LONG g_overlayHidden = 1;
static volatile LONG g_overlayScreen[4] = { 0, 0, 0, 0 };
static volatile LONG g_forceRender = 1;
static volatile LONG g_boxHover = 0;
static volatile LONG g_dy = 0;   // rows shift down 20 in the main-menu variant

// numeric edit state
static char          g_edit[16];
static int           g_editLen = 0;
static int           g_editFresh = 0;
static volatile LONG g_editing = 0;
static volatile LONG g_caretOn = 0;
static DWORD         g_caretTick = 0;

static Bitmap* g_fontBmp = NULL;
static Bitmap* g_slotBmp = NULL;
static Bitmap* g_knobBmp = NULL;

static HDC     g_layerDC = NULL;
static HBITMAP g_layerBmp = NULL;
static HGDIOBJ g_layerOld = NULL;
static void*   g_layerBits = NULL;
static int     g_layerW = 0, g_layerH = 0;
static LONG    g_lastRenderedSens = -1;

// ---------------------------------------------------------------------------
//  log (only when MouseSpeedDebug = 1 in the game's registry key)
// ---------------------------------------------------------------------------
static void LogV(const char* fmt, ...) {
    static int verbose = -1;
    if (verbose < 0) {
        verbose = 0;
        HKEY k;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\PopCap\\PlantsVsZombies", 0, KEY_READ, &k) == ERROR_SUCCESS) {
            DWORD v = 0, sz = sizeof(v), t = 0;
            if (RegQueryValueExW(k, L"MouseSpeedDebug", NULL, &t, (BYTE*)&v, &sz) == ERROR_SUCCESS && v == 1) verbose = 1;
            RegCloseKey(k);
        }
    }
    if (!verbose) return;
    char path[MAX_PATH];
    GetModuleFileNameA(g_self, path, MAX_PATH);
    char* dot = strrchr(path, '.');
    if (dot) strcpy(dot, "_mod.log");
    HANDLE h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME st; GetLocalTime(&st);
    char buf[1024];
    int n = snprintf(buf, sizeof(buf), "%02d:%02d:%02d.%03d  ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf + n, sizeof(buf) - n - 2, fmt, ap);
    va_end(ap);
    strncat(buf, "\r\n", sizeof(buf) - strlen(buf) - 1);
    DWORD wr; WriteFile(h, buf, (DWORD)strlen(buf), &wr, NULL);
    CloseHandle(h);
}
#define LOG(...) LogV(__VA_ARGS__)

// ---------------------------------------------------------------------------
//  sensitivity <-> slider position (logarithmic)
// ---------------------------------------------------------------------------
static double PosFromSens(double s) {
    if (s < kSensMin) s = kSensMin;
    if (s > kSensMax) s = kSensMax;
    return log(s / kSensMin) / log(kSensMax / kSensMin);
}
static int SensFromPos(double t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    double s = kSensMin * pow(kSensMax / kSensMin, t);
    double steps = floor(s * 100.0 / kSensStep + 0.5);
    int v = (int)(steps * kSensStep);
    if (v < (int)(kSensMin * 100)) v = (int)(kSensMin * 100);
    if (v > (int)(kSensMax * 100)) v = (int)(kSensMax * 100);
    return v;
}
static int KnobXForSens(int sensC) {
    double t = PosFromSens(sensC / 100.0);
    return (int)((SLIDER_W - KNOB_W) * t + 0.5);
}

// ---------------------------------------------------------------------------
//  config: the game's own registry key
// ---------------------------------------------------------------------------
static const wchar_t* kRegKey = L"Software\\PopCap\\PlantsVsZombies";
static const wchar_t* kRegVal = L"MouseSensitivity";

static void LoadConfig() {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegKey, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        DWORD v = 100, sz = sizeof(v), type = 0;
        if (RegQueryValueExW(k, kRegVal, NULL, &type, (BYTE*)&v, &sz) == ERROR_SUCCESS &&
            (type == REG_DWORD || type == REG_BINARY) && sz == 4) {
            if (v < (DWORD)(kSensMin * 100)) v = (DWORD)(kSensMin * 100);
            if (v > (DWORD)(kSensMax * 100)) v = (DWORD)(kSensMax * 100);
            InterlockedExchange(&g_sensC, (LONG)v);
        }
        RegCloseKey(k);
    }
}

static void SaveConfig() {
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegKey, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
        DWORD v = (DWORD)g_sensC;
        RegSetValueExW(k, kRegVal, 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
        RegCloseKey(k);
    }
}

static void SetSensitivity(int sensC, bool save) {
    if (sensC < (int)(kSensMin * 100)) sensC = (int)(kSensMin * 100);
    if (sensC > (int)(kSensMax * 100)) sensC = (int)(kSensMax * 100);
    if (sensC == g_sensC) { InterlockedExchange(&g_forceRender, 1); return; }
    InterlockedExchange(&g_sensC, sensC);
    InterlockedExchange(&g_forceRender, 1);
    if (save) SaveConfig();
}

// ---------------------------------------------------------------------------
//  bitmap helpers
// ---------------------------------------------------------------------------
static void PremultiplyBgra(BYTE* p, int count) {
    for (int i = 0; i < count; i++, p += 4) {
        unsigned a = p[3];
        if (a == 255) continue;
        p[0] = (BYTE)(p[0] * a / 255);
        p[1] = (BYTE)(p[1] * a / 255);
        p[2] = (BYTE)(p[2] * a / 255);
    }
}

static Bitmap* MakeBitmap(const unsigned char* data, int w, int h) {
    int n = w * h * 4;
    BYTE* copy = (BYTE*)malloc(n);
    if (!copy) return NULL;
    memcpy(copy, data, n);
    PremultiplyBgra(copy, w * h);
    return new Bitmap(w, h, w * 4, PixelFormat32bppPARGB, copy);
}

// ---------------------------------------------------------------------------
//  bitmap fonts (the game's own DwarvenTodcraft faces)
// ---------------------------------------------------------------------------
struct FontSet {
    const unsigned char* chars;
    const short*         widths;
    const short (*rects)[4];
    const signed char (*offs)[2];
    int                  count;
    int                  ascent;
    int                  spaceW;
    Bitmap*              bmp;
};

static FontSet g_f18 = { g_fontChars, g_fontWidths, g_fontRects, g_fontOffs,
                         FONT_CHAR_COUNT, FONT_ASCENT, FONT_SPACE_WIDTH, NULL };
static FontSet g_f15 = { g_F15Chars, g_F15Widths, g_F15Rects, g_F15Offs,
                         F15_CHAR_COUNT, F15_ASCENT, 8, NULL };

static int CharIndexF(const FontSet& f, int c) {
    for (int i = 0; i < f.count; i++)
        if (f.chars[i] == (unsigned char)c) return i;
    return -1;
}

static int TextWidthF(const FontSet& f, const char* s) {
    int w = 0;
    for (; *s; s++) {
        int i = CharIndexF(f, *s);
        w += (i < 0) ? f.spaceW : f.widths[i];
    }
    return w;
}

// x is the left edge, baseline is the alphabetic baseline
static void DrawTextF(Graphics& g, const FontSet& f, const char* s, int x, int baseline,
                      BYTE r, BYTE gg, BYTE b, double scale) {
    if (!f.bmp) return;
    ColorMatrix cm = {
        r / 255.0f, 0, 0, 0, 0,
        0, gg / 255.0f, 0, 0, 0,
        0, 0, b / 255.0f, 0, 0,
        0, 0, 0, 1, 0,
        0, 0, 0, 0, 1
    };
    ImageAttributes ia;
    ia.SetColorMatrix(&cm);
    int penX = x;
    int baseY = baseline - f.ascent;
    for (const char* p = s; *p; p++) {
        int i = CharIndexF(f, *p);
        if (i < 0) { penX += f.spaceW; continue; }
        const short* rc = f.rects[i];
        const signed char* o = f.offs[i];
        RectF dst((float)((penX + o[0] - ROW_L) * scale),
                  (float)((baseY + o[1] - ROW_T) * scale),
                  (float)(rc[2] * scale), (float)(rc[3] * scale));
        g.DrawImage(f.bmp, dst, (float)rc[0], (float)rc[1], (float)rc[2], (float)rc[3],
                    UnitPixel, &ia);
        penX += f.widths[i];
    }
}

// ---------------------------------------------------------------------------
//  layer target
// ---------------------------------------------------------------------------
static bool EnsureLayer(int w, int h) {
    if (g_layerW == w && g_layerH == h && g_layerDC) return true;
    if (g_layerDC) {
        if (g_layerOld) SelectObject(g_layerDC, g_layerOld);
        DeleteDC(g_layerDC); g_layerDC = NULL;
    }
    if (g_layerBmp) { DeleteObject(g_layerBmp); g_layerBmp = NULL; }

    HDC screen = GetDC(NULL);
    BITMAPINFO bi; ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = NULL;
    HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HDC dc = CreateCompatibleDC(screen);
    ReleaseDC(NULL, screen);
    if (!bmp || !dc) { if (bmp) DeleteObject(bmp); if (dc) DeleteDC(dc); return false; }
    g_layerOld = SelectObject(dc, bmp);
    g_layerDC = dc; g_layerBmp = bmp; g_layerBits = bits;
    g_layerW = w; g_layerH = h;
    return true;
}

static void FillRound(Graphics& g, const RectF& r, float rad, const Color& c) {
    GraphicsPath p;
    float d = rad * 2.0f;
    if (d > r.Width) d = r.Width;
    if (d > r.Height) d = r.Height;
    p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    p.AddArc(r.GetRight() - d, r.Y, d, d, 270.0f, 90.0f);
    p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0.0f, 90.0f);
    p.AddArc(r.X, r.GetBottom() - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
    SolidBrush b(c);
    g.FillPath(&b, &p);
}

static void StrokeRound(Graphics& g, const RectF& r, float rad, const Color& c, float w) {
    GraphicsPath p;
    float d = rad * 2.0f;
    if (d > r.Width) d = r.Width;
    if (d > r.Height) d = r.Height;
    p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    p.AddArc(r.GetRight() - d, r.Y, d, d, 270.0f, 90.0f);
    p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0.0f, 90.0f);
    p.AddArc(r.X, r.GetBottom() - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
    Pen pen(c, w);
    g.DrawPath(&pen, &p);
}

// ---------------------------------------------------------------------------
//  render the row
// ---------------------------------------------------------------------------
static void RenderRow(int physW, int physH, double scale) {
    if (!EnsureLayer(physW, physH)) return;
    Bitmap target(physW, physH, physW * 4, PixelFormat32bppPARGB, (BYTE*)g_layerBits);
    Graphics g(&target);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.SetCompositingMode(CompositingModeSourceOver);
    g.Clear(Color(0, 0, 0, 0));

    // ---- label ---------------------------------------------------------
    DrawTextF(g, g_f18, LABEL_TEXT, LABEL_X - TextWidthF(g_f18, LABEL_TEXT), LABEL_BASE,
              107, 109, 145, scale);

    // ---- slider --------------------------------------------------------
    if (g_slotBmp) {
        float sx = (float)((SLIDER_X - ROW_L) * scale);
        float sy = (float)((SLIDER_Y + (SLIDER_H - SLOT_H) / 2 - ROW_T) * scale);
        g.DrawImage(g_slotBmp, RectF(sx, sy, (float)(SLIDER_W * scale), (float)(SLOT_H * scale)),
                    0.0f, 0.0f, (float)SLIDER_W, (float)SLOT_H, UnitPixel);
    }
    if (g_knobBmp) {
        int kx = KnobXForSens(g_sensC);
        float dx = (float)((SLIDER_X + kx - ROW_L) * scale);
        float dy = (float)((SLIDER_Y + (SLIDER_H - KNOB_H) / 2 - ROW_T) * scale);
        g.DrawImage(g_knobBmp, RectF(dx, dy, (float)(KNOB_W * scale), (float)(KNOB_H * scale)),
                    0.0f, 0.0f, (float)KNOB_W, (float)KNOB_H, UnitPixel);
    }

    // ---- numeric box: a slot carved into the stone ----------------------
    bool editing = (g_editing != 0);
    bool hover = (g_boxHover != 0);
    float rad = 6.0f * (float)scale;
    RectF boxR((float)((BOX_X - ROW_L) * scale), (float)((BOX_Y - ROW_T) * scale),
               (float)(BOX_W * scale), (float)(BOX_H * scale));
    // recess shadow along the top/inner edge, then the panel itself
    FillRound(g, boxR, rad, Color(235, 38, 41, 52));
    Color border = editing ? Color(255, 224, 188, 92)
                 : hover   ? Color(255, 108, 112, 132)
                           : Color(255, 26, 28, 35);
    StrokeRound(g, boxR, rad, border, (editing ? 2.0f : 1.2f) * (float)scale);

    char txt[24];
    if (editing) {
        if (g_editLen > 0) { memcpy(txt, g_edit, g_editLen); txt[g_editLen] = 0; }
        else txt[0] = 0;
    } else {
        snprintf(txt, sizeof(txt), "x%.2f", g_sensC / 100.0);
    }
    int tw = TextWidthF(g_f15, txt);
    int tx = BOX_X + (BOX_W - tw) / 2;
    if (editing) tx = BOX_X + 7;            // left aligned while typing
    DrawTextF(g, g_f15, txt, tx, BOX_BASE, 198, 202, 216, scale);

    if (editing && g_caretOn) {
        float cx = (float)((tx + tw + 1 - ROW_L) * scale);
        float cy0 = (float)((BOX_Y + 7 - ROW_T) * scale);
        float ch = (float)((BOX_H - 14) * scale);
        SolidBrush cb(Color(255, 238, 240, 248));
        g.FillRectangle(&cb, cx, cy0, 1.8f * (float)scale, ch);
    }

    g.Flush(FlushIntentionSync);

    HDC screen = GetDC(NULL);
    POINT dst = { (LONG)g_overlayScreen[0], (LONG)g_overlayScreen[1] };
    SIZE sz = { physW, physH };
    POINT src = { 0, 0 };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_overlay, screen, &dst, &sz, g_layerDC, &src, 0, &bf, ULW_ALPHA);
    ReleaseDC(NULL, screen);
    g_lastRenderedSens = g_sensC;
    InterlockedExchange(&g_forceRender, 0);
}

// ---------------------------------------------------------------------------
//  geometry
// ---------------------------------------------------------------------------
// The options dialog keeps drawing underneath a confirmation panel, so the
// overlay has to notice that it is covered.  Sample one pixel of the stone
// face that no widget covers; when a panel is drawn on top it changes.
static DWORD g_probeBase = 0;
static bool  g_probeValid = false;
static volatile LONG g_probeNeedBase = 0;

static bool SampleFace(DWORD* out) {
    if (!g_game || !IsWindow(g_game)) return false;
    RECT cr;
    POINT tl = { 0, 0 };
    if (!GetClientRect(g_game, &cr) || cr.bottom <= 0 || cr.right <= 0) return false;
    ClientToScreen(g_game, &tl);
    double sc = (double)cr.bottom / 600.0;
    int x = tl.x + (int)(480 * sc);
    int y = tl.y + (int)(300 * sc);
    HDC dc = GetDC(NULL);
    if (!dc) return false;
    COLORREF c = GetPixel(dc, x, y);
    ReleaseDC(NULL, dc);
    if (c == CLR_INVALID) return false;
    *out = (DWORD)c;
    return true;
}

static bool FaceCovered() {
    if (!g_probeValid) return false;
    DWORD c;
    if (!SampleFace(&c)) return false;
    int dr = abs((int)((c & 0xFF) - (g_probeBase & 0xFF)));
    int dg = abs((int)(((c >> 8) & 0xFF) - ((g_probeBase >> 8) & 0xFF)));
    int db = abs((int)(((c >> 16) & 0xFF) - ((g_probeBase >> 16) & 0xFF)));
    return (dr + dg + db) > 20;
}
static bool ComputeGeometry(double* scale, RECT* screenRect) {
    if (FaceCovered()) return false;
    if (!g_game || !IsWindow(g_game) || IsIconic(g_game)) return false;
    HWND fg = GetForegroundWindow();
    if (!fg || GetAncestor(fg, GA_ROOT) != g_game) return false;
    RECT cr;
    if (!GetClientRect(g_game, &cr)) return false;
    if (cr.right < 200 || cr.bottom < 150) return false;
    *scale = (double)cr.bottom / kCanvasH;
    POINT tl = { 0, 0 };
    ClientToScreen(g_game, &tl);
    int x = tl.x + (int)((g_dlgX + ROW_L) * *scale + 0.5);
    int y = tl.y + (int)((g_dlgY + ROW_T + g_dy) * *scale + 0.5);
    int w = (int)(ROW_W * *scale + 0.5);
    int h = (int)(ROW_H * *scale + 0.5);
    if (w < 8 || h < 8) return false;
    screenRect->left = x; screenRect->top = y; screenRect->right = x + w; screenRect->bottom = y + h;
    return true;
}

// ---------------------------------------------------------------------------
//  numeric edit
// ---------------------------------------------------------------------------
static void EditStart() {
    if (g_editing) return;
    snprintf(g_edit, sizeof(g_edit), "%.2f", g_sensC / 100.0);
    g_editLen = (int)strlen(g_edit);
    g_editFresh = 1;
    g_caretTick = GetTickCount();
    InterlockedExchange(&g_caretOn, 1);
    InterlockedExchange(&g_editing, 1);
    InterlockedExchange(&g_forceRender, 1);
    LOG("edit start");
}

static void EditAppend(char c) {
    if (!g_editing) return;
    if (g_editFresh) { g_editLen = 0; g_editFresh = 0; g_edit[0] = 0; }
    if (c == '.' && strchr(g_edit, '.')) return;
    if (g_editLen >= 6) return;
    g_edit[g_editLen++] = c;
    g_edit[g_editLen] = 0;
    g_caretTick = GetTickCount();
    InterlockedExchange(&g_caretOn, 1);
    InterlockedExchange(&g_forceRender, 1);
}

static void EditBackspace() {
    if (!g_editing) return;
    if (g_editFresh) { g_editLen = 0; g_editFresh = 0; g_edit[0] = 0; }
    else if (g_editLen > 0) g_editLen--;
    g_edit[g_editLen] = 0;
    g_caretTick = GetTickCount();
    InterlockedExchange(&g_caretOn, 1);
    InterlockedExchange(&g_forceRender, 1);
}

static void EditFinish(bool apply) {
    if (!g_editing) return;
    if (apply && g_editLen > 0) {
        double v = atof(g_edit);
        if (v > 0.001) {
            // out-of-range entries are clamped by SetSensitivity
            int c = (int)(v * 100.0 + 0.5);
            SetSensitivity(c, true);
            LOG("edit commit %s -> %d", g_edit, g_sensC);
        } else {
            LOG("edit ignored '%s'", g_edit);
        }
    }
    g_editLen = 0;
    g_edit[0] = 0;
    InterlockedExchange(&g_editing, 0);
    InterlockedExchange(&g_forceRender, 1);
}

// ---------------------------------------------------------------------------
//  overlay window
// ---------------------------------------------------------------------------
static int MouseToSens(int clientX, double scale) {
    double lx = ROW_L + clientX / scale;
    double t = (lx - (SLIDER_X + KNOB_W / 2.0)) / (double)(SLIDER_W - KNOB_W);
    return SensFromPos(t);
}

static LRESULT CALLBACK OverlayProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_LBUTTONDOWN: {
        RECT rc;
        if (!GetWindowRect(h, &rc)) return 0;
        double scale = (double)(rc.bottom - rc.top) / ROW_H;
        int lx = ROW_L + (int)(GET_X_LPARAM(lp) / scale);
        int ly = ROW_T + (int)(GET_Y_LPARAM(lp) / scale);   // overlay-local, no context offset
        if (lx >= BOX_X && lx < BOX_X + BOX_W && ly >= BOX_Y && ly < BOX_Y + BOX_H) {
            EditStart();
            return 0;
        }
        if (g_editing) EditFinish(true);
        if (ly >= SLIDER_Y - 2 && ly < SLIDER_Y + SLIDER_H + 2 && lx >= SLIDER_X - 6) {
            InterlockedExchange(&g_dragging, 1);
            SetSensitivity(MouseToSens(GET_X_LPARAM(lp), scale), true);
            SetCapture(h);
        }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (g_dragging) {
            RECT rc;
            if (GetWindowRect(h, &rc)) {
                double scale = (double)(rc.bottom - rc.top) / ROW_H;
                SetSensitivity(MouseToSens(GET_X_LPARAM(lp), scale), true);
            }
        }
        return 0;
    case WM_LBUTTONUP:
        if (g_dragging) { InterlockedExchange(&g_dragging, 0); ReleaseCapture(); }
        return 0;
    case WM_MOUSEWHEEL: {
        int d = GET_WHEEL_DELTA_WPARAM(wp);
        SetSensitivity(g_sensC + (d > 0 ? kSensStep * 2 : -kSensStep * 2), true);
        return 0;
    }
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_ARROW));
        return TRUE;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void UpdateOverlay() {
    if (!g_overlay) return;
    static int lastState = -1;
    DWORD since = GetTickCount() - (DWORD)g_lastDrawTick;
    bool open = (g_lastDrawTick != 0) && (since < 150);

    // capture the unobstructed face colour shortly after a dialog appears
    if (g_probeNeedBase) {
        static int delay = 0;
        if (++delay >= 5) {
            delay = 0;
            DWORD c;
            if (SampleFace(&c)) {
                g_probeBase = c;
                g_probeValid = true;
                LOG("probe base=%06X", (unsigned)c);
            } else {
                LOG("probe sample failed");
            }
            InterlockedExchange(&g_probeNeedBase, 0);
        }
    }

    double scale = 1.0;
    RECT r;
    bool ok = open && ComputeGeometry(&scale, &r);
    int state = ok ? 1 : 0;
    if (state != lastState) {
        lastState = state;
        LOG("overlay state=%d scale=%.3f rect=%ld,%ld %ldx%ld", state, scale,
            ok ? r.left : 0, ok ? r.top : 0,
            ok ? r.right - r.left : 0, ok ? r.bottom - r.top : 0);
    }
    if (!ok) {
        if (g_editing) EditFinish(true);
        if (!g_overlayHidden) {
            ShowWindow(g_overlay, SW_HIDE);
            InterlockedExchange(&g_overlayHidden, 1);
        }
        return;
    }

    int w = r.right - r.left, h = r.bottom - r.top;
    bool moved = (g_overlayScreen[0] != r.left || g_overlayScreen[1] != r.top ||
                  g_overlayScreen[2] != w || g_overlayScreen[3] != h);
    if (moved) {
        g_overlayScreen[0] = r.left; g_overlayScreen[1] = r.top;
        g_overlayScreen[2] = w; g_overlayScreen[3] = h;
    }

    // caret blink
    if (g_editing) {
        if (GetTickCount() - g_caretTick > 480) {
            g_caretTick = GetTickCount();
            InterlockedExchange(&g_caretOn, g_caretOn ? 0 : 1);
            InterlockedExchange(&g_forceRender, 1);
        }
    } else if (g_caretOn) {
        InterlockedExchange(&g_caretOn, 0);
    }

    if (moved || g_overlayHidden || g_layerW != w || g_layerH != h ||
        g_forceRender || g_lastRenderedSens != g_sensC) {
        RenderRow(w, h, scale);
    }

    SetWindowPos(g_overlay, HWND_TOPMOST, r.left, r.top, w, h,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    if (g_overlayHidden) InterlockedExchange(&g_overlayHidden, 0);
}

// ---------------------------------------------------------------------------
//  hook target
// ---------------------------------------------------------------------------
extern "C" void OnDialogDraw(void* self, void* g) {
    (void)g;
    if (!self) return;
    {
        static DWORD lastTick = 0;
        DWORD now = GetTickCount();
        if (now - lastTick > 400) InterlockedExchange(&g_probeNeedBase, 1);
        lastTick = now;
    }
    {
        static DWORD lastTick = 0;
        DWORD now = GetTickCount();
        if (now - lastTick > 400) InterlockedExchange(&g_probeNeedBase, 1);
        lastTick = now;
    }
    // the main-menu variant pushes the rows down by up to 20px
    bool sel = (*(unsigned char*)((char*)self + kOffFromSelector)) != 0;
    InterlockedExchange(&g_dy, sel ? 20 : 0);
    InterlockedExchange(&g_lastDrawTick, (LONG)GetTickCount());
    InterlockedExchange(&g_dlgX, *(LONG*)((char*)self + kOffWidgetX));
    InterlockedExchange(&g_dlgY, *(LONG*)((char*)self + kOffWidgetY));
}

// Repack the dialog after the game laid it out, so the new row fits the pause
// menu (which shows Almanac / Restart / Main Menu as well).
extern "C" void OnDialogResize(void* self) {
    if (!self) return;
    static volatile LONG once = 0;
    if (InterlockedExchange(&once, 1) == 0) LOG("resize hook fired");
    bool sel = (*(unsigned char*)((char*)self + kOffFromSelector)) != 0;
    int dM = sel ? 5 : 0, dS = sel ? 10 : 0, dH = sel ? 15 : 0, dF = sel ? 20 : 0;
    CallWidgetResize(*(void**)((char*)self + 0x15c), 199, 102 + dM, 135, 38);
    CallWidgetResize(*(void**)((char*)self + 0x160), 199, 127 + dS, 135, 38);
    CallWidgetResize(*(void**)((char*)self + 0x168), 283, 153 + dH, 46, 45);
    CallWidgetResize(*(void**)((char*)self + 0x164), 284, 179 + dF, 46, 45);
    {
        static volatile LONG dumped = 0;
        if (InterlockedExchange(&dumped, 1) == 0) {
            int offs[4] = { 0x15c, 0x160, 0x168, 0x164 };
            const char* names[4] = { "music", "sfx", "hwaccel", "fullscreen" };
            for (int i = 0; i < 4; i++) {
                void* w = *(void**)((char*)self + offs[i]);
                if (!w) { LOG("%s: null", names[i]); continue; }
                int* q = (int*)((char*)w + 0x30);
                LOG("%s rect %d,%d %dx%d", names[i], q[0], q[1], q[2], q[3]);
            }
        }
    }
    CallWidgetResize(*(void**)((char*)self + 0x16c), 107, 256, 209, 46);
    CallWidgetResize(*(void**)((char*)self + 0x174), 107, 298, 209, 46);
    CallWidgetResize(*(void**)((char*)self + 0x170), 107, 340, 209, 46);
    CallWidgetResize(*(void**)((char*)self + 0x178), 30, 392, 360, 100);
}

static bool PatchDword(DWORD addr, DWORD expect, DWORD value) {
    DWORD* p = (DWORD*)addr;
    if (*p != expect) {
        LOG("patch %08X: expected %08X, found %08X", addr, expect, *p);
        return false;
    }
    DWORD old;
    if (!VirtualProtect(p, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    *p = value;
    VirtualProtect(p, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 4);
    return true;
}

static bool InstallResizeHook() {
    static const unsigned char prologue[8] = { 0x8B, 0x44, 0x24, 0x10, 0x8B, 0x54, 0x24, 0x08 };
    unsigned char* p = (unsigned char*)kResizeAddr;
    if (memcmp(p, prologue, 8) != 0) {
        LOG("resize prologue mismatch");
        return false;
    }
    unsigned char* tramp = (unsigned char*)VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE,
                                                       PAGE_EXECUTE_READWRITE);
    if (!tramp) return false;
    memcpy(tramp, prologue, 8);
    tramp[8] = 0xE9;
    *(DWORD*)(tramp + 9) = (DWORD)(kResizeAddr + 8) - (DWORD)(tramp + 13);
    g_trampoline2 = tramp;

    DWORD old;
    if (!VirtualProtect(p, 32, PAGE_EXECUTE_READWRITE, &old)) return false;
    p[0] = 0xE9;
    *(DWORD*)(p + 1) = (DWORD)&ResizeHook - (DWORD)(p + 5);
    p[5] = 0x90; p[6] = 0x90; p[7] = 0x90;
    VirtualProtect(p, 32, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 32);
    LOG("resize hook installed");
    return true;
}
static bool InstallHook() {
    unsigned char* p = (unsigned char*)kDrawAddr;
    if (memcmp(p, kDrawPrologue, 6) != 0) {
        LOG("prologue mismatch");
        return false;
    }
    unsigned char* tramp = (unsigned char*)VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE,
                                                       PAGE_EXECUTE_READWRITE);
    if (!tramp) return false;
    memcpy(tramp, kDrawPrologue, 6);
    tramp[6] = 0xE9;
    *(DWORD*)(tramp + 7) = (DWORD)(kDrawAddr + 6) - (DWORD)(tramp + 11);
    g_trampoline = tramp;

    DWORD old;
    if (!VirtualProtect(p, 32, PAGE_EXECUTE_READWRITE, &old)) return false;
    p[0] = 0xE9;
    *(DWORD*)(p + 1) = (DWORD)&DrawHook - (DWORD)(p + 5);
    p[5] = 0x90;
    VirtualProtect(p, 32, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 32);

    InstallResizeHook();
    PatchDword(0x45CC4E, 140, 126);   // "Music"      label baseline
    PatchDword(0x45CD28, 167, 151);   // "Sound FX"
    PatchDword(0x45CE02, 197, 175);   // "3D Acceleration"
    PatchDword(0x45CEED, 229, 202);   // "Full Screen"

    g_hooked = true;
    LOG("hook installed at %08X", kDrawAddr);
    return true;
}

// ---------------------------------------------------------------------------
//  mouse scaling hook
// ---------------------------------------------------------------------------
static HHOOK g_llHook = NULL;
static HHOOK g_kbHook = NULL;
static double g_vx = 0, g_vy = 0;
static POINT  g_lastPos = { 0, 0 };
static int    g_engineInit = 0;

static bool PointerOverOverlay(POINT pt) {
    if (g_overlayHidden) return false;
    return pt.x >= g_overlayScreen[0] && pt.x < g_overlayScreen[2] &&
           pt.y >= g_overlayScreen[1] && pt.y < g_overlayScreen[3];
}

static LRESULT CALLBACK MouseProc(int code, WPARAM wp, LPARAM lp) {
    if (code != HC_ACTION) return CallNextHookEx(g_llHook, code, wp, lp);

    if (wp == WM_LBUTTONDOWN && g_editing) {
        // clicking outside the numeric box commits the edit
        MSLLHOOKSTRUCT* m = (MSLLHOOKSTRUCT*)lp;
        if (!PointerOverOverlay(m->pt)) {
            EditFinish(true);
        } else {
            RECT r; double scale = 1.0; RECT gr;
            if (g_overlay && GetWindowRect(g_overlay, &r)) {
                scale = (double)(r.bottom - r.top) / ROW_H;
                int lx = (int)((m->pt.x - r.left) / scale);
                int ly = (int)((m->pt.y - r.top) / scale);
                if (!(lx >= BOX_X - ROW_L && lx < BOX_X - ROW_L + BOX_W &&
                      ly >= BOX_Y - ROW_T && ly < BOX_Y - ROW_T + BOX_H)) {
                    EditFinish(true);
                }
            }
            (void)gr;
        }
    }

    if (wp != WM_MOUSEMOVE) return CallNextHookEx(g_llHook, code, wp, lp);

    MSLLHOOKSTRUCT* m = (MSLLHOOKSTRUCT*)lp;
    LONG sens = g_sensC;
    if (sens == 100 || !g_game || g_dragging || g_editing || PointerOverOverlay(m->pt)) {
        g_engineInit = 0;
        return CallNextHookEx(g_llHook, code, wp, lp);
    }
    HWND fg = GetForegroundWindow();
    if (!fg || GetAncestor(fg, GA_ROOT) != g_game) {
        g_engineInit = 0;
        return CallNextHookEx(g_llHook, code, wp, lp);
    }
    RECT cr;
    if (!GetClientRect(g_game, &cr)) { g_engineInit = 0; return CallNextHookEx(g_llHook, code, wp, lp); }
    POINT tl = { 0, 0 };
    ClientToScreen(g_game, &tl);
    if (m->pt.x < tl.x || m->pt.y < tl.y ||
        m->pt.x >= tl.x + cr.right || m->pt.y >= tl.y + cr.bottom) {
        g_engineInit = 0;
        return CallNextHookEx(g_llHook, code, wp, lp);
    }
    // reject if another window is on top of the game at that point
    HWND under = WindowFromPoint(m->pt);
    if (under) {
        HWND uroot = GetAncestor(under, GA_ROOT);
        if (uroot != g_game) {
            g_engineInit = 0;
            return CallNextHookEx(g_llHook, code, wp, lp);
        }
    }

    double f = sens / 100.0;
    POINT cur; GetCursorPos(&cur);
    if (!g_engineInit || cur.x != g_lastPos.x || cur.y != g_lastPos.y) {
        g_vx = cur.x; g_vy = cur.y; g_lastPos = cur; g_engineInit = 1;
    }
    g_vx += (m->pt.x - g_lastPos.x) * f;
    g_vy += (m->pt.y - g_lastPos.y) * f;

    int vx0 = GetSystemMetrics(SM_XVIRTUALSCREEN), vy0 = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN), vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (g_vx < vx0) g_vx = vx0;
    if (g_vy < vy0) g_vy = vy0;
    if (g_vx > vx0 + vw - 1) g_vx = vx0 + vw - 1;
    if (g_vy > vy0 + vh - 1) g_vy = vy0 + vh - 1;

    int tx = (int)floor(g_vx + 0.5), ty = (int)floor(g_vy + 0.5);
    SetCursorPos(tx, ty);
    POINT a; GetCursorPos(&a);
    if (a.x != tx) g_vx = a.x;
    if (a.y != ty) g_vy = a.y;
    g_lastPos = a;
    return 1;
}

// ---------------------------------------------------------------------------
//  keyboard hook (only while the numeric box is being edited)
// ---------------------------------------------------------------------------
static LRESULT CALLBACK KbProc(int code, WPARAM wp, LPARAM lp) {
    if (code != HC_ACTION || !g_editing) return CallNextHookEx(g_kbHook, code, wp, lp);
    KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lp;
    DWORD vk = k->vkCode;
    bool down = (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN);

    bool isDigit = (vk >= '0' && vk <= '9') || (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9);
    bool isDot = (vk == VK_OEM_PERIOD || vk == VK_DECIMAL);
    bool isBack = (vk == VK_BACK);
    bool isEnter = (vk == VK_RETURN);
    bool isEsc = (vk == VK_ESCAPE);

    if (down) {
        if (isDigit) {
            char c = (vk >= '0' && vk <= '9') ? (char)vk : (char)('0' + (vk - VK_NUMPAD0));
            EditAppend(c);
        } else if (isDot) {
            EditAppend('.');
        } else if (isBack) {
            EditBackspace();
        } else if (isEnter) {
            EditFinish(true);
        } else if (isEsc) {
            EditFinish(false);
        }
    }
    if (isDigit || isDot || isBack || isEnter || isEsc) return 1;
    return CallNextHookEx(g_kbHook, code, wp, lp);
}

// ---------------------------------------------------------------------------
//  main worker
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

// The game destroys and recreates its window when switching between fullscreen
// and windowed mode, so the handle must be re-validated continuously.
static void PollProc() {
    static int tick = 0;
    bool needFind = (!g_game || !IsWindow(g_game));

    if (!needFind && ((++tick & 15) == 0)) {
        HWND found = NULL;
        EnumWindows(FindGameProc, (LPARAM)&found);
        if (found && found != g_game) {
            g_game = found;
            LOG("game window re-acquired %p", (void*)found);
        }
        if (!found) { g_game = NULL; needFind = true; }
    }

    if (needFind) {
        HWND found = NULL;
        EnumWindows(FindGameProc, (LPARAM)&found);
        if (found) {
            g_game = found;
            LOG("game window %p", (void*)found);
            if (!g_hooked) InstallHook();
        } else {
            g_game = NULL;
        }
    }
    UpdateOverlay();
}

static LRESULT CALLBACK MsgProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_TIMER) { PollProc(); return 0; }
    return DefWindowProcW(h, msg, wp, lp);
}

static ULONG_PTR g_gdiToken = 0;
static DWORD WINAPI Worker(LPVOID) {
    GdiplusStartupInput si;
    GdiplusStartup(&g_gdiToken, &si, NULL);

    LoadConfig();
    LOG("worker start, sens=%d", g_sensC);

    WNDCLASSEXW wc; ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.hInstance = g_self;
    wc.lpfnWndProc = MsgProc;
    wc.lpszClassName = L"PvZOptMsg";
    RegisterClassExW(&wc);

    g_msg = CreateWindowExW(0, L"PvZOptMsg", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, g_self, NULL);

    WNDCLASSEXW wc2; ZeroMemory(&wc2, sizeof(wc2));
    wc2.cbSize = sizeof(wc2);
    wc2.hInstance = g_self;
    wc2.lpfnWndProc = OverlayProc;
    wc2.lpszClassName = L"PvZOptRow";
    wc2.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassExW(&wc2);

    g_overlay = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"PvZOptRow", L"", WS_POPUP, 0, 0, ROW_W, ROW_H, NULL, NULL, g_self, NULL);

    g_f18.bmp = MakeBitmap(g_fontStrip, FONT_STRIP_W, FONT_STRIP_H);
    g_f15.bmp = MakeBitmap(g_font15Strip, F15_STRIP_W, F15_STRIP_H);
    g_slotBmp = MakeBitmap(g_slotImg, SLIDER_W, SLOT_H);
    g_knobBmp = MakeBitmap(g_knobImg, KNOB_W, KNOB_H);

    g_llHook = SetWindowsHookExW(WH_MOUSE_LL, MouseProc, g_self, 0);
    g_kbHook = SetWindowsHookExW(WH_KEYBOARD_LL, KbProc, g_self, 0);
    LOG("hooks mouse=%p kb=%p overlay=%p", (void*)g_llHook, (void*)g_kbHook, (void*)g_overlay);

    SetTimer(g_msg, 1, 25, NULL);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

// ---------------------------------------------------------------------------
//  entry points
// ---------------------------------------------------------------------------
BOOL APIENTRY DllMain(HMODULE mod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = mod;
        DisableThreadLibraryCalls(mod);
        CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    }
    return TRUE;
}

extern "C" __declspec(dllexport) void PvZOptInit() { }
