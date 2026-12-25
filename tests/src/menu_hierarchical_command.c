// Guest test (i386): an item whose command key is hMenuCmd has the submenu whose ID is its mark, whether it is set
// with AppendMenu() or SetItemCmd() (Menu Manager reference; observed on Mojave 10.14.4 i386: no command key, the
// ID follows the mark).
//
// Build: clang -arch i386 menu_hierarchical_command.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    failures += !ok;
}

static int isItem(MenuRef menu, MenuItemIndex item, int command, int mark, int hierarchical)
{
    CharParameter cmd = -1, ch = -1;
    MenuID id = -1;
    UInt16 key = 1;

    GetItemCmd(menu, item, &cmd);
    GetItemMark(menu, item, &ch);
    return cmd == command && ch == mark && GetMenuItemHierarchicalID(menu, item, &id) == noErr && id == hierarchical
        && GetMenuItemCommandKey(menu, item, false, &key) == noErr && key == 0;
}

int main(void)
{
    MenuRef menu = NewMenu(200, "\001m");
    MenuRef sub = NewMenu(150, "\001s");
    MenuRef found = NULL;

    AppendMenu(menu, "\005a/\033!\226");     // "a/", hMenuCmd, "!", 150
    report("AppendMenu", isItem(menu, 1, hMenuCmd, 150, 150));
    InsertMenu(sub, -1);
    report("submenu", GetMenuItemHierarchicalMenu(menu, 1, &found) == noErr && found == sub);

    AppendMenu(menu, "\001b");
    SetItemCmd(menu, 2, hMenuCmd);
    report("SetItemCmd", isItem(menu, 2, hMenuCmd, 0, 0));
    SetItemMark(menu, 2, 150);
    report("mark gives the ID", isItem(menu, 2, hMenuCmd, 150, 150));
    SetItemCmd(menu, 2, 0);
    report("command cleared", isItem(menu, 2, 0, 150, 0));
    return failures != 0;
}
