#include <windows.h>
#include <stdio.h>
#include <math.h>

/* Does SetCursorPos() take effect *inside* a real low-level mouse hook? */

static HHOOK g_hook;
static FILE* g_log;
static volatile LONG g_n = 0;

static void L(const char* f, ...) { va_list a; va_start(a,f); vfprintf(g_log,f,a); fflush(g_log); va_end(a); }

static LRESULT CALLBACK LL(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && wp == WM_MOUSEMOVE && g_n < 40) {
        MSLLHOOKSTRUCT* m = (MSLLHOOKSTRUCT*)lp;
        POINT before; GetCursorPos(&before);
        int tx = (int)m->pt.x + 120, ty = (int)m->pt.y + 60;
        BOOL ok = SetCursorPos(tx, ty);
        POINT after; GetCursorPos(&after);
        long n = InterlockedIncrement(&g_n);
        L("#%02ld pt=%ld,%ld before=%ld,%ld SetCursorPos(%d,%d)=%d after=%ld,%ld\n",
          n, m->pt.x, m->pt.y, before.x, before.y, tx, ty, ok, after.x, after.y);
        return 1;
    }
    return CallNextHookEx(g_hook, code, wp, lp);
}

static DWORD WINAPI HookThread(LPVOID) {
    g_hook = SetWindowsHookExW(WH_MOUSE_LL, LL, GetModuleHandleW(NULL), 0);
    L("hook=%p err=%lu\n", (void*)g_hook, GetLastError());
    MSG m; while (GetMessageW(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}

int main(void) {
    g_log = fopen("settest.log", "w");
    CreateThread(NULL, 0, HookThread, NULL, 0, NULL);
    Sleep(300);
    POINT p;
    L("--- programmatic SetCursorPos + readback (outside hook) ---\n");
    SetCursorPos(400, 400); GetCursorPos(&p); L("set 400,400 -> read %ld,%ld\n", p.x, p.y);
    SetCursorPos(700, 300); GetCursorPos(&p); L("set 700,300 -> read %ld,%ld\n", p.x, p.y);

    L("--- injecting 3 relative moves ---\n");
    for (int i = 0; i < 3; i++) {
        mouse_event(MOUSEEVENTF_MOVE, 30, 10, 0, 0);
        Sleep(120);
        GetCursorPos(&p);
        L("after inject #%d cursor=%ld,%ld\n", i + 1, p.x, p.y);
    }
    Sleep(400);
    GetCursorPos(&p);
    L("final cursor=%ld,%ld\n", p.x, p.y);
    L("done\n");
    fclose(g_log);
    return 0;
}
