// Copyright (C) 2026 Lubos Dolezel
//
// The dialog color table ('dctb') with the ID of a dialog resource gives the content color of the dialog's window, and an alert
// color table ('actb') that of an alert (Inside Macintosh: Macintosh Toolbox Essentials, Dialog Manager; both have the format of
// the window color table, 'wctb'). A dialog without one keeps the default. Needs a window system.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("PASS carbon_dialog_color_table (resource dialogs are 32-bit only)\n");
	return 0;
}
#else

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static void add(OSType type, short id, const void* bytes, Size size)
{
	Handle h = NewHandle(size);

	memcpy(*h, bytes, size);
	AddResource(h, type, id, "\p");
	CHECK(ResError() == noErr);
}

static void put16(unsigned char** p, int v) { *(*p)++ = (v >> 8) & 255; *(*p)++ = v & 255; }

static int isColor(WindowRef window, const RGBColor* want)
{
	RGBColor got = { 0, 0, 0 };

	return GetWindowContentColor(window, &got) == noErr && got.red == want->red && got.green == want->green && got.blue == want->blue;
}

static const RGBColor kDialog = { 0x1111, 0x8888, 0x3333 }, kAlert = { 0x9999, 0x2222, 0x4444 };
static int alertSeen;

static pascal Boolean alertFilter(DialogRef dialog, EventRecord* event, DialogItemIndex* hit)
{
	CHECK(isColor(GetDialogWindow(dialog), &kAlert));
	alertSeen = 1;
	*hit = 1;
	return true;
}

static void colorTable(OSType type, short id, const RGBColor* color)
{
	unsigned char bytes[16], *p = bytes;

	put16(&p, 0); put16(&p, 0);          // seed
	put16(&p, 0);                        // flags
	put16(&p, 0);                        // one entry
	put16(&p, 0);                        // the content
	put16(&p, color->red); put16(&p, color->green); put16(&p, color->blue);
	add(type, id, bytes, p - bytes);
}

int main(void)
{
	unsigned char bytes[64], *p;
	char dir[] = "/tmp/carbon_dialog_color_XXXXXX", path[256];
	FSRef fileRef;
	FSSpec spec;

	CHECK(mkdtemp(dir) != NULL);
	snprintf(path, sizeof path, "%s/c.rsrc", dir);
	fclose(fopen(path, "w"));
	CHECK(FSPathMakeRef((const UInt8 *) path, &fileRef, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&fileRef, 0, NULL, NULL, &spec, NULL) == noErr);
	FSpCreateResFile(&spec, 'TEST', 'rsrc', 0);
	CHECK(ResError() == noErr);
	short file = FSpOpenResFile(&spec, fsRdWrPerm);
	CHECK(file != -1);

	// an item list with one button, "OK"
	p = bytes;
	put16(&p, 0);
	put16(&p, 0); put16(&p, 0);
	put16(&p, 60); put16(&p, 60); put16(&p, 80); put16(&p, 140);
	*p++ = 4; *p++ = 2; *p++ = 'O'; *p++ = 'K';
	add('DITL', 128, bytes, p - bytes);

	// visible dialogs 128 (with a table) and 129 (without), and an alert 128
	for (short id = 128; id <= 129; id++)
	{
		p = bytes;
		put16(&p, 80); put16(&p, 80); put16(&p, 180); put16(&p, 280);
		put16(&p, dBoxProc);
		*p++ = 1; *p++ = 0; *p++ = 0; *p++ = 0;
		put16(&p, 0); put16(&p, 0);
		put16(&p, 128);
		*p++ = 0; *p++ = 0;
		add('DLOG', id, bytes, p - bytes);
	}
	p = bytes;
	put16(&p, 80); put16(&p, 80); put16(&p, 180); put16(&p, 280);
	put16(&p, 128);
	put16(&p, 0x4444);
	add('ALRT', 128, bytes, p - bytes);
	colorTable('dctb', 128, &kDialog);
	colorTable('actb', 128, &kAlert);

	DialogRef with = GetNewDialog(128, NULL, (WindowRef) -1), without = GetNewDialog(129, NULL, (WindowRef) -1);
	CHECK(with != NULL && without != NULL);
	if (with && without)
	{
		CHECK(isColor(GetDialogWindow(with), &kDialog));
		CHECK(!isColor(GetDialogWindow(without), &kDialog));
		DisposeDialog(with);
		DisposeDialog(without);
	}
	Alert(128, NewModalFilterUPP(alertFilter));
	CHECK(alertSeen);

	CloseResFile(file);
	unlink(path);
	rmdir(dir);
	if (failures)
		return 1;
	printf("PASS carbon_dialog_color_table\n");
	return 0;
}
#endif
