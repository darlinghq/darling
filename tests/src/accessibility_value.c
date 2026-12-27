// CFLAGS: -framework CoreFoundation -framework ApplicationServices
//
// Copyright (C) 2026 Darling developers
//
// AXValue wraps a CGPoint, CGSize, CGRect, CFRange or AXError in a Core Foundation object: values
// of the same type and contents are equal, and reading one as another type fails.
// Passes on macOS 26.7.3 (arm64).
// Prints OK, or one line per failure with a non-zero exit status.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL: line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static void checkDescription(AXValueRef value, const char *expected)
{
	char text[200] = "", start[40], *rest = text;
	CFStringRef description = CFCopyDescription(value);
	CFStringGetCString(description, text, sizeof text, kCFStringEncodingUTF8);
	CFRelease(description);
	snprintf(start, sizeof start, "<AXValue %p> ", value);
	if (strncmp(text, start, strlen(start)) == 0)
		rest += strlen(start);
	if (strcmp(rest, expected) != 0) {
		printf("FAIL: description %s\n", text);
		failures++;
	}
}

static void checkValue(AXValueType type, const void *data, const void *other, size_t size, const char *description)
{
	AXValueRef value = AXValueCreate(type, data), same = AXValueCreate(type, data), different = AXValueCreate(type, other);
	UInt8 out[64];

	CHECK(value != NULL && same != NULL && different != NULL);
	if (value == NULL || same == NULL || different == NULL)
		return;
	CHECK(CFGetTypeID(value) == AXValueGetTypeID());
	CHECK(AXValueGetType(value) == type);
	CHECK(CFEqual(value, same) && CFHash(value) == CFHash(same));
	CHECK(!CFEqual(value, different));

	for (AXValueType as = kAXValueTypeIllegal; as <= kAXValueTypeAXError + 1; as++) {
		memset(out, 0xaa, sizeof out);
		CHECK(AXValueGetValue(value, as, out) == (as == type));
		CHECK(as == type ? memcmp(out, data, size) == 0 : out[0] == 0xaa);
		CHECK(out[as == type ? size : 1] == 0xaa);
	}
	checkDescription(value, description);
	CFRelease(value);
	CFRelease(same);
	CFRelease(different);
}

int main(void)
{
	const CGPoint point = { 1.5, 2 }, otherPoint = { 1.5, 3 };
	const CGSize size = { 1.5, 2 }, otherSize = { 0, 2 };
	const CGRect rect = { { 1, 2 }, { 3, 4 } }, otherRect = { { 1, 2 }, { 3, 5 } };
	const CFRange range = { 5, 6 }, otherRange = { 5, 7 };
	const AXError error = kAXErrorNoValue, otherError = kAXErrorSuccess;

	setvbuf(stdout, NULL, _IONBF, 0);
	checkValue(kAXValueTypeCGPoint, &point, &otherPoint, sizeof point,
		"{value = x:1.500000 y:2.000000 type = kAXValueCGPointType}");
	checkValue(kAXValueTypeCGSize, &size, &otherSize, sizeof size,
		"{value = w:1.500000 h:2.000000 type = kAXValueCGSizeType}");
	checkValue(kAXValueTypeCGRect, &rect, &otherRect, sizeof rect,
		"{value = x:1.000000 y:2.000000 w:3.000000 h:4.000000 type = kAXValueCGRectType}");
	checkValue(kAXValueTypeCFRange, &range, &otherRange, sizeof range,
		"{value = location:5 length:6 type = kAXValueCFRangeType}");
	checkValue(kAXValueTypeAXError, &error, &otherError, sizeof error,
		"{value = error:-25212 type = kAXValueAXErrorType}");

	// The same bytes in another type are another value
	AXValueRef asPoint = AXValueCreate(kAXValueTypeCGPoint, &point), asSize = AXValueCreate(kAXValueTypeCGSize, &size);
	CHECK(asPoint != NULL && asSize != NULL && !CFEqual(asPoint, asSize));

	CFStringRef name = CFCopyTypeIDDescription(AXValueGetTypeID());
	CHECK(name != NULL && CFEqual(name, CFSTR("AXValue")));

	// No type, an unknown type, no data
	CHECK(AXValueCreate(kAXValueTypeIllegal, &rect) == NULL);
	CHECK(AXValueCreate(kAXValueTypeAXError + 1, &rect) == NULL);
	CHECK(AXValueCreate(kAXValueTypeCGPoint, NULL) == NULL);

	// No value, and an object that is not an AXValue
	CGPoint out = { 7, 8 };
	AXValueRef string = (AXValueRef)CFSTR("string");
	CHECK(AXValueGetType(NULL) == kAXValueTypeIllegal && AXValueGetType(string) == kAXValueTypeIllegal);
	CHECK(!AXValueGetValue(NULL, kAXValueTypeCGPoint, &out) && !AXValueGetValue(string, kAXValueTypeCGPoint, &out));
	CHECK(!AXValueGetValue(string, kAXValueTypeIllegal, &out));
	CHECK(out.x == 7 && out.y == 8);

	CHECK(kAXValueCGPointType == 1 && kAXValueCGSizeType == 2 && kAXValueCGRectType == 3);
	CHECK(kAXValueCFRangeType == 4 && kAXValueAXErrorType == 5 && kAXValueIllegalType == 0);

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
