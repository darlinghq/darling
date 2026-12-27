// Copyright (C) 2026 Lubos Dolezel
// CFLAGS: -framework OpenGL -framework CoreFoundation
//
// Applications look OpenGL functions up through the framework's bundle (RetroArch and GLFW do):
// CFBundleGetBundleWithIdentifier(CFSTR("com.apple.opengl")), then CFBundleGetFunctionPointerForName.
#include <CoreFoundation/CoreFoundation.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL %d: %s\n", __LINE__, #cond); } } while (0)

int main(void)
{
	CHECK(CGLGetCurrentContext() == NULL); // links the framework

	CFBundleRef bundle = CFBundleGetBundleWithIdentifier(CFSTR("com.apple.opengl"));
	if (!bundle) {
		printf("FAIL: no bundle com.apple.opengl\n");
		return 1;
	}
	CFStringRef name = CFBundleGetValueForInfoDictionaryKey(bundle, kCFBundleNameKey);
	CHECK(name && CFEqual(name, CFSTR("OpenGL")));
	CHECK(CFBundleGetFunctionPointerForName(bundle, CFSTR("glClear")) == (void *) glClear);
	CHECK(CFBundleGetFunctionPointerForName(bundle, CFSTR("CGLGetCurrentContext")) == (void *) CGLGetCurrentContext);
	CHECK(CFBundleGetFunctionPointerForName(bundle, CFSTR("glNoSuchFunction")) == NULL);

	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
