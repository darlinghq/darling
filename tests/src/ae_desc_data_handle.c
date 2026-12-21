// Copyright (C) 2026 Lubos Dolezel
//
// The dataHandle of an Apple Event descriptor is a Memory Manager handle that holds the descriptor's data bytes
// (32-bit API; in 64-bit code the field is opaque). Descriptors from AECreateDesc, AECoercePtr, AEDuplicateDesc,
// AEGetNthDesc, AEGetParamDesc and AEGetAttributeDesc all have one: GetHandleSize is the data size, *dataHandle the bytes,
// and AEGetDescData gives the same. A handle a program makes itself works as the data of a descriptor, and
// AEDisposeDesc disposes of it. Programs of the Mac OS 9 style read an open-documents event this way: the
// file specification of each item of the direct parameter is copied out of the item's handle.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__

int main(void)
{
	printf("PASS ae_desc_data_handle (dataHandle is opaque in 64-bit code)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_ERR(expr, expected) do { OSErr e_ = (expr); if (e_ != (expected)) { printf("FAIL line %d: %s returned %d, expected %d\n", __LINE__, #expr, (int) e_, (int) (expected)); g_failures++; } } while (0)

// The descriptor's handle holds exactly these bytes, and AEGetDescData agrees
static void check_handle(const AEDesc* desc, const void* bytes, long size)
{
	Handle h = (Handle) desc->dataHandle;
	CHECK(h != NULL);
	if (h == NULL)
		return;
	CHECK(GetHandleSize(h) == size);
	CHECK(MemError() == noErr);
	CHECK(*h != NULL);
	if (*h != NULL && GetHandleSize(h) == size) {
		CHECK(size == 0 || memcmp(*h, bytes, size) == 0);
		char copy[256];
		CHECK(size <= (long) sizeof(copy));
		CHECK(AEGetDescDataSize(desc) == size);
		CHECK_ERR(AEGetDescData(desc, copy, sizeof(copy)), noErr);
		CHECK(size == 0 || memcmp(copy, bytes, size) == 0);
	}
}

static void test_created_and_coerced(void)
{
	AEDesc d, copy;
	CHECK_ERR(AECreateDesc('TEXT', "hello world", 11, &d), noErr);
	check_handle(&d, "hello world", 11);
	HLock((Handle) d.dataHandle);
	CHECK(MemError() == noErr);
	HUnlock((Handle) d.dataHandle);

	CHECK_ERR(AEDuplicateDesc(&d, &copy), noErr);
	CHECK(copy.dataHandle != d.dataHandle);
	check_handle(&copy, "hello world", 11);
	CHECK_ERR(AEReplaceDescData('TEXT', "abcdefghijklmnopqrstuvwxyz", 26, &copy), noErr);
	check_handle(&copy, "abcdefghijklmnopqrstuvwxyz", 26);
	AEDisposeDesc(&copy);
	AEDisposeDesc(&d);

	CHECK_ERR(AECreateDesc('TEXT', "", 0, &d), noErr);
	check_handle(&d, "", 0);
	AEDisposeDesc(&d);

	SInt32 value = 70000;
	CHECK_ERR(AECoercePtr(typeSInt32, &value, 4, typeSInt64, &d), noErr);
	CHECK(GetHandleSize((Handle) d.dataHandle) == 8);
	AEDisposeDesc(&d);

	SInt16 small = 5;
	CHECK_ERR(AECoercePtr(typeSInt16, &small, 2, typeSInt32, &d), noErr);
	CHECK(GetHandleSize((Handle) d.dataHandle) == 4);
	AEDisposeDesc(&d);
}

static void test_items_and_parameters(void)
{
	AEDesc list, item, event, target, param;
	unsigned char spec[70];
	memset(spec, 0x5a, sizeof(spec));
	spec[2 + 4] = 4;
	memcpy(spec + 2 + 4 + 1, "Test", 4);

	CHECK_ERR(AECreateList(NULL, 0, false, &list), noErr);
	CHECK_ERR(AEPutPtr(&list, 1, typeFSS, spec, sizeof(spec)), noErr);
	CHECK_ERR(AEPutPtr(&list, 2, 'TEXT', "second", 6), noErr);

	AEKeyword keyword;
	CHECK_ERR(AEGetNthDesc(&list, 1, typeWildCard, &keyword, &item), noErr);
	check_handle(&item, spec, sizeof(spec));
	AEDisposeDesc(&item);
	CHECK_ERR(AEGetNthDesc(&list, 2, typeWildCard, &keyword, &item), noErr);
	check_handle(&item, "second", 6);
	AEDisposeDesc(&item);

	// an Apple Event: its parameter is a copy of the list, whose items are read through their handles
	ProcessSerialNumber psn = { 0, 2 };
	CHECK_ERR(AECreateDesc(typeProcessSerialNumber, &psn, sizeof(psn), &target), noErr);
	check_handle(&target, &psn, sizeof(psn));
	CHECK_ERR(AECreateAppleEvent('aevt', 'odoc', &target, kAutoGenerateReturnID, kAnyTransactionID, &event), noErr);
	CHECK_ERR(AEPutParamDesc(&event, keyDirectObject, &list), noErr);
	CHECK_ERR(AEPutParamPtr(&event, 'Test', 'TEXT', "param", 5), noErr);

	CHECK_ERR(AEGetParamDesc(&event, 'Test', typeWildCard, &param), noErr);
	check_handle(&param, "param", 5);
	AEDisposeDesc(&param);
	CHECK_ERR(AEGetAttributeDesc(&event, keyEventClassAttr, typeWildCard, &param), noErr);
	FourCharCode eventClass = 'aevt';
	check_handle(&param, &eventClass, sizeof(eventClass));
	AEDisposeDesc(&param);

	CHECK_ERR(AEGetParamDesc(&event, keyDirectObject, typeAEList, &param), noErr);
	long count = 0;
	CHECK_ERR(AECountItems(&param, &count), noErr);
	CHECK(count == 2);
	CHECK_ERR(AEGetNthDesc(&param, 1, typeWildCard, &keyword, &item), noErr);
	CHECK(item.descriptorType == typeFSS);
	Handle h = (Handle) item.dataHandle;
	CHECK(GetHandleSize(h) == (Size) sizeof(spec));
	if (GetHandleSize(h) == (Size) sizeof(spec)) {
		unsigned char copy[70];
		BlockMoveData(*h, copy, sizeof(copy));
		CHECK(memcmp(copy, spec, sizeof(spec)) == 0);
	}
	AEDisposeDesc(&item);
	AEDisposeDesc(&param);

	AEDisposeDesc(&event);
	AEDisposeDesc(&target);
	// the list is still usable after the event that held a copy of it is gone
	CHECK_ERR(AECountItems(&list, &count), noErr);
	CHECK(count == 2);
	AEDisposeDesc(&list);
}

static void test_list_and_record_handles(void)
{
	AEDesc list, record, item;
	CHECK_ERR(AECreateList(NULL, 0, false, &list), noErr);
	CHECK_ERR(AECreateList(NULL, 0, true, &record), noErr);
	CHECK(list.dataHandle != NULL && record.dataHandle != NULL);
	CHECK(list.dataHandle != record.dataHandle);
	// a list or a record is still told from a plain descriptor, and from the descriptors that share nothing with it
	CHECK(!AECheckIsRecord(&list));
	CHECK(AECheckIsRecord(&record));
	CHECK_ERR(AEPutPtr(&list, 0, 'TEXT', "x", 1), noErr);
	CHECK_ERR(AEPutParamPtr(&record, 'abcd', 'TEXT', "y", 1), noErr);
	CHECK_ERR(AECreateDesc('TEXT', "x", 1, &item), noErr);
	long count = -1;
	CHECK(AECountItems(&item, &count) == errAEWrongDataType);
	AEDisposeDesc(&item);
	CHECK_ERR(AECountItems(&list, &count), noErr);
	CHECK(count == 1);
	AEDisposeDesc(&list);
	AEDisposeDesc(&record);
}

// A program of the Mac OS 9 style fills an AEDesc itself: a handle of its own, disposed by AEDisposeDesc
static void test_program_made_handle(void)
{
	Handle mine = NewHandle(5);
	CHECK(mine != NULL);
	memcpy(*mine, "olden", 5);
	AEDesc desc;
	desc.descriptorType = 'TEXT';
	desc.dataHandle = (AEDataStorage) mine;
	CHECK(AEGetDescDataSize(&desc) == 5);
	char buffer[8] = { 0 };
	CHECK_ERR(AEGetDescData(&desc, buffer, 5), noErr);
	CHECK(memcmp(buffer, "olden", 5) == 0);
	AEDesc copy;
	CHECK_ERR(AEDuplicateDesc(&desc, &copy), noErr);
	CHECK(copy.dataHandle != desc.dataHandle);
	check_handle(&copy, "olden", 5);
	AEDisposeDesc(&copy);

	// a list item made from it is a copy: the program's handle stays its own
	AEDesc list;
	CHECK_ERR(AECreateList(NULL, 0, false, &list), noErr);
	CHECK_ERR(AEPutDesc(&list, 0, &desc), noErr);
	AEDisposeDesc(&list);
	CHECK(GetHandleSize(mine) == 5);

	// the data grows with the handle
	SetHandleSize(mine, 8);
	CHECK(MemError() == noErr);
	memcpy(*mine + 5, "ish", 3);
	CHECK(AEGetDescDataSize(&desc) == 8);
	memset(buffer, 0, sizeof(buffer));
	CHECK_ERR(AEGetDescData(&desc, buffer, 8), noErr);
	CHECK(memcmp(buffer, "oldenish", 8) == 0);

	AEDisposeDesc(&desc);
	CHECK(desc.descriptorType == typeNull);
	CHECK(desc.dataHandle == NULL);
}

int main(void)
{
	test_created_and_coerced();
	test_items_and_parameters();
	test_list_and_record_handles();
	test_program_made_handle();
	if (g_failures) {
		printf("FAIL ae_desc_data_handle: %d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS ae_desc_data_handle\n");
	return 0;
}
#endif
