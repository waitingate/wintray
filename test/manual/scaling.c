// Checks by hand which icon size wintray loads on a scaled screen. Build it in
// the repo folder:
//   gcc -Os -Wall -o scaling.exe test/manual/scaling.c -luser32 -lshell32 -lgdi32
// Give it the full path of an .ico with 16, 20, 24 and 32 pixel pictures, and
// run it once as it is and once DPI aware:
//   scaling.exe C:\full\path\app.ico
//   scaling.exe C:\full\path\app.ico aware
// It shows the icon for 3 seconds and prints the small icon size Windows gives
// the program and the size of the icon wintray loaded. Without DPI awareness
// Windows says 16 at any scale; with it, 20, 24 or 32 at 125, 150 or 200%.
#include "../../wintray.c"          // for own_icon
#include <stdio.h>

static void quit(struct wintray_menu_item *m) { (void)m; wintray_exit(); }
static struct wintray_menu_item menu[] = {{"Exit", 0, 0, quit, NULL}, {NULL, 0, 0, NULL, NULL}};
static void CALLBACK done(HWND h, UINT m, UINT_PTR id, DWORD t) { (void)h; (void)m; (void)id; (void)t; wintray_exit(); }

int main(void)
{
    // The path as UTF-8, which argv isn't: it uses the system code page.
    int argc;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    static char path[4 * MAX_PATH];
    if (!argv || argc < 2 ||
        !WideCharToMultiByte(CP_UTF8, 0, argv[1], -1, path, sizeof path, NULL, NULL)) {
        puts("usage: scaling.exe C:\\full\\path\\app.ico [aware]");
        return 2;
    }
    if (argc > 2 && !lstrcmpiW(argv[2], L"aware"))
        SetProcessDPIAware();

    static struct wintray t;
    t.tooltip = "wintray scaling check";
    t.icon_filepath = path;
    t.menu = menu;
    if (wintray_init(&t)) {
        puts("wintray_init failed");
        return 1;
    }
    int want = GetSystemMetrics(SM_CXSMICON);
    ICONINFO ii;
    BITMAP bm = {0};
    if (own_icon && GetIconInfo(own_icon, &ii)) {
        GetObjectW(ii.hbmColor ? ii.hbmColor : ii.hbmMask, sizeof bm, &bm);
        DeleteObject(ii.hbmColor);
        DeleteObject(ii.hbmMask);
    }
    if (bm.bmWidth)
        printf("small icon size %d, icon loaded %ld pixels wide\n", want, bm.bmWidth);
    else
        printf("small icon size %d, no icon loaded from that path\n", want);
    SetTimer(NULL, 0, 3000, done);
    while (wintray_loop(1) == 0)
        ;
    return bm.bmWidth == want ? 0 : 1;
}
