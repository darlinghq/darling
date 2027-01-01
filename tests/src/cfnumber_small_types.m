/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A number keeps the integer type it was created with, whatever its value: CFNumberGetType(), CFNumberGetByteSize(),
 * -objCType and the bytes -getValue: writes do not differ between small and large values. Expected values are those
 * of macOS 26.7.3; long and NSInteger are 32-bit numbers in the i386 slice. macOS 10.14.4 answers differently for -1 to 12
 * (x86_64 and i386): it hands out shared SInt32 numbers, -objCType "i". Darling keeps the type as 26.7.3 does, and the
 * test accepts either answer for these values when it runs on macOS.
 *
 * Build: clang -framework Foundation -fobjc-arc -o cfnumber_small_types cfnumber_small_types.m
 */
#import <Foundation/Foundation.h>
#include <string.h>
#include <unistd.h>

/* The number made of a long or an NSInteger, which are the same size. */
#ifdef __LP64__
#define LONG_NUMBER "q", kCFNumberSInt64Type, 8
#else
#define LONG_NUMBER "i", kCFNumberSInt32Type, 4
#endif

static int failures;

static void expectNumber(const char *what, long long value, NSNumber *number, const char *objCType, CFNumberType type, size_t size)
{
	unsigned char bytes[16];
	size_t written = 0;
	long long read = 0;

	memset(bytes, 0xAA, sizeof(bytes));
	/* Only Darling has /Volumes/SystemRoot. */
	if (value >= -1 && value <= 12 && access("/Volumes/SystemRoot", F_OK) != 0 && strcmp([number objCType], "i") == 0)
	{
		objCType = "i";
		type = kCFNumberSInt32Type;
		size = 4;
	}

	[number getValue: bytes];
	while (written < sizeof(bytes) && bytes[written] != 0xAA)
		written++;
	switch (size)
	{
		case 1: read = *(int8_t *) bytes; break;
		case 2: read = *(int16_t *) bytes; break;
		case 4: read = *(int32_t *) bytes; break;
		default: memcpy(&read, bytes, sizeof(read)); break;
	}

	if (strcmp([number objCType], objCType) != 0
		|| CFNumberGetType((__bridge CFNumberRef) number) != type
		|| CFNumberGetByteSize((__bridge CFNumberRef) number) != (CFIndex) size
		|| written != size || read != value || [number longLongValue] != value)
	{
		printf("FAIL: %s %lld: objCType %s (%s), type %ld (%ld), size %ld (%zu), wrote %zu\n", what, value,
			[number objCType], objCType, (long) CFNumberGetType((__bridge CFNumberRef) number), (long) type,
			(long) CFNumberGetByteSize((__bridge CFNumberRef) number), size, written);
		failures++;
	}
}

static void checkCreate(const char *what, long long value, CFNumberType given, const void *bytes, const char *objCType,
	CFNumberType type, size_t size)
{
	NSNumber *number = CFBridgingRelease(CFNumberCreate(NULL, given, bytes));
	expectNumber(what, value, number, objCType, type, size);
}

static void checkValue(long long value)
{
	int8_t i8 = value;
	int16_t i16 = value;
	int32_t i32 = value;
	int64_t i64 = value;
	long l = value;

	/* The widest first, so that a number cached for one type would be found for the narrower ones. */
	checkCreate("SInt64", value, kCFNumberSInt64Type, &i64, "q", kCFNumberSInt64Type, 8);
	checkCreate("SInt8", value, kCFNumberSInt8Type, &i8, "c", kCFNumberSInt8Type, 1);
	checkCreate("SInt16", value, kCFNumberSInt16Type, &i16, "s", kCFNumberSInt16Type, 2);
	checkCreate("SInt32", value, kCFNumberSInt32Type, &i32, "i", kCFNumberSInt32Type, 4);
	checkCreate("long", value, kCFNumberLongType, &l, LONG_NUMBER);
	checkCreate("NSInteger", value, kCFNumberNSIntegerType, &l, LONG_NUMBER);

	expectNumber("numberWithChar", value, [NSNumber numberWithChar: value], "c", kCFNumberSInt8Type, 1);
	expectNumber("numberWithShort", value, [NSNumber numberWithShort: value], "s", kCFNumberSInt16Type, 2);
	expectNumber("numberWithInt", value, [NSNumber numberWithInt: value], "i", kCFNumberSInt32Type, 4);
	expectNumber("numberWithLong", value, [NSNumber numberWithLong: value], LONG_NUMBER);
	expectNumber("numberWithLongLong", value, [NSNumber numberWithLongLong: value], "q", kCFNumberSInt64Type, 8);
	expectNumber("numberWithInteger", value, [NSNumber numberWithInteger: value], LONG_NUMBER);
	if (value >= 0)
	{
		expectNumber("numberWithUnsignedChar", value, [NSNumber numberWithUnsignedChar: value], "s", kCFNumberSInt16Type, 2);
		expectNumber("numberWithUnsignedShort", value, [NSNumber numberWithUnsignedShort: value], "i", kCFNumberSInt32Type, 4);
		expectNumber("numberWithUnsignedInt", value, [NSNumber numberWithUnsignedInt: value], "q", kCFNumberSInt64Type, 8);
		expectNumber("numberWithUnsignedLongLong", value, [NSNumber numberWithUnsignedLongLong: value], "q", kCFNumberSInt64Type, 8);
		expectNumber("numberWithUnsignedInteger", value, [NSNumber numberWithUnsignedInteger: value], "q", kCFNumberSInt64Type, 8);
	}

	NSData *data = [NSKeyedArchiver archivedDataWithRootObject: [NSNumber numberWithLongLong: value]
		requiringSecureCoding: NO error: NULL];
	expectNumber("unarchived long long", value, [NSKeyedUnarchiver unarchivedObjectOfClass: [NSNumber class] fromData: data error: NULL],
		"q", kCFNumberSInt64Type, 8);
}

int main(void)
{
	@autoreleasepool
	{
		/* -1 to 12 are the values CoreFoundation shares instances of; 100 is outside them. */
		long long values[] = { -1, 0, 1, 2, 12, 13, 100 };

		for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++)
			checkValue(values[i]);

		if (failures)
			return 1;
		printf("PASS: numbers keep their integer type\n");
	}
	return 0;
}
