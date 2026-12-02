// Copyright (C) 2026 Lubos Dolezel
//
// Menu Manager: menus filled from resources and from the font families (32-bit only, as in macOS): InsertResMenu,
// AppendResMenu, InsertIntlResMenu, InsertFontResMenu, CreateStandardFontMenu, UpdateStandardFontMenu and
// GetFontFamilyFromMenuSelection. The expected results are those observed on macOS 10.14.4 with a plain command-line
// program (no menu is shown): probes rm1 to rm8 in vd-upstream/mac-probes/rl1207-host6/menu-resmenu-font. The font
// families differ between systems, so the font menus are checked against the Font Manager of the system the test
// runs on. The tests of the QUIRK behaviours are marked.
// Reference: Menu Manager Reference (InsertResMenu, AppendResMenu, InsertFontResMenu, InsertIntlResMenu,
// CreateStandardFontMenu, UpdateStandardFontMenu, GetFontFamilyFromMenuSelection).
#include <Carbon/Carbon.h>
#include <ctype.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/xattr.h>
#include <unistd.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS carbon_menu_resmenu (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kHierFonts = 1 };

// ------------------------------------------------------------------------------------------------ resource files

static void put16(unsigned char **p, int v) { *(*p)++ = (unsigned char) (v >> 8); *(*p)++ = (unsigned char) v; }
static void put32(unsigned char **p, unsigned v) { put16(p, v >> 16); put16(p, v & 0xffff); }

struct Res { OSType type; short id; const char *name; };

// A resource fork with named resources (4 bytes of data each): header, data, map with a name list
static long build_fork(unsigned char *out, const struct Res *rs, int n)
{
	unsigned char *data = out + 256, *p = data;
	static long offsets[512];
	for (int i = 0; i < n; i++) {
		offsets[i] = p - data;
		put32(&p, 4);
		put32(&p, 0x01020304);
	}
	long dataLength = p - data;
	unsigned char *map = p, *q = map;
	OSType types[16];
	int nt = 0;
	for (int i = 0; i < n; i++) {
		int seen = 0;
		for (int j = 0; j < nt; j++)
			if (types[j] == rs[i].type)
				seen = 1;
		if (!seen)
			types[nt++] = rs[i].type;
	}
	memset(q, 0, 22);
	q += 22;
	put16(&q, 0);
	put16(&q, 28);
	unsigned char *nameListPtr = q;
	put16(&q, 0);
	put16(&q, nt - 1);
	long refs = 2 + 8 * nt;
	for (int t = 0; t < nt; t++) {
		int count = 0;
		for (int i = 0; i < n; i++)
			if (rs[i].type == types[t])
				count++;
		put32(&q, types[t]);
		put16(&q, count - 1);
		put16(&q, (int) refs);
		refs += 12 * count;
	}
	static unsigned char names[16384];
	static int nameOff[512];
	int nlen = 0;
	for (int i = 0; i < n; i++) {
		if (rs[i].name) {
			nameOff[i] = nlen;
			names[nlen++] = (unsigned char) strlen(rs[i].name);
			memcpy(names + nlen, rs[i].name, strlen(rs[i].name));
			nlen += (int) strlen(rs[i].name);
		} else
			nameOff[i] = -1;
	}
	long namesStart = (q - map) + 12 * n;
	for (int t = 0; t < nt; t++)
		for (int i = 0; i < n; i++)
			if (rs[i].type == types[t]) {
				put16(&q, rs[i].id);
				put16(&q, nameOff[i] < 0 ? 0xffff : nameOff[i]);
				put32(&q, (unsigned) offsets[i]);
				put32(&q, 0);
			}
	memcpy(q, names, (size_t) nlen);
	q += nlen;
	put16(&nameListPtr, (int) namesStart);
	long mapLength = q - map;
	unsigned char *h = out;
	put32(&h, 256);
	put32(&h, (unsigned) (256 + dataLength));
	put32(&h, (unsigned) dataLength);
	put32(&h, (unsigned) mapLength);
	memcpy(map, out, 16);
	return 256 + dataLength + mapLength;
}

static char g_dir[64];

static short make_file(const char *leaf, const struct Res *rs, int n)
{
	static unsigned char fork[60000];
	long length = build_fork(fork, rs, n);
	char path[200], fork_path[250];
	snprintf(path, sizeof(path), "%s/%s", g_dir, leaf);
	close(open(path, O_CREAT | O_WRONLY | O_TRUNC, 0644));
	snprintf(fork_path, sizeof(fork_path), "%s/..namedfork/rsrc", path);
	int fd = open(fork_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (fd >= 0) {
		if (write(fd, fork, (size_t) length) != length)
			printf("FAIL: cannot write the resource fork\n"), exit(2);
		close(fd);
	} else if (setxattr(path, "com.apple.ResourceFork", fork, (size_t) length, 0, 0) != 0) {
		printf("FAIL: cannot write the resource fork\n");
		exit(2);
	}
	FSRef ref;
	short file;
	if (FSPathMakeRef((const UInt8 *) path, &ref, NULL) != noErr || (file = FSOpenResFile(&ref, fsRdPerm)) < 0) {
		printf("FAIL: cannot open the resource file\n");
		exit(2);
	}
	return file;
}

static void remove_file(const char *leaf)
{
	char path[250];
	snprintf(path, sizeof(path), "%s/%s/..namedfork/rsrc", g_dir, leaf);
	unlink(path);
	snprintf(path, sizeof(path), "%s/%s", g_dir, leaf);
	unlink(path);
}

// ------------------------------------------------------------------------------------------------ helpers

static MenuRef new_menu(MenuID id)
{
	MenuRef menu = NULL;
	CreateNewMenu(id, 0, &menu);
	return menu;
}

static MenuRef three_items(void)
{
	MenuRef menu = new_menu(300);
	AppendMenuItemTextWithCFString(menu, CFSTR("zz"), 0, 0, NULL);
	AppendMenuItemTextWithCFString(menu, CFSTR("aa"), 0, 0, NULL);
	AppendMenuItemTextWithCFString(menu, CFSTR("bb"), 0, 0, NULL);
	return menu;
}

// The texts of a menu, space separated
static void texts(MenuRef menu, char *out, size_t size)
{
	out[0] = 0;
	for (int i = 1; i <= CountMenuItems(menu); i++) {
		Str255 text;
		GetMenuItemText(menu, i, text);
		if (strlen(out) + text[0] + 2 >= size)
			return;
		if (i > 1)
			strcat(out, " ");
		strncat(out, (char *) text + 1, text[0]);
	}
}

static int has_text(MenuRef menu, const char *wanted)
{
	for (int i = 1; i <= CountMenuItems(menu); i++) {
		Str255 text;
		GetMenuItemText(menu, i, text);
		if (text[0] == strlen(wanted) && memcmp(text + 1, wanted, text[0]) == 0)
			return 1;
	}
	return 0;
}

// ------------------------------------------------------------------------------------------------ resource menus

static void test_resource_names(void)
{
	// the names of one file: sorted, no duplicates (a duplicate of a name is left out, a name that differs in case is
	// not), no unnamed or empty names, no names starting with a period or a percent sign, "-" is a separator, and
	// the characters of an item string have no meaning
	struct Res a[] = {
		{ 'STR ', 128, "Zeta" }, { 'STR ', 129, "alpha" }, { 'STR ', 130, "Beta" }, { 'STR ', 131, "alpha" }, { 'STR ', 132, NULL },
		{ 'STR ', 133, "(disabled" }, { 'STR ', 134, "-" }, { 'STR ', 135, "a;b" }, { 'STR ', 136, "^1x" }, { 'STR ', 137, "!x" },
		{ 'STR ', 138, "<Bx" }, { 'STR ', 139, "/Qx" }, { 'STR ', 140, ".dot" }, { 'STR ', 141, "%pct" }, { 'STR ', 142, "" },
		{ 'STR ', 144, "Alpha" },
		{ 'DRVR', 12, "Calc" }, { 'DRVR', 13, ".Sony" }, { 'XXXX', 1, "xx1" },
	};
	short file = make_file("a.rsrc", a, sizeof(a) / sizeof(a[0]));
	char buffer[600];
	MenuRef menu = new_menu(300);
	AppendResMenu(menu, 'STR ');
	texts(menu, buffer, sizeof(buffer));
	CHECK(strcmp(buffer, "!x (disabled - /Qx <Bx Alpha a;b alpha Beta Zeta ^1x") == 0);
	CHECK(CountMenuItems(menu) == 11);
	MenuItemAttributes attributes = 99;
	CHECK(GetMenuItemAttributes(menu, 3, &attributes) == noErr && attributes == (kMenuItemAttrSeparator | kMenuItemAttrDisabled));
	CHECK(!IsMenuItemEnabled(menu, 3));
	CHECK(IsMenuItemEnabled(menu, 2) && IsMenuItemEnabled(menu, 1));
	for (int i = 1; i <= 11; i++) {
		CharParameter mark = 1, command = 1;
		Style style = 1;
		MenuID hier = 5;
		TextEncoding encoding = 7;
		GetItemMark(menu, i, &mark);
		GetItemCmd(menu, i, &command);
		GetItemStyle(menu, i, &style);
		GetMenuItemHierarchicalID(menu, i, &hier);
		GetMenuItemTextEncoding(menu, i, &encoding);
		CHECK(mark == 0 && command == 0 && style == 0 && hier == 0 && encoding == 0);
	}
	DisposeMenu(menu);

	// other types: a type with resources lists them; 'DRVR' lists nothing even when the file has such resources; a type
	// nothing has lists nothing; type 0 does nothing
	menu = new_menu(300);
	AppendResMenu(menu, 'XXXX');
	CHECK(CountMenuItems(menu) == 1 && has_text(menu, "xx1"));
	AppendResMenu(menu, 'DRVR');
	AppendResMenu(menu, 'ZZZZ');
	AppendResMenu(menu, 0);
	CHECK(CountMenuItems(menu) == 1);
	DisposeMenu(menu);

	// resource names of the font types are not what the menu lists: it lists the font families
	struct Res fonts[] = { { 'FOND', 20000, "MyFamilyA" }, { 'FONT', 20001, "MyFontA" } };
	short fontFile = make_file("f.rsrc", fonts, 2);
	menu = new_menu(300);
	AppendResMenu(menu, 'FOND');
	CHECK(!has_text(menu, "MyFamilyA") && !has_text(menu, "MyFontA"));
	DisposeMenu(menu);
	CloseResFile(fontFile);
	remove_file("f.rsrc");

	// two files: the names of both, a name in both once, whichever file is the current one
	struct Res b[] = { { 'STR ', 200, "Gamma" }, { 'STR ', 201, "alpha" }, { 'STR ', 202, "Aardvark" } };
	short second = make_file("b.rsrc", b, 3);
	menu = new_menu(300);
	AppendResMenu(menu, 'STR ');
	texts(menu, buffer, sizeof(buffer));
	CHECK(strcmp(buffer, "!x (disabled - /Qx <Bx Aardvark Alpha a;b alpha Beta Gamma Zeta ^1x") == 0);
	UseResFile(file);
	DisposeMenu(menu);
	menu = new_menu(300);
	AppendResMenu(menu, 'STR ');
	texts(menu, buffer, sizeof(buffer));
	CHECK(strcmp(buffer, "!x (disabled - /Qx <Bx Aardvark Alpha a;b alpha Beta Gamma Zeta ^1x") == 0);
	DisposeMenu(menu);

	// NULL and invalid menus: nothing happens
	AppendResMenu(NULL, 'STR ');
	InsertResMenu(NULL, 'STR ', 0);
	InsertIntlResMenu(NULL, 'STR ', 0, 0);
	InsertFontResMenu(NULL, 0, 0);
	CloseResFile(second);
	CloseResFile(file);
	remove_file("b.rsrc");
	remove_file("a.rsrc");
}

static void test_insert_positions(void)
{
	struct Res rs[] = { { 'STR ', 128, "dd" }, { 'STR ', 129, "cc" }, { 'STR ', 130, "bb" }, { 'STR ', 131, "ee" } };
	short file = make_file("p.rsrc", rs, 4);
	char buffer[200];
	struct { MenuItemIndex after; const char *expected; } cases[] = {
		{ 0, "bb cc dd ee zz aa bb" }, { 1, "zz bb cc dd ee aa bb" }, { 2, "zz aa bb cc dd ee bb" }, { 3, "zz aa bb bb cc dd ee" },
		{ 4, "zz aa bb bb cc dd ee" }, { 100, "zz aa bb bb cc dd ee" }, { 32767, "zz aa bb bb cc dd ee" },
		// QUIRK: a negative index puts the names at the start
		{ (MenuItemIndex) -1, "bb cc dd ee zz aa bb" },
	};
	// QUIRK: after an item index that is negative as a signed 16-bit number the names go to the start of the menu, and
	// the items already in the menu are neither sorted nor compared with the new names (a name already there is
	// added again). Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), probe
	// mac-probes/rl1207-host6/menu-resmenu-font/rm5.c.
	// Test: test_quirk_insert_positions (this function)
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		MenuRef menu = three_items();
		InsertResMenu(menu, 'STR ', cases[i].after);
		texts(menu, buffer, sizeof(buffer));
		if (strcmp(buffer, cases[i].expected) != 0)
			printf("after %d: got \"%s\"\n", cases[i].after, buffer);
		CHECK(strcmp(buffer, cases[i].expected) == 0);
		DisposeMenu(menu);
	}
	// a second call adds the names again
	MenuRef menu = new_menu(300);
	AppendResMenu(menu, 'STR ');
	AppendResMenu(menu, 'STR ');
	CHECK(CountMenuItems(menu) == 8);
	// a disabled menu: the new items are enabled
	DisableMenuItem(menu, 0);
	InsertResMenu(menu, 'STR ', 8);
	CHECK(CountMenuItems(menu) == 12 && IsMenuItemEnabled(menu, 12));
	DisposeMenu(menu);
	CloseResFile(file);
	remove_file("p.rsrc");
}

static void test_script_filters(void)
{
	// resource numbers 0..16383 are Roman, then 512 numbers for each script; the script filter picks the script
	struct Res rs[] = { { 'STR ', 128, "rom" }, { 'STR ', 0, "zero" }, { 'STR ', -5, "neg" }, { 'STR ', 16383, "top" },
		{ 'STR ', 16384, "jap" }, { 'STR ', 16895, "japlast" }, { 'STR ', 16896, "tch" }, { 'STR ', 17407, "tchlast" }, { 'STR ', 17408, "kor" } };
	short file = make_file("s.rsrc", rs, 9);
	char buffer[200];
	short romanFilters[] = { 0, -1, -2 };
	for (int i = 0; i < 3; i++) {
		MenuRef menu = new_menu(300);
		InsertIntlResMenu(menu, 'STR ', 0, romanFilters[i]);
		texts(menu, buffer, sizeof(buffer));
		CHECK(strcmp(buffer, "neg rom top zero") == 0);
		DisposeMenu(menu);
	}
	MenuRef menu = new_menu(300);
	InsertIntlResMenu(menu, 'STR ', 0, 1);
	CHECK(CountMenuItems(menu) == 2);
	DisposeMenu(menu);
	menu = new_menu(300);
	InsertIntlResMenu(menu, 'STR ', 0, 2);
	CHECK(CountMenuItems(menu) == 2);
	DisposeMenu(menu);
	menu = new_menu(300);
	InsertIntlResMenu(menu, 'STR ', 0, 3);
	CHECK(CountMenuItems(menu) == 1);
	DisposeMenu(menu);
	// QUIRK_FILTERS: -3 lists all scripts, the Roman ones first; any other negative filter, and a script nothing
	// belongs to, list nothing. Observed on macOS 10.14.4 i386 (tier 2), probe rm8.c and rm5.c.
	// Test: test_quirk_negative_script_filters (this function)
	menu = new_menu(300);
	InsertIntlResMenu(menu, 'STR ', 0, -3);
	CHECK(CountMenuItems(menu) == 9);
	texts(menu, buffer, sizeof(buffer));
	CHECK(strncmp(buffer, "neg rom top zero", 16) == 0);
	DisposeMenu(menu);
	short none[] = { -4, -5, -100, -32768, 4, 5, 25, 32767 };
	for (int i = 0; i < 8; i++) {
		menu = new_menu(300);
		InsertIntlResMenu(menu, 'STR ', 0, none[i]);
		CHECK(CountMenuItems(menu) == 0);
		DisposeMenu(menu);
	}
	// the script of an item is its text encoding
	menu = new_menu(300);
	InsertIntlResMenu(menu, 'STR ', 0, 0);
	TextEncoding encoding = 9;
	CHECK(GetMenuItemTextEncoding(menu, 1, &encoding) == noErr && encoding == 0);
	DisposeMenu(menu);

	CloseResFile(file);
	remove_file("s.rsrc");
}

static const char *const kOrdered[] = {
	"!z", "\"z", "#z", "$z", "&z", "'z", "(z", ")z", "*z", "+z", ",z", "-z", "/z", "02", "0z", "10", "1z", "2z", 
	"3z", "4z", "5z", "6z", "7z", "8z", "9", "9z", ":z", ";z", "<z", "=z", ">z", "?z", "@z", "A", "Ab", "Az", "a", 
	"a.b", "a1", "aB", "ab", "az", "a_", "Bz", "bz", "Cz", "cz", "Dz", "dz", "Ez", "ea", "ez", "Fz", "fa", "fz", 
	"Gz", "gz", "Hz", "hz", "Iz", "iz", "Jz", "jz", "Kz", "kz", "Lz", "lz", "Mz", "mz", "Nz", "nz", "Oz", "oz", 
	"Pz", "pz", "Qz", "qz", "Rz", "rz", "Sz", "sz", "Tz", "tz", "Uz", "uz", "Vz", "vz", "Wz", "wz", "Xz", "xy", 
	"xz", "Yz", "yz", "Zz", "zz", "[z", "\\z", "]z", "^z", "_z", "`z", "{z", "|z", "}z", "~z", 
};

static void test_name_order(void)
{
	// QUIRK: the order of the names is per character: punctuation, digits, then : ; < = > ? @, then the letters (a
	// capital before the small letter of the same letter), then [ \ ] ^ _ ` { | } ~. Not documented. Evidence:
	// black-box observation on macOS 10.14.4 i386 (tier 2): probe rm4.c, which lists names of one character and "z".
	// Test: test_quirk_name_order (this function)
	size_t n = sizeof(kOrdered) / sizeof(kOrdered[0]);
	static struct Res rs[200];
	// the resources go in reverse order
	for (size_t i = 0; i < n; i++) {
		rs[i].type = 'STR ';
		rs[i].id = (short) (1000 + i);
		rs[i].name = kOrdered[n - 1 - i];
	}
	short file = make_file("o.rsrc", rs, (int) n);
	MenuRef menu = new_menu(300);
	AppendResMenu(menu, 'STR ');
	CHECK((size_t) CountMenuItems(menu) == n);
	for (size_t i = 0; i < n && i < CountMenuItems(menu); i++) {
		Str255 text;
		GetMenuItemText(menu, (MenuItemIndex) (i + 1), text);
		if (text[0] != strlen(kOrdered[i]) || memcmp(text + 1, kOrdered[i], text[0]) != 0) {
			printf("FAIL: item %d is \"%.*s\", expected \"%s\"\n", (int) i + 1, text[0], text + 1, kOrdered[i]);
			g_failures++;
		}
	}
	DisposeMenu(menu);
	CloseResFile(file);
	remove_file("o.rsrc");
}

// ------------------------------------------------------------------------------------------------ fonts

// The family numbers and names of the Font Manager, the names that start with a period left out
static int families(SInt16 *numbers, int capacity)
{
	FMFontFamilyIterator iterator;
	int n = 0;
	SInt16 family;
	if (FMCreateFontFamilyIterator(NULL, NULL, 0, &iterator) != noErr)
		return 0;
	while (FMGetNextFontFamily(&iterator, &family) == noErr && n < capacity) {
		Str255 name;
		if (FMGetFontFamilyName(family, name) == noErr && name[0] > 0 && name[1] != '.')
			numbers[n++] = family;
	}
	FMDisposeFontFamilyIterator(&iterator);
	return n;
}

static void test_font_menus(void)
{
	static SInt16 numbers[4000];
	int total = families(numbers, 4000);
	CHECK(total > 0);

	// the 'FOND' and 'FONT' types list every family that is not hidden, the same for both
	MenuRef fond = new_menu(300), font = new_menu(301), fonts = new_menu(302), all = new_menu(303), intl = new_menu(304);
	AppendResMenu(fond, 'FOND');
	AppendResMenu(font, 'FONT');
	InsertFontResMenu(fonts, 0, -3);
	InsertIntlResMenu(all, 'FOND', 0, -3);
	CHECK(CountMenuItems(fond) == total);
	CHECK(CountMenuItems(font) == total && CountMenuItems(fonts) == total && CountMenuItems(all) == total);
	// the Roman families are the ones for the filters 0, -1 and -2; none for a script that has no family
	MenuRef roman = new_menu(305), system = new_menu(306), current = new_menu(307), four = new_menu(308);
	InsertFontResMenu(roman, 0, 0);
	InsertFontResMenu(system, 0, -1);
	InsertIntlResMenu(current, 'FOND', 0, -2);
	InsertFontResMenu(four, 0, 4);
	CHECK(CountMenuItems(roman) > 0 && CountMenuItems(roman) <= total);
	CHECK(CountMenuItems(system) == CountMenuItems(roman) && CountMenuItems(current) == CountMenuItems(roman));
	CHECK(CountMenuItems(four) == 0);
	InsertFontResMenu(intl, 0, 32767);
	CHECK(CountMenuItems(intl) == 0);

	// every item is the name of a family, in its own text encoding; the Roman ones come first and are in order by the
	// first character, ignoring case
	int romanCount = 0, previous = 0;
	for (int i = 1; i <= CountMenuItems(fond); i++) {
		Str255 text;
		TextEncoding encoding = 77;
		short number = -9;
		GetMenuItemText(fond, i, text);
		GetMenuItemTextEncoding(fond, i, &encoding);
		GetFNum(text, &number);
		CHECK(text[0] > 0 && text[1] != '.');
		CHECK(number != 0);
		if (encoding == 0) {
			romanCount++;
			CHECK(i == romanCount);
			int first = toupper(text[1]);
			CHECK(first >= previous);
			previous = first;
		}
	}
	CHECK(romanCount == CountMenuItems(roman));
	CHECK(IsMenuItemEnabled(fond, 1));

	// the items in front are kept, the families come after the item
	MenuRef menu = three_items();
	InsertFontResMenu(menu, 1, 0);
	Str255 text;
	GetMenuItemText(menu, 1, text);
	CHECK(text[0] == 2 && text[1] == 'z');
	GetMenuItemText(menu, CountMenuItems(menu), text);
	CHECK(text[0] == 2 && text[1] == 'b');
	CHECK(CountMenuItems(menu) == 3 + CountMenuItems(roman));
	DisposeMenu(menu);
}

static void test_standard_font_menu(void)
{
	static SInt16 numbers[4000];
	int total = families(numbers, 4000);
	ItemCount hierarchical = 999;
	MenuRef menu = three_items();

	CHECK(CreateStandardFontMenu(menu, 1, 0, 0, &hierarchical) == noErr);
	CHECK(hierarchical == 0 && CountMenuItems(menu) == 3 + total);
	Str255 text;
	GetMenuItemText(menu, 1, text);
	CHECK(text[0] == 2 && text[1] == 'z');
	// QUIRK: the families are added at the end whatever the item given (here 1); see the code comment of
	// CreateStandardFontMenu. Test: test_quirk_standard_font_menu_appends (this function)
	GetMenuItemText(menu, 3, text);
	CHECK(text[0] == 2 && text[1] == 'b');
	GetMenuItemText(menu, 4, text);
	CHECK(!(text[0] == 2 && text[1] == 'a'));
	// the font family and style of an item
	SInt16 family = -77, style = -77;
	CHECK(GetFontFamilyFromMenuSelection(menu, 1, &family, &style) == noErr && family == -1 && style == 0);
	family = -77;
	CHECK(GetFontFamilyFromMenuSelection(menu, 0, &family, &style) == noErr && family == -1 && style == 0);
	for (int i = 3; i <= CountMenuItems(menu) - 1; i += 7) {
		short expected = 0;
		GetMenuItemText(menu, i, text);
		GetFNum(text, &expected);
		family = -77;
		style = -77;
		CHECK(GetFontFamilyFromMenuSelection(menu, i, &family, &style) == noErr && style == 0);
		if (i > 3)
			CHECK(family == expected);
	}
	family = -77;
	style = -77;
	CHECK(GetFontFamilyFromMenuSelection(menu, CountMenuItems(menu) + 1, &family, &style) == paramErr && family == -77 && style == -77);
	CHECK(GetFontFamilyFromMenuSelection(menu, 1, NULL, NULL) == paramErr);
	CHECK(GetFontFamilyFromMenuSelection(NULL, 1, &family, &style) == menuInvalidErr);
	// Update keeps the menu as it is while the fonts are, with or without a count
	CHECK(UpdateStandardFontMenu(menu, &hierarchical) == noErr && hierarchical == 0 && CountMenuItems(menu) == 3 + total);
	CHECK(UpdateStandardFontMenu(menu, NULL) == noErr && CountMenuItems(menu) == 3 + total);
	GetMenuItemText(menu, 3, text);
	CHECK(text[0] == 2 && text[1] == 'b');
	// a second call makes a second set of items, after the first
	CHECK(CreateStandardFontMenu(menu, 0, 0, 0, NULL) == noErr && CountMenuItems(menu) == 3 + 2 * total);
	// Update puts the families where they were, items added after them stay after
	DisposeMenu(menu);
	menu = three_items();
	CreateStandardFontMenu(menu, 0, 0, 0, NULL);
	AppendMenuItemTextWithCFString(menu, CFSTR("qq"), 0, 0, NULL);
	CHECK(UpdateStandardFontMenu(menu, NULL) == noErr && CountMenuItems(menu) == 4 + total);
	GetMenuItemText(menu, CountMenuItems(menu), text);
	CHECK(text[0] == 2 && text[1] == 'q');
	GetMenuItemText(menu, 1, text);
	CHECK(text[0] == 2 && text[1] == 'z');
	DisposeMenu(menu);

	// a menu that is no standard font menu: Update gives menuPropertyNotFoundErr; a menu that is none menuInvalidErr
	menu = three_items();
	hierarchical = 999;
	CHECK(UpdateStandardFontMenu(menu, &hierarchical) == menuPropertyNotFoundErr && CountMenuItems(menu) == 3);
	CHECK(UpdateStandardFontMenu(NULL, &hierarchical) == menuInvalidErr);
	CHECK(CreateStandardFontMenu(NULL, 0, 0, 0, &hierarchical) == menuInvalidErr);
	DisposeMenu(menu);

	// after an item beyond the end or a negative one, and the option bits that mean nothing
	menu = three_items();
	CHECK(CreateStandardFontMenu(menu, 100, 0, 0, NULL) == noErr && CountMenuItems(menu) == 3 + total);
	GetMenuItemText(menu, 3, text);
	CHECK(text[0] == 2 && text[1] == 'b');
	DisposeMenu(menu);
	menu = three_items();
	CHECK(CreateStandardFontMenu(menu, 0, 0, 0x80000002, NULL) == noErr && CountMenuItems(menu) == 3 + total);
	DisposeMenu(menu);
}

static void test_hierarchical_font_menu(void)
{
	static SInt16 numbers[4000];
	int total = families(numbers, 4000);
	ItemCount hierarchical = 999;
	MenuRef menu = three_items();

	CHECK(CreateStandardFontMenu(menu, 3, 400, kHierFonts, &hierarchical) == noErr);
	// a family with more than one face has a submenu with an ID counted up from the first one; each is a menu the
	// Menu Manager finds by its ID and has the faces as items
	int submenus = 0;
	CHECK(CountMenuItems(menu) <= 3 + total);
	for (int i = 4; i <= CountMenuItems(menu); i++) {
		MenuID hier = -9;
		GetMenuItemHierarchicalID(menu, i, &hier);
		if (hier == 0)
			continue;
		CHECK(hier == 400 + submenus);
		submenus++;
		MenuRef sub = GetMenuHandle(hier);
		CHECK(sub != NULL);
		if (!sub)
			continue;
		CHECK(CountMenuItems(sub) >= 2);
		SInt16 family = -77, style = -77;
		CHECK(GetFontFamilyFromMenuSelection(sub, 1, &family, &style) == noErr && family != -77 && (style & ~3) == 0);
		CHECK(GetFontFamilyFromMenuSelection(menu, i, &family, &style) == noErr && style == 0);
	}
	CHECK(submenus == (int) hierarchical);
	ItemCount before = CountMenuItems(menu);
	ItemCount updated = 999;
	CHECK(UpdateStandardFontMenu(menu, &updated) == noErr && updated == hierarchical && CountMenuItems(menu) == before);
	// the number of submenus is not asked for
	MenuRef other = three_items();
	CHECK(CreateStandardFontMenu(other, 0, 700, kHierFonts, NULL) == noErr);
	DisposeMenu(other);
	DisposeMenu(menu);
}

int main(void)
{
	strcpy(g_dir, "/tmp/rmenuXXXXXX");
	if (!mkdtemp(g_dir)) {
		printf("FAIL: no scratch directory\n");
		return 2;
	}
	test_resource_names();
	test_insert_positions();
	test_script_filters();
	test_name_order();
	test_font_menus();
	test_standard_font_menu();
	test_hierarchical_font_menu();
	rmdir(g_dir);
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS carbon_menu_resmenu\n");
	return 0;
}

#endif
