// CFLAGS: -framework Carbon
//
// GLFW looks the keyboard layout API up through the bundle com.apple.HIToolbox, and glfwInit() fails without it.
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL %d: %s\n", __LINE__, #cond); } } while (0)

int main(void)
{
	CHECK(TISGetInputSourceProperty != NULL); // links the framework

	CFBundleRef bundle = CFBundleGetBundleWithIdentifier(CFSTR("com.apple.HIToolbox"));
	if (!bundle) {
		printf("FAIL: no bundle com.apple.HIToolbox\n");
		return 1;
	}
	CFStringRef name = CFBundleGetValueForInfoDictionaryKey(bundle, kCFBundleNameKey);
	CHECK(name && CFEqual(name, CFSTR("HIToolbox")));
	CHECK(CFBundleGetFunctionPointerForName(bundle, CFSTR("TISGetInputSourceProperty")) == (void *) TISGetInputSourceProperty);
	CHECK(CFBundleGetFunctionPointerForName(bundle, CFSTR("TISCopyCurrentKeyboardLayoutInputSource")) == (void *) TISCopyCurrentKeyboardLayoutInputSource);
	CHECK(CFBundleGetFunctionPointerForName(bundle, CFSTR("LMGetKbdType")) == (void *) LMGetKbdType);
	CHECK(CFBundleGetDataPointerForName(bundle, CFSTR("kTISPropertyUnicodeKeyLayoutData")) == (void *) &kTISPropertyUnicodeKeyLayoutData);
	CHECK(CFBundleGetFunctionPointerForName(bundle, CFSTR("HIToolboxNoSuchFunction")) == NULL);

	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
