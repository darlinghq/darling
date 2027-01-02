// Copyright (C) 2026 Darling Developers
//
// CoreUI CUIRenderer property lifecycle:
//   - CUICreateRenderer returns a distinct CUIRenderer CFType object holding an isolated copy of the
//     properties dictionary (or an empty dict on NULL / non-dictionary input).
//   - CUIRendererCopyProperties returns an immutable copy, or NULL on NULL or non-renderer types
//     (including ordinary NSDictionary / CFString values).
//   - CUIRendererSetProperties replaces keys from a dictionary copy, clears keys on NULL properties,
//     and ignores non-renderer targets or non-dictionary properties without clearing existing keys
//     or throwing.
//
// Build: clang -fno-objc-arc -fblocks -framework Foundation -o /tmp/coreui_renderer tests/src/coreui_renderer.m
// Exits non-zero on failure.

#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <stdatomic.h>
#include <stdio.h>

typedef CFTypeRef (*CUICreateRendererFn)(CFDictionaryRef);
typedef CFDictionaryRef (*CUIRendererCopyPropertiesFn)(CFTypeRef);
typedef void (*CUIRendererSetPropertiesFn)(CFTypeRef, CFDictionaryRef);

static int fail;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

int main(void)
{
	@autoreleasepool {
		void *h = dlopen("/System/Library/PrivateFrameworks/CoreUI.framework/CoreUI", RTLD_NOW);
		expect(h != NULL, "CoreUI loads");
		if (!h)
			return 1;

		CUICreateRendererFn createRenderer = (CUICreateRendererFn)dlsym(h, "CUICreateRenderer");
		CUIRendererCopyPropertiesFn copyProps = (CUIRendererCopyPropertiesFn)dlsym(h, "CUIRendererCopyProperties");
		CUIRendererSetPropertiesFn setProps = (CUIRendererSetPropertiesFn)dlsym(h, "CUIRendererSetProperties");
		expect(createRenderer != NULL && copyProps != NULL && setProps != NULL, "renderer C functions exported");

		if (createRenderer == NULL || copyProps == NULL || setProps == NULL)
			return 1;

		NSMutableDictionary *mutInit = [NSMutableDictionary dictionaryWithObjectsAndKeys:
			@"SystemAppearance", @"CoreThemeAppearanceName",
			@"com.apple.systemappearance", @"CoreThemeBundleIdentifier",
			nil];
		NSDictionary *expectedInit = [NSDictionary dictionaryWithDictionary:mutInit];

		CFTypeRef r1 = createRenderer((CFDictionaryRef)mutInit);
		expect(r1 != NULL, "CUICreateRenderer(dict) returns non-NULL");
		expect(r1 != NULL && CFGetTypeID(r1) != CFDictionaryGetTypeID(),
			"CUIRenderer has distinct CFTypeID from CFDictionary");

		/* Mutating caller dictionary must not affect stored renderer properties. */
		[mutInit setObject:@"MutatedAfterCreate" forKey:@"ExtraKey"];

		CFDictionaryRef copied1 = copyProps(r1);
		expect(copied1 != NULL && [(NSDictionary *)copied1 isEqualToDictionary:expectedInit],
			"CUIRendererCopyProperties returns isolated copy matching initial properties");

		/* Invalid CF types and non-dictionary properties must be ignored without clearing existing keys. */
		NSDictionary *plainImm = [NSDictionary dictionaryWithObject:@"Aqua" forKey:@"CoreThemeAppearanceName"];
		expect(copyProps((CFTypeRef)plainImm) == NULL, "CUIRendererCopyProperties(NSDictionary) returns NULL");
		expect(copyProps(CFSTR("bad")) == NULL, "CUIRendererCopyProperties(CFString) returns NULL");
		setProps((CFTypeRef)plainImm, (CFDictionaryRef)expectedInit);
		setProps(CFSTR("bad"), (CFDictionaryRef)expectedInit);
		setProps(r1, (CFTypeRef)CFSTR("not-a-dict"));
		setProps(r1, (CFDictionaryRef)r1);
		CFDictionaryRef afterInvalid = copyProps(r1);
		expect(afterInvalid != NULL && [(NSDictionary *)afterInvalid isEqualToDictionary:expectedInit],
			"invalid CUIRendererSetProperties preserves existing properties");
		if (afterInvalid != NULL)
			CFRelease(afterInvalid);

		/* Custom-callback CFDictionary input still yields safe retained storage. */
		CFMutableDictionaryRef customCF = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, NULL, NULL);
		NSMutableString *heapKey = [[NSMutableString alloc] initWithString:@"CustomKey"];
		NSMutableString *heapVal = [[NSMutableString alloc] initWithString:@"CustomVal"];
		CFDictionarySetValue(customCF, heapKey, heapVal);
		CFTypeRef rCustom = createRenderer(customCF);
		CFRelease(customCF);
		[heapKey release];
		[heapVal release];
		CFDictionaryRef customCopy = copyProps(rCustom);
		expect(customCopy != NULL && [[(NSDictionary *)customCopy objectForKey:@"CustomKey"] isEqualToString:@"CustomVal"],
			"CUICreateRenderer copies entries into standard retaining dictionary");
		if (customCopy != NULL)
			CFRelease(customCopy);
		if (rCustom != NULL)
			CFRelease(rCustom);

		NSMutableDictionary *mutNew = [NSMutableDictionary dictionaryWithObject:@"Aqua" forKey:@"CoreThemeAppearanceName"];
		setProps(r1, (CFDictionaryRef)mutNew);
		[mutNew setObject:@"MutatedAfterSet" forKey:@"ExtraAfterSet"];
		CFDictionaryRef copied2 = copyProps(r1);
		NSDictionary *expectedNew = [NSDictionary dictionaryWithObject:@"Aqua" forKey:@"CoreThemeAppearanceName"];
		expect(copied2 != NULL && copied1 != copied2 && [(NSDictionary *)copied2 isEqualToDictionary:expectedNew],
			"CUIRendererSetProperties replaces keys cleanly and returns fresh copies");
		if (copied1 != NULL)
			CFRelease(copied1);
		if (copied2 != NULL)
			CFRelease(copied2);

		setProps(r1, NULL);
		CFDictionaryRef cleared = copyProps(r1);
		expect(cleared != NULL && [(NSDictionary *)cleared count] == 0,
			"CUIRendererSetProperties(r, NULL) clears keys");
		if (cleared != NULL)
			CFRelease(cleared);

		/* Multi-threaded renderer copy/set contention check. */
		dispatch_group_t grp = dispatch_group_create();
		dispatch_queue_t q = dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0);
		__block atomic_int raceFail = 0;
		for (int t = 0; t < 4; t++) {
			dispatch_group_async(grp, q, ^{
				@autoreleasepool {
					for (int i = 0; i < 200; i++) {
						NSDictionary *p = [NSDictionary dictionaryWithObject:@"v" forKey:@"k"];
						setProps(r1, (CFDictionaryRef)p);
						CFDictionaryRef c = copyProps(r1);
						if (c == NULL) {
							atomic_store(&raceFail, 1);
						} else {
							CFRelease(c);
						}
					}
				}
			});
		}
		dispatch_group_wait(grp, DISPATCH_TIME_FOREVER);
		dispatch_release(grp);
		expect(atomic_load(&raceFail) == 0, "concurrent CUIRendererCopyProperties/SetProperties succeeds");

		if (r1 != NULL)
			CFRelease(r1);

		CFTypeRef rNull = createRenderer(NULL);
		expect(rNull != NULL, "CUICreateRenderer(NULL) returns non-NULL");
		CFDictionaryRef emptyCopy = copyProps(rNull);
		expect(emptyCopy != NULL && [(NSDictionary *)emptyCopy count] == 0,
			"CUICreateRenderer(NULL) initializes empty properties");
		if (emptyCopy != NULL)
			CFRelease(emptyCopy);
		if (rNull != NULL)
			CFRelease(rNull);

		CFTypeRef rBad = createRenderer((CFDictionaryRef)CFSTR("not-a-dict"));
		expect(rBad != NULL, "CUICreateRenderer(non-dict) returns non-NULL");
		CFDictionaryRef badCopy = copyProps(rBad);
		expect(badCopy != NULL && [(NSDictionary *)badCopy count] == 0,
			"CUICreateRenderer(non-dict) initializes empty properties");
		if (badCopy != NULL)
			CFRelease(badCopy);
		if (rBad != NULL)
			CFRelease(rBad);

		expect(copyProps(NULL) == NULL, "CUIRendererCopyProperties(NULL) returns NULL");
		setProps(NULL, (CFDictionaryRef)expectedInit);
		expect(YES, "CUIRendererSetProperties(NULL, dict) is a safe no-op");
	}
	if (!fail)
		printf("PASS: coreui_renderer\n");
	return fail;
}
