// Copyright (C) 2026 Lubos Dolezel
//
// Menu Manager text encodings and menu fonts (32-bit only, as in macOS): SetMenuItemTextEncoding and
// GetMenuItemTextEncoding give an item the encoding its Pascal strings are read and written in, SetMenuFont and
// GetMenuFont keep a font family number and a size on the menu. The expected results are those observed on macOS
// 10.14.4 (a plain command-line program, no menu is shown); the tests of the QUIRK behaviours are marked.
// Reference: Menu Manager Reference (SetMenuItemTextEncoding, SetMenuFont).
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS carbon_menu_text_encoding (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static MenuRef new_menu(void)
{
	MenuRef menu = NULL;
	CreateNewMenu(300, 0, &menu);
	return menu;
}

// The bytes of the Pascal text of an item, as a string of hex pairs
static void hex_text(MenuRef menu, MenuItemIndex item, char *out)
{
	Str255 text;
	GetMenuItemText(menu, item, text);
	out[0] = 0;
	for (int i = 1; i <= text[0]; i++)
		sprintf(out + strlen(out), "%02x", text[i]);
}

static void test_encoding_roundtrip(void)
{
	MenuRef menu = new_menu();
	TextEncoding encoding = 0x7777;
	AppendMenuItemTextWithCFString(menu, CFSTR("one"), 0, 0, NULL);
	CHECK(GetMenuItemTextEncoding(menu, 1, &encoding) == noErr && encoding == 0xFFFFFFFE);
	CHECK(SetMenuItemTextEncoding(menu, 1, 0x0201) == noErr);
	CHECK(GetMenuItemTextEncoding(menu, 1, &encoding) == noErr && encoding == 0x0201);
	CHECK(SetMenuItemTextEncoding(menu, 1, 0) == noErr);
	CHECK(GetMenuItemTextEncoding(menu, 1, &encoding) == noErr && encoding == 0);
	// any value is kept, one that is no encoding included
	CHECK(SetMenuItemTextEncoding(menu, 1, 0x7777) == noErr);
	CHECK(GetMenuItemTextEncoding(menu, 1, &encoding) == noErr && encoding == 0x7777);
	CHECK(SetMenuItemTextEncoding(menu, 1, 0xFFFFFFFF) == noErr);
	CHECK(GetMenuItemTextEncoding(menu, 1, &encoding) == noErr && encoding == 0xFFFFFFFF);
	// items that do not exist
	CHECK(SetMenuItemTextEncoding(menu, 0, 0) == paramErr);
	CHECK(SetMenuItemTextEncoding(menu, 2, 0) == paramErr);
	CHECK(GetMenuItemTextEncoding(menu, 2, &encoding) == paramErr);
	CHECK(GetMenuItemTextEncoding(menu, 0, &encoding) == paramErr);
	CHECK(SetMenuItemTextEncoding(NULL, 1, 0) == menuInvalidErr);
	// the encoding stays with the item when its text changes or items come and go
	SetMenuItemTextEncoding(menu, 1, 0x0201);
	SetMenuItemTextWithCFString(menu, 1, CFSTR("two"));
	GetMenuItemTextEncoding(menu, 1, &encoding);
	CHECK(encoding == 0x0201);
	InsertMenuItemTextWithCFString(menu, CFSTR("new"), 0, 0, 0);
	GetMenuItemTextEncoding(menu, 1, &encoding);
	CHECK(encoding == 0xFFFFFFFE);
	GetMenuItemTextEncoding(menu, 2, &encoding);
	CHECK(encoding == 0x0201);
	DeleteMenuItem(menu, 1);
	GetMenuItemTextEncoding(menu, 1, &encoding);
	CHECK(encoding == 0x0201);
	ReleaseMenu(menu);
}

static void test_pascal_text_follows_encoding(void)
{
	MenuRef menu = new_menu();
	// 84 is a Cyrillic capital De in Mac Cyrillic, and N with a tilde in Mac Roman
	Str255 text = { 2, 0x84, 'x' };
	char hex[600];
	CFStringRef string = NULL;
	AppendMenuItemTextWithCFString(menu, CFSTR("a"), 0, 0, NULL);
	SetMenuItemTextEncoding(menu, 1, 7);
	SetMenuItemText(menu, 1, text);
	CopyMenuItemTextAsCFString(menu, 1, &string);
	CHECK(string && CFStringGetLength(string) == 2 && CFStringGetCharacterAtIndex(string, 0) == 0x0414);
	if (string) CFRelease(string);
	hex_text(menu, 1, hex);
	CHECK(strcmp(hex, "8478") == 0);

	SetMenuItemTextEncoding(menu, 1, 0);
	SetMenuItemText(menu, 1, text);
	CopyMenuItemTextAsCFString(menu, 1, &string);
	CHECK(string && CFStringGetLength(string) == 2 && CFStringGetCharacterAtIndex(string, 0) == 0x00D1);
	if (string) CFRelease(string);
	hex_text(menu, 1, hex);
	CHECK(strcmp(hex, "8478") == 0);

	// the text that came from a Pascal string is read again when the encoding changes
	SetMenuItemTextEncoding(menu, 1, 7);
	CopyMenuItemTextAsCFString(menu, 1, &string);
	CHECK(string && CFStringGetLength(string) == 2 && CFStringGetCharacterAtIndex(string, 0) == 0x0414);
	if (string) CFRelease(string);
	hex_text(menu, 1, hex);
	CHECK(strcmp(hex, "8478") == 0);
	ReleaseMenu(menu);
}

// QUIRK test: the Pascal text of an item without an encoding fits the text; test_quirk_default_item_encoding_fits_text
static void test_quirk_default_item_encoding_fits_text(void)
{
	static const struct { UniChar letter; const char *hex; } kCases[] = {
		{ 0x00E9, "788e" },   // Mac Roman
		{ 0x20AC, "78db" },   // Mac Roman
		{ 0x0414, "7884" },   // Mac Cyrillic
		{ 0x03B1, "78e1" },   // Mac Greek
		{ 0x2603, "783f" },   // no script holds it: a question mark
	};
	MenuRef menu = new_menu();
	char hex[600];
	for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); i++) {
		UniChar chars[2] = { 'x', kCases[i].letter };
		CFStringRef string = CFStringCreateWithCharacters(NULL, chars, 2);
		AppendMenuItemTextWithCFString(menu, string, 0, 0, NULL);
		hex_text(menu, (MenuItemIndex) (i + 1), hex);
		if (strcmp(hex, kCases[i].hex) != 0) {
			printf("FAIL: U+%04X gives %s, expected %s\n", kCases[i].letter, hex, kCases[i].hex);
			g_failures++;
		}
		CFRelease(string);
	}
	// an encoding that cannot write the text: test_quirk_unencodable_text_is_empty
	SetMenuItemTextEncoding(menu, 1, 7);
	hex_text(menu, 1, hex);
	CHECK(strcmp(hex, "") == 0);
	SetMenuItemTextEncoding(menu, 1, 0x7777);
	hex_text(menu, 1, hex);
	CHECK(strcmp(hex, "") == 0);
	// the Unicode base encoding writes the 16-bit characters of the machine
	SetMenuItemTextEncoding(menu, 1, 0x0100);
	hex_text(menu, 1, hex);
	CHECK(strcmp(hex, "7800e900") == 0);
	ReleaseMenu(menu);
}

// A font family number that exists on the system: the first family of the Font Manager
static SInt16 g_family = 3;

static void find_family(void)
{
	FMFontFamilyIterator iterator;
	SInt16 family;
	if (FMCreateFontFamilyIterator(NULL, NULL, 0, &iterator) == noErr) {
		if (FMGetNextFontFamily(&iterator, &family) == noErr)
			g_family = family;
		FMDisposeFontFamilyIterator(&iterator);
	}
}

static void test_menu_font(void)
{
	MenuRef menu = new_menu();
	SInt16 font = 77;
	UInt16 size = 77;
	CHECK(GetMenuFont(menu, &font, &size) == noErr && font == 0 && size == 0);
	CHECK(SetMenuFont(menu, g_family, 14) == noErr);
	CHECK(GetMenuFont(menu, &font, &size) == noErr && font == g_family && size == 14);
	CHECK(SetMenuFont(menu, 0, 9) == noErr);
	CHECK(GetMenuFont(menu, &font, &size) == noErr && font == 0 && size == 9);
	CHECK(SetMenuFont(menu, g_family, 0) == noErr);
	CHECK(GetMenuFont(menu, &font, &size) == noErr && font == g_family && size == 0);
	// either result may be left out
	size = 55;
	CHECK(GetMenuFont(menu, NULL, &size) == noErr && size == 0);
	font = 55;
	CHECK(GetMenuFont(menu, &font, NULL) == noErr && font == g_family);
	CHECK(SetMenuFont(NULL, 1, 1) == menuInvalidErr);
	CHECK(GetMenuFont(NULL, &font, &size) == menuInvalidErr);
	ReleaseMenu(menu);
}

// QUIRK test: test_quirk_menu_font_limits
static void test_quirk_menu_font_limits(void)
{
	MenuRef menu = new_menu();
	SInt16 font;
	UInt16 size;
	SetMenuFont(menu, g_family, 14);
	CHECK(SetMenuFont(menu, g_family, 24) == noErr);
	CHECK(SetMenuFont(menu, g_family, 25) == paramErr);
	CHECK(SetMenuFont(menu, g_family, 65535) == paramErr);
	CHECK(SetMenuFont(menu, 30000, 12) == paramErr);
	CHECK(SetMenuFont(menu, 200, 12) == paramErr);
	CHECK(SetMenuFont(menu, 32767, 12) == paramErr);
	// a refused call changes nothing
	SetMenuFont(menu, g_family, 14);
	SetMenuFont(menu, 5, 99);
	GetMenuFont(menu, &font, &size);
	CHECK(font == g_family && size == 14);
	ReleaseMenu(menu);
}

int main(void)
{
	setbuf(stdout, NULL);
	find_family();
	test_encoding_roundtrip();
	test_pascal_text_follows_encoding();
	test_quirk_default_item_encoding_fits_text();
	test_menu_font();
	test_quirk_menu_font_limits();
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS carbon_menu_text_encoding\n");
	return 0;
}

#endif
