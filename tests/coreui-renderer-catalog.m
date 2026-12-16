// Copyright (C) 2026 Darling Developers
//
// CoreUI CUIRenderer property functions and CUICatalog initializers work as
// observed from SwiftUICore and bundle resource loading:
//   - CUICreateRenderer returns a distinct CUIRenderer CFType object holding an isolated copy of the
//     properties dictionary (or empty dict on NULL / non-dictionary input).
//   - CUIRendererCopyProperties returns an immutable copy, or NULL on NULL or non-renderer types
//     (including ordinary NSDictionary / CFString values).
//   - CUIRendererSetProperties replaces keys from a dictionary copy, clears keys on NULL properties,
//     and ignores non-renderer targets or non-dictionary properties without throwing.
//   - CUICatalog validates file URLs (rejecting non-file URLs even when their path exists locally),
//     handles error == NULL safely, resolves bundle .car resources (including ".car" suffix and
//     nil bundle -> mainBundle), caches defaultUICatalogForBundle: per class + standardized path and
//     systemUICatalog as a singleton, returns an NSArray from appearanceNames, and forwards unknown
//     selectors without raising.
//
//   clang -fno-objc-arc -fblocks -framework Foundation -o /tmp/coreui-renderer-catalog tests/coreui-renderer-catalog.m
// Exits non-zero on failure.

#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>

@interface NSObject (CoreUIProbe)
- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error;
- (instancetype)initWithName:(NSString *)name fromBundle:(NSBundle *)bundle error:(NSError **)error;
+ (instancetype)defaultUICatalogForBundle:(NSBundle *)bundle;
+ (instancetype)systemUICatalog;
- (NSArray *)appearanceNames;
- (id)unimplementedCoreUIInstanceMessage;
+ (id)unimplementedCoreUIClassMessage;
@end

typedef CFTypeRef (*CUICreateRendererFn)(CFDictionaryRef);
typedef CFDictionaryRef (*CUIRendererCopyPropertiesFn)(CFTypeRef);
typedef void (*CUIRendererSetPropertiesFn)(CFTypeRef, CFDictionaryRef);

static int fail;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

static NSString *createTempDir(NSString *prefix)
{
	NSString *path = [NSTemporaryDirectory()
		stringByAppendingPathComponent:[NSString stringWithFormat:@"%@-%@",
			prefix, [[NSUUID UUID] UUIDString]]];
	[[NSFileManager defaultManager] createDirectoryAtPath:path
				  withIntermediateDirectories:YES
						   attributes:nil
							error:NULL];
	return path;
}

static NSBundle *createBundleDir(NSString *root, NSString *name, BOOL withAssetsCar)
{
	NSString *bundlePath = [root stringByAppendingPathComponent:name];
	NSString *contentsPath = [bundlePath stringByAppendingPathComponent:@"Contents"];
	NSString *resPath = [contentsPath stringByAppendingPathComponent:@"Resources"];
	[[NSFileManager defaultManager] createDirectoryAtPath:resPath
				  withIntermediateDirectories:YES
						   attributes:nil
							error:NULL];
	NSDictionary *info = [NSDictionary dictionaryWithObjectsAndKeys:
		[NSString stringWithFormat:@"org.darlinghq.test.%@", name], @"CFBundleIdentifier",
		name, @"CFBundleName",
		@"6.0", @"CFBundleInfoDictionaryVersion",
		nil];
	[info writeToFile:[contentsPath stringByAppendingPathComponent:@"Info.plist"] atomically:YES];
	if (withAssetsCar) {
		[[NSData data] writeToFile:[resPath stringByAppendingPathComponent:@"Assets.car"] atomically:YES];
	}
	return [NSBundle bundleWithPath:bundlePath];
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

		if (createRenderer != NULL && copyProps != NULL && setProps != NULL) {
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

			/* Passing invalid CF types or non-renderer dictionaries must not crash or masquerade. */
			NSDictionary *plainImm = [NSDictionary dictionaryWithObject:@"Aqua" forKey:@"CoreThemeAppearanceName"];
			CFMutableDictionaryRef customCF = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, NULL, NULL);
			expect(copyProps((CFTypeRef)plainImm) == NULL, "CUIRendererCopyProperties(NSDictionary) returns NULL");
			expect(copyProps(CFSTR("bad")) == NULL, "CUIRendererCopyProperties(CFString) returns NULL");
			setProps((CFTypeRef)plainImm, (CFDictionaryRef)expectedInit);
			setProps(CFSTR("bad"), (CFDictionaryRef)expectedInit);
			setProps(r1, (CFTypeRef)CFSTR("not-a-dict"));
			setProps(r1, r1);
			expect(YES, "invalid renderer/property arguments ignored safely without exception");

			/* Custom-callback CFDictionary input still yields safe retained storage. */
			const void *rawKey = [@"CustomKey" retain];
			const void *rawVal = [@"CustomVal" retain];
			CFDictionarySetValue(customCF, rawKey, rawVal);
			CFTypeRef rCustom = createRenderer(customCF);
			CFRelease(customCF);
			[rawKey release];
			[rawVal release];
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
			__block BOOL raceFail = NO;
			for (int t = 0; t < 4; t++) {
				dispatch_group_async(grp, q, ^{
					for (int i = 0; i < 200; i++) {
						NSDictionary *p = [NSDictionary dictionaryWithObject:@"v" forKey:@"k"];
						setProps(r1, (CFDictionaryRef)p);
						CFDictionaryRef c = copyProps(r1);
						if (c == NULL) {
							raceFail = YES;
						} else {
							CFRelease(c);
						}
					}
				});
			}
			dispatch_group_wait(grp, DISPATCH_TIME_FOREVER);
			dispatch_release(grp);
			expect(!raceFail, "concurrent CUIRendererCopyProperties/SetProperties succeeds");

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

			expect(copyProps(NULL) == NULL, "CUIRendererCopyProperties(NULL) returns NULL");
			setProps(NULL, (CFDictionaryRef)expectedInit);
			expect(YES, "CUIRendererSetProperties(NULL, dict) is a safe no-op");
		}

		Class catCls = NSClassFromString(@"CUICatalog");
		expect(catCls != Nil, "CUICatalog exists");

		NSString *tmpRoot = createTempDir(@"coreui-test");
		NSString *tempCarPath = [tmpRoot stringByAppendingPathComponent:@"Sample.car"];
		[[NSData data] writeToFile:tempCarPath atomically:YES];
		NSURL *tempCarURL = [NSURL fileURLWithPath:tempCarPath];

		NSError *err = nil;
		id catFromURL = [[catCls alloc] initWithURL:tempCarURL error:&err];
		expect(catFromURL != nil && err == nil, "initWithURL succeeds for existing file URL");
		[catFromURL release];

		err = nil;
		NSURL *missingURL = [NSURL fileURLWithPath:[tmpRoot stringByAppendingPathComponent:@"Missing.car"]];
		id catMissing = [[catCls alloc] initWithURL:missingURL error:&err];
		expect(catMissing == nil && err != nil, "initWithURL returns nil + NSError for nonexistent URL");
		expect([[catCls alloc] initWithURL:missingURL error:NULL] == nil,
			"initWithURL with error:NULL succeeds returning nil safely");

		err = nil;
		NSURL *nonFileExistingPathURL = [NSURL URLWithString:[NSString stringWithFormat:@"https://example.com%@", tempCarPath]];
		id catNonFile = [[catCls alloc] initWithURL:nonFileExistingPathURL error:&err];
		expect(catNonFile == nil && err != nil,
			"initWithURL rejects non-file URL even when path matches an existing local file");

		err = nil;
		id catDir = [[catCls alloc] initWithURL:[NSURL fileURLWithPath:tmpRoot] error:&err];
		expect(catDir == nil && err != nil, "initWithURL returns nil + NSError for directory URL");

		err = nil;
		id catNilURL = [[catCls alloc] initWithURL:nil error:&err];
		expect(catNilURL == nil && err != nil, "initWithURL returns nil + NSError for nil URL");

		NSBundle *sysAppBundle = [NSBundle bundleWithPath:@"/System/Library/CoreServices/SystemAppearance.bundle"];
		expect(sysAppBundle != nil, "SystemAppearance.bundle exists");

		err = nil;
		id catNamed = [[catCls alloc] initWithName:@"SystemAppearance" fromBundle:sysAppBundle error:&err];
		expect(catNamed != nil && err == nil, "initWithName SystemAppearance from SystemAppearance.bundle succeeds");
		NSArray *appNames = [catNamed appearanceNames];
		expect(appNames != nil && [appNames isKindOfClass:[NSArray class]], "appearanceNames returns NSArray");
		[catNamed release];

		err = nil;
		id catNamedExt = [[catCls alloc] initWithName:@"SystemAppearance.car" fromBundle:sysAppBundle error:&err];
		expect(catNamedExt != nil && err == nil, "initWithName SystemAppearance.car succeeds");
		[catNamedExt release];

		err = nil;
		id catBadName = [[catCls alloc] initWithName:@"NoSuchCatalog" fromBundle:sysAppBundle error:&err];
		expect(catBadName == nil && err != nil, "initWithName missing name returns nil + NSError");

		err = nil;
		id catEmptyName = [[catCls alloc] initWithName:@"" fromBundle:sysAppBundle error:&err];
		expect(catEmptyName == nil && err != nil, "initWithName empty name returns nil + NSError");

		err = nil;
		id catNilName = [[catCls alloc] initWithName:nil fromBundle:sysAppBundle error:&err];
		expect(catNilName == nil && err != nil, "initWithName nil name returns nil + NSError");
		expect([[catCls alloc] initWithName:nil fromBundle:nil error:NULL] == nil,
			"initWithName nil name + nil bundle + error:NULL returns nil safely");

		NSBundle *withAssets = createBundleDir(tmpRoot, @"WithAssets.bundle", YES);
		NSBundle *withAssetsUnstd = [NSBundle bundleWithPath:[tmpRoot stringByAppendingPathComponent:@"./WithAssets.bundle"]];
		NSBundle *withoutAssets = createBundleDir(tmpRoot, @"WithoutAssets.bundle", NO);

		id d1 = [catCls defaultUICatalogForBundle:withAssets];
		id d2 = [catCls defaultUICatalogForBundle:withAssetsUnstd];
		expect(d1 != nil && d1 == d2, "defaultUICatalogForBundle caches instance across unstandardized bundle paths");
		expect([catCls defaultUICatalogForBundle:withoutAssets] == nil,
			"defaultUICatalogForBundle returns nil without Assets.car");
		expect([catCls defaultUICatalogForBundle:nil] == nil,
			"defaultUICatalogForBundle(nil) safely resolves mainBundle without Assets.car");

		id s1 = [catCls systemUICatalog];
		id s2 = [catCls systemUICatalog];
		expect(s1 != nil && s1 == s2, "systemUICatalog returns cached non-nil singleton");

		BOOL raised = NO;
		id fwdRes = nil;
		@try {
			fwdRes = [s1 unimplementedCoreUIInstanceMessage];
			[catCls unimplementedCoreUIClassMessage];
		} @catch (NSException *e) {
			raised = YES;
		}
		expect(!raised && fwdRes == nil, "unimplemented CUICatalog messages forward without raising");

		[[NSFileManager defaultManager] removeItemAtPath:tmpRoot error:NULL];
	}
	return fail;
}
