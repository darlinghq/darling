// Copyright (C) 2026 Darling Developers
//
// UCKeyboardLayoutStringMax against hand-built 'uchr' layouts, from the structures in the public
// UnicodeUtilities.h. The entry point is private (no header declares it), so the test declares it.
//
// Cases: the bound a 1.1 layout declares in its feature info; a layout without that info, where
// the bound comes from the tables (a three-character sequence is the longest output); and the
// error cases (null layout, null output, no keyboard types).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

// Not declared by the SDK: private UnicodeUtilities entry point.
extern OSStatus UCKeyboardLayoutStringMax(const UCKeyboardLayout *keyLayoutPtr, UInt32 *maxStringLength);

enum {
  FMT_LAYOUT = 0x1002,
  FMT_FEATURE_INFO = 0x2001,
  FMT_MODIFIERS = 0x3001,
  FMT_TABLE_INDEX = 0x4001,
  FMT_SEQUENCES = 0x7001,
};

static uint8_t blob[512];
static size_t at;

static void w16(size_t o, uint16_t v) { memcpy(blob + o, &v, 2); }
static void w32(size_t o, uint32_t v) { memcpy(blob + o, &v, 4); }
static size_t put16(uint16_t v) { w16(at, v); at += 2; return at - 2; }
static size_t put32(uint32_t v) { w32(at, v); at += 4; return at - 4; }
static void pad4(void) { while (at % 4) blob[at++] = 0; }

static int failures;
static void expect(const char *what, int ok)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

// Builds a layout with one keyboard type and the given key outputs; when with_info is set the
// 1.1 feature info declares declared_max.
static size_t build(int with_info, uint32_t declared_max, const uint16_t *keys, size_t key_count)
{
	size_t info_off = 0, mod_off, index_off, table_off, seq_off, seq_data_off;
	UCKeyboardLayout *layout = (UCKeyboardLayout *) blob;

	memset(blob, 0, sizeof blob);
	at = sizeof(UCKeyboardLayout);   // header plus one type entry (keyboardTypeList[1])

	if (with_info)
	{
		pad4();
		info_off = at;
		put16(FMT_FEATURE_INFO);
		put16(0);
		put32(declared_max);
	}

	pad4();
	mod_off = at;
	put16(FMT_MODIFIERS);
	put16(0);
	put32(1);
	blob[at++] = 0;

	pad4();
	index_off = at;
	put16(FMT_TABLE_INDEX);
	put16((uint16_t) key_count);
	put32(1);
	put32(0);   // patched below with the table offset

	pad4();
	table_off = at;
	for (size_t i = 0; i < key_count; i++)
		put16(keys[i]);

	pad4();
	seq_off = at;
	put16(FMT_SEQUENCES);
	put16(1);
	put16(0);   // patched below
	put16(0);   // patched below

	pad4();
	seq_data_off = at;
	put16('a'); put16('b'); put16('c');

	// sequence offsets are relative to the start of the sequence index
	w16(seq_off + 4, (uint16_t) (seq_data_off - seq_off));
	w16(seq_off + 6, (uint16_t) (seq_data_off + 6 - seq_off));
	w32(index_off + 8, (uint32_t) table_off);

	w16(0, FMT_LAYOUT);
	w16(2, 0x0001);
	w32(4, (uint32_t) info_off);
	w32(8, 1);
	w32(12, 0x0000);            // keyboardTypeFirst
	w32(16, 0xFFFF);            // keyboardTypeLast
	w32(20, (uint32_t) mod_off);
	w32(24, (uint32_t) index_off);
	w32(28, 0);                 // keyStateRecordsIndexOffset
	w32(32, 0);                 // keyStateTerminatorsOffset
	w32(36, (uint32_t) seq_off);
	(void) layout;
	return at;
}

int main(void)
{
	UInt32 value = 0;
	OSStatus status;

	// The declared bound.
	{
		const uint16_t keys[] = { 'x', kUCKeyOutputSequenceIndexMask | 0 };
		build(1, 5, keys, 2);
		status = UCKeyboardLayoutStringMax((const UCKeyboardLayout *) blob, &value);
		expect("layout with feature info: noErr", status == noErr);
		expect("layout with feature info: the declared length", value == 5);
	}

	// No feature info: the three-character sequence is the longest output.
	{
		const uint16_t keys[] = { 'x', kUCKeyOutputSequenceIndexMask | 0 };
		build(0, 0, keys, 2);
		status = UCKeyboardLayoutStringMax((const UCKeyboardLayout *) blob, &value);
		expect("layout without feature info: noErr", status == noErr);
		expect("layout without feature info: the longest sequence", value == 3);
	}

	// A layout with only single characters reports one.
	{
		const uint16_t keys[] = { 'x', 'y' };
		build(0, 0, keys, 2);
		status = UCKeyboardLayoutStringMax((const UCKeyboardLayout *) blob, &value);
		expect("single characters: noErr", status == noErr);
		expect("single characters: one", value == 1);
	}

	// Error cases.
	{
		status = UCKeyboardLayoutStringMax(NULL, &value);
		expect("null layout: paramErr", status == paramErr);
		build(0, 0, (const uint16_t[]){ 'x' }, 1);
		status = UCKeyboardLayoutStringMax((const UCKeyboardLayout *) blob, NULL);
		expect("null output: paramErr", status == paramErr);
		w32(8, 0);
		status = UCKeyboardLayoutStringMax((const UCKeyboardLayout *) blob, &value);
		expect("no keyboard types: paramErr", status == paramErr);
	}

	printf("%d failure(s)\n", failures);
	return failures == 0 ? 0 : 1;
}
