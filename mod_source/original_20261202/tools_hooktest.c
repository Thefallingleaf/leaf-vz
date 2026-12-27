#include <windows.h>
#include <stdio.h>
#include <math.h>

static HHOOK      g_hook = NULL;
static volatile LONG g_sensX1000 = 2000;
static double     vx, vy;
static POINT      last;
static volatile int s_inited = 0;
static FILE*      g_log = NULL;

static void logf_(const char* fmt, ...) {
    va_list ap; va_start(ap, fmt);
    if (g_log) { vfprintf(g_log, fmt, ap); fflush(g_log); }
    va_end(ap);
}

static LRESULT CALLBACK LLProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && wParam == WM_MOUSEMOVE) {
        MSLLHOOKSTRUCT* m = (MSLLHOOKSTRUCT*)lParam;
        double s = g_sensX1000 / 1000.0;
        if (s <= 0.0001 || s == 1.0) return CallNextHookEx(g_hook, nCode, wParam, lParam);
        if (!s_inited) { last = m->pt; vx = m->pt.x; vy = m->pt.y; s_inited = 1; }
        vx += (m->pt.x - last.x) * s;
        vy += (m->pt.y - last.y) * s;
        int tx = (int)floor(vx + 0.5), ty = (int)floor(vy + 0.5);
        BOOL ok = SetCursorPos(tx, ty);
        POINT a; GetCursorPos(&a);
        if (a.x != tx) vx = a.x;
        if (a.y != ty) vy = a.y;
        last = a;
        logf_("HOOK  wParam=move pt=%ld,%ld  target=%d,%d  act=%ld,%ld setok=%d injected=%d\n",
              m->pt.x, m->pt.y, tx, ty, a.x, a.y, ok, (m->flags & LLMHF_INJECTED) ? 1 : 0);
        return 1;
    }
    return CallNextHookEx(g_hook, nCode, wParam, lParam);
}

static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_MOUSEMOVE) {
        logf_("WND   client=%d,%d\n", (short)LOWORD(lp), (short)HIWORD(lp));
        return 0;
    }
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProc(h, msg, wp, lp);
}

static DWORD WINAPI HookThread(LPVOID) {
    g_hook = SetWindowsHookEx(WH_MOUSE_LL, LLProc, GetModuleHandle(NULL), 0);
    logf_("hook installed=%p err=%lu\n", (void*)g_hook, GetLastError());
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessage(&msg); }
    return 0;
}

static DWORD WINAPI Driver(LPVOID hwndv) {
    HWND hwnd = (HWND)hwndv;
    Sleep(700);
    POINT p;
    logf_("--- step 0: place cursor at 300,250 (client 100,50) ---\n");
    SetCursorPos(300, 250); Sleep(250);
    GetCursorPos(&p); logf_("cursor now %ld,%ld\n", p.x, p.y);
    s_inited = 0;

    logf_("--- step 1: inject +60 x ---\n");
    mouse_event(MOUSEEVENTF_MOVE, 60, 0, 0, 0); Sleep(300);
    GetCursorPos(&p); logf_("cursor now %ld,%ld  (expect +120 => 420)\n", p.x, p.y);
    s_inited = 0;

    logf_("--- step 2: inject +40 x again ---\n");
    mouse_event(MOUSEEVENTF_MOVE, 40, 0, 0, 0); Sleep(300);
    GetCursorPos(&p); logf_("cursor now %ld,%ld  (expect +80)\n", p.x, p.y);
    s_inited = 0;

    logf_("--- step 3: sens=1.0 passthrough, inject +30 ---\n");
    g_sensX1000 = 1000;
    mouse_event(MOUSEEVENTF_MOVE, 30, 0, 0, 0); Sleep(300);
    GetCursorPos(&p); logf_("cursor now %ld,%ld  (expect +30)\n", p.x, p.y);
    s_inited = 0;

    logf_("--- step 4: sens=0.5, inject +40 ---\n");
    g_sensX1000 = 500;
    mouse_event(MOUSEEVENTF_MOVE, 40, 0, 0, 0); Sleep(300);
    GetCursorPos(&p); logf_("cursor now %ld,%ld  (expect +20)\n", p.x, p.y);

    logf_("--- step 5: vertical, sens=2.0, inject +50 y ---\n");
    g_sensX1000 = 2000; s_inited = 0;
    mouse_event(MOUSEEVENTF_MOVE, 0, 50, 0, 0); Sleep(300);
    GetCursorPos(&p); logf_("cursor now %ld,%ld  (expect +100)\n", p.x, p.y);

    logf_("DONE\n");
    PostMessage(hwnd, WM_CLOSE, 0, 0);
    return 0;
}

int main(void) {
    g_log = fopen("hooktest.log", "w");
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = "HookTestWnd";
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    HWND hwnd = CreateWindowExA(WS_EX_TOPMOST, "HookTestWnd", "HookTest",
                                WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                200, 200, 500, 400, NULL, NULL, wc.hInstance, NULL);
    logf_("window=%p\n", (void*)hwnd);
    SetForegroundWindow(hwnd);
    HANDLE t = CreateThread(NULL, 0, HookThread, NULL, 0, NULL);
    Sleep(400);
    CreateThread(NULL, 0, Driver, hwnd, 0, NULL);
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessage(&msg); }
    (void)t;
    if (g_hook) UnhookWindowsHookEx(g_hook);
    logf_("exited\n");
    fclose(g_log);
    return 0;
}
