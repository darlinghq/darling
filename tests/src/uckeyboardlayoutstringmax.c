// Copyright (C) 2026 Lubos Dolezel
//
// UCKeyboardLayoutStringMax, exported by CarbonCore but declared in no header, against hand-built
// 'uchr' layouts (structures from the public UnicodeUtilities.h). It covers a quirk: the function is
// undocumented SPI, and every expected value below was observed on macOS 26.7.3 by calling the
// exported function with the same layouts. See the QUIRK comment at UCKeyboardLayoutStringMax in
// CarbonCore's UnicodeUtilities.cpp. Build for x86_64 and i386.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

extern OSStatus UCKeyboardLayoutStringMax(const UCKeyboardLayout* layout, UniCharCount* maxStringLength);

enum { NO_FEATURE = -1, MAX_TYPES = 3, KEYS = 16 };

// What one keyboard-type entry points to.
typedef struct {
	int records;      // a state records index with one record
	int terminators;  // a terminators table with one terminator
	int nseq;         // sequences in the sequence data (0: no sequence data)
	int seqlen[4];    // their lengths in characters
} TypeSpec;

typedef struct {
	long long declared; // maxOutputStringLength, or NO_FEATURE
	int ntypes;         // keyboard-type entries (default 1)
	TypeSpec type[MAX_TYPES];
} Spec;

static uint8_t blob[8192];
static size_t at;
static size_t typeHeader[MAX_TYPES], seqTable[MAX_TYPES], recTable[MAX_TYPES], termTable[MAX_TYPES];
static size_t featureInfo;

static void set16(size_t o, uint16_t v) { memcpy(blob + o, &v, 2); }
static void set32(size_t o, uint32_t v) { memcpy(blob + o, &v, 4); }
static size_t add16(uint16_t v) { set16(at, v); at += 2; return at - 2; }
static size_t add32(uint32_t v) { set32(at, v); at += 4; return at - 4; }
static void pad(void) { while (at % 4) blob[at++] = 0; }

static const UCKeyboardLayout* build(const Spec* s)
{
	int ntypes = s->ntypes ? s->ntypes : 1;
	memset(blob, 0, sizeof blob);
	at = 0;
	add16(kUCKeyLayoutHeaderFormat);
	add16(0x0100);
	size_t featureAt = add32(0);
	add32((uint32_t) ntypes);
	for (int i = 0; i < ntypes; i++) {
		typeHeader[i] = at;
		at += sizeof(UCKeyboardTypeHeader);
	}
	pad();

	featureInfo = 0;
	if (s->declared != NO_FEATURE) {
		featureInfo = at;
		set32(featureAt, (uint32_t) at);
		add16(kUCKeyLayoutFeatureInfoFormat);
		add16(0);
		add32((uint32_t) s->declared);
	}

	// Every modifier combination uses table 0, which maps key n to 'a' + n; key 0 is a state key.
	size_t modifiers = at;
	add16(kUCKeyModifiersToTableNumFormat);
	add16(0);
	add32(8);
	at += 8;
	pad();
	size_t charIndex = at;
	add16(kUCKeyToCharTableIndexFormat);
	add16(KEYS);
	add32(1);
	add32((uint32_t) (at + 4));
	add16(kUCKeyOutputStateIndexMask | 0);
	for (int k = 1; k < KEYS; k++)
		add16((uint16_t) ('a' + k));
	pad();

	for (int i = 0; i < ntypes; i++) {
		const TypeSpec* t = &s->type[i];
		recTable[i] = termTable[i] = seqTable[i] = 0;
		if (t->records) {
			recTable[i] = at;
			add16(kUCKeyStateRecordsIndexFormat);
			add16(1);
			add32((uint32_t) (at + 4));
			add16('e'); // stateZeroCharData
			add16(0);   // stateZeroNextState
			add16(0);   // stateEntryCount
			add16(kUCKeyStateEntryTerminalFormat);
			pad();
		}
		if (t->terminators) {
			termTable[i] = at;
			add16(kUCKeyStateTerminatorsFormat);
			add16(1);
			add16('x');
			pad();
		}
		if (t->nseq) {
			seqTable[i] = at;
			add16(kUCKeySequenceDataIndexFormat);
			add16((uint16_t) t->nseq);
			size_t offsets = at;
			at += 2 * (t->nseq + 1);
			for (int q = 0; q < t->nseq; q++) {
				set16(offsets + 2 * q, (uint16_t) (at - seqTable[i]));
				for (int c = 0; c < t->seqlen[q]; c++)
					add16((uint16_t) ('A' + c));
			}
			set16(offsets + 2 * t->nseq, (uint16_t) (at - seqTable[i]));
			pad();
		}
		UCKeyboardTypeHeader h = {
			.keyboardTypeFirst = i ? 10 * i : 0,
			.keyboardTypeLast = i ? 10 * i + 1 : 0,
			.keyModifiersToTableNumOffset = (uint32_t) modifiers,
			.keyToCharTableIndexOffset = (uint32_t) charIndex,
			.keyStateRecordsIndexOffset = (uint32_t) recTable[i],
			.keyStateTerminatorsOffset = (uint32_t) termTable[i],
			.keySequenceDataIndexOffset = (uint32_t) seqTable[i],
		};
		memcpy(blob + typeHeader[i], &h, sizeof h);
	}
	return (const UCKeyboardLayout*) blob;
}

static int failures;

// Calls the function, and checks the status, the count, and that nothing past the count was written.
static void expect(const char* name, const UCKeyboardLayout* layout, OSStatus wantStatus, UniCharCount want)
{
	struct { UniCharCount count; uint32_t guard; } out;
	memset(&out, 0xA5, sizeof out);
	const UniCharCount untouched = out.count;

	OSStatus st = UCKeyboardLayoutStringMax(layout, &out.count);
	UniCharCount expect = wantStatus == noErr ? want : untouched;
	if (st != wantStatus || out.count != expect || out.guard != 0xA5A5A5A5) {
		printf("FAIL %s: status %d count %lu guard %08x (expected %d, %lu)\n", name, (int) st,
			(unsigned long) out.count, out.guard, (int) wantStatus, (unsigned long) expect);
		failures++;
	} else
		printf("ok   %s: %lu\n", name, (unsigned long) out.count);
}

// paramErr, with the count set anyway.
static void expectPartial(const char* name, const UCKeyboardLayout* layout, UniCharCount want)
{
	struct { UniCharCount count; uint32_t guard; } out;
	memset(&out, 0xA5, sizeof out);
	OSStatus st = UCKeyboardLayoutStringMax(layout, &out.count);
	if (st != paramErr || out.count != want || out.guard != 0xA5A5A5A5) {
		printf("FAIL %s: status %d count %lu guard %08x (expected %d, %lu)\n", name, (int) st,
			(unsigned long) out.count, out.guard, (int) paramErr, (unsigned long) want);
		failures++;
	} else
		printf("ok   %s: paramErr, %lu\n", name, (unsigned long) out.count);
}

#define FULL(...) { .records = 1, .terminators = 1, .nseq = __VA_ARGS__ }

int main(void)
{
	Spec s;

	// Errors: the count stays untouched.
	s = (Spec) { .declared = 2 };
	expect("NULL layout", NULL, paramErr, 0);
	if (UCKeyboardLayoutStringMax(build(&s), NULL) != paramErr) {
		printf("FAIL NULL count pointer\n");
		failures++;
	}
	build(&s);
	set16(0, 0x1234);
	expect("bad header format", (const UCKeyboardLayout*) blob, paramErr, 0);
	build(&s);
	set32(8, 0);
	expect("no keyboard types", (const UCKeyboardLayout*) blob, paramErr, 0);

	// A sequence data table with a bad format fails, but the count reached before it is stored.
	s = (Spec) { .declared = 5, .type = { FULL(1, { 3 }) } };
	build(&s);
	set16(seqTable[0], 0x1234);
	expectPartial("bad sequence data format", (const UCKeyboardLayout*) blob, 6);
	s = (Spec) { .declared = 1, .ntypes = 2, .type = { FULL(1, { 3 }), FULL(1, { 3 }) } };
	build(&s);
	set16(seqTable[1], 0x1234);
	expectPartial("bad sequence data format in the second entry", (const UCKeyboardLayout*) blob, 6);
	build(&s);
	set16(seqTable[0], 0x1234);
	expectPartial("bad sequence data format in the first entry", (const UCKeyboardLayout*) blob, 2);

	// The declared maximum: never below 2, otherwise one more than declared.
	s = (Spec) { .declared = NO_FEATURE };
	expect("no feature info", build(&s), noErr, 2);
	const long long declared[] = { 0, 1, 2, 5, 100 };
	const UniCharCount declaredResult[] = { 2, 2, 3, 6, 101 };
	for (int i = 0; i < 5; i++) {
		char name[64];
		snprintf(name, sizeof name, "declared %lld", declared[i]);
		s = (Spec) { .declared = declared[i] };
		expect(name, build(&s), noErr, declaredResult[i]);
	}
	s = (Spec) { .declared = 0x7fffffff };
	expect("declared 0x7fffffff", build(&s), noErr, 0x80000000u);
	s = (Spec) { .declared = 0x80000000u };
	expect("declared 0x80000000", build(&s), noErr, 0x80000001u);
	s = (Spec) { .declared = 0xfffffffeu };
	expect("declared 0xfffffffe", build(&s), noErr, 0xffffffffu);
	s = (Spec) { .declared = 0xffffffffu };
	expect("declared 0xffffffff wraps", build(&s), noErr, 2);
	s = (Spec) { .declared = 0xffffffffu, .type = { FULL(1, { 3 }) } };
	expect("declared 0xffffffff wraps, sequence of 3", build(&s), noErr, 6);
	s = (Spec) { .declared = 9, .type = { FULL(1, { 3 }) } };
	build(&s);
	set16(featureInfo, 0x1234);
	expect("feature info with a bad format is ignored", (const UCKeyboardLayout*) blob, noErr, 6);

	// Sequences: the longest one, doubled when the entry also has records and terminators.
	s = (Spec) { .declared = 1, .type = { { .nseq = 1, .seqlen = { 5 } } } };
	expect("sequence of 5", build(&s), noErr, 5);
	s = (Spec) { .declared = 2, .type = { { .nseq = 1, .seqlen = { 3 } } } };
	expect("declared 2, sequence of 3", build(&s), noErr, 3);
	s = (Spec) { .declared = 1, .type = { { .terminators = 1, .nseq = 1, .seqlen = { 3 } } } };
	expect("sequence of 3 with terminators only", build(&s), noErr, 3);
	s = (Spec) { .declared = 1, .type = { { .records = 1, .nseq = 1, .seqlen = { 3 } } } };
	expect("sequence of 3 with records only", build(&s), noErr, 3);
	s = (Spec) { .declared = 1, .type = { FULL(1, { 3 }) } };
	expect("sequence of 3 with records and terminators", build(&s), noErr, 6);
	s = (Spec) { .declared = 0, .type = { FULL(1, { 4 }) } };
	expect("sequence of 4 with records and terminators", build(&s), noErr, 8);
	s = (Spec) { .declared = 2, .type = { FULL(1, { 2 }) } };
	expect("declared 2, sequence of 2 with records and terminators", build(&s), noErr, 4);
	s = (Spec) { .declared = 3, .type = { FULL(1, { 1 }) } };
	expect("declared 3, sequence of 1 with records and terminators", build(&s), noErr, 4);
	s = (Spec) { .declared = 2, .type = { { .records = 1, .terminators = 1 } } };
	expect("declared 2, records and terminators, no sequences", build(&s), noErr, 3);
	s = (Spec) { .declared = 1, .type = { FULL(3, { 1, 5, 2 }) } };
	expect("sequences of 1, 5 and 2", build(&s), noErr, 10);

	// Table offsets count even when the table is empty.
	s = (Spec) { .declared = 1, .type = { FULL(1, { 3 }) } };
	build(&s);
	set16(termTable[0] + 2, 0);
	expect("empty terminators table", (const UCKeyboardLayout*) blob, noErr, 6);
	build(&s);
	set16(recTable[0] + 2, 0);
	expect("empty records index", (const UCKeyboardLayout*) blob, noErr, 6);
	build(&s);
	set16(seqTable[0] + 2, 0);
	expect("empty sequence data", (const UCKeyboardLayout*) blob, noErr, 2);

	// Odd byte lengths are rounded down: sequences of 5 and 3 bytes.
	s = (Spec) { .declared = 1, .type = { FULL(2, { 2, 2 }) } };
	build(&s);
	set16(seqTable[0] + 6, 15);
	expect("odd byte lengths", (const UCKeyboardLayout*) blob, noErr, 4);

	// Every keyboard-type entry counts, each on its own tables.
	s = (Spec) { .declared = 1, .ntypes = 2, .type = { { 0 }, FULL(1, { 3 }) } };
	expect("second entry has the tables", build(&s), noErr, 6);
	s = (Spec) { .declared = 1, .ntypes = 3, .type = { { 0 }, { 0 }, FULL(1, { 3 }) } };
	expect("third entry has the tables", build(&s), noErr, 6);
	s = (Spec) { .declared = 1, .ntypes = 2, .type = {
		{ .records = 1, .nseq = 1, .seqlen = { 3 } }, { .terminators = 1, .nseq = 1, .seqlen = { 3 } } } };
	expect("records and terminators in different entries", build(&s), noErr, 3);
	s = (Spec) { .declared = 1, .ntypes = 2, .type = {
		{ .records = 1, .terminators = 1 }, { .nseq = 1, .seqlen = { 3 } } } };
	expect("sequences in another entry", build(&s), noErr, 3);
	s = (Spec) { .declared = 1, .ntypes = 2, .type = { FULL(1, { 3 }), { 0 } } };
	build(&s);
	set32(8, 1);
	expect("entries past keyboardTypeCount are not read", (const UCKeyboardLayout*) blob, noErr, 6);

	if (failures) {
		printf("%d FAILED\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
