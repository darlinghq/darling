#include <X11/Xlib.h>
#include <X11/Xutil.h>

int DarlingX11ReadNormalHints(unsigned long window,
                              int *hasMinAndMax,
                              int *minWidth, int *minHeight,
                              int *maxWidth, int *maxHeight)
{
    Display *display = XOpenDisplay(NULL);
    if (display == NULL)
        return 0;

    XSizeHints hints;
    long supplied = 0;
    Status found = XGetWMNormalHints(display, (Window)window, &hints, &supplied);
    if (found) {
        long expected = PMinSize | PMaxSize;
        *hasMinAndMax = ((supplied & expected) == expected) &&
                        ((hints.flags & expected) == expected);
        *minWidth = hints.min_width;
        *minHeight = hints.min_height;
        *maxWidth = hints.max_width;
        *maxHeight = hints.max_height;
    }

    XCloseDisplay(display);
    return found != 0;
}

void DarlingX11RequestResize(unsigned long window,
                             unsigned int width,
                             unsigned int height)
{
    Display *display = XOpenDisplay(NULL);
    if (display == NULL)
        return;

    XResizeWindow(display, (Window)window, width, height);
    XFlush(display);
    XCloseDisplay(display);
}
