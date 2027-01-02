// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK test: the CFNumber functions take a CFBoolean as the number 0 or 1 of the type kCFNumberCharType. Observed on
// macOS 10.14.4 (x86_64, i386) and 26.7.3 (x86_64).
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL %d: %s\n", __LINE__, #condition); failures++; } } while (0)

int main(void) {
    for (int value = 0; value < 2; value++) {
        CFNumberRef boolean = (CFNumberRef) (value ? kCFBooleanTrue : kCFBooleanFalse);
        int number = -1;
        SInt32 number32 = -1;
        SInt64 number64 = -1;
        char character = -1;
        double real = -1;
        CHECK(CFNumberGetValue(boolean, kCFNumberIntType, &number) && number == value);
        CHECK(CFNumberGetValue(boolean, kCFNumberSInt32Type, &number32) && number32 == value);
        CHECK(CFNumberGetValue(boolean, kCFNumberSInt64Type, &number64) && number64 == value);
        CHECK(CFNumberGetValue(boolean, kCFNumberCharType, &character) && character == value);
        CHECK(CFNumberGetValue(boolean, kCFNumberDoubleType, &real) && real == value);
        CHECK(CFNumberGetType(boolean) == kCFNumberCharType);
        CHECK(CFNumberGetByteSize(boolean) == 1);
        CHECK(!CFNumberIsFloatType(boolean));
        // it stays a CFBoolean
        CHECK(CFGetTypeID(boolean) == CFBooleanGetTypeID());
        CHECK(CFBooleanGetValue((CFBooleanRef) boolean) == value);
    }
    printf(failures ? "FAIL\n" : "PASS\n");
    return failures != 0;
}
