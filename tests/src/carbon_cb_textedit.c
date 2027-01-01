// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

static void findWord(unsigned short currentPos, short caller, TEPtr pTE, TEHandle hTE,
	unsigned short* wordStart, unsigned short* wordEnd)
{
	*wordStart = 0;
	*wordEnd = currentPos;
}

static TERecalcUPP savedRecalc;
static unsigned recalcCalls, findCalls;

static void recalc(TEPtr text, unsigned short length, unsigned short* start, unsigned short* first, unsigned short* last)
{
	recalcCalls++;
	InvokeTERecalcUPP(text, length, start, first, last, savedRecalc);
}

static void doText(TEPtr text, unsigned short first, unsigned short last, short selector, GrafPtr* port, short* position)
{
	if (selector == teFind)
	{
		findCalls++;
		*position = 2;
	}
}

static void test_text_hooks(void)
{
	Rect bounds = { 0, 0, 80, 110 };
	TEHandle text = TENew(&bounds, &bounds);
	CHECK(text);
	if (!text)
		return;
	TEDoTextUPP previous = TEGetDoTextHook(), drawHook = NewTEDoTextUPP(doText);
	savedRecalc = TEGetRecalcHook();
	TERecalcUPP recalcHook = NewTERecalcUPP(recalc);
	CHECK(previous && savedRecalc && drawHook && recalcHook);
	TESetRecalcHook(recalcHook);
	CHECK(TEGetRecalcHook() == recalcHook);
	TESetText("word", 4, text);
	TECalText(text);
	CHECK(recalcCalls > 0 && (*text)->nLines > 0);
	TESetDoTextHook(drawHook);
	CHECK(TEGetDoTextHook() == drawHook);
	Point point = { 2, 2 };
	CHECK(TEGetOffset(point, text) == 2 && findCalls > 0);
	TESetDoTextHook(previous);
	TESetRecalcHook(savedRecalc);
	DisposeTEDoTextUPP(drawHook);
	DisposeTERecalcUPP(recalcHook);
	TEDispose(text);
}

int main(void)
{
	Handle saved = TEGetScrapHandle(), data = NewHandle(8);

	CHECK(data != NULL);
	if (!data)
		return 1;
	TESetScrapHandle(data);
	CHECK(TEGetScrapHandle() == data);
	CHECK(TEScrapHandle() == data);
	TESetScrapHandle(saved);
	CHECK(TEGetScrapHandle() == saved);
	DisposeHandle(data);

	TEFindWordUPP old = TEGetFindWordHook(), hook = NewTEFindWordUPP(findWord);
	unsigned short first = 8, last = 9;

	CHECK(hook != NULL);
	TESetFindWordHook(hook);
	InvokeTEFindWordUPP(3, teWordSelect, NULL, NULL, &first, &last, TEGetFindWordHook());
	CHECK(first == 0 && last == 3);
	TESetFindWordHook(old);
	DisposeTEFindWordUPP(hook);

	test_text_hooks();
	if (!failures)
		puts("PASS carbon_cb_textedit");
	return failures != 0;
}
