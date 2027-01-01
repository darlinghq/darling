// CFLAGS: -framework Foundation -framework AppKit -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// Clean-room Darling regression test for 3 ContactsUI stub classes (macOS 26, arm64e).
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface NSObject (CNUIDarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end

static int g_failures = 0;
static const char k_suffix[] = "/ContactsUI.framework/Versions/A/ContactsUI";

static int has_fw_suffix(const char *path)
{
	if (!path)
		return 0;
	size_t len = strlen(path);
	size_t slen = sizeof(k_suffix) - 1;
	return len >= slen && strcmp(path + len - slen, k_suffix) == 0;
}

static void check_class(void *handle, const char *name, const char *expected_super, int is_vc)
{
	Class cls = NSClassFromString([NSString stringWithUTF8String:name]);
#if __OBJC2__
	char sym_name[128];
	snprintf(sym_name, sizeof(sym_name), "OBJC_CLASS_$_%s", name);
	dlerror();
	Class exported = (Class)dlsym(handle, sym_name);
	if (exported == Nil || cls == Nil || exported != cls) {
		fprintf(stderr, "FAIL: %s lookup failed (dlsym=%p, runtime=%p)\n",
			name, (void *)exported, (void *)cls);
		g_failures++;
		return;
	}
	snprintf(sym_name, sizeof(sym_name), "OBJC_METACLASS_$_%s", name);
	void *meta = dlsym(handle, sym_name);
	Dl_info meta_info = { 0 };
	if (meta == NULL || meta != (void *)object_getClass(cls) ||
	    !dladdr(meta, &meta_info) || !has_fw_suffix(meta_info.dli_fname)) {
		fprintf(stderr, "FAIL: %s metaclass mismatch or unexpected image (%p vs %p, %s)\n",
			name, meta, (void *)object_getClass(cls), meta_info.dli_fname ? meta_info.dli_fname : "(null)");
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
	if (!has_fw_suffix(img)) {
		fprintf(stderr, "FAIL: %s unexpected image: %s\n", name, img ? img : "(null)");
		g_failures++;
		return;
	}
	Class super_cls = class_getSuperclass(cls);
	const char *super_name = super_cls ? class_getName(super_cls) : "(nil)";
	if (strcmp(super_name, expected_super) != 0) {
		fprintf(stderr, "FAIL: %s superclass %s != %s\n", name, super_name, expected_super);
		g_failures++;
		return;
	}
	if ([cls conformsToProtocol:@protocol(NSSecureCoding)] ||
	    [cls conformsToProtocol:@protocol(NSCopying)]) {
		fprintf(stderr, "FAIL: %s unexpectedly conforms to NSSecureCoding/NSCopying\n", name);
		g_failures++;
	}
	if ([cls respondsToSelector:@selector(darlingStubClassProbe)]) {
		fprintf(stderr, "FAIL: %s class respondsToSelector unexpectedly YES\n", name);
		g_failures++;
	}
	id inst = is_vc
		? [(NSViewController *)[cls alloc] initWithNibName:nil bundle:nil]
		: [[cls alloc] init];
	if (inst == nil) {
		fprintf(stderr, "FAIL: %s init returned nil\n", name);
		g_failures++;
		return;
	}
	if ([inst respondsToSelector:@selector(darlingStubInstanceProbe)]) {
		fprintf(stderr, "FAIL: %s instance respondsToSelector unexpectedly YES\n", name);
		g_failures++;
	}
	// Darling stub-forwarding contract check.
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
	void *handle = dlopen("/System/Library/Frameworks/ContactsUI.framework/Versions/A/ContactsUI", RTLD_NOW);
	if (!handle) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen ContactsUI failed: %s\n", err ? err : "(null)");
		[pool release];
		return 1;
	}
	check_class(handle, "CNContactHeaderViewController", "NSViewController", 1);
	check_class(handle, "CNUIDatabaseFetcher", "NSObject", 0);
	check_class(handle, "CNUISymbolRepository", "NSObject", 0);
	[pool release];
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
