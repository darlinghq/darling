// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

int main(void)
{
	CFIndex count = 0;
	KeyboardLayoutRef current = NULL, layout = NULL;
	const void* value = NULL;

	CHECK(KLGetKeyboardLayoutCount(&count) == noErr && count >= 0);
	CHECK(KLGetKeyboardLayoutCount(NULL) != noErr);
	CHECK(KLGetKeyboardLayoutAtIndex(count, &layout) != noErr);
	CHECK(KLGetKeyboardLayoutWithName(CFSTR("unmatched-layout-name"), &layout) == kKLKeyboardLayoutNotFoundErr);
	if (count)
	{
		CHECK(KLGetKeyboardLayoutAtIndex(0, &layout) == noErr && layout);
		CHECK(KLGetCurrentKeyboardLayout(&current) == noErr && current);
		if (current)
		{
			CHECK(KLGetKeyboardLayoutProperty(current, kKLName, &value) == noErr && value);
			if (value)
				CHECK(KLGetKeyboardLayoutWithName(value, &layout) == noErr && layout);
			CHECK(KLGetKeyboardLayoutProperty(current, (KeyboardLayoutPropertyTag) 1234567, &value) != noErr);
			CHECK(KLSetCurrentKeyboardLayout(current) == noErr);
		}
	}
	CHECK(KLGetKeyboardLayoutWithIdentifier(0x7fffffff, &layout) == kKLKeyboardLayoutNotFoundErr);
	if (!failures)
		puts("PASS carbon_cb_keyboards");
	return failures != 0;
}
