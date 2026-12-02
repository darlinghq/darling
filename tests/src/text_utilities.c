// Copyright (C) 2026 Lubos Dolezel
//
// The text utilities of CarbonCore: EqualString, StripDiacritics, the order calls, CharacterByteType, FontToScript,
// GetScriptVariable, Munger, GetIndString (quirks). The values are those observed on macOS 10.14.4 (i386).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>

static int g_failures;
static volatile int g_line;
static void onAlarm(int sig)
{
	char text[64] = "TIMEOUT after line ";
	int n = (int) strlen(text), v = g_line, digits = 0, t = v;
	do { digits++; t /= 10; } while (t);
	for (int i = digits - 1; i >= 0; i--) { text[n + i] = '0' + v % 10; v /= 10; }
	text[n + digits] = '\n';
	write(1, text, n + digits + 1);
	_exit(2);
}
#define CHECK(cond) do { g_line = __LINE__; if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP text_utilities (32-bit only)\n");
	return 0;
}
#else

int main(void)
{
	setbuf(stdout, NULL);
	signal(SIGALRM, onAlarm);
	alarm(90);

// ---- Text utilities
	const unsigned char accented[] = { 4, 'c', 'a', 'f', 0x8E };   // Mac Roman e acute
	const unsigned char upper[] = { 4, 'C', 'A', 'F', 'e' };
	CHECK(EqualString(accented, upper, false, false));
	CHECK(!EqualString(accented, upper, true, false));
	CHECK(!EqualString(accented, upper, false, true));
	CHECK(EqualString(upper, upper, true, true));
	CHECK(!EqualString(upper, (const unsigned char*) "\3abc", false, false));
	unsigned char text[] = { 'c', 'a', 'f', 0x8E, 0xA0, 0x80 };
	StripDiacritics((Ptr) text, 6, 0);
	CHECK(memcmp(text, "cafe\xA0" "A", 6) == 0);
	unsigned char text2[] = { 'c', 'a', 'f', 0x8E, 'x' };
	UppercaseStripDiacritics((Ptr) text2, 5, 0);
	CHECK(memcmp(text2, "CAFEX", 5) == 0);
	CHECK(CharacterByteType((Ptr) "abc", 1, 0) == smSingleByte);
	unsigned char sjis[] = { 'a', 0x82, 0xA0, 'b' };   // text_utilities_quirk_character_byte_type_ranges
	CHECK(CharacterByteType((Ptr) sjis, 0, smJapanese) == smSingleByte && CharacterByteType((Ptr) sjis, 1, smJapanese) == smFirstByte
		&& CharacterByteType((Ptr) sjis, 2, smJapanese) == smLastByte && CharacterByteType((Ptr) sjis, 3, smJapanese) == smSingleByte);
	CHECK(ScriptOrder(0, 0) == 0 && ScriptOrder(0, 1) == -1 && ScriptOrder(1, 0) == 1);   // text_utilities_quirk_script_order_is_code_order
	CHECK(LanguageOrder(0, 11) == -1 && LanguageOrder(11, 0) == 1 && LanguageOrder(3, 3) == 0);
	CHECK(TextOrder("a", "b", 1, 1, 0, 0, 0, 0) == -1 && TextOrder("b", "a", 1, 1, 0, 0, 0, 0) == 1 && TextOrder("a", "a", 1, 1, 0, 0, 0, 0) == 0);
	CHECK(TextOrder("A", "a", 1, 1, 0, 0, 0, 0) == -1);   // text_utilities_quirk_text_order_upper_case_first
	CHECK(TextOrder("ab", "abc", 2, 3, 0, 0, 0, 0) == -1 && TextOrder("\x8E", "f", 1, 1, 0, 0, 0, 0) == -1);
	CHECK(FontToScript(0) == 0 && FontToScript(21) == 0);   // text_utilities_quirk_font_to_script_is_roman
	CHECK(GetSysDirection() == 0);
	CHECK(GetScriptVariable(0, 0) == 0x1000 && GetScriptVariable(0, 4) == 255 && GetScriptVariable(0, 1) == 0);   // ..._script_variables_roman

	// Munger: search and replace, insertion, replacement by length, and the quirks
	Handle m = NewHandle(10);
	memcpy(*m, "abcdefghij", 10);
	CHECK(Munger(m, 0, "def", 3, "XY", 2) == 5 && GetHandleSize(m) == 9 && memcmp(*m, "abcXYghij", 9) == 0);
	CHECK(Munger(m, 0, "zzz", 3, "Q", 1) == -1);
	CHECK(Munger(m, 2, NULL, 0, "123", 3) == 5 && memcmp(*m, "ab123cXYghij", 12) == 0);
	CHECK(Munger(m, 2, NULL, 3, "AB", 2) == 4 && memcmp(*m, "abABcXYghij", 11) == 0);
	CHECK(Munger(m, 0, "AB", 2, NULL, 0) == 2 && GetHandleSize(m) == 11);   // text_utilities_quirk_munger_nil_replacement
	CHECK(Munger(m, 1, NULL, -1, "ZZ", 2) == 3 && GetHandleSize(m) == 3 && memcmp(*m, "aZZ", 3) == 0);
	CHECK(Munger(m, 0, "Z", 1, "", 0) == 1 && memcmp(*m, "aZ", 2) == 0 && GetHandleSize(m) == 2);
	CHECK(Munger(m, -1, "Q", 1, "Q", 1) == -1);
	DisposeHandle(m);
	Str255 str;
	str[0] = 77;
	GetIndString(str, 20000, 1);
	CHECK(str[0] == 0);
	CHECK(GetString(20000) == NULL);

		printf(g_failures ? "FAILED %d checks\n" : "PASS text_utilities\n", g_failures);
	return g_failures != 0;
}
#endif
