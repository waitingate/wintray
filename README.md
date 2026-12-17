# wintray

A small C library that puts an icon in the Windows notification area (the
tray next to the clock), with a tooltip and a right-click menu.

![A wintray menu with a grayed-out title, check marks, a submenu and separator lines](docs/menu.png)

- Two files: add `wintray.h` and `wintray.c` to your program.
- Menus can have check marks, grayed-out items, separator lines and submenus.
- All text is UTF-8, so any language works.
- Only the Win32 API: no other libraries, not even the C runtime. It works in
  an exe or a DLL, on Windows 7 and later.
- Builds with MinGW-w64 (GCC) and with Visual Studio (MSVC).

On this page: [Quick start](#quick-start), [How it works](#how-it-works),
[Your own icon](#your-own-icon), [Examples](#examples), [API](#api),
[Common problems](#common-problems), [Good to know](#good-to-know),
[Other compilers](#other-compilers), [Limits](#limits), [Testing](#testing).

## Quick start

You need a C compiler for Windows. The commands here use
[MinGW-w64](https://winlibs.com/), which is GCC for Windows; for Visual
Studio, see [Other compilers](#other-compilers).

Copy `wintray.h` and `wintray.c` from this repository into a new folder, and
save this next to them as `app.c`:

```c
#include "wintray.h"

static void quit(struct wintray_menu_item *item)
{
    wintray_exit();                     // removes the icon and ends the loop in main()
}

static struct wintray_menu_item menu[] = {
    { .text = "Exit", .cb = quit },
    { 0 }                               // the end of the menu: an item with no text
};

static struct wintray tray = {
    .tooltip = "My tool",               // shown when the mouse rests on the icon
    .menu = menu,
};

int main(void)
{
    if (wintray_init(&tray) < 0)        // shows the icon
        return 1;
    while (wintray_loop(1) == 0) {}     // handles clicks until wintray_exit()
    return 0;
}
```

Build it in that folder:

```
gcc -Os -s -mwindows -static -o app.exe app.c wintray.c -luser32 -lshell32
```

- `-mwindows` makes a program without a console window.
- `-static` puts the MinGW runtime into the exe, so it runs on PCs without
  MinGW. With the usual UCRT build of MinGW-w64, the exe also needs the
  Universal C Runtime: Windows 10 and 11 have it, Windows 7 and 8.1 get it
  with update KB2999226.
- `-Os -s` make the exe smaller.
- `-luser32 -lshell32` link the two Windows libraries that wintray uses.

Run `app.exe`, right-click the new icon and choose Exit. Can't find the icon?
Windows 11 hides new icons at first: click the `^` arrow next to the clock.

## How it works

You describe the icon in a `struct wintray`: the tooltip, the menu, and if
you like an icon of your own and a function to call on a left click. The menu
is an array of `struct wintray_menu_item`, one per line, ending with an empty
item (`{ 0 }`). Then four calls do the work:

- `wintray_init(&tray)` shows the icon. It returns 0, or -1 if that failed.
- `wintray_loop(1)` waits for a click or another message and handles it,
  which is when your callbacks run. Call it again and again until it returns
  -1.
- `wintray_update(&tray)` shows what you changed in the struct or the menu,
  such as a new tooltip or a check mark.
- `wintray_exit()` removes the icon and makes `wintray_loop()` return -1.

`wintray_get_instance()` gives you the struct back, which is handy inside a
menu callback (the first example below uses it).

wintray doesn't copy the struct, the menu or the strings; it keeps pointers to
them. So they have to stay where they are while the icon is shown: make them
static or global, not local variables. And call wintray only from the thread
that called `wintray_init()`.

## Your own icon

Without one, the tray shows the standard Windows program icon. There are two
ways to use your own `.ico` file.

The easier one puts it into the exe, so there is no extra file to ship.
Create `app.rc` with this line:

```
1 ICON "icon.ico"
```

Set `.icon_id = 1` in the `tray` struct, then build with:

```
windres app.rc -O coff -o app_rc.o
gcc -Os -s -mwindows -static -o app.exe app.c wintray.c app_rc.o -luser32 -lshell32
```

The other one loads it from a file at run time. Set `.icon_filepath` to the
file's full path, such as `"C:\\Program Files\\My Tool\\icon.ico"` (in C,
each backslash is written twice), and keep the file in a folder that only you
or administrators can change. A relative path such as `"icon.ico"` won't load:
Windows would look for it in several folders, every folder on the PATH
included, and might pick up somebody else's file. For the same reason wintray
won't open a device or a named pipe, such as `\\.\COM1`, `NUL` or
`\\server\pipe\name`. A network path works, but Windows then connects to that
server with your login on every `wintray_update()`, and wintray waits for it.

If the icon doesn't load, the tray shows the standard icon, and there is no
error. [Common problems](#common-problems) has the usual reasons.

## Examples

Each example with a `main()` is a complete program; build it like the quick
start.

### Check marks, submenus and separators

This is the menu in the picture at the top, after choosing Paused.

```c
#include "wintray.h"

static void toggle(struct wintray_menu_item *item)
{
    item->checked = !item->checked;
    wintray_update(wintray_get_instance());     // show the change
}

static void pick_speed(struct wintray_menu_item *item);

static struct wintray_menu_item speed[] = {
    { .text = "Slow", .cb = pick_speed },
    { .text = "Normal", .checked = 1, .cb = pick_speed },
    { .text = "Fast", .cb = pick_speed },
    { 0 }
};

// Checks the chosen speed and unchecks the others.
static void pick_speed(struct wintray_menu_item *item)
{
    for (struct wintray_menu_item *m = speed; m->text; m++)
        m->checked = (m == item);
    wintray_update(wintray_get_instance());
}

static void quit(struct wintray_menu_item *item)
{
    wintray_exit();
}

static struct wintray_menu_item menu[] = {
    { .text = "My tool 1.0", .disabled = 1 },   // grayed out, can't be clicked
    { .text = "-" },                            // a separator line
    { .text = "Paused", .cb = toggle },
    { .text = "Speed", .submenu = speed },      // opens the speed menu
    { .text = "-" },
    { .text = "Exit", .cb = quit },
    { 0 }
};

static struct wintray tray = { .tooltip = "My tool", .menu = menu };

int main(void)
{
    if (wintray_init(&tray) < 0)
        return 1;
    while (wintray_loop(1) == 0) {}
    return 0;
}
```

### Do something on a left click

When `cb` is set in the `tray` struct, a left click calls it (once for a
double-click) and a right click opens the menu. Without `cb`, both open the
menu.

```c
#include <windows.h>
#include "wintray.h"

static void say_hello(struct wintray *tray)
{
    MessageBoxW(NULL, L"Hello from the tray", L"My tool", MB_OK);
}

static void quit(struct wintray_menu_item *item)
{
    wintray_exit();
}

static struct wintray_menu_item menu[] = {
    { .text = "Exit", .cb = quit },
    { 0 }
};

static struct wintray tray = { .tooltip = "Click me", .cb = say_hello, .menu = menu };

int main(void)
{
    if (wintray_init(&tray) < 0)
        return 1;
    while (wintray_loop(1) == 0) {}
    return 0;
}
```

### Change the tooltip every second

Call wintray only from the thread that called `wintray_init()`. A thread timer
runs on that thread, inside `wintray_loop()`, so it's the right place for work
that repeats, and it may call `wintray_update()` or `wintray_exit()` even
while the menu is open.

```c
#include <stdio.h>
#include <windows.h>
#include "wintray.h"

static void quit(struct wintray_menu_item *item)
{
    wintray_exit();
}

static struct wintray_menu_item menu[] = {
    { .text = "Exit", .cb = quit },
    { 0 }
};

static struct wintray tray = { .tooltip = "Starting", .menu = menu };
static char tip[64];                    // wintray keeps the pointer, so not a local
static int seconds;

static void CALLBACK every_second(HWND hwnd, UINT msg, UINT_PTR id, DWORD time)
{
    seconds++;
    snprintf(tip, sizeof tip, "Running for %d seconds", seconds);
    tray.tooltip = tip;
    wintray_update(&tray);
}

int main(void)
{
    if (wintray_init(&tray) < 0)
        return 1;
    SetTimer(NULL, 0, 1000, every_second);   // NULL window: a thread timer
    while (wintray_loop(1) == 0) {}
    return 0;
}
```

The icon changes the same way: with two icons in `app.rc` (`1 ICON "idle.ico"`
and `2 ICON "busy.ico"`), set `tray.icon_id = 2` and call `wintray_update(&tray)`.

### Keep your own main loop

`wintray_loop(1)` waits for the next message, such as a click or a timer, and
handles it. `wintray_loop(0)` handles one message if one is waiting and
otherwise returns at once. Either way it returns only when the message has
been handled: if a click opened the menu, that's when the menu closes, and the
same goes for a callback that shows a dialog.

If your program has a loop of its own, put this in place of the quick start's
`while` line, with `#include <windows.h>` at the top. It waits up to 10 ms for
a message instead of sleeping, so a click is handled at once:

```c
for (;;) {
    // your own work here
    MsgWaitForMultipleObjectsEx(0, NULL, 10, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    if (wintray_loop(0) < 0)
        break;
}
```

### From C++

`wintray.h` works from C++. Compile `wintray.c` as C. C++20 takes the
`.field =` style of the C examples, with the fields in the order of the API
below; before C++20, list the values in that order:

```cpp
#include "wintray.h"

static void quit(wintray_menu_item *) { wintray_exit(); }

static wintray_menu_item menu[] = {
    {"Exit", 0, 0, quit, nullptr},
    {nullptr, 0, 0, nullptr, nullptr}
};
static wintray tray = {nullptr, "My tool", nullptr, menu, 0};

int main()
{
    if (wintray_init(&tray) < 0)
        return 1;
    while (wintray_loop(1) == 0) {}
}
```

```
gcc -c -Os wintray.c -o wintray.o
g++ -Os -s -mwindows -static -o app.exe app.cpp wintray.o -luser32 -lshell32
```

## API

All of it, as `wintray.h` declares it:

```c
struct wintray_menu_item;

struct wintray {
    const char *icon_filepath;          // .ico file (full path), used if icon_id is 0
    const char *tooltip;                // UTF-8
    void (*cb)(struct wintray *);       // left click; if NULL, left click opens the menu
    struct wintray_menu_item *menu;     // ends with an item whose text is NULL
    int icon_id;                        // icon resource ID (1 to 65535), or 0
};

struct wintray_menu_item {
    const char *text;                   // UTF-8, "-" for a separator
    int disabled;                       // 1: grayed out
    int checked;                        // 1: check mark
    void (*cb)(struct wintray_menu_item *);    // called when the item is clicked
    struct wintray_menu_item *submenu;  // NULL, or an array like the main menu
};

int  wintray_init(struct wintray *tray);    // 0 on success, -1 on error or if already running
int  wintray_loop(int blocking);            // handles one message (1: waits for one); -1 on WM_QUIT
void wintray_update(struct wintray *tray);  // call after changing the icon, tooltip or menu
void wintray_exit(void);                    // removes the icon and its window, which posts WM_QUIT

// The struct that the last wintray_init() or wintray_update() took; NULL before
// the first wintray_init().
struct wintray *wintray_get_instance(void);
```

## Common problems

### I can't see the icon

Windows 11 hides new icons at first: click the `^` arrow next to the clock.
To keep it on the taskbar, turn it on in Settings, under Personalization,
Taskbar, Other system tray icons. If it isn't in either place, check what
`wintray_init()` returned: -1 means there is no icon, for example because the
program already shows one (wintray does one per program).

### The tray shows the standard icon instead of mine

wintray doesn't report an icon it couldn't load; it shows the standard one
instead. With `icon_id`, check that `app_rc.o` is on the build line and that
the number in `app.rc` is the same. With `icon_filepath`, the file has to
exist and the path has to be a full one, valid UTF-8 and within the
[limit](#limits): a path that is too long is never cut short, since that
could make it name a different file. Relative paths, devices and pipes never
load (see [Your own icon](#your-own-icon)).

### The icon looks blurry

On a screen scaled above 100%, a program that isn't DPI aware is told that
small icons are 16 pixels, and Windows stretches what it shows, the menu too.
At 150% your icon is then a 16x16 picture blown up to 24 pixels. Call
`SetProcessDPIAware()` before `wintray_init()`, or declare DPI awareness in
the program's manifest, and wintray loads the size the screen really uses:
20, 24 or 32 pixels at 125, 150 or 200%, so put those sizes in the icon.
wintray leaves this to you because it applies to the whole program; in a DLL
it is the host program's choice.

### An & in my menu text is gone, or a letter is underlined

In menu text, `&` underlines the next letter as a shortcut key; write `&&`
for a real `&`. Take care with text you didn't write yourself, such as file
names: double every `&` in it. And a text of just `-` becomes a separator
line.

### Clicking a menu item did nothing

When the program changes the menu while it is open (from a timer, say), a
click counts only if the item is still there and the same after the change
(more in [Good to know](#good-to-know)). So an item whose text keeps
changing, such as a clock or a counter, can't be clicked once it changed
under the open menu. Show a value like that in a disabled item of its own.

### A message box closes as soon as it opens

`wintray_exit()` posts `WM_QUIT`, which ends every message loop on the
thread, a message box's too. Show the message box before you call
`wintray_exit()`.

### A callback runs again while its dialog is open

While a callback shows a dialog or message box, the icon keeps working:
another click calls `cb` again, inside the first call, and the menu still
opens. Use a flag if a callback must not run twice at once.

### The program uses more memory once the menu has been opened

Opening the menu takes the keyboard focus, so Windows loads its input method
(IME) support into the program. On Windows 11 with a Chinese input method
that came to about 40 DLLs, 10 threads and 4 MB, kept until the program
exits. A program with nothing to type into can call `ImmDisableIME(-1)` (from
`<imm.h>`, link `imm32`) before `wintray_init()`. On a thread of its own, as
in a DLL, `ImmDisableIME(GetCurrentThreadId())` turns it off for that thread
only. wintray doesn't do this itself, because it would also turn off Chinese,
Japanese and Korean typing in the program's own windows.

### The icon went away

If Explorer restarted, the icon comes back by itself within a few seconds. If
another program closed the icon's window (taskkill without /f, an
installer), the icon is gone and `wintray_loop()` returns -1, as after
`wintray_exit()`. Call `wintray_init()` again if you want it back.

## Good to know

- Items you take out of the menu aren't used again once `wintray_update()`
  returns, so you can free them then.
- `wintray_update()` and `wintray_exit()` do nothing while there is no icon
  window: before a `wintray_init()` succeeds, and after `wintray_exit()` or
  the window being closed, until the next one. So code that sets up the
  tooltip and menu can run before the icon is shown, on the thread that will
  call `wintray_init()`, and a second `wintray_exit()` posts no second
  `WM_QUIT`. Do check what `wintray_init()` returns, though: after a failed
  one, `wintray_loop(1)` just waits like any message loop.
- An open menu never changes under the user. A `wintray_update()` made while
  it is open waits until it closes, and runs before the clicked item's `cb`.
  The click then counts only if the new menu still has, in the same place, an
  item with the same text, `cb`, `checked` and `disabled` (and not in a
  grayed-out submenu), since the user chose what they saw; `cb` gets the new
  item.
- To show the icon again after `wintray_exit()`, call `wintray_init()` once
  `wintray_loop()` has returned -1, not from inside a callback or timer.
- A `WM_QUIT` from your own code ends `wintray_loop()` too, but leaves the
  icon. Call `wintray_exit()` to remove it. That posts one more `WM_QUIT`, so
  call `wintray_loop()` once more before a new `wintray_init()`; it returns -1
  at once.
- If your program runs as administrator, ordinary programs can still send
  clicks to its icon, because Windows lets those messages through for tray
  icons. They can run `cb` or open the menu, though choosing an item still
  takes the user. So don't let `cb` start anything an ordinary program
  shouldn't be able to.
- In a DLL, run wintray on a thread of its own, since `wintray_exit()` posts
  `WM_QUIT`. Stop it before the DLL is unloaded, and not from `DllMain`, as
  `wintray_exit()` only works on the wintray thread: post `WM_QUIT` to that
  thread (`PostThreadMessageW`), call `wintray_exit()` there once
  `wintray_loop()` returns -1, and wait for the thread to end.

## Other compilers

wintray needs C99 or later. In Visual Studio or another IDE, add `wintray.c`
to your project and link `user32.lib` and `shell32.lib`, plus `kernel32.lib`
if the project leaves out the default libraries. From a Developer Command
Prompt, the quick start builds with:

```
cl /std:c11 app.c wintray.c user32.lib shell32.lib
```

GitHub Actions builds `wintray.c` with MSVC for x64 and x86 at
`/std:c11 /W4 /WX`, without the C runtime, along with the examples above. If
your program doesn't use the C runtime either, turn off the compiler checks
that call into it: `/GS-`, and in a new Visual Studio project also the SDL
checks (`/sdl-`), the run-time checks (no `/RTC1`) and Just My Code (`/JMC-`).
With GCC, leave out `-fstack-protector-strong` and `-fstack-protector-all` for
the same reason.

## Limits

- One icon per program.
- Up to 256 menu items and 256 submenus, at most 8 levels deep.
- 255 characters per menu item and 127 for the tooltip, counted in UTF-16
  units, so most emoji count as two. Longer text is cut between characters,
  which can still split an emoji made of several, such as a flag.
- Icon file paths of up to 259 units. A longer one isn't cut short; it loads
  no icon.
- Windows 7 or later.

## Coming from zserge/tray or dmikushin/tray

Replace `tray_` with `wintray_` and `struct tray` with `struct wintray`.
Strings are UTF-8 instead of the ANSI code page, `icon_filepath` has to be the
full path of an .ico file (the originals use `ExtractIconEx`, which also takes
an .exe or .dll, and a relative path), and `struct wintray` has an extra
`icon_id` field at the end.

zserge/tray needs a few more changes: `icon` is now `icon_filepath`,
`struct tray_menu` is now `struct wintray_menu_item` (without the `context`
field), and `struct wintray` has `tooltip` and `cb` before `menu`, so check
your initializers.

## Testing

I build it with MinGW-w64 GCC 13.2 (WinLibs) and do the checks by hand on
Windows 11; earlier versions were also tried under Wine.

Most of the testing needs no Windows at all. `test/test.c` runs the library
against fake Win32 functions, with clicks and Explorer calls coming in at
awkward moments; `sh test/run.sh` builds and runs it on Linux under
AddressSanitizer. GitHub Actions runs it on every push to main, every pull
request and once a week, and also builds `wintray.c` with MinGW-w64 and with
MSVC, 64 and 32 bit, and every complete example in this README.

The same tests build on Windows with MinGW too, just without
AddressSanitizer:

```
gcc -std=gnu11 -fshort-wchar -g -O1 -fsanitize=undefined -fsanitize-trap=undefined -Wall -Wextra -I test test/test.c -o logic-test.exe
.\logic-test.exe exe
.\logic-test.exe dll
.\logic-test.exe gmhfail
```

Before a release I also check by hand that a double-click calls `cb` once, a
fast double right-click opens one menu, and the icon from `icon_id` shows.

The two programs in `test/manual/` are for checks that need the real desktop;
the comment at the top of each says how to build and run it. `restart.c` shows
an icon and prints when Explorer loses it and gets it back: restart Windows
Explorer from Task Manager while it runs. `scaling.c` prints the small icon
size Windows reports and the size wintray loaded, with and without DPI
awareness.
Explorer remembers every program that has shown a tray icon, under
`HKCU\Control Panel\NotifyIconSettings`, so delete their entries afterwards
or they stay listed in Settings.

## License

MIT, see [LICENSE](LICENSE). The API is based on
[tray](https://github.com/zserge/tray) by Serge Zaitsev.
