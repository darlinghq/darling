// Copyright (C) 2026 Lubos Dolezel
//
// NSURLIsPackageKey for directories whose type the running program declares in its own Info.plist
// (UTExportedTypeDeclarations, UTImportedTypeDeclarations, CFBundleDocumentTypes with
// LSTypeIsPackage), and for the standard package extensions. LaunchServices answers the key; a
// program that was never registered has no registry entries, but its declarations apply to its
// own documents (Mojave: a running application's declared package types are honoured).
// Mac behaviour of the standard cases: symbolic links, regular files and .framework directories
// are not packages; trailing slashes do not matter.
//
// Built without ARC: clang -framework Foundation launchservices-main-bundle-package-types.m
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <unistd.h>

static int failures;
#define CHECK(cond, msg) do { if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, (msg)); failures++; } } while (0)

static NSDictionary *gInfo;
static IMP gOriginal;

static id fakeInfoDictionary(id self, SEL _cmd)
{
	if (self == [NSBundle mainBundle] && gInfo != nil)
		return gInfo;
	return ((id (*)(id, SEL)) gOriginal)(self, _cmd);
}

static BOOL isPackage(NSString *path)
{
	NSNumber *value = nil;
	if (![[NSURL fileURLWithPath: path] getResourceValue: &value forKey: NSURLIsPackageKey error: NULL])
		return NO;
	return [value boolValue];
}

int main(void)
{
	@autoreleasepool {
		Method method = class_getInstanceMethod([NSBundle class], @selector(infoDictionary));
		gOriginal = method_getImplementation(method);
		method_setImplementation(method, (IMP) fakeInfoDictionary);

		NSFileManager *fm = [NSFileManager defaultManager];
		NSString *root = [[NSTemporaryDirectory() stringByResolvingSymlinksInPath]
			stringByAppendingPathComponent: [NSString stringWithFormat: @"ls-pkg-%d", getpid()]];
		NSArray *dirs = @[ @"a.kext", @"b.exppkg", @"c.imppkg", @"d.childpkg", @"e.docpkg", @"f.tagpkg", @"g.notpkg",
			@"h.plaindir", @"i.dynpkg", @"j.Lib.framework" ];
		for (NSString *dir in dirs)
			[fm createDirectoryAtPath: [root stringByAppendingPathComponent: dir] withIntermediateDirectories: YES attributes: nil error: NULL];
		NSString *fileWithExtension = [root stringByAppendingPathComponent: @"l.exppkg"];
		[@"x" writeToFile: fileWithExtension atomically: NO encoding: NSUTF8StringEncoding error: NULL];
		NSString *link = [root stringByAppendingPathComponent: @"m.kext"];
		[fm createSymbolicLinkAtPath: link withDestinationPath: [root stringByAppendingPathComponent: @"a.kext"] error: NULL];

		#define P(name) [root stringByAppendingPathComponent: (name)]

		gInfo = [@{
			@"CFBundleDocumentTypes" : @[
				@{ @"CFBundleTypeExtensions" : @[ @"docpkg" ], @"LSTypeIsPackage" : @YES },
				@{ @"LSItemContentTypes" : @[ @"com.example.tagpkg" ], @"LSTypeIsPackage" : @YES },
				@{ @"CFBundleTypeExtensions" : @[ @"notpkg" ], @"LSTypeIsPackage" : @NO },
			],
			@"UTExportedTypeDeclarations" : @[
				@{ @"UTTypeIdentifier" : @"com.example.exppkg", @"UTTypeConformsTo" : @"com.apple.package",
				   @"UTTypeTagSpecification" : @{ @"public.filename-extension" : @"exppkg" } },
				@{ @"UTTypeIdentifier" : @"com.example.tagpkg", @"UTTypeConformsTo" : @[ @"public.directory" ],
				   @"UTTypeTagSpecification" : @{ @"public.filename-extension" : @[ @"tagpkg" ] } },
				@{ @"UTTypeIdentifier" : @"com.example.basepkg", @"UTTypeConformsTo" : @[ @"com.apple.package" ] },
				@{ @"UTTypeIdentifier" : @"COM.EXAMPLE.ChildPkg", @"UTTypeConformsTo" : @[ @"com.example.basepkg" ],
				   @"UTTypeTagSpecification" : @{ @"public.filename-extension" : @[ @"childpkg" ] } },
			],
			@"UTImportedTypeDeclarations" : @[
				@{ @"UTTypeIdentifier" : @"com.example.imppkg", @"UTTypeConformsTo" : @[ @"com.apple.bundle" ],
				   @"UTTypeTagSpecification" : @{ @"public.filename-extension" : @[ @"imppkg" ] } },
			],
		} retain];

		CHECK(isPackage(P(@"a.kext")), "a standard package extension is a package");
		CHECK(isPackage(P(@"b.exppkg")), "an exported type conforming to com.apple.package");
		CHECK(isPackage(P(@"c.imppkg")), "an imported type conforming to com.apple.bundle");
		CHECK(isPackage(P(@"d.childpkg")), "a declared type conforming through another declared type, identifiers compared without case");
		CHECK(isPackage(P(@"e.docpkg")), "a document type with LSTypeIsPackage and an extension");
		CHECK(isPackage(P(@"f.tagpkg")), "a document type with LSTypeIsPackage and a content type with an extension");
		CHECK(!isPackage(P(@"g.notpkg")), "a document type with LSTypeIsPackage false");
		CHECK(!isPackage(P(@"h.plaindir")), "a plain directory");
		CHECK(!isPackage(P(@"j.Lib.framework")), "a .framework directory is not a package");
		CHECK(!isPackage(fileWithExtension), "a regular file with a package extension");
		CHECK(!isPackage(link), "a symbolic link to a package");
		CHECK(isPackage([P(@"b.exppkg") stringByAppendingString: @"//"]), "repeated trailing slashes");

		// Another Info.plist, with entries of the wrong types: the answers follow it, nothing crashes.
		[gInfo release];
		gInfo = [@{
			@"CFBundleDocumentTypes" : @"not an array",
			@"UTExportedTypeDeclarations" : @[ @"not a dictionary",
				@{ @"UTTypeIdentifier" : @"com.example.dynpkg", @"UTTypeConformsTo" : @"com.apple.package",
				   @"UTTypeTagSpecification" : @{ @"public.filename-extension" : @"dynpkg" } } ],
			@"UTImportedTypeDeclarations" : @123,
		} retain];
		CHECK(isPackage(P(@"i.dynpkg")), "the declarations are read again when the Info.plist changes");
		CHECK(!isPackage(P(@"e.docpkg")), "an extension of the previous Info.plist is no longer a package");
		CHECK(isPackage(P(@"a.kext")), "the standard extensions stay");

		[fm removeItemAtPath: root error: NULL];
		[gInfo release];
		gInfo = nil;
	}
	if (failures == 0) {
		printf("PASS\n");
		return 0;
	}
	return 1;
}
