// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// Clean-room Darling regression test for CoreSpotlight _CSSuggestionToken and 7 constants (macOS 26, arm64e).
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface NSObject (CSDarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end

static int g_failures = 0;
static const char k_suffix[] = "/CoreSpotlight.framework/Versions/A/CoreSpotlight";

static int has_fw_suffix(const char *path)
{
	if (!path)
		return 0;
	size_t len = strlen(path);
	size_t slen = sizeof(k_suffix) - 1;
	return len >= slen && strcmp(path + len - slen, k_suffix) == 0;
}

static void check_const(void *handle, const char *name, const char *expected_utf8)
{
	dlerror();
	void *sym = dlsym(handle, name);
	if (!sym) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: missing symbol %s (%s)\n", name, err ? err : "not found");
		g_failures++;
		return;
	}
	Dl_info info = { 0 };
	if (!dladdr(sym, &info) || !has_fw_suffix(info.dli_fname)) {
		fprintf(stderr, "FAIL: %s unexpected image: %s\n",
			name, info.dli_fname ? info.dli_fname : "(null)");
		g_failures++;
		return;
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
		const char *actual = [value UTF8String];
		fprintf(stderr, "FAIL: %s = \"%s\" (expected \"%s\")\n",
			name, actual ? actual : "(non-utf8)", expected_utf8);
		g_failures++;
	}
}

static void check_token_class(void *handle)
{
	const char *name = "_CSSuggestionToken";
	Class cls = NSClassFromString(@"_CSSuggestionToken");
#if __OBJC2__
	dlerror();
	Class exported = (Class)dlsym(handle, "OBJC_CLASS_$__CSSuggestionToken");
	if (exported == Nil || cls == Nil || exported != cls) {
		fprintf(stderr, "FAIL: %s lookup failed (dlsym=%p, runtime=%p)\n",
			name, (void *)exported, (void *)cls);
		g_failures++;
		return;
	}
	void *meta = dlsym(handle, "OBJC_METACLASS_$__CSSuggestionToken");
	Dl_info meta_info = { 0 };
	if (meta == NULL || meta != (void *)object_getClass(cls) ||
	    !dladdr(meta, &meta_info) || !has_fw_suffix(meta_info.dli_fname)) {
		fprintf(stderr, "FAIL: OBJC_METACLASS_$__CSSuggestionToken mismatch or unexpected image (%p vs %p, %s)\n",
			meta, (void *)object_getClass(cls), meta_info.dli_fname ? meta_info.dli_fname : "(null)");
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
	if (strcmp(super_name, "NSObject") != 0) {
		fprintf(stderr, "FAIL: %s superclass %s != NSObject\n", name, super_name);
		g_failures++;
	}
	if (![cls conformsToProtocol:@protocol(NSSecureCoding)] ||
	    ![cls conformsToProtocol:@protocol(NSCopying)]) {
		fprintf(stderr, "FAIL: %s missing NSSecureCoding/NSCopying conformance\n", name);
		g_failures++;
	}
	if (![cls respondsToSelector:@selector(supportsSecureCoding)] || ![cls supportsSecureCoding]) {
		fprintf(stderr, "FAIL: %s supportsSecureCoding did not return YES\n", name);
		g_failures++;
	}
	if (![cls instancesRespondToSelector:@selector(encodeWithCoder:)] ||
	    ![cls instancesRespondToSelector:@selector(initWithCoder:)]) {
		fprintf(stderr, "FAIL: %s missing NSCoding methods\n", name);
		g_failures++;
	} else {
		id decoded = [[cls alloc] initWithCoder:nil];
		if (decoded != nil) {
			fprintf(stderr, "FAIL: %s initWithCoder:nil returned non-nil\n", name);
			[decoded release];
			g_failures++;
		}
	}
	id inst = [[cls alloc] init];
	if (inst == nil) {
		fprintf(stderr, "FAIL: [[%s alloc] init] returned nil\n", name);
		g_failures++;
		return;
	}
	id copied = [inst copy];
	if (copied == nil) {
		fprintf(stderr, "FAIL: [%s copy] returned nil\n", name);
		g_failures++;
	} else {
		[copied release];
	}
	if ([cls respondsToSelector:@selector(darlingStubClassProbe)] ||
	    [inst respondsToSelector:@selector(darlingStubInstanceProbe)]) {
		fprintf(stderr, "FAIL: %s respondsToSelector unexpectedly YES\n", name);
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
	void *handle = dlopen("/System/Library/Frameworks/CoreSpotlight.framework/Versions/A/CoreSpotlight", RTLD_NOW);
	if (!handle) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen CoreSpotlight failed: %s\n", err ? err : "(null)");
		[pool release];
		return 1;
	}
	check_token_class(handle);
	static const struct {
		const char *name;
		const char *value;
	} k_consts[] = {
		{ "CSItemSummaryTypeAttachment", "attachment" },
		{ "CSItemSummaryTypeContact", "contact" },
		{ "CSItemSummaryTypeDate", "date" },
		{ "CSItemSummaryTypeText", "text" },
		{ "MDItemContentType", "kMDItemContentType" },
		{ "MDItemKind", "kMDItemKind" },
		{ "MDItemUniqueIdentifier", "_kMDItemExternalID" },
	};
	for (size_t i = 0; i < sizeof(k_consts) / sizeof(k_consts[0]); i++)
		check_const(handle, k_consts[i].name, k_consts[i].value);
	[pool release];
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
