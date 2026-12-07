/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The keyboard and the pointer every machine has, as a program that enumerates HID devices sees them
 * (IOHIDManager): at least one device matched as Keyboard (Generic Desktop 6) and at least one as Mouse
 * (Generic Desktop 2, and as Pointer, 1) must exist, also when the host's input devices cannot be read
 * (iokitd then publishes a built-in keyboard and pointer), each with the elements a keyboard or a
 * mouse has: the keys and modifiers of the Keyboard/Keypad page as buttons, the buttons of the Button
 * page, and X, Y and the wheel as input values (relative on the built-in pointer); their values can be
 * read and the built-in device's are zero while nothing is pressed or moving. Applications that take the first device of a list found a NULL list before.
 *
 * Prints one SHAPE line per device and run of elements (usage pages and usages, element kinds), for
 * comparing the enumeration with a Mac. The built-in devices are told by the Built-In property; the
 * test also passes with real devices.
 * Link with -framework IOKit -framework CoreFoundation.
 */
#include <stdio.h>
#include <string.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDLib.h>

static int failures;

static void check(const char *what, int cond)
{
	printf("%s: %s\n", cond ? "PASS" : "FAIL", what);
	if (!cond)
		failures++;
}

static int number_property(IOHIDDeviceRef dev, CFStringRef key, int *out)
{
	CFTypeRef v = IOHIDDeviceGetProperty(dev, key);

	return v && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue(v, kCFNumberIntType, out);
}

static IOHIDManagerRef manager(int page, int usage)
{
	IOHIDManagerRef mgr = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
	CFMutableDictionaryRef d = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFNumberRef p = CFNumberCreate(NULL, kCFNumberIntType, &page);
	CFNumberRef u = CFNumberCreate(NULL, kCFNumberIntType, &usage);

	CFDictionarySetValue(d, CFSTR(kIOHIDDeviceUsagePageKey), p);
	CFDictionarySetValue(d, CFSTR(kIOHIDDeviceUsageKey), u);
	IOHIDManagerSetDeviceMatching(mgr, d);
	CFRelease(p);
	CFRelease(u);
	CFRelease(d);
	return mgr;
}

static IOHIDDeviceRef first_device(IOHIDManagerRef mgr, CFIndex *count)
{
	CFSetRef devs = IOHIDManagerCopyDevices(mgr);
	IOHIDDeviceRef dev = NULL;

	*count = devs ? CFSetGetCount(devs) : 0;
	if (devs && *count > 0)
	{
		const void *values[64];

		CFSetGetValues(devs, values);
		dev = (IOHIDDeviceRef) CFRetain(values[0]);
	}
	if (devs)
		CFRelease(devs);
	return dev;
}

static IOHIDElementRef find(CFArrayRef elements, uint32_t page, uint32_t usage)
{
	for (CFIndex i = 0; i < CFArrayGetCount(elements); i++)
	{
		IOHIDElementRef e = (IOHIDElementRef) CFArrayGetValueAtIndex(elements, i);

		if (IOHIDElementGetUsagePage(e) == page && IOHIDElementGetUsage(e) == usage)
			return e;
	}
	return NULL;
}

static const char *type_name(IOHIDElementType type)
{
	switch (type)
	{
		case kIOHIDElementTypeInput_Misc: return "input_misc";
		case kIOHIDElementTypeInput_Button: return "input_button";
		case kIOHIDElementTypeInput_Axis: return "input_axis";
		case kIOHIDElementTypeInput_ScanCodes: return "input_scancodes";
		case kIOHIDElementTypeOutput: return "output";
		case kIOHIDElementTypeFeature: return "feature";
		case kIOHIDElementTypeCollection: return "collection";
	}
	return "other";
}

/* The elements in cookie order, a run of consecutive usages of one kind on one line */
static void shape(const char *label, IOHIDDeviceRef dev, CFArrayRef elements)
{
	int page = 0, usage = 0, vendor = 0;
	CFTypeRef product = IOHIDDeviceGetProperty(dev, CFSTR(kIOHIDProductKey));
	CFTypeRef transport = IOHIDDeviceGetProperty(dev, CFSTR(kIOHIDTransportKey));
	char name[128] = "", trans[64] = "";
	CFArrayRef pairs = IOHIDDeviceGetProperty(dev, CFSTR(kIOHIDDeviceUsagePairsKey));

	number_property(dev, CFSTR(kIOHIDPrimaryUsagePageKey), &page);
	number_property(dev, CFSTR(kIOHIDPrimaryUsageKey), &usage);
	number_property(dev, CFSTR(kIOHIDVendorIDKey), &vendor);
	if (product && CFGetTypeID(product) == CFStringGetTypeID())
		CFStringGetCString(product, name, sizeof name, kCFStringEncodingUTF8);
	if (transport && CFGetTypeID(transport) == CFStringGetTypeID())
		CFStringGetCString(transport, trans, sizeof trans, kCFStringEncodingUTF8);
	printf("SHAPE %s: primary %d:%d, transport %s, pairs", label, page, usage, trans);
	for (CFIndex i = 0; pairs && i < CFArrayGetCount(pairs); i++)
	{
		CFDictionaryRef pair = CFArrayGetValueAtIndex(pairs, i);
		int p = 0, u = 0;

		CFNumberGetValue(CFDictionaryGetValue(pair, CFSTR(kIOHIDDeviceUsagePageKey)), kCFNumberIntType, &p);
		CFNumberGetValue(CFDictionaryGetValue(pair, CFSTR(kIOHIDDeviceUsageKey)), kCFNumberIntType, &u);
		printf(" %d:%d", p, u);
	}
	printf("\n");

	IOHIDElementType runType = 0;
	uint32_t runPage = 0, runFirst = 0, runLast = 0;
	int runRelative = 0, runLo = 0, runHi = 0, inRun = 0;

	for (CFIndex i = 0; i <= CFArrayGetCount(elements); i++)
	{
		IOHIDElementRef e = i < CFArrayGetCount(elements) ? (IOHIDElementRef) CFArrayGetValueAtIndex(elements, i) : NULL;
		int same = e && inRun && IOHIDElementGetType(e) == runType && IOHIDElementGetUsagePage(e) == runPage
			&& IOHIDElementGetUsage(e) == runLast + 1 && IOHIDElementIsRelative(e) == runRelative
			&& IOHIDElementGetType(e) != kIOHIDElementTypeCollection;

		if (same)
		{
			runLast++;
			continue;
		}
		if (inRun)
			printf("SHAPE   %s %s page %u usage 0x%x-0x%x%s logical %d..%d\n", label, type_name(runType), runPage,
				runFirst, runLast, runRelative ? " relative" : "", runLo, runHi);
		if (e)
		{
			runType = IOHIDElementGetType(e);
			runPage = IOHIDElementGetUsagePage(e);
			runFirst = runLast = IOHIDElementGetUsage(e);
			runRelative = IOHIDElementIsRelative(e);
			runLo = (int) IOHIDElementGetLogicalMin(e);
			runHi = (int) IOHIDElementGetLogicalMax(e);
			inRun = 1;
		}
	}
}

static void examine(const char *label, int page, int usage, int expect_button_usages, int mouse)
{
	CFIndex count = 0;
	IOHIDManagerRef mgr = manager(page, usage);
	IOHIDDeviceRef dev = first_device(mgr, &count);
	char what[160];

	snprintf(what, sizeof what, "%s: a device is matched as %d:%d", label, page, usage);
	check(what, dev != NULL);
	if (!dev)
		return;

	int p = 0, u = 0;
	check("  its primary usage is Generic Desktop keyboard or mouse",
		number_property(dev, CFSTR(kIOHIDPrimaryUsagePageKey), &p) && number_property(dev, CFSTR(kIOHIDPrimaryUsageKey), &u)
		&& p == 1 && u == (mouse ? 2 : 6));
	check("  IOHIDDeviceConformsTo", IOHIDDeviceConformsTo(dev, page, usage));
	check("  it opens", IOHIDDeviceOpen(dev, kIOHIDOptionsTypeNone) == kIOReturnSuccess);

	CFArrayRef elements = IOHIDDeviceCopyMatchingElements(dev, NULL, kIOHIDOptionsTypeNone);

	int builtin = IOHIDDeviceGetProperty(dev, CFSTR("Built-In")) == kCFBooleanTrue;

	check("  it has elements", elements && CFArrayGetCount(elements) > 0);
	if (!elements)
	{
		CFRelease(dev);
		return;
	}
	shape(label, dev, elements);

	if (!mouse)
	{
		int ok = 1;

		for (uint32_t usage_code = 0x04; usage_code <= 0x73; usage_code++)
		{
			IOHIDElementRef e = find(elements, kHIDPage_KeyboardOrKeypad, usage_code);

			if (!e || IOHIDElementGetType(e) != kIOHIDElementTypeInput_Button || IOHIDElementGetLogicalMin(e) != 0
				|| IOHIDElementGetLogicalMax(e) != 1)
				ok = 0;
		}
		check("  keys 0x04 .. 0x73 are button elements with the range 0..1", ok);
		ok = 1;
		for (uint32_t usage_code = 0xe0; usage_code <= 0xe7; usage_code++)
		{
			IOHIDElementRef e = find(elements, kHIDPage_KeyboardOrKeypad, usage_code);

			if (!e || IOHIDElementGetType(e) != kIOHIDElementTypeInput_Button)
				ok = 0;
		}
		check("  the modifiers 0xe0 .. 0xe7 are button elements", ok);
		check("  it has no mouse buttons", find(elements, kHIDPage_Button, 1) == NULL);
		check("  its collection is an application collection of the keyboard usage",
			find(elements, kHIDPage_GenericDesktop, kHIDUsage_GD_Keyboard) != NULL);
	}
	else
	{
		int ok = 1;

		for (uint32_t button = 1; button <= (uint32_t) expect_button_usages; button++)
		{
			IOHIDElementRef e = find(elements, kHIDPage_Button, button);

			if (!e || IOHIDElementGetType(e) != kIOHIDElementTypeInput_Button)
				ok = 0;
		}
		check("  the buttons are button elements of the Button page", ok);
		for (uint32_t axis = 0x30; axis <= 0x31; axis++)
		{
			IOHIDElementRef e = find(elements, kHIDPage_GenericDesktop, axis);

			/* a real device can be a tablet, with absolute positions */
			snprintf(what, sizeof what, "  Generic Desktop 0x%x is an input value%s", axis, builtin ? ", relative" : "");
			check(what, e && IOHIDElementGetType(e) == kIOHIDElementTypeInput_Misc && (!builtin || IOHIDElementIsRelative(e)));
		}
		IOHIDElementRef wheel = find(elements, kHIDPage_GenericDesktop, kHIDUsage_GD_Wheel);
		check("  the wheel is a relative input value", wheel && IOHIDElementIsRelative(wheel));
		check("  it has no keys", find(elements, kHIDPage_KeyboardOrKeypad, 4) == NULL);
	}

	/* Nothing is pressed or moving in a test that has no input: every value of the built-in device reads zero */
	int zero = 1, readable = 1;

	for (CFIndex i = 0; i < CFArrayGetCount(elements); i++)
	{
		IOHIDElementRef e = (IOHIDElementRef) CFArrayGetValueAtIndex(elements, i);
		IOHIDValueRef value = NULL;

		if (IOHIDElementGetType(e) == kIOHIDElementTypeCollection || IOHIDElementGetType(e) == kIOHIDElementTypeOutput)
			continue;
		if (IOHIDDeviceGetValue(dev, e, &value) != kIOReturnSuccess || !value)
			readable = 0;
		else if (IOHIDValueGetIntegerValue(value) != 0)
			zero = 0;
	}
	check("  IOHIDDeviceGetValue reads every input element", readable);
	check("  at rest every value is zero", zero || !builtin);
	printf("INFO %s: %ld devices, %s\n", label, (long) count, builtin ? "built-in" : "a host device");

	CFRelease(elements);
	IOHIDDeviceClose(dev, kIOHIDOptionsTypeNone);
	CFRelease(dev);
	CFRelease(mgr);
}

int main(void)
{
	examine("keyboard", kHIDPage_GenericDesktop, kHIDUsage_GD_Keyboard, 0, 0);
	examine("mouse", kHIDPage_GenericDesktop, kHIDUsage_GD_Mouse, 1, 1);
	examine("pointer", kHIDPage_GenericDesktop, kHIDUsage_GD_Pointer, 1, 1);

	printf(failures ? "FAILED: %d\n" : "ALL PASSED\n", failures);
	return failures != 0;
}
