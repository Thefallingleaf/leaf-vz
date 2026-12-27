#include <windows.h>
#include <stdio.h>
#include <math.h>

static volatile LONG g_sensX1000 = 1000;
static double vx, vy;
static POINT  last;
static int    s_inited = 0;

static LRESULT HookMove(MSLLHOOKSTRUCT* m) {
    double s = g_sensX1000 / 1000.0;
    if (!s_inited) { last = m->pt; vx = m->pt.x; vy = m->pt.y; s_inited = 1; }
    vx += (m->pt.x - last.x) * s;
    vy += (m->pt.y - last.y) * s;
    int tx = (int)floor(vx + 0.5), ty = (int)floor(vy + 0.5);
    SetCursorPos(tx, ty);
    POINT a; GetCursorPos(&a);
    if (a.x != tx) vx = a.x;
    if (a.y != ty) vy = a.y;
    last = a;
    return 1;
}

/* Simulate the OS: the proposed position is derived from the CURRENT cursor
   position plus the raw mouse delta, exactly like a real low level mouse packet
   after we swallowed the previous one. */
static POINT feed(LONG dx, LONG dy) {
    POINT cur; GetCursorPos(&cur);
    MSLLHOOKSTRUCT m = {0};
    m.pt.x = cur.x + dx; m.pt.y = cur.y + dy;
    HookMove(&m);
    POINT got; GetCursorPos(&got);
    return got;
}

static int fails = 0;
static void check(const char* name, int dx, int dy, double sens, int ex, int ey) {
    SetCursorPos(600, 500);
    s_inited = 0;
    MSLLHOOKSTRUCT a = {0}; a.pt = (POINT){600, 500}; HookMove(&a);   /* anchor */
    g_sensX1000 = (LONG)(sens * 1000);
    POINT got = feed(dx, dy);
    int ok = (got.x == ex && got.y == ey);
    if (!ok) fails++;
    printf("%-38s sens=%.2f step=(%d,%d)  want=(%d,%d) got=(%ld,%ld)  %s\n",
           name, sens, dx, dy, ex, ey, got.x, got.y, ok ? "OK" : "*** FAIL ***");
}

int main(void) {
    check("2.0x  +40",  40,   0, 2.0, 680, 500);
    check("2.0x  +80y",  0,  80, 2.0, 600, 660);
    check("0.5x  +40",  40,   0, 0.5, 620, 500);
    check("1.0x  +40",  40,   0, 1.0, 640, 500);
    check("3.0x  -33-20", -33, -20, 3.0, 501, 440);
    check("4.0x  +0",    0,   0, 4.0, 600, 500);

    /* 100 single pixel moves at 1.5x must accumulate exactly 150 px */
    SetCursorPos(300, 300); s_inited = 0;
    MSLLHOOKSTRUCT a = {0}; a.pt = (POINT){300, 300}; HookMove(&a);
    g_sensX1000 = 1500;
    POINT got = {0,0};
    for (int i = 0; i < 100; i++) got = feed(1, 0);
    printf("100 x 1px @1.5x: want x=450 got x=%ld  %s\n", got.x,
           got.x == 450 ? "OK" : "*** FAIL ***");
    if (got.x != 450) fails++;

    /* edge clamp: push far right, then come back */
    SetCursorPos(1800, 500); s_inited = 0;
    MSLLHOOKSTRUCT a2 = {0}; a2.pt = (POINT){1800, 500}; HookMove(&a2);
    g_sensX1000 = 3000;
    POINT g2 = feed(200, 0);
    printf("clamp: pushed +200 at 3x from x=1800 -> x=%ld (screen width %d)\n",
           g2.x, GetSystemMetrics(SM_CXSCREEN));
    POINT g3 = feed(-100, 0);
    printf("after reversing -100 at 3x -> x=%ld\n", g3.x);

    printf("\n%s (%d failures)\n", fails ? "SELFTEST FAILED" : "SELFTEST PASSED", fails);
    return fails ? 1 : 0;
}
