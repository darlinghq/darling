// CFLAGS: -framework Carbon
//
// MuseScore looks keyboard layout functions up through the framework's bundle:
// CFBundleGetBundleWithIdentifier(CFSTR("com.apple.Carbon")), then CFBundleGetFunctionPointerForName.
// They are in HIToolbox, which Carbon re-exports.
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL %d: %s\n", __LINE__, #cond); } } while (0)

int main(void)
{
	CHECK(TISGetInputSourceProperty != NULL); // links the framework

	CFBundleRef bundle = CFBundleGetBundleWithIdentifier(CFSTR("com.apple.Carbon"));
	if (!bundle) {
		printf("FAIL: no bundle com.apple.Carbon\n");
		return 1;
	}
	CFStringRef name = CFBundleGetValueForInfoDictionaryKey(bundle, kCFBundleNameKey);
	CHECK(name && CFEqual(name, CFSTR("Carbon")));
	CHECK(CFBundleGetFunctionPointerForName(bundle, CFSTR("TISGetInputSourceProperty")) == (void *) TISGetInputSourceProperty);
	CHECK(CFBundleGetFunctionPointerForName(bundle, CFSTR("TISCopyCurrentKeyboardLayoutInputSource")) == (void *) TISCopyCurrentKeyboardLayoutInputSource);
	CHECK(CFBundleGetFunctionPointerForName(bundle, CFSTR("LMGetKbdType")) == (void *) LMGetKbdType);
	CHECK(CFBundleGetFunctionPointerForName(bundle, CFSTR("CarbonNoSuchFunction")) == NULL);

	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
