// SPDX-License-Identifier: GPL-3.0-or-later
// Clean-room regression test for MonitorPanel MPDisplayMgr export,
// superclass, and +sharedMgr singleton contract.
// CFLAGS: -framework Foundation -fno-objc-arc
#import <Foundation/Foundation.h>
#import <objc/message.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	void *handle = dlopen("/System/Library/PrivateFrameworks/MonitorPanel.framework/Versions/A/MonitorPanel", RTLD_NOW);
	if (!handle)
		fprintf(stderr, "dlopen failed: %s\n", dlerror());
	CHECK(handle != NULL);

	Class cls = objc_getClass("MPDisplayMgr");
	CHECK(cls != Nil);

#ifdef __LP64__
	if (handle && cls != Nil) {
		void *cls_sym = dlsym(handle, "OBJC_CLASS_$_MPDisplayMgr");
		void *meta_sym = dlsym(handle, "OBJC_METACLASS_$_MPDisplayMgr");
		CHECK(cls_sym != NULL);
		CHECK(meta_sym != NULL);
		CHECK((Class)cls_sym == cls);
		CHECK((Class)meta_sym == object_getClass(cls));
	}
#endif

	if (cls != Nil) {
		const char *img = class_getImageName(cls);
		CHECK(img != NULL && strstr(img, "MonitorPanel.framework") != NULL);

		Class sup = class_getSuperclass(cls);
		CHECK(sup != Nil && strcmp(class_getName(sup), "NSObject") == 0);

		SEL sel = sel_registerName("sharedMgr");
		Method m = class_getClassMethod(cls, sel);
		CHECK(m != NULL);
		if (m != NULL) {
			const char *enc = method_getTypeEncoding(m);
#ifdef __LP64__
			CHECK(enc != NULL && strcmp(enc, "@16@0:8") == 0);
#else
			CHECK(enc != NULL && strcmp(enc, "@8@0:4") == 0);
#endif
			id (*sendShared)(id, SEL) = (id (*)(id, SEL))objc_msgSend;
			id a = sendShared(cls, sel);
			id b = sendShared(cls, sel);
			CHECK(a != nil);
			CHECK(a == b);
			CHECK([a isKindOfClass:cls]);

			Class sub = objc_allocateClassPair(cls, "_TestSub_MPDisplayMgr", 0);
			CHECK(sub != Nil);
			if (sub != Nil) {
				objc_registerClassPair(sub);
				id s = sendShared(sub, sel);
				CHECK(s == a);
			}
		}

		id inst = [[cls alloc] init];
		CHECK(inst != nil);
		[inst release];
	}

	[pool release];
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
