// AECompareDesc and AESizeOfFlattenedDesc. The results of the comparisons are those of macOS 26.7.3.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int same(const AEDesc *a, const AEDesc *b)
{
	Boolean result = 9, reverse = 9;
	CHECK(AECompareDesc(a, b, &result) == noErr);
	CHECK(AECompareDesc(b, a, &reverse) == noErr);
	CHECK(result == reverse);
	return result;
}

// The size is the one that AEFlattenDesc asks for, uses and accepts.
static void check_size(const AEDesc *desc)
{
	Size size = AESizeOfFlattenedDesc(desc), used = 0;
	CHECK(size > 0);
	char *buffer = malloc(size);
	CHECK(AEFlattenDesc(desc, buffer, size, &used) == noErr && used == size);
	CHECK(AEFlattenDesc(desc, buffer, size - 1, &used) == errAEBufferTooSmall);
	AEDesc copy;
	CHECK(AEFlattenDesc(desc, buffer, size, &used) == noErr && AEUnflattenDesc(buffer, &copy) == noErr);
	CHECK(same(desc, &copy) == 1);
	AEDisposeDesc(&copy);
	free(buffer);
}

int main(void)
{
	SInt32 one = 1, two = 2;
	AEDesc a, b, other, unsignedOne, null1, null2, text, empty;
	CHECK(AECreateDesc(typeSInt32, &one, sizeof(one), &a) == noErr);
	CHECK(AECreateDesc(typeSInt32, &one, sizeof(one), &b) == noErr);
	CHECK(AECreateDesc(typeSInt32, &two, sizeof(two), &other) == noErr);
	CHECK(AECreateDesc(typeUInt32, &one, sizeof(one), &unsignedOne) == noErr);
	CHECK(AECreateDesc(typeUTF8Text, "abc", 3, &text) == noErr);
	CHECK(AECreateDesc(typeUTF8Text, "", 0, &empty) == noErr);
	AEInitializeDesc(&null1);
	CHECK(AECreateDesc(typeNull, NULL, 0, &null2) == noErr);

	CHECK(same(&a, &b) == 1);
	CHECK(same(&a, &a) == 1);
	CHECK(same(&a, &other) == 0);
	CHECK(same(&a, &unsignedOne) == 0);
	CHECK(same(&null1, &null2) == 1);
	CHECK(same(&null1, &a) == 0);
	CHECK(same(&null1, &empty) == 0);
	CHECK(same(&text, &empty) == 0);

	AEDescList list, equalList, turnedList, shortList, emptyList;
	CHECK(AECreateList(NULL, 0, false, &list) == noErr && AEPutDesc(&list, 0, &a) == noErr && AEPutDesc(&list, 0, &text) == noErr);
	CHECK(AECreateList(NULL, 0, false, &equalList) == noErr && AEPutDesc(&equalList, 0, &b) == noErr && AEPutDesc(&equalList, 0, &text) == noErr);
	CHECK(AECreateList(NULL, 0, false, &turnedList) == noErr && AEPutDesc(&turnedList, 0, &text) == noErr && AEPutDesc(&turnedList, 0, &a) == noErr);
	CHECK(AECreateList(NULL, 0, false, &shortList) == noErr && AEPutDesc(&shortList, 0, &a) == noErr);
	CHECK(AECreateList(NULL, 0, false, &emptyList) == noErr);
	CHECK(same(&list, &equalList) == 1);
	CHECK(same(&list, &turnedList) == 0);
	CHECK(same(&list, &shortList) == 0);

	AERecord record, turnedRecord, otherRecord, otherValue, emptyRecord;
	CHECK(AECreateList(NULL, 0, true, &record) == noErr);
	CHECK(AEPutParamDesc(&record, 'aaaa', &a) == noErr && AEPutParamDesc(&record, 'bbbb', &list) == noErr);
	CHECK(AECreateList(NULL, 0, true, &turnedRecord) == noErr);
	CHECK(AEPutParamDesc(&turnedRecord, 'bbbb', &equalList) == noErr && AEPutParamDesc(&turnedRecord, 'aaaa', &b) == noErr);
	CHECK(AECreateList(NULL, 0, true, &otherRecord) == noErr);
	CHECK(AEPutParamDesc(&otherRecord, 'aaaa', &a) == noErr && AEPutParamDesc(&otherRecord, 'cccc', &list) == noErr);
	CHECK(AECreateList(NULL, 0, true, &otherValue) == noErr);
	CHECK(AEPutParamDesc(&otherValue, 'aaaa', &other) == noErr && AEPutParamDesc(&otherValue, 'bbbb', &list) == noErr);
	CHECK(AECreateList(NULL, 0, true, &emptyRecord) == noErr);
	CHECK(same(&record, &turnedRecord) == 1);
	CHECK(same(&record, &otherRecord) == 0);
	CHECK(same(&record, &otherValue) == 0);
	CHECK(same(&record, &list) == 0);
	CHECK(same(&emptyList, &emptyRecord) == 0);

	AEDesc target;
	SInt32 pid = 4242;
	AppleEvent event, otherEvent;
	CHECK(AECreateDesc(typeKernelProcessID, &pid, sizeof(pid), &target) == noErr);
	CHECK(AECreateAppleEvent('aevt', 'odoc', &target, 1, kAnyTransactionID, &event) == noErr);
	CHECK(AECreateAppleEvent('aevt', 'pdoc', &target, 1, kAnyTransactionID, &otherEvent) == noErr);
	CHECK(AEPutParamDesc(&event, keyDirectObject, &list) == noErr && AEPutParamDesc(&otherEvent, keyDirectObject, &list) == noErr);
	CHECK(same(&event, &event) == 1);
	CHECK(same(&event, &otherEvent) == 0);

	const AEDesc *all[] = { &a, &null1, &text, &empty, &list, &emptyList, &record, &emptyRecord, &event };
	for (unsigned i = 0; i < sizeof(all) / sizeof(all[0]); i++)
		check_size(all[i]);

	printf(g_failures ? "%d failures\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
