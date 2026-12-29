// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

static Boolean copyItem(short item, ScriptCode* script, StringPtr* string, void* context)
{
	unsigned char (*names)[8] = context;

	if (item < 0 || item >= 2)
		return false;
	*script = smRoman;
	*string = names[item];
	return true;
}

int main(void)
{
	TypeSelectRecord record;
	EventRecord event = { .what = keyDown, .when = 100, .message = 'B' };
	unsigned char names[][8] = { { 3, 'a', 'n', 't' }, { 4, 'b', 'e', 'e', 's' } };
	IndexToStringUPP callback = NewIndexToStringUPP(copyItem);
	ScriptCode script;
	StringPtr string;

	TypeSelectClear(&record);
	CHECK(record.tsrKeyStrokes[0] == 0);
	CHECK(TypeSelectNewKey(&event, &record));
	CHECK(TypeSelectCompare(&record, smRoman, names[1]) == 0);
	CHECK(InvokeIndexToStringUPP(1, &script, &string, names, callback));
	CHECK(script == smRoman && string == names[1]);
	CHECK(TypeSelectFindItem(&record, 2, tsNormalSelectMode, callback, names) == 1);
	DisposeIndexToStringUPP(callback);
	if (!failures)
		puts("PASS carbon_cb_type_select");
	return failures != 0;
}
