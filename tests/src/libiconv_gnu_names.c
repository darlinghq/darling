/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * The <iconv.h> of the Mac OS X 10.4 SDK defines iconv_open and the others as
 * macros for names with the prefix "lib", so programs built with it import
 * these from libiconv. They are declared here as such a program sees them.
 */

#include <errno.h>
#include <iconv.h>
#include <stdio.h>
#include <string.h>

/* later headers may define some of these as macros */
#undef libiconv_open
#undef libiconv
#undef libiconv_close
#undef libiconvctl
#undef libiconvlist

extern iconv_t libiconv_open(const char* to, const char* from);
extern size_t libiconv(iconv_t cd, char** in, size_t* inLeft, char** out, size_t* outLeft);
extern int libiconv_close(iconv_t cd);
extern int libiconvctl(iconv_t cd, int request, void* argument);
extern void libiconvlist(int (*each)(unsigned int count, const char* const* names, void* data), void* data);

static int failed;

#define CHECK(condition) do { \
	if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failed = 1; } \
	} while (0)

static size_t convert(const char* to, const char* from, const char* in, size_t inLength, char* out, size_t outSize)
{
	iconv_t cd = libiconv_open(to, from);
	char* inPointer = (char*) in;
	char* outPointer = out;
	size_t outLeft = outSize;

	CHECK(cd != (iconv_t) -1);
	if (cd == (iconv_t) -1)
		return 0;
	CHECK(libiconv(cd, &inPointer, &inLength, &outPointer, &outLeft) != (size_t) -1);
	CHECK(inLength == 0);
	CHECK(libiconv_close(cd) == 0);
	return outSize - outLeft;
}

static int stop(unsigned int count, const char* const* names, void* data)
{
	CHECK(count > 0 && names != NULL && names[0] != NULL);
	++*(int*) data;
	return 1;
}

int main(void)
{
	/* "a", U+00E9, U+20AC */
	static const char utf8[] = "a\xc3\xa9\xe2\x82\xac";
	static const char utf16[] = { 0x00, 0x61, 0x00, (char) 0xe9, 0x20, (char) 0xac };
	char wide[32], back[32], bad[] = "\xff";
	char* in = bad;
	char* out = back;
	size_t inLeft = 1, outLeft = sizeof(back), length;
	int trivial = -1, calls = 0;
	iconv_t cd;

	length = convert("UTF-16BE", "UTF-8", utf8, strlen(utf8), wide, sizeof(wide));
	CHECK(length == sizeof(utf16) && memcmp(wide, utf16, sizeof(utf16)) == 0);
	length = convert("UTF-8", "UTF-16BE", utf16, sizeof(utf16), back, sizeof(back));
	CHECK(length == strlen(utf8) && memcmp(back, utf8, length) == 0);

	cd = libiconv_open("UTF-16BE", "UTF-8");
	CHECK(cd != (iconv_t) -1);
	errno = 0;
	CHECK(libiconv(cd, &in, &inLeft, &out, &outLeft) == (size_t) -1);
	CHECK(errno == EILSEQ);
	CHECK(libiconvctl(cd, ICONV_TRIVIALP, &trivial) == 0);
	CHECK(trivial == 0);
	CHECK(libiconv_close(cd) == 0);

	libiconvlist(stop, &calls);
	CHECK(calls == 1);

	printf(failed ? "FAIL\n" : "PASS\n");
	return failed;
}
