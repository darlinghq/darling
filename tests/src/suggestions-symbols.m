// Clean-room regression test for Suggestions class/metaclass exports,
// superclass chains, and SGTMailQueryGenius* string constants.
// Build: clang -framework Foundation -framework AppKit -fno-objc-arc tests/src/suggestions-symbols.m
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void check_exported_class(void *handle, const char *cls_name, const char *super_name)
{
	/* The class symbols exist in the 64-bit ABI only. */
#ifdef __LP64__
	if (handle) {
		char sym[128];
		snprintf(sym, sizeof(sym), "OBJC_CLASS_$_%s", cls_name);
		CHECK(dlsym(handle, sym) != NULL);
		snprintf(sym, sizeof(sym), "OBJC_METACLASS_$_%s", cls_name);
		CHECK(dlsym(handle, sym) != NULL);
	}
#endif
	Class cls = objc_getClass(cls_name);
	CHECK(cls != Nil);
	if (cls == Nil)
		return;
	Class sup = class_getSuperclass(cls);
	CHECK(sup != Nil && strcmp(class_getName(sup), super_name) == 0);
}

static void check_string_key(void *handle, const char *sym_name, NSString *expected)
{
	void *sym = dlsym(handle, sym_name);
	CHECK(sym != NULL);
	if (!sym)
		return;
	NSString *value = *(NSString *const *)sym;
	CHECK(value != nil && [value isKindOfClass:[NSString class]]);
	if (value != nil && [value isKindOfClass:[NSString class]])
		CHECK([value isEqualToString:expected]);
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	void *handle = dlopen("/System/Library/PrivateFrameworks/Suggestions.framework/Versions/A/Suggestions", RTLD_NOW);
	if (!handle)
		fprintf(stderr, "dlopen failed: %s\n", dlerror());
	CHECK(handle != NULL);

	check_exported_class(handle, "SGTSuggester", "NSObject");
	check_exported_class(handle, "SGTSearchQuerySuggester", "SGTSuggester");
	check_exported_class(handle, "SGTCoreSpotlightBasedSuggester", "SGTSearchQuerySuggester");
	check_exported_class(handle, "SGTMailboxSuggester", "SGTSuggester");
	check_exported_class(handle, "SGTCategory", "NSObject");
	check_exported_class(handle, "SGTInput", "NSObject");
	check_exported_class(handle, "SGTQueryGenius", "NSObject");
	check_exported_class(handle, "SGTMailQueryGenius", "SGTQueryGenius");
	check_exported_class(handle, "SGTSearchField", "NSSearchField");

	const char *subclassed[] = { "SGTCategory", "SGTQueryGenius", "SGTSearchField" };
	for (size_t i = 0; i < sizeof(subclassed) / sizeof(subclassed[0]); i++) {
		Class base = objc_getClass(subclassed[i]);
		CHECK(base != Nil && object_getClass(base) != Nil);
		if (base != Nil) {
			NSString *sub_name = [NSString stringWithFormat:@"_TestSub_%s", subclassed[i]];
			Class sub = objc_allocateClassPair(base, [sub_name UTF8String], 0);
			CHECK(sub != Nil);
			if (sub != Nil)
				objc_registerClassPair(sub);
		}
	}

	if (handle) {
		check_string_key(handle, "SGTMailQueryGeniusAccountKey", @"account");
		check_string_key(handle, "SGTMailQueryGeniusDisplayNameKey", @"displayName");
		check_string_key(handle, "SGTMailQueryGeniusRepresentedObjectKey", @"representedObject");
	}

	[pool release];
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
