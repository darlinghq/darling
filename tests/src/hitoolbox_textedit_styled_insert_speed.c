// Copyright (C) 2026 Lubos Dolezel
//
// Styled text of a few thousand characters goes into a TextEdit record in a moment (TextEdit reference: TEStyleInsert, TEStyleNew).
// A record in a window port that holds 6000 characters in runs of different fonts, faces and sizes is laid out by the insert; the
// insert must take well under a second, not minutes. Needs a window system. 32-bit only.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("PASSED (TextEdit's classic records are 32-bit only)\n");
	return 0;
}
#else
static double now(void)
{
	struct timeval tv;

	gettimeofday(&tv, NULL);
	return tv.tv_sec + tv.tv_usec / 1e6;
}

int main(void)
{
	enum { kLength = 6400, kRuns = 40 };
	Rect frame = { 50, 50, 400, 500 }, dest = { 0, 0, 3000, 400 };
	char* text = malloc(kLength);

	for (int i = 0; i < kLength; i++)
		text[i] = (i % 61 == 60) ? '\r' : (i % 7 == 6) ? ' ' : 'a' + (i * 5) % 26;

	InitCursor();
	WindowRef window = NewCWindow(NULL, &frame, (ConstStr255Param) "\4Text", true, 0, (WindowRef) -1, false, 0);

	CHECK(window != NULL);
	if (!window)
		return 1;
	SetPort(GetWindowPort(window));
	TEHandle te = TEStyleNew(&dest, &dest);

	CHECK(te != NULL);
	StScrpHandle scrap = (StScrpHandle) NewHandleClear(2 + kRuns * sizeof(ScrpSTElement));

	(*scrap)->scrpNStyles = kRuns;
	for (int i = 0; i < kRuns; i++)
	{
		ScrpSTElement* e = &(*scrap)->scrpStyleTab[i];

		e->scrpStartChar = i * (kLength / kRuns);
		e->scrpHeight = 14;
		e->scrpAscent = 11;
		e->scrpFont = (i % 3) ? 3 : 22;
		e->scrpFace = (i % 4) ? 0 : bold;
		e->scrpSize = 9 + (i % 5);
	}
	double start = now();

	TEStyleInsert(text, kLength, scrap, te);
	double took = now() - start;

	printf("TEStyleInsert of %d characters in %d runs: %.2f s\n", kLength, kRuns, took);
	CHECK(took < 10.0);
	CHECK((*te)->teLength == kLength);
	CHECK((*te)->nLines > 10);
	TEDispose(te);
	DisposeWindow(window);
	if (g_failures)
		return 1;
	printf("PASSED\n");
	return 0;
}
#endif
