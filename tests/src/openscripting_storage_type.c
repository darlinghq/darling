// OSAGetStorageType, OSAAddStorageType, OSARemoveStorageType (OpenScripting, OSAComp.h): the trailer that ends generic storage
// data and names the scripting component that owns it. Expected results are black-box observations on macOS 26.7.3 x86_64
// (the same inputs through the public calls from Python ctypes).
#include <CoreServices/CoreServices.h>
#include <OpenScripting/OpenScripting.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s\n", #cond); failures++; } else printf("PASS: %s\n", #cond); } while (0)

static AEDataStorage make(const void* bytes, Size size)
{
	Handle h = NewHandle(size);
	if (size > 0)
		memcpy(*h, bytes, size);
	return (AEDataStorage) h;
}

static Boolean same(AEDataStorage h, const void* bytes, Size size)
{
	return GetHandleSize((Handle) h) == size && (size == 0 || memcmp(*h, bytes, size) == 0);
}

// the 12-byte trailer: type, version 1, length, marker
#define TRAILER(t, len) t "\x00\x01\x00" len "\xfa\xde\xde\xad"

static void test_get_and_remove_trailer(void)
{
	static const char data[] = "DATA" TRAILER("ascr", "\x0c");
	AEDataStorage h = make(data, sizeof(data) - 1);
	DescType type = 0;
	CHECK(OSAGetStorageType(h, &type) == noErr);
	CHECK(type == 'ascr');
	CHECK(OSARemoveStorageType(h) == noErr);
	CHECK(same(h, "DATA", 4));
	CHECK(OSAGetStorageType(h, &type) == errOSABadStorageType);
	DisposeHandle((Handle) h);
}

static void test_no_trailer(void)
{
	AEDataStorage h = make("hello world!!", 13);
	DescType type = 'none';
	CHECK(OSAGetStorageType(h, &type) == errOSABadStorageType);
	CHECK(type == 'none');
	CHECK(OSARemoveStorageType(h) == errOSABadStorageType);
	CHECK(same(h, "hello world!!", 13));
	CHECK(OSAGetStorageType(NULL, &type) == errOSABadStorageType);
	DisposeHandle((Handle) h);
}

// a trailer whose version is not 1 is not one
static void test_other_version(void)
{
	static const char data[] = "DATAascr\x00\x02\x00\x0c\xfa\xde\xde\xad";
	AEDataStorage h = make(data, sizeof(data) - 1);
	DescType type;
	CHECK(OSAGetStorageType(h, &type) == errOSABadStorageType);
	DisposeHandle((Handle) h);
}

// the length field says how many bytes OSARemoveStorageType removes
static void test_remove_uses_length(void)
{
	static const char data[] = "DATA" TRAILER("ascr", "\x08");
	AEDataStorage h = make(data, sizeof(data) - 1);
	DescType type;
	CHECK(OSAGetStorageType(h, &type) == noErr && type == 'ascr');
	CHECK(OSARemoveStorageType(h) == noErr);
	CHECK(same(h, "DATAascr", 8));
	DisposeHandle((Handle) h);
}

// QUIRK test: a trailer is recognized only in data of even length (see OSAStorage.c)
static void test_quirk_trailer_needs_even_length(void)
{
	static const char odd[] = "DATAX" TRAILER("ascr", "\x0d");
	AEDataStorage h = make(odd, sizeof(odd) - 1);
	DescType type;
	CHECK(OSAGetStorageType(h, &type) == errOSABadStorageType);
	CHECK(OSARemoveStorageType(h) == errOSABadStorageType);
	DisposeHandle((Handle) h);
}

static void test_add(void)
{
	// even length: the trailer is appended with the length 12
	AEDataStorage h = make("ab", 2);
	static const char even[] = "ab" TRAILER("test", "\x0c");
	CHECK(OSAAddStorageType(h, 'test') == noErr);
	CHECK(same(h, even, sizeof(even) - 1));
	DisposeHandle((Handle) h);

	// odd length: a padding byte, then the trailer with the length 13
	h = make("hello world!!", 13);
	static const char odd[] = "hello world!!\x00" TRAILER("test", "\x0d");
	CHECK(OSAAddStorageType(h, 'test') == noErr);
	CHECK(same(h, odd, sizeof(odd) - 1));
	DescType type = 0;
	CHECK(OSAGetStorageType(h, &type) == noErr && type == 'test');
	CHECK(OSARemoveStorageType(h) == noErr);
	CHECK(same(h, "hello world!!", 13));
	DisposeHandle((Handle) h);

	// a trailer that is there is replaced
	static const char data[] = "DATA" TRAILER("ascr", "\x0c");
	static const char replaced[] = "DATA" TRAILER("test", "\x0c");
	h = make(data, sizeof(data) - 1);
	CHECK(OSAAddStorageType(h, 'test') == noErr);
	CHECK(same(h, replaced, sizeof(replaced) - 1));
	DisposeHandle((Handle) h);

	// data that is empty, or only a trailer, is refused, and the trailer is gone
	h = make("", 0);
	CHECK(OSAAddStorageType(h, 'test') == errAENotAEDesc);
	CHECK(GetHandleSize((Handle) h) == 0);
	DisposeHandle((Handle) h);
	static const char only[] = TRAILER("ascr", "\x0c");
	h = make(only, sizeof(only) - 1);
	CHECK(OSAAddStorageType(h, 'test') == errAENotAEDesc);
	CHECK(GetHandleSize((Handle) h) == 0);
	DisposeHandle((Handle) h);
}

int main(void)
{
	test_get_and_remove_trailer();
	test_no_trailer();
	test_other_version();
	test_remove_uses_length();
	test_quirk_trailer_needs_even_length();
	test_add();
	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
