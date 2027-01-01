/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * c2pstrcpy and p2cstrcpy (CopyCStringToPascal, CopyPascalStringToC) with the destination being the source: the characters are
 * moved by one byte, as c2pstr and p2cstr move them. Black-box observation on macOS 10.14.4 i386 gives the same results.
 */
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(what, cond) do { if (cond) printf("PASS %s\n", what); else { printf("FAIL %s\n", what); failures++; } } while (0)

int main(void)
{
	char buffer[300];
	unsigned char pstr[300];

	strcpy(buffer, "ROMs");
	c2pstrcpy((StringPtr) buffer, buffer);
	CHECK("c2pstrcpy in place", buffer[0] == 4 && memcmp(buffer + 1, "ROMs", 4) == 0);
	p2cstrcpy(buffer, (ConstStr255Param) buffer);
	CHECK("p2cstrcpy in place", strcmp(buffer, "ROMs") == 0);
	strcpy(buffer, "Saved Games:NonexistentFile");
	CopyCStringToPascal(buffer, (StringPtr) buffer);
	CHECK("CopyCStringToPascal in place", buffer[0] == 27 && memcmp(buffer + 1, "Saved Games:NonexistentFile", 27) == 0);
	CopyPascalStringToC((ConstStr255Param) buffer, buffer);
	CHECK("CopyPascalStringToC in place", strcmp(buffer, "Saved Games:NonexistentFile") == 0);
	// apart, and a C string of more than 255 characters is cut to 255
	memset(buffer, 'x', 299);
	buffer[299] = 0;
	c2pstrcpy(pstr, buffer);
	CHECK("c2pstrcpy cuts to 255", pstr[0] == 255 && pstr[255] == 'x');
	memset(buffer, 'x', 299);
	buffer[299] = 0;
	c2pstrcpy((StringPtr) buffer, buffer);
	CHECK("c2pstrcpy in place cuts to 255", (unsigned char) buffer[0] == 255 && buffer[1] == 'x' && buffer[255] == 'x');
	p2cstrcpy(buffer, (ConstStr255Param) "\003abc");
	CHECK("p2cstrcpy apart", strcmp(buffer, "abc") == 0);
	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
