// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// Clean-room regression test for AuthKit AKUsernameFormatter and string constants.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface NSObject (AKDarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end

static int g_failures = 0;

static void check_const(void *handle, const char *name, const char *expected_utf8)
{
	void *sym = dlsym(handle, name);
	if (!sym) {
		fprintf(stderr, "FAIL: missing symbol %s\n", name);
		g_failures++;
		return;
	}
	Dl_info info = { 0 };
	if (!dladdr(sym, &info) || !info.dli_fname || strstr(info.dli_fname, "/AuthKit.framework/") == NULL) {
		fprintf(stderr, "FAIL: %s unexpected image: %s\n",
			name, (info.dli_fname ? info.dli_fname : "(null)"));
		g_failures++;
	}
	NSString *value = *(NSString *const *)sym;
	NSString *expected = [NSString stringWithUTF8String:expected_utf8];
	if (value == nil) {
		fprintf(stderr, "FAIL: %s is nil (expected \"%s\")\n", name, expected_utf8);
		g_failures++;
	} else if (![value isKindOfClass:[NSString class]]) {
		fprintf(stderr, "FAIL: %s is not an NSString (%s)\n", name, class_getName([value class]));
		g_failures++;
	} else if (![value isEqualToString:expected]) {
		// the value may be Apple's text, so only its length is printed
		fprintf(stderr, "FAIL: %s has length %lu (expected \"%s\")\n",
			name, (unsigned long)[value length], expected_utf8);
		g_failures++;
	}
}

static void check_class(void *handle, const char *name, const char *expected_super)
{
	Class cls = NSClassFromString([NSString stringWithUTF8String:name]);
#if __OBJC2__
	char sym_name[128];
	snprintf(sym_name, sizeof(sym_name), "OBJC_CLASS_$_%s", name);
	Class exported = (Class)dlsym(handle, sym_name);
	if (exported == Nil || cls == Nil || exported != cls) {
		fprintf(stderr, "FAIL: %s lookup failed (dlsym=%p, runtime=%p)\n",
			name, (void *)exported, (void *)cls);
		g_failures++;
		return;
	}
	snprintf(sym_name, sizeof(sym_name), "OBJC_METACLASS_$_%s", name);
	if (dlsym(handle, sym_name) == NULL) {
		fprintf(stderr, "FAIL: missing metaclass symbol %s\n", sym_name);
		g_failures++;
	}
#else
	(void)handle;
	if (cls == Nil) {
		fprintf(stderr, "FAIL: %s lookup failed (runtime=%p)\n", name, (void *)cls);
		g_failures++;
		return;
	}
#endif
	const char *img = class_getImageName(cls);
	if (img == NULL || strstr(img, "/AuthKit.framework/") == NULL) {
		fprintf(stderr, "FAIL: %s unexpected image: %s\n", name, img ? img : "(null)");
		g_failures++;
	}
	Class super_cls = class_getSuperclass(cls);
	const char *super_name = super_cls ? class_getName(super_cls) : "(nil)";
	if (strcmp(super_name, expected_super) != 0) {
		fprintf(stderr, "FAIL: %s superclass %s != %s\n", name, super_name, expected_super);
		g_failures++;
	}
	if (class_getInstanceSize(cls) != sizeof(id)) {
		fprintf(stderr, "FAIL: %s instance size %zu != %zu\n",
			name, class_getInstanceSize(cls), sizeof(id));
		g_failures++;
	}
	if ([cls conformsToProtocol:@protocol(NSSecureCoding)]) {
		fprintf(stderr, "FAIL: %s unexpectedly conforms to NSSecureCoding\n", name);
		g_failures++;
	}
	if ([cls conformsToProtocol:@protocol(NSCopying)]) {
		fprintf(stderr, "FAIL: %s unexpectedly conforms to NSCopying\n", name);
		g_failures++;
	}
	if ([cls respondsToSelector:@selector(darlingStubClassProbe)] ||
	    [cls respondsToSelector:@selector(darlingStubClassProbeWithArg:second:)]) {
		fprintf(stderr, "FAIL: %s class respondsToSelector unexpectedly YES\n", name);
		g_failures++;
	}
	id inst = [[cls alloc] init];
	if (inst == nil) {
		fprintf(stderr, "FAIL: [[%s alloc] init] returned nil\n", name);
		g_failures++;
		return;
	}
	if ([inst respondsToSelector:@selector(darlingStubInstanceProbe)] ||
	    [inst respondsToSelector:@selector(darlingStubInstanceProbeWithArg:second:)]) {
		fprintf(stderr, "FAIL: %s instance respondsToSelector unexpectedly YES\n", name);
		g_failures++;
	}
	@try {
		id c_ret = [cls performSelector:@selector(darlingStubClassProbe)];
		id c_arg_ret = [cls performSelector:@selector(darlingStubClassProbeWithArg:second:) withObject:@"a" withObject:@"b"];
		id i_ret = [inst performSelector:@selector(darlingStubInstanceProbe)];
		id i_arg_ret = [inst performSelector:@selector(darlingStubInstanceProbeWithArg:second:) withObject:@"a" withObject:@"b"];
		if (c_ret != nil || c_arg_ret != nil || i_ret != nil || i_arg_ret != nil) {
			fprintf(stderr, "FAIL: %s stub forwarding returned non-nil\n", name);
			g_failures++;
		}
	} @catch (NSException *ex) {
		const char *ename = [[ex name] UTF8String];
		fprintf(stderr, "FAIL: %s stub forwarding threw %s\n", name, ename ? ename : "(unknown)");
		g_failures++;
	}
	[inst release];
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	void *handle = dlopen("/System/Library/PrivateFrameworks/AuthKit.framework/Versions/A/AuthKit", RTLD_NOW);
	if (!handle) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen AuthKit failed: %s\n", err ? err : "(null)");
		[pool release];
		return 1;
	}
	check_class(handle, "AKUsernameFormatter", "NSObject");
	check_const(handle, "AKPrivateEmailErrorDomain", "AKPrivateEmailError");
	check_const(handle, "AKSecurityUpgradeContextGeneric", "com.apple.authkit.generic");
	check_const(handle, "AKAppleIDEmailsDidChangeNotification", "AKAppleIDEmailsDidChangeNotification");
	check_const(handle, "AKAuthenticationDSIDKey", "AKDSID");
	check_const(handle, "AKAuthenticationPasswordKey", "AKPassword");
	check_const(handle, "AKAuthenticationRememberPasswordKey", "AKRememberPassword");
	[pool release];
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
