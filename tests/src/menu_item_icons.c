// Guest test (i386): the icon calls of the Menu Manager. A new item has no icon; an icon handle and its type, or an
// icon index, are given back as set; an item that is not there is paramErr for the handle calls (observed on Mojave
// 10.14.4 i386).
//
// Build: clang -arch i386 menu_item_icons.c -framework Carbon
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
    Handle handle = NewHandle(16), got = (Handle) 1;
    UInt8 type = 99;
    short icon = 99;

    AppendMenu(menu, "\003one");
    OSStatus status = GetMenuItemIconHandle(menu, 1, &type, &got);
    GetItemIcon(menu, 1, &icon);
    report("new item", status == noErr && type == 0 && got == NULL && icon == 0);

    status = SetMenuItemIconHandle(menu, 1, kMenuSmallIconType, handle);
    report("set handle", status == noErr && GetMenuItemIconHandle(menu, 1, &type, &got) == noErr
        && type == kMenuSmallIconType && got == handle);
    status = SetMenuItemIconHandle(menu, 1, kMenuNoIcon, NULL);
    report("remove handle", status == noErr && GetMenuItemIconHandle(menu, 1, &type, &got) == noErr
        && type == 0 && got == NULL);
    report("no such item", SetMenuItemIconHandle(menu, 7, kMenuSmallIconType, handle) == paramErr
        && GetMenuItemIconHandle(menu, 7, &type, &got) == paramErr);
    SetItemIcon(menu, 1, 44);
    GetItemIcon(menu, 1, &icon);
    report("icon index", icon == 44);
    return failures != 0;
}
