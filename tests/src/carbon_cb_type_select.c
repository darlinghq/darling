// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

static Boolean copyItem(short item, ScriptCode* script, StringPtr* string, void* context)
{
	const char** names = context;
	static Str255 buffer;

	buffer[0] = (UInt8) strlen(names[item - 1]);
	memcpy(buffer + 1, names[item - 1], buffer[0]);
	*script = smRoman;
	*string = buffer;
	return true;
}

static TypeSelectRecord recordOf(const char* keys)
{
	TypeSelectRecord record = { 0 };

	record.tsrScript = smRoman;
	record.tsrKeyStrokes[0] = (UInt8) strlen(keys);
	memcpy(record.tsrKeyStrokes + 1, keys, record.tsrKeyStrokes[0]);
	return record;
}

// The results for the modes previous, normal and next, as measured on Mac OS X 10.14.4 i386
static void checkList(const char** names, const char* keys, short previous, short normal, short next, IndexToStringUPP callback)
{
	TypeSelectRecord record = recordOf(keys);
	short got[3];

	got[0] = TypeSelectFindItem(&record, 4, tsPreviousSelectMode, callback, names);
	got[1] = TypeSelectFindItem(&record, 4, tsNormalSelectMode, callback, names);
	got[2] = TypeSelectFindItem(&record, 4, tsNextSelectMode, callback, names);
	if (got[0] != previous || got[1] != normal || got[2] != next)
	{
		printf("FAIL keys %s: %d %d %d\n", keys, got[0], got[1], got[2]);
		failures++;
	}
}

int main(void)
{
	static const char* words[] = { "delta", "alpha", "charlie", "bravo" };
	static const char* cases[] = { "b2", "Bat", "bat", "b1" };
	IndexToStringUPP callback = NewIndexToStringUPP(copyItem);

	checkList(words, "a", 1, 2, 2, callback);
	checkList(words, "alpha", 1, 2, 4, callback);
	checkList(words, "alphaz", 2, 4, 4, callback);
	checkList(words, "bz", 4, 3, 3, callback);
	checkList(words, "d", 3, 1, 1, callback);
	checkList(words, "z", 1, 1, 2, callback);
	checkList(cases, "a", 2, 4, 4, callback);
	checkList(cases, "bat", 1, 2, 4, callback);
	checkList(cases, "bz", 3, 2, 4, callback);

	TypeSelectRecord record = recordOf("alpha");
	Str255 prefix = "\palphabet";

	CHECK(TypeSelectCompare(&record, smRoman, prefix) == -1);
	CHECK(TypeSelectFindItem(&record, 0, tsNormalSelectMode, callback, words) == 0);

	EventRecord event = { .what = keyDown, .when = 1000, .message = 'B' };
	UInt32 join = 2 * GetDblTime();

	TypeSelectClear(&record);
	CHECK(record.tsrKeyStrokes[0] == 0);
	CHECK(TypeSelectNewKey(&event, &record));
	event.when += join;
	event.modifiers = shiftKey | optionKey | controlKey;
	CHECK(TypeSelectNewKey(&event, &record) && record.tsrKeyStrokes[0] == 2);
	event.when += join + 1;
	event.modifiers = 0;
	event.message = '\t';
	CHECK(TypeSelectNewKey(&event, &record) && record.tsrKeyStrokes[0] == 1);
	event.message = 8;
	CHECK(!TypeSelectNewKey(&event, &record));
	event.message = 27;
	CHECK(!TypeSelectNewKey(&event, &record));
	event.message = 'c';
	event.modifiers = cmdKey;
	CHECK(!TypeSelectNewKey(&event, &record));
	event.modifiers = 0;
	event.what = autoKey;
	CHECK(!TypeSelectNewKey(&event, &record));

	DisposeIndexToStringUPP(callback);
	if (!failures)
		puts("PASS carbon_cb_type_select");
	return failures != 0;
}
