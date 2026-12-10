// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// C2PStr and P2CStr (c2pstr and p2cstr in the 32-bit interfaces) convert a string in place and return the same pointer (Inside
// Macintosh: Text, "Using the Text Utilities"; Universal Interfaces' TextUtils.h: StringPtr C2PStr(Ptr cString), Ptr P2CStr(StringPtr
// pString)). A program that ignores the result, as old programs do, reads the converted string from the buffer it passed. The bytes
// after the string are not touched by the conversion, so the C string ends at the zero it writes and not at whatever follows.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	unsigned char buf[256 + 8];

	// C to Pascal, in place
	memset(buf, 0xEC, sizeof buf);
	strcpy((char*) buf, "Guest");
	StringPtr p = C2PStr((char*) buf);
	CHECK((void*) p == (void*) buf);
	CHECK(buf[0] == 5 && memcmp(buf + 1, "Guest", 5) == 0);
	CHECK(buf[6] == 0xEC); // the byte after the 5 characters and their length is whatever was there after the zero

	// Pascal to C, in place: the result ends at the zero that replaces the length byte's place after the characters
	memset(buf, 0, sizeof buf);
	buf[0] = 5;
	memcpy(buf + 1, "Guest", 5);
	buf[6] = 0xEC; buf[7] = 0x98; buf[8] = 0x28; // what a longer string left behind, and a zero after it
	char* c = P2CStr(buf);
	CHECK((void*) c == (void*) buf);
	CHECK(strcmp((char*) buf, "Guest") == 0);
	CHECK(strlen((char*) buf) == 5);

	// the empty string both ways
	buf[0] = 0; buf[1] = 'x';
	CHECK(strlen(P2CStr(buf)) == 0 && buf[0] == 0);
	buf[0] = 0;
	CHECK(C2PStr((char*) buf) == (StringPtr) buf && buf[0] == 0);

	// the longest Pascal string, 255 characters, goes to a C string of 255 characters and back
	buf[0] = 255;
	for (int i = 1; i <= 255; i++)
		buf[i] = 'a' + i % 26;
	buf[256] = 0;
	CHECK(strlen(P2CStr(buf)) == 255);
	CHECK(buf[0] == 'a' + 1 && buf[254] == 'a' + 255 % 26 && buf[255] == 0);
	C2PStr((char*) buf);
	CHECK(buf[0] == 255 && buf[1] == 'a' + 1 && buf[255] == 'a' + 255 % 26);

#if !__LP64__
	// the lower-case spellings of the 32-bit interfaces
	memset(buf, 0, sizeof buf);
	strcpy((char*) buf, "Peter");
	CHECK(c2pstr((char*) buf) == (StringPtr) buf && buf[0] == 5 && memcmp(buf + 1, "Peter", 5) == 0);
	CHECK(p2cstr(buf) == (char*) buf && strcmp((char*) buf, "Peter") == 0);
#endif

	if (g_failures == 0)
		printf("PASS carboncore_textutils_cstr\n");
	return g_failures != 0;
}
