// Copyright (C) 2026 Lubos Dolezel
//
// Guest test (i386): a program that reads events with WaitNextEvent() gets a click in the menu bar (here the strip of
// a window made with the Carbon Window Manager) as a mouse down that FindWindow() places in the menu bar, and
// MenuSelect() then gives the item chosen (Event Manager and Menu Manager reference).
//
// Needs a window system (X11 or Wayland). The clicks are posted with CGEventPost(). Prints PASS or FAIL.
//
// Build: clang -arch i386 carbon_menu_click_event.c -framework Carbon
#include <Carbon/Carbon.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static WindowRef g_window;
static int g_step;

// the window-system number of the window of this process (there is one)
static int windowNumber(void)
{
    CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID);
    int number = 0;

    for (CFIndex i = 0; list && i < CFArrayGetCount(list); i++)
    {
        CFDictionaryRef info = CFArrayGetValueAtIndex(list, i);
        CFDictionaryRef dict = CFDictionaryGetValue(info, kCGWindowBounds);
        int pid = 0;
        CGRect bounds;

        CFNumberGetValue(CFDictionaryGetValue(info, kCGWindowOwnerPID), kCFNumberIntType, &pid);
        if (pid == getpid() && dict && CGRectMakeWithDictionaryRepresentation(dict, &bounds) && bounds.size.width >= 440)
            CFNumberGetValue(CFDictionaryGetValue(info, kCGWindowNumber), kCFNumberIntType, &number);
    }
    if (list)
        CFRelease(list);
    return number;
}

static void mouse(CGEventType type, double x, double y)
{
    CGEventRef event = CGEventCreateMouseEvent(NULL, type, CGPointMake(x, y), kCGMouseButtonLeft);

    // as the events of the pointer do, it names the window under it
    CGEventSetIntegerValueField(event, kCGMouseEventWindowUnderMousePointer, windowNumber());
    CGEventPost(kCGSessionEventTap, event);
    CFRelease(event);
}

// a click on the title, then one on the first item below it
static void step(EventLoopTimerRef timer, void *data)
{
    Rect content;

    GetWindowBounds(g_window, kWindowContentRgn, &content);
    double x = content.left + 20, y = content.top - 11;

    switch (g_step++)
    {
        case 0: mouse(kCGEventLeftMouseDown, x, y); break;
        case 1: mouse(kCGEventLeftMouseUp, x, y); break;
        case 2: mouse(kCGEventLeftMouseDown, x, y + 22); break;
        case 3: mouse(kCGEventLeftMouseUp, x, y + 22); break;
    }
}

static void on_alarm(int sig)
{
    printf("FAIL: timed out in step %d\n", g_step);
    _exit(1);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY"))
    {
        printf("SKIP: no window system\n");
        return 0;
    }
    signal(SIGALRM, on_alarm);
    alarm(60);

    MenuRef menu = NewMenu(6001, "\004File");
    AppendMenu(menu, "\014First;Second");
    InsertMenu(menu, 0);
    DrawMenuBar();

    Rect bounds = { 200, 200, 500, 640 };
    if (CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, &bounds, &g_window) != noErr)
        return 1;
    ShowWindow(g_window);

    EventLoopTimerRef timer;
    InstallEventLoopTimer(GetCurrentEventLoop(), 2.0, 1.0, NewEventLoopTimerUPP(step), NULL, &timer);

    for (int i = 0; i < 600; i++)
    {
        EventRecord event;
        WindowRef window = NULL;

        if (!WaitNextEvent(everyEvent, &event, 6, NULL) || event.what != mouseDown)
            continue;

        WindowPartCode part = FindWindow(event.where, &window);
        if (part != inMenuBar)
        {
            printf("FAIL: mouse down in part %d\n", part);
            return 1;
        }
        SInt32 choice = MenuSelect(event.where);
        int ok = choice == ((6001 << 16) | 1);
        printf("%s: chose %lx\n", ok ? "PASS" : "FAIL", (long) choice);
        return !ok;
    }
    printf("FAIL: no mouse down from WaitNextEvent\n");
    return 1;
}
