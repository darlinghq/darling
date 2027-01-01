// Guest test (i386): the menu of the application's Dock tile. There is none at first; the menu set is given back and
// held with a reference of its own, and NULL takes it away (retain counts observed on Mojave 10.14.4 i386).
//
// Build: clang -arch i386 menu_dock_tile.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    failures += !ok;
}

int main(void)
{
    MenuRef menu = NewMenu(200, "\001m");

    report("none at first", GetApplicationDockTileMenu() == NULL);
    report("set", SetApplicationDockTileMenu(menu) == noErr && GetApplicationDockTileMenu() == menu
        && GetMenuRetainCount(menu) == 2);
    report("set again", SetApplicationDockTileMenu(menu) == noErr && GetMenuRetainCount(menu) == 2);
    report("remove", SetApplicationDockTileMenu(NULL) == noErr && GetApplicationDockTileMenu() == NULL
        && GetMenuRetainCount(menu) == 1);
    return failures != 0;
}
