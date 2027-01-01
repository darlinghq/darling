// Guest test (i386): TXNDrawCFStringTextBox() makes the box the rectangle of the text (top and left kept for flush
// left text), wraps unless told not to, only measures with kTXNDontDrawTextMask and rejects an empty box, as observed
// on macOS 10.14.4.
//
// Build: clang -arch i386 mlte_text_box.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    failures += !ok;
}

static OSStatus box(CFStringRef text, OptionBits tags, Rect *r, short right)
{
    TXNTextBoxOptionsData options = { tags, 0, 0, 0, NULL };
    Rect in = { 10, 20, 200, right };

    *r = in;
    return TXNDrawCFStringTextBox(text, r, NULL, &options);
}

int main(void)
{
    CFStringRef word = CFSTR("Hi"), line = CFSTR("a somewhat longer line of text that must wrap in the box");
    Rect one, wrapped, straight, empty = { 10, 20, 10, 20 }, r;
    Rect bounds = { 100, 100, 400, 500 };
    WindowRef window;

    report("one line", box(word, kTXNDontDrawTextMask, &one, 120) == noErr && one.top == 10 && one.left == 20
        && one.right > 20 && one.right < 120 && one.bottom > 15 && one.bottom < 40);
    report("wraps", box(line, kTXNDontDrawTextMask, &wrapped, 120) == noErr && wrapped.right <= 120
        && wrapped.bottom > one.bottom + 10);
    report("no wrap", box(line, kTXNDontDrawTextMask | kTXNDontWrapTextMask, &straight, 120) == noErr
        && straight.right > 120 && straight.bottom == one.bottom);
    report("empty text", box(CFSTR(""), kTXNDontDrawTextMask, &r, 120) == noErr && r.bottom == 200 && r.right == 120);
    report("empty box", TXNDrawCFStringTextBox(word, &empty, NULL, NULL) == paramErr);

    if (CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, &bounds, &window) != noErr)
        return 1;
    ShowWindow(window);
    SetPortWindowPort(window);
    report("draws", box(line, 0, &r, 120) == noErr && r.bottom == wrapped.bottom);
    DisposeWindow(window);
    return failures != 0;
}
