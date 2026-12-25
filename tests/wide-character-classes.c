// Copyright (C) 2026 Lubos Dolezel
// Guest test: the wide-character classes, column widths and case mappings of the UTF-8 locales.
// A representative set of code points; the expected answers are those of macOS 26.7.3, except
// where marked as taken from macOS 10.14.4 (the older release answers more widely there).
// Compile for the guest: clang tests/wide-character-classes.c
#include <ctype.h>
#include <locale.h>
#include <stdio.h>
#include <wchar.h>
#include <wctype.h>

static int failures;
static const char *current_locale;

#define CHECK(code, expression) do { \
		wint_t c = (code); \
		if (!(expression)) { \
			printf("FAIL: %s U+%04X: %s\n", current_locale, (unsigned)c, #expression); \
			failures++; \
		} \
	} while (0)

static void run(void)
{
	// ideographs, kana and Hangul are alphabetic and two columns wide
	static const wint_t wide_letters[] = {
		0x3005, 0x3042, 0x30AB, 0x3400, 0x4E2D, 0x9FFF, 0xAC00, 0xFA0E, 0x20000, 0x30000 };
	for (size_t i = 0; i < sizeof(wide_letters) / sizeof(wide_letters[0]); i++)
		CHECK(wide_letters[i], iswalpha(c) && iswalnum(c) && iswprint(c) && iswgraph(c)
			&& !iswupper(c) && !iswlower(c) && !iswdigit(c) && !iswspace(c) && wcwidth(c) == 2);

	// cased letters: Latin, Greek, Cyrillic, Armenian, fullwidth, Deseret and Adlam
	static const struct { wint_t upper, lower; } pairs[] = {
		{ 'A', 'a' }, { 0xC9, 0xE9 }, { 0x391, 0x3B1 }, { 0x3A9, 0x3C9 }, { 0x410, 0x430 },
		{ 0x42F, 0x44F }, { 0x531, 0x561 }, { 0xFF21, 0xFF41 }, { 0x10400, 0x10428 },
		{ 0x1E900, 0x1E922 } };
	for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
		CHECK(pairs[i].upper, iswalpha(c) && iswupper(c) && !iswlower(c)
			&& towlower(c) == pairs[i].lower && towupper(c) == c);
		CHECK(pairs[i].lower, iswalpha(c) && iswlower(c) && !iswupper(c)
			&& towupper(c) == pairs[i].upper && towlower(c) == c);
	}
	CHECK(0xB5, towupper(c) == 0x39C);

	// Arabic, Hebrew, Devanagari and Thai letters are alphabetic without case, one column wide
	static const wint_t letters[] = { 0x5D0, 0x627, 0x915, 0xE01 };
	for (size_t i = 0; i < sizeof(letters) / sizeof(letters[0]); i++)
		CHECK(letters[i], iswalpha(c) && !iswupper(c) && !iswlower(c) && wcwidth(c) == 1
			&& towupper(c) == c && towlower(c) == c);

	// combining marks and format characters take no column
	static const wint_t marks[] = { 0x300, 0x301, 0x64B, 0x903, 0x93E, 0xE31, 0x20DD, 0xFE0F, 0xE0100 };
	for (size_t i = 0; i < sizeof(marks) / sizeof(marks[0]); i++)
		CHECK(marks[i], !iswalpha(c) && !iswcntrl(c) && iswprint(c) && wcwidth(c) == 0);
	CHECK(0x1160, iswalpha(c) && wcwidth(c) == 0);
	CHECK(0x200B, iswcntrl(c) && !iswprint(c) && wcwidth(c) == 0);
	CHECK(0x200D, iswcntrl(c) && !iswprint(c) && wcwidth(c) == 0);

	// emoji and other symbols
	CHECK(0x1F600, iswprint(c) && iswgraph(c) && !iswalpha(c) && wcwidth(c) == 2);
	CHECK(0x231A, wcwidth(c) == 2);
	CHECK(0x2600, wcwidth(c) == 1);
	CHECK(0x1F1E6, wcwidth(c) == 1);
	// symbols are punctuation on macOS 10.14.4
	CHECK(0x2600, iswpunct(c));
	CHECK(0x1F600, iswpunct(c));
	CHECK('+', iswpunct(c));
	CHECK('!', iswpunct(c));
	CHECK(0x3001, iswpunct(c) && wcwidth(c) == 2);
	CHECK(0xAD, iswprint(c) && wcwidth(c) == 1); // macOS 10.14.4

	// only ASCII digits are digits; other digits are still alphanumeric
	CHECK('7', iswdigit(c) && iswxdigit(c) && iswalnum(c) && !iswalpha(c));
	CHECK('f', iswxdigit(c) && iswalpha(c));
	CHECK(0x660, !iswdigit(c) && !iswxdigit(c) && iswalnum(c) && wcwidth(c) == 1);
	CHECK(0xFF10, !iswdigit(c) && !iswxdigit(c) && iswalnum(c) && wcwidth(c) == 2);

	// spaces and controls
	CHECK(' ', iswspace(c) && iswblank(c) && iswprint(c) && !iswgraph(c));
	CHECK('\t', iswspace(c) && iswblank(c) && iswcntrl(c) && wcwidth(c) == -1);
	CHECK('\n', iswspace(c) && !iswblank(c) && iswcntrl(c));
	CHECK(0x85, iswspace(c) && iswcntrl(c)); // macOS 10.14.4
	CHECK(0x3000, iswspace(c) && iswblank(c) && wcwidth(c) == 2); // blank: macOS 10.14.4
	CHECK(0x2028, iswspace(c) && !iswblank(c) && wcwidth(c) == 0);
	CHECK(0x1B, iswcntrl(c) && !iswprint(c) && !iswspace(c));

	// private use is printable; surrogates and unassigned code points are nothing
	CHECK(0xE000, iswprint(c) && !iswalpha(c) && wcwidth(c) == 1);
	CHECK(0xD800, !iswprint(c) && !iswalpha(c) && !iswcntrl(c) && wcwidth(c) == -1);
	CHECK(0xFDD0, !iswprint(c) && wcwidth(c) == -1);
	CHECK(0x10FFFF, !iswprint(c) && wcwidth(c) == -1);

	// the narrow functions agree for ASCII
	CHECK('a', isalpha(c) && !isupper(c) && toupper(c) == 'A');
}

int main(void)
{
	static const char *const locales[] = { "en_US.UTF-8", "C.UTF-8", "am_ET.UTF-8", "ja_JP.UTF-8" };
	for (size_t i = 0; i < sizeof(locales) / sizeof(locales[0]); i++) {
		current_locale = locales[i];
		if (!setlocale(LC_CTYPE, current_locale)) {
			printf("FAIL: setlocale(%s)\n", current_locale);
			failures++;
			continue;
		}
		run();
	}
	printf("%s: %d failure(s)\n", failures ? "FAIL" : "PASS", failures);
	return failures != 0;
}
