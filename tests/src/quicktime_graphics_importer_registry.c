// Copyright (C) 2026 Lubos Dolezel
// The graphics importers are Component Manager components that exist without a QuickTime call before, under the file
// type and under the file name extension (QuickTime). Expected values are black-box observation of macOS 10.14.4 (i386).
#include <QuickTime/QuickTime.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

// a 2 x 2 GIF picture: red, green, blue, white
static const unsigned char kGif[] = { 'G','I','F','8','9','a', 2,0,2,0, 0xA1,0,0, 255,0,0, 0,255,0, 0,0,255, 255,255,255,
	0x2C, 0,0,0,0, 2,0,2,0, 0, 2, 3, 0x44,0x34,0x05, 0, 0x3B };

static unsigned count(OSType subtype, UInt32 flags, UInt32 mask)
{
	ComponentDescription d = { GraphicsImporterComponentType, subtype, 0, flags, mask };
	return (unsigned) CountComponents(&d);
}

int main(void)
{
	static const OSType subtypes[] = { 'BMP ', 'BMPf', 'GIF ', 'GIFf', 'JPE ', 'JPEG', 'JPG ', 'PCT ', 'PIC ', 'PICT', 'PNG ',
		'PNGf', 'PSD ', '8BPS', 'TGA ', 'TPIC', 'TIF ', 'TIFF' };
	ComponentInstance ci;

	for (size_t i = 0; i < sizeof(subtypes) / sizeof(subtypes[0]); i++) {
		ci = NULL;
		OSErr err = OpenADefaultComponent(GraphicsImporterComponentType, subtypes[i], &ci);
		if (err != noErr || !ci) {
			printf("FAIL: no importer for '%.4s' (subtype %u), error %d\n", (const char *) &subtypes[i], (unsigned) i, err);
			failures++;
		} else
			CloseComponent(ci);
	}

	// extensions are upper case, and an unknown type or subtype is cantFindHandler
	ci = (ComponentInstance) 1;
	CHECK(OpenADefaultComponent(GraphicsImporterComponentType, 'gif ', &ci) == cantFindHandler && ci == NULL);
	CHECK(OpenADefaultComponent('zzzz', 'zzzz', &ci) == cantFindHandler);
	CHECK(OpenDefaultComponent(GraphicsImporterComponentType, 'zzzz') == NULL);

	// the flag 0x1000 marks an extension: the flags count in the bits of the mask
	CHECK(count('TGA ', 0, 0) == 1);
	CHECK(count('TGA ', 0, 0x1000) == 0);
	CHECK(count('TGA ', 0x1000, 0x1000) == 1);
	CHECK(count('GIF ', 0, 0x1000) == 0);
	CHECK(count('GIFf', 0, 0x1000) == 1);

	// the importer found by extension reads a picture
	ci = NULL;
	CHECK(OpenADefaultComponent(GraphicsImporterComponentType, 'GIF ', &ci) == noErr && ci);
	if (ci) {
		Handle data = NewHandle(sizeof kGif);
		memcpy(*data, kGif, sizeof kGif);
		Rect r = { 9, 9, 9, 9 };
		CHECK(GraphicsImportSetDataHandle(ci, data) == noErr);
		CHECK(GraphicsImportGetNaturalBounds(ci, &r) == noErr && r.right == 2 && r.bottom == 2);
		CloseComponent(ci);
		DisposeHandle(data);
	}

	printf("%d failures\n", failures);
	return failures != 0;
}
