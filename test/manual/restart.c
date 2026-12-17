// Checks by hand that the icon comes back after Explorer restarts. Build it in
// the repo folder:
//   gcc -Os -Wall -o restart.exe test/manual/restart.c -luser32 -lshell32
// Run it, and while it runs restart Windows Explorer from Task Manager. It
// shows an icon for a minute (or the seconds given) and prints each time
// Explorer loses the icon or has it again.
#include "../../wintray.c"          // for nid
#include <stdio.h>
#include <stdlib.h>

static DWORD start, gone_at, back_at;
static int ticks, limit, there = -1, lost;

static void quit(struct wintray_menu_item *m) { (void)m; wintray_exit(); }
static struct wintray_menu_item menu[] = {{"Exit", 0, 0, quit, NULL}, {NULL, 0, 0, NULL, NULL}};

// A NIM_MODIFY that changes nothing fails for an icon Explorer doesn't have.
static void CALLBACK tick(HWND h, UINT m, UINT_PTR id, DWORD t)
{
    (void)h; (void)m; (void)id; (void)t;
    NOTIFYICONDATAW probe = nid;
    probe.uFlags = 0;
    int now = Shell_NotifyIconW(NIM_MODIFY, &probe) != 0;
    DWORD ms = GetTickCount() - start;
    if (now != there) {
        printf("%6.1f s  icon %s\n", ms / 1000.0, now ? "there" : "gone");
        fflush(stdout);
        if (!now && there == 1) {
            lost = 1;
            gone_at = ms;
        } else if (now && lost) {
            back_at = ms;
        }
        there = now;
    }
    if (++ticks >= limit)
        wintray_exit();
}

int main(int argc, char **argv)
{
    limit = (argc > 1 ? atoi(argv[1]) : 60) * 2;
    static struct wintray t;
    t.tooltip = "wintray restart check";
    t.menu = menu;
    if (wintray_init(&t)) {
        puts("wintray_init failed");
        return 1;
    }
    start = GetTickCount();
    SetTimer(NULL, 0, 500, tick);
    while (wintray_loop(1) == 0)
        ;
    if (!lost) {
        puts("Explorer didn't lose the icon: restart it while this runs");
        return 1;
    }
    if (there != 1) {
        puts("the icon did not come back");
        return 1;
    }
    printf("the icon came back %.1f s after Explorer lost it\n", (back_at - gone_at) / 1000.0);
    return 0;
}
