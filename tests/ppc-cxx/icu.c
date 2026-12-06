/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * ICU (libicucore) of the ppc slice, through its C interface: word and line break iterators and collators. ICU is C++
 * code that runs on the slice's libc++ (its mutexes are std::call_once and std::mutex). Built by build.sh in this
 * directory; run it in the guest: `darling shell <output>` prints a line for each check and "PASS".
 */

#include <stdio.h>
#include <string.h>
#include <unicode/ubrk.h>
#include <unicode/ucol.h>
#include <unicode/ustring.h>

static int failures;
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		printf("%s: ", passed_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

static int boundaries(UBreakIteratorType type, const UChar* text, int32_t length, int32_t* out, int max)
{
	UErrorCode status = U_ZERO_ERROR;
	UBreakIterator* bi = ubrk_open(type, "en_US", text, length, &status);
	if (U_FAILURE(status) || bi == NULL) {
		printf("ubrk_open: %s\n", u_errorName(status));
		return -1;
	}
	int n = 0;
	for (int32_t at = ubrk_first(bi); at != UBRK_DONE && n < max; at = ubrk_next(bi))
		out[n++] = at;
	ubrk_close(bi);
	return n;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);

	UChar text[64];
	UErrorCode status = U_ZERO_ERROR;
	int32_t length = 0;
	u_strFromUTF8(text, 64, &length, "Hello, big world.", -1, &status);
	CHECK(U_SUCCESS(status) && length == 17, "u_strFromUTF8 (%d)", (int) length);

	// Words: Hello|,| |big| |world|.
	int32_t at[16];
	int n = boundaries(UBRK_WORD, text, length, at, 16);
	CHECK(n == 8 && at[1] == 5 && at[4] == 10 && at[6] == 16 && at[7] == 17,
	      "ubrk_open(UBRK_WORD): %d boundaries, Hello ends at %d", n, n > 1 ? (int) at[1] : -1);

	// Lines: after "Hello, ", "big ", "world."
	n = boundaries(UBRK_LINE, text, length, at, 16);
	CHECK(n == 4 && at[1] == 7 && at[2] == 11 && at[3] == 17, "ubrk_open(UBRK_LINE): %d boundaries (%d, %d)", n,
	      n > 1 ? (int) at[1] : -1, n > 2 ? (int) at[2] : -1);

	// A second iterator of each kind (the cached rules)
	n = boundaries(UBRK_LINE, text, length, at, 16);
	CHECK(n == 4, "ubrk_open(UBRK_LINE) again: %d boundaries", n);

	// Collation: case and accents come after the base letters
	status = U_ZERO_ERROR;
	UCollator* coll = ucol_open("en_US", &status);
	CHECK(U_SUCCESS(status) && coll != NULL, "ucol_open(en_US): %s", u_errorName(status));
	if (coll != NULL) {
		UChar a[8], b[8], c[8];
		u_strFromUTF8(a, 8, NULL, "apple", -1, &status);
		u_strFromUTF8(b, 8, NULL, "Banana", -1, &status);
		u_strFromUTF8(c, 8, NULL, "\xc3\xa1pple", -1, &status);
		CHECK(ucol_strcoll(coll, a, -1, b, -1) == UCOL_LESS, "ucol_strcoll: apple < Banana");
		CHECK(ucol_strcoll(coll, a, -1, c, -1) == UCOL_LESS && ucol_strcoll(coll, c, -1, b, -1) == UCOL_LESS,
		      "ucol_strcoll: apple < \xc3\xa1pple < Banana");
		ucol_setStrength(coll, UCOL_PRIMARY);
		CHECK(ucol_strcoll(coll, a, -1, c, -1) == UCOL_EQUAL, "ucol_strcoll, primary strength: apple = \xc3\xa1pple");
		ucol_close(coll);
	}
	status = U_ZERO_ERROR;
	UCollator* sv = ucol_open("sv", &status);
	if (sv != NULL) {
		UChar z[4], ae[4];
		u_strFromUTF8(z, 4, NULL, "z", -1, &status);
		u_strFromUTF8(ae, 4, NULL, "\xc3\xa4", -1, &status);
		CHECK(U_SUCCESS(status) && ucol_strcoll(sv, z, -1, ae, -1) == UCOL_LESS, "ucol_strcoll(sv): z < \xc3\xa4");
		ucol_close(sv);
	} else {
		CHECK(0, "ucol_open(sv): %s", u_errorName(status));
	}

	if (failures == 0)
		printf("PASS\n");
	else
		printf("FAIL (%d failures)\n", failures);
	return failures != 0;
}
