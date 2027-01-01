// Copyright (C) 2026 Lubos Dolezel
//
// TEGetHeight: the lines are numbered from 1, both ends count, the two numbers may come in either order and each is brought into
// the lines of the record (black-box observation on macOS 10.14.4 i386). A program that scrolls a text takes its range from the
// height of all lines.
#include <Carbon/Carbon.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	Rect dest = { 0, 0, 1000, 200 };
	Rect bounds = { 50, 50, 250, 350 };
	WindowRef window = NewCWindow(NULL, &bounds, "\p", false, documentProc, (WindowRef) -1, false, 0);

	SetPortWindowPort(window);

	TEHandle te = TENew(&dest, &dest);

	TESetText("one\rtwo\rthree", 13, te);
	CHECK((*te)->nLines == 3);

	long line = (*te)->lineHeight;

	CHECK(line > 0);
	CHECK(TEGetHeight(32767, 0, te) == 3 * line);
	CHECK(TEGetHeight(0, 32767, te) == 3 * line);
	CHECK(TEGetHeight(0, 3, te) == 3 * line);
	CHECK(TEGetHeight(3, 1, te) == 3 * line);
	CHECK(TEGetHeight(2, 1, te) == 2 * line);
	CHECK(TEGetHeight(1, 2, te) == 2 * line);
	CHECK(TEGetHeight(2, 2, te) == line);
	CHECK(TEGetHeight(0, 0, te) == line);
	CHECK(TEGetHeight(4, 4, te) == line);

	TESetText("", 0, te);
	CHECK(TEGetHeight(32767, 0, te) == line);
	TEDispose(te);

	// a styled record has no single line height in its lineHeight field
	te = TEStyleNew(&dest, &dest);
	TESetText("one\rtwo\rthree", 13, te);
	CHECK(TEGetHeight(32767, 0, te) > 0);
	CHECK(TEGetHeight(0, (*te)->nLines, te) == TEGetHeight(32767, 0, te));
	TEDispose(te);
	DisposeWindow(window);

	printf(g_failures ? "%d failures\n" : "PASS\n", g_failures);
	return g_failures != 0;
}
