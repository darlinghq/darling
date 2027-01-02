// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Lubos Dolezel
// The Font Manager of a program of the classic Mac OS (_QDSetClassicFontFamilies, which the classic launcher calls): the numbers of the
// font families are in the documented ranges, the standard families exist with their documented numbers, the font resources of the
// open files are families, and the list of families can be limited without taking the other fonts away. A program that is not classic is
// not changed.
// Reference: Inside Macintosh: Text, "Font Family IDs" (the constants and table 4-1); Technical Note TE02, "Font Family Numbers"; Inside
// Macintosh: Macintosh Toolbox Essentials, "AppendResMenu" (all open resource files; no names that start with a period or a percent
// sign).
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_classic_font_families (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); g_failures++; } } while (0)

enum { kMost = 4096 };
struct List { int count; struct { SInt16 number; char name[256]; } item[kMost]; };
static struct List g_before, g_all, g_classic, g_named;

static const struct { const char *name; SInt16 number; } kConstants[] = { {"New York", 2}, {"Geneva", 3}, {"Monaco", 4}, {"Venice", 5}, {"London", 6},
	{"Athens", 7}, {"San Francisco", 8}, {"Toronto", 9}, {"Cairo", 11}, {"Los Angeles", 12}, {"Times", 20}, {"Helvetica", 21}, {"Courier", 22},
	{"Symbol", 23}, {"Mobile", 24}, {"Chicago", 0}, {"Palatino", 0} };
enum { kConstantCount = sizeof(kConstants) / sizeof(kConstants[0]) };

static void (*setFamilies)(SInt32 fonts, const char *names);

static void toC(ConstStr255Param p, char *c)
{
	memcpy(c, p + 1, p[0]);
	c[p[0]] = 0;
}

static void readList(struct List *list)
{
	FMFontFamilyIterator it;
	FMFontFamily family;

	list->count = 0;
	CHECK(FMCreateFontFamilyIterator(NULL, NULL, 0, &it) == noErr, "no iterator");
	while (list->count < kMost && FMGetNextFontFamily(&it, &family) == noErr) {
		Str255 name;
		CHECK(FMGetFontFamilyName(family, name) == noErr, "family %d has no name", family);
		list->item[list->count].number = family;
		toC(name, list->item[list->count++].name);
	}
	FMDisposeFontFamilyIterator(&it);
}

static int find(const struct List *list, const char *name)
{
	for (int i = 0; i < list->count; i++)
		if (strcmp(list->item[i].name, name) == 0)
			return i;
	return -1;
}

static int constantOf(const char *name)
{
	for (int i = 0; i < kConstantCount; i++)
		if (strcasecmp(kConstants[i].name, name) == 0)
			return i;
	return -1;
}

static short numberOf(const char *name)
{
	Str255 p;
	short number = -7;

	p[0] = (unsigned char) strlen(name);
	memcpy(p + 1, name, p[0]);
	GetFNum(p, &number);
	return number;
}

static const char *nameOf(short number)
{
	static char name[256];
	Str255 p;

	GetFontName(number, p);
	toC(p, name);
	return name;
}

static short widthIn(short number)
{
	TextFont(number);
	TextSize(18);
	return TextWidth("September Wim", 0, 13);
}

// The numbers of the list are those a Roman font family can have
static void checkNumbers(const struct List *list, const char *what)
{
	for (int i = 0; i < list->count; i++) {
		const char *name = list->item[i].name;
		SInt16 number = list->item[i].number;
		int c = constantOf(name);

		if (c >= 0 && kConstants[c].number)
			CHECK(number == kConstants[c].number, "%s: %s has the number %d", what, name, number);
		else
			CHECK(number >= 1024 && number <= 16382, "%s: %s has the number %d", what, name, number);
		CHECK(numberOf(name) == number, "%s: GetFNum of %s is %d, not %d", what, name, numberOf(name), number);
		CHECK(i == 0 || number > list->item[i - 1].number, "%s: the numbers are not in order, each once", what);
	}
}

static void checkAll(void)
{
	static const char *const always[] = { "New York", "Geneva", "Monaco", "Times", "Helvetica", "Courier" };
	int ambiguous = 0;

	setFamilies(1, NULL);
	readList(&g_all);
	checkNumbers(&g_all, "all");
	CHECK(g_all.count == g_before.count, "all: %d families, %d before", g_all.count, g_before.count);
	for (int i = 0; i < g_before.count; i++) {
		CHECK(find(&g_all, g_before.item[i].name) >= 0, "all: %s is gone", g_before.item[i].name);
		// the number that the family has for other programs still names it, unless it is now another one's
		int taken = 0;
		for (int k = 0; k < g_all.count; k++)
			taken |= g_all.item[k].number == g_before.item[i].number;
		if (taken)
			ambiguous++;
		else
			CHECK(strcmp(nameOf(g_before.item[i].number), g_before.item[i].name) == 0, "the number %d is %s, not %s", g_before.item[i].number,
				nameOf(g_before.item[i].number), g_before.item[i].name);
	}
	printf("%d families, %d of whose other numbers are taken\n", g_all.count, ambiguous);
	for (size_t i = 0; i < sizeof(always) / sizeof(always[0]); i++) {
		short number = kConstants[constantOf(always[i])].number;
		CHECK(numberOf(always[i]) == number, "%s is %d", always[i], numberOf(always[i]));
		CHECK(strcmp(nameOf(number), always[i]) == 0, "%d is %s, not %s", number, nameOf(number), always[i]);
		CHECK(RealFont(number, 12), "%s is no real font", always[i]);
	}
	CHECK(numberOf("Palatino") >= 1024 && numberOf("Palatino") <= 16382, "Palatino is %d", numberOf("Palatino"));
	if (find(&g_before, "New York") < 0)
		CHECK(widthIn(2) == widthIn(20), "New York is %d wide, its stand-in %d", widthIn(2), widthIn(20));
	CHECK(numberOf("No Such Font Family") == 0, "an unknown family is %d", numberOf("No Such Font Family"));
	CHECK(nameOf(1000)[0] == 0 && !RealFont(1000, 12), "1000 is %s", nameOf(1000));
}

static void checkClassic(void)
{
	int hidden = -1;

	setFamilies(2, NULL);
	readList(&g_classic);
	checkNumbers(&g_classic, "classic");
	for (int i = 0; i < g_classic.count; i++)
		CHECK(constantOf(g_classic.item[i].name) >= 0, "classic: %s is in the list", g_classic.item[i].name);
	CHECK(find(&g_classic, "Times") >= 0 && find(&g_classic, "Geneva") >= 0 && find(&g_classic, "Palatino") >= 0, "classic: a standard family is missing");
	for (int i = 0; i < g_all.count && hidden < 0; i++)
		if (find(&g_classic, g_all.item[i].name) < 0)
			hidden = i;
	if (hidden < 0) {
		printf("no family to hide\n");
		return;
	}
	// a document that uses a font that is not in the list keeps it, by name and by number
	short number = g_all.item[hidden].number;
	const char *name = g_all.item[hidden].name;
	CHECK(numberOf(name) == number && strcmp(nameOf(number), name) == 0 && RealFont(number, 12), "%s (%d) is %d and %s", name, number, numberOf(name),
		nameOf(number));
	short hiddenWidth = widthIn(number);
	setFamilies(1, NULL);
	CHECK(widthIn(number) == hiddenWidth, "%s is %d wide when it is not in the list and %d when it is", name, hiddenWidth, widthIn(number));

	char names[600];
	snprintf(names, sizeof(names), " %s , No Such Font,,times", name);
	setFamilies(2, names);
	readList(&g_named);
	CHECK(g_named.count == (strcmp(name, "Times") ? 2 : 1) && find(&g_named, name) >= 0 && find(&g_named, "Times") >= 0, "named: %d families", g_named.count);
	setFamilies(2, " , ");
	readList(&g_named);
	CHECK(g_named.count == g_classic.count, "no names: %d families, not %d", g_named.count, g_classic.count);
}

static int menuHas(MenuRef menu, const char *name)
{
	int found = 0;

	for (int i = 1; i <= CountMenuItems(menu); i++) {
		Str255 text;
		char c[256];
		GetMenuItemText(menu, (short) i, text);
		toC(text, c);
		found += strcmp(c, name) == 0;
	}
	return found;
}

// The font resources of an open file
static void checkResources(void)
{
	FSRef dir;
	FSCatalogInfo info;
	short file;
	Boolean load = LMGetResLoad();

	CHECK(FSPathMakeRef((const UInt8 *) "/private/tmp", &dir, NULL) == noErr, "no /private/tmp");
	CHECK(FSGetCatalogInfo(&dir, kFSCatInfoVolume | kFSCatInfoNodeID, &info, NULL, NULL, NULL) == noErr, "no catalog information");
	HCreateResFile(info.volume, (SInt32) info.nodeID, "\pqdclassicfonts.rsrc");
	file = HOpenResFile(info.volume, (SInt32) info.nodeID, "\pqdclassicfonts.rsrc", fsRdWrPerm);
	CHECK(file > 0, "no resource file");
	if (file <= 0)
		return;
	AddResource(NewHandleClear(54), 'FOND', 3000, "\pDarling Own Family");
	AddResource(NewHandleClear(54), 'FOND', 3001, "\p%Darling Percent");
	AddResource(NewHandleClear(54), 'FOND', 3002, "\pHelvetica");
	AddResource(NewHandle(0), 'FONT', 240 * 128, "\pDarling Old Family");
	AddResource(NewHandleClear(26), 'FONT', 240 * 128 + 9, "\pDarling Size Name");
	CHECK(ResError() == noErr, "the resources cannot be added");

	for (SInt32 fonts = 1; fonts <= 2; fonts++) {
		setFamilies(fonts, NULL);
		readList(&g_named);
		int own = find(&g_named, "Darling Own Family"), old = find(&g_named, "Darling Old Family"), helvetica = find(&g_named, "Helvetica");
		CHECK(own >= 0 && g_named.item[own].number == 3000, "the 'FOND' of the file is not in the list");
		CHECK(old >= 0 && g_named.item[old].number == 240, "the font name resource of the file is not in the list");
		CHECK(find(&g_named, "Darling Size Name") < 0, "the font of a size is in the list");
		CHECK(helvetica >= 0 && g_named.item[helvetica].number == 3002, "the file's Helvetica does not win");
		MenuRef menu = NewMenu(200, "\pFont");
		AppendResMenu(menu, 'FONT');
		CHECK(menuHas(menu, "Darling Own Family") == 1 && menuHas(menu, "Darling Old Family") == 1 && menuHas(menu, "Helvetica") == 1, "the menu lacks a family of the file, or has it twice");
		CHECK(menuHas(menu, "%Darling Percent") == 0, "a name that starts with a percent sign is in the menu");
		CHECK(CountMenuItems(menu) == g_named.count - 1, "%d items for %d families", CountMenuItems(menu), g_named.count);
		DisposeMenu(menu);
	}
	CHECK(LMGetResLoad() == load, "ResLoad was changed");
	setFamilies(0, NULL);
	readList(&g_named);
	CHECK(g_named.count == g_before.count, "a program that is not classic has the families of the file");
	CloseResFile(file);
	HDelete(info.volume, (SInt32) info.nodeID, "\pqdclassicfonts.rsrc");
}

int main(void)
{
	GWorldPtr world = NULL;
	Rect bounds = { 0, 0, 40, 200 };

	setFamilies = (void (*)(SInt32, const char *)) dlsym(RTLD_DEFAULT, "_QDSetClassicFontFamilies");
	if (!setFamilies) {
		printf("FAIL qd_classic_font_families: no _QDSetClassicFontFamilies\n");
		return 1;
	}
	CHECK(NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr, "no graphics world");
	SetGWorld(world, NULL);
	readList(&g_before);
	CHECK(g_before.count > 0, "no font families");
	checkAll();
	checkClassic();
	checkResources();
	setFamilies(0, NULL);
	readList(&g_named);
	CHECK(g_named.count == g_before.count, "%d families afterwards, %d before", g_named.count, g_before.count);
	for (int i = 0; i < g_named.count && i < g_before.count; i++)
		CHECK(g_named.item[i].number == g_before.item[i].number && strcmp(g_named.item[i].name, g_before.item[i].name) == 0, "family %d is another one afterwards", i);
	printf(g_failures ? "FAIL qd_classic_font_families\n" : "PASS qd_classic_font_families\n");
	return g_failures != 0;
}
#endif
