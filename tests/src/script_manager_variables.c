// Copyright (C) 2026 Lubos Dolezel
//
// GetScriptManagerVariable (the selectors with a fixed answer, the region code range and the KCHR
// cache block when the system has a keyboard layout) and UpdateSystemActivity.
// The expected values were observed on macOS 10.14.4 (i386 and x86_64). Selectors that depend on
// the scripts a system has enabled are only range-checked. Build for x86_64 and i386.
#include <Carbon/Carbon.h>
#include <CoreServices/CoreServices.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

extern long GetScriptManagerVariable(short selector);
extern OSErr SetScriptManagerVariable(short selector, long param);
extern OSErr SetScriptVariable(short script, short selector, long param);
extern long GetScriptVariable(short script, short selector);
#if !__LP64__
extern short FontScript(void);
extern short CharacterType(Ptr textBuf, short textOffset, short script);
extern Boolean FillParseTable(char* table, short script);
extern short TransliterateText(Handle srcHandle, Handle dstHandle, short target, long srcMask, short script);
extern short IntlScript(void);
extern void KeyScript(short code);
#endif
extern OSErr UpdateSystemActivity(UInt8 activity);
extern void AutoSleepControl(Boolean enableSleep);

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_VAR(selector, expected) do { long v_ = GetScriptManagerVariable(selector); if (v_ != (long) (expected)) { printf("FAIL %d: selector %d is %ld, expected %ld\n", __LINE__, selector, v_, (long) (expected)); g_failures++; } } while (0)

int main(void)
{
	CHECK_VAR(0, 0x1000);   // smVersion
	CHECK_VAR(2, 0);        // smMunged
	CHECK_VAR(6, 0);        // smBidirect
	CHECK_VAR(8, 0);        // smFontForce
	CHECK_VAR(10, 255);     // smIntlForce
	CHECK_VAR(12, 0);       // smForced
	CHECK_VAR(14, 0);       // smDefault
	CHECK_VAR(16, 0);       // smPrint
	CHECK_VAR(18, 0);       // smSysScript
	CHECK_VAR(20, 0);       // smLastScript
	CHECK_VAR(22, 0);       // smKeyScript
	CHECK_VAR(24, 0);       // smSysRef
	CHECK_VAR(26, 0);       // smKeyCache
	CHECK_VAR(28, 0);       // smKeySwap
	CHECK_VAR(30, 0);       // smGenFlags
	CHECK_VAR(32, 0);       // smOverride
	CHECK_VAR(34, 0);       // smCharPortion
	CHECK_VAR(42, 255);     // smKeyDisableState
	// A selector that does not exist.
	CHECK_VAR(1, 0);
	CHECK_VAR(44, 0);
	CHECK_VAR(100, 0);
	CHECK_VAR(-1, 0);

	CHECK(GetScriptManagerVariable(4) >= 1);   // smEnabled counts at least the Roman script
	long region = GetScriptManagerVariable(40); // smRegionCode
	CHECK(region >= 0 && region <= 100);

	// The KCHR cache is the same block each time, and well formed. There may be none when the
	// system has no keyboard layout.
	const uint8_t* kchr = (const uint8_t*) GetScriptManagerVariable(38);
	if (kchr) {
		CHECK(kchr == (const uint8_t*) GetScriptManagerVariable(38));
		uint16_t version, tables;
		memcpy(&version, kchr, 2);
		memcpy(&tables, kchr + 258, 2);
		CHECK(version == 0);
		CHECK(tables >= 1 && tables <= 256);
		for (int m = 0; m < 256; m++)
			CHECK(kchr[2 + m] < tables);

		// Its characters are those of the current Unicode layout for the keys that make one ASCII
		// character: the unmodified, Shift, Option and Control layers (dead keys are left out).
		TISInputSourceRef source = TISCopyCurrentKeyboardLayoutInputSource();
		CFDataRef layout_data = source ? (CFDataRef) TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData) : NULL;
		CHECK(layout_data != NULL);
		if (layout_data) {
			const UCKeyboardLayout* layout = (const UCKeyboardLayout*) CFDataGetBytePtr(layout_data);
			const uint8_t layers[] = { 0x00, 0x02, 0x08, 0x10 };
			int compared = 0;
			for (unsigned l = 0; l < sizeof(layers); l++) {
				for (UInt16 key = 0; key < 128; key++) {
					UInt32 dead = 0;
					UniChar ch[4];
					UniCharCount length = 0;
					OSStatus err = UCKeyTranslate(layout, key, kUCKeyActionDown, layers[l], LMGetKbdType(), kUCKeyTranslateNoDeadKeysMask, &dead, 4, &length, ch);
					if (err != noErr || length != 1 || ch[0] >= 0x80 || ch[0] == 0)
						continue;
					uint8_t value = kchr[260 + (size_t) kchr[2 + layers[l]] * 128 + key];
					if (value == 0)
						continue; // a dead key: the table has no character for it
					if (value != ch[0]) {
						printf("FAIL: key %d, modifiers %02x: KCHR has %02x, layout %04x\n", key, layers[l], value, ch[0]);
						g_failures++;
					}
					compared++;
				}
			}
			CHECK(compared > 100);
		}
		if (source)
			CFRelease(source);
	} else {
		printf("note: no KCHR cache (no keyboard layout)\n");
	}

	// script_manager_quirk_set_variables: SetScriptManagerVariable stores the even verbs 0 to 40 (QUIRK in Script.cpp, observed on macOS 10.14.4)
	CHECK(SetScriptManagerVariable(8, 5) == 0);
	CHECK_VAR(8, 5);
	CHECK(SetScriptManagerVariable(8, 0) == 0);
	CHECK_VAR(8, 0);
	CHECK(SetScriptManagerVariable(2, 0x1234) == 0);
	CHECK_VAR(2, 0x1234);
	CHECK(SetScriptManagerVariable(2, 0) == 0);
	CHECK(SetScriptManagerVariable(30, 5) == 0);  // smGenFlags: accepted, not kept
	CHECK_VAR(30, 0);
	CHECK(SetScriptManagerVariable(1, 5) == -1);
	CHECK(SetScriptManagerVariable(42, 5) == -1);
	CHECK(SetScriptManagerVariable(-2, 5) == -1);
	CHECK_VAR(42, 255);
	// script_manager_quirk_set_script_variable: SetScriptVariable for the Roman script stores nothing
	CHECK(SetScriptVariable(0, 4, 5) == 0);
	CHECK(GetScriptVariable(0, 4) == 255);
	CHECK(SetScriptVariable(-1, 12, 5) == 0);
	CHECK(GetScriptVariable(0, 12) == 1024);
	CHECK(SetScriptVariable(0, 1, 5) == -1);
	CHECK(SetScriptVariable(0, 42, 5) == -1);
	CHECK(SetScriptVariable(99, 4, 5) == -2);
#if !__LP64__
	// the Roman script is the font, international and keyboard script of a system with only that script
	CHECK(FontScript() == 0);
	CHECK(IntlScript() == 0);
	KeyScript(-2);
	CHECK_VAR(22, 0);
	// script_manager_quirk_character_type: the classification of the Roman script, as observed on macOS 10.14.4
	{
		char text[256];
		for (int i = 0; i < 256; i++)
			text[i] = (char) i;
		CHECK(CharacterType(text, 0, 0) == 0x0300);     // a control character
		CHECK(CharacterType(text, 32, 0) == 0x0300);    // space
		CHECK(CharacterType(text, '!', -1) == 0x0000);  // punctuation
		CHECK(CharacterType(text, '#', 0) == 0x0200);   // a symbol
		CHECK(CharacterType(text, '7', 0) == 0x0100);   // a digit
		CHECK(CharacterType(text, 'A', 0) == 0x4001);   // an upper case ASCII letter
		CHECK(CharacterType(text, 'z', 0) == 0x0001);   // a lower case ASCII letter
		CHECK(CharacterType(text, 0x80, 0) == 0x4007);  // an upper case letter beyond ASCII
		CHECK(CharacterType(text, 0x8A, 0) == 0x0007);  // a lower case letter beyond ASCII
		CHECK(CharacterType(text, 0xCA, 0) == 0x0200);  // the non-breaking space is a symbol
	}
	// script_manager_quirk_fill_parse_table: the Roman script has an all-zero table
	{
		char table[256];
		memset(table, 0x55, sizeof table);
		CHECK(FillParseTable(table, 0) == true);
		int zero = 1;
		for (int i = 0; i < 256; i++)
			zero &= table[i] == 0;
		CHECK(zero);
		CHECK(FillParseTable(table, 25) == false);
	}
	// script_manager_quirk_find_script_run: one run of the whole text
	{
		long used = -5;
		char text[] = "Hello world";
		ScriptRunStatus status = FindScriptRun(text, 11, &used);
		CHECK(status.script == 0 && status.variant == 0 && used == 11);
		status = FindScriptRun(text, 0, &used);
		CHECK(status.script == 0 && used == 0);
	}
	// script_manager_quirk_transliterate: the case of Mac Roman letters
	{
		const char source[] = "Hello, World 123 \x8a\xe4";
		Handle src = NewHandle(sizeof source - 1), dst = NewHandle(0);
		memcpy(*src, source, sizeof source - 1);
		CHECK(TransliterateText(src, dst, 0x8000, -1, 0) == 0);
		CHECK(GetHandleSize(dst) == (Size) sizeof source - 1 && memcmp(*dst, "HELLO, WORLD 123 \x80\xe4", sizeof source - 1) == 0);
		CHECK(TransliterateText(src, dst, 0x4000, 1, 0) == 0);
		CHECK(memcmp(*dst, "hello, world 123 \x8a\xe4", sizeof source - 1) == 0);
		CHECK(TransliterateText(src, dst, 0, -1, 0) == 0);
		CHECK(memcmp(*dst, source, sizeof source - 1) == 0);
		DisposeHandle(src);
		DisposeHandle(dst);
	}
#endif

	// UpdateSystemActivity takes the five activity types and nothing else.
	for (int activity = 0; activity <= 4; activity++)
		CHECK(UpdateSystemActivity((UInt8) activity) == noErr);
	CHECK(UpdateSystemActivity(5) == paramErr);
	CHECK(UpdateSystemActivity(6) == paramErr);
	CHECK(UpdateSystemActivity(255) == paramErr);

	// The deprecated sleep switch is process-global and has no observable return value. Both
	// settings must be callable even when the host does not expose idle-sleep control.
	AutoSleepControl(false);
	AutoSleepControl(true);

	if (g_failures == 0)
		printf("PASS\n");
	else
		printf("%d failure(s)\n", g_failures);
	return g_failures != 0;
}
