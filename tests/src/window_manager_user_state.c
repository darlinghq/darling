// Guest test (i386): the user state of a window is what SetWindowUserState() gave, and ZoomWindow() goes back to it
// (Window Manager reference).
//
// Build: clang -arch i386 window_manager_user_state.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    failures += !ok;
}

static int isRect(const Rect *r, short top, short left, short bottom, short right)
{
    return r->top == top && r->left == left && r->bottom == bottom && r->right == right;
}

int main(void)
{
    Rect bounds = { 100, 100, 300, 400 };
    Rect user = { 120, 150, 320, 450 };
    Rect got = { 0, 0, 0, 0 };
    WindowRef window;

    if (CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, &bounds, &window) != noErr)
        return 1;
    ShowWindow(window);

    SetWindowUserState(window, &user);
    report("set and get", GetWindowUserState(window, &got) == &got && isRect(&got, 120, 150, 320, 450));

    ZoomWindow(window, inZoomOut, false);
    ZoomWindow(window, inZoomIn, false);
    GetWindowBounds(window, kWindowContentRgn, &got);
    report("zoom in goes to the user state", got.right - got.left == 300 && got.bottom - got.top == 200);

    DisposeWindow(window);
    return failures != 0;
}
