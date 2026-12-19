// Copyright (C) 2026 Lubos Dolezel
//
// UTType (UniformTypeIdentifiers) agrees with the UTType C functions of
// LaunchServices: identifier and tag lookups, conformance (transitive and
// reflexive), dynamic types for unknown tags, supertypes, runtime-declared
// types and NSSecureCoding. When the process may write to /Applications, a
// bundle that exports a type is registered and its type is looked up once
// launchservicesd has picked the bundle up.
//
// Everything except the bundle part also holds on macOS 27.0.1, where the
// program passes unchanged; the bundle part is skipped there because
// /Applications is not writable.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// UniformTypeIdentifiers is loaded at run time and used through id, so the
// program links without the framework's import library.
static id UT(NSString *name)
{
	void *p = dlsym(RTLD_DEFAULT, [name UTF8String]);
	return p ? *(id *) p : nil;
}

static id (*sendId)(id, SEL, id) = (id (*)(id, SEL, id)) objc_msgSend;
static BOOL (*sendBool)(id, SEL, id) = (BOOL (*)(id, SEL, id)) objc_msgSend;
static id (*sendId2)(id, SEL, id, id) = (id (*)(id, SEL, id, id)) objc_msgSend;
static id (*sendTag)(id, SEL, id, id, id) = (id (*)(id, SEL, id, id, id)) objc_msgSend;

static id typeWithIdentifier(NSString *identifier) { return sendId(NSClassFromString(@"UTType"), @selector(typeWithIdentifier:), identifier); }
static id typeWithExtension(NSString *ext) { return sendId(NSClassFromString(@"UTType"), @selector(typeWithFilenameExtension:), ext); }
static id typeWithMIME(NSString *mime) { return sendId(NSClassFromString(@"UTType"), @selector(typeWithMIMEType:), mime); }

static void testBundleDeclaredType(void)
{
	NSFileManager *fm = [NSFileManager defaultManager];
	NSString *app = @"/Applications/UTTypeConformanceTest.app";
	NSString *contents = [app stringByAppendingPathComponent: @"Contents"];
	[fm removeItemAtPath: app error: nil];
	if (![fm createDirectoryAtPath: contents withIntermediateDirectories: YES attributes: nil error: nil]) {
		printf("SKIP: cannot create %s\n", [app UTF8String]);
		return;
	}
	NSDictionary *plist = @{
		@"CFBundleIdentifier": @"org.darlinghq.test.uttypeconformance",
		@"CFBundleName": @"UTTypeConformanceTest",
		@"CFBundlePackageType": @"APPL",
		@"UTExportedTypeDeclarations": @[ @{
			@"UTTypeIdentifier": @"org.darlinghq.test.uttypeconformance.doc",
			@"UTTypeDescription": @"UTType test document",
			@"UTTypeConformsTo": @[ @"public.plain-text" ],
			@"UTTypeTagSpecification": @{ @"public.filename-extension": @[ @"uttcdoc", @"uttcdocx" ] },
		} ],
	};
	CHECK([plist writeToFile: [contents stringByAppendingPathComponent: @"Info.plist"] atomically: YES]);

	id found = nil;
	for (int i = 0; i < 40 && !found; i++) {
		found = typeWithIdentifier(@"org.darlinghq.test.uttypeconformance.doc");
		if (!found)
			[NSThread sleepForTimeInterval: 0.5];
	}
	CHECK(found != nil);
	if (found) {
		CHECK([[found valueForKey: @"declared"] boolValue]);
		CHECK(sendBool(found, @selector(conformsToType:), UT(@"UTTypePlainText")));
		CHECK([[found valueForKey: @"preferredFilenameExtension"] isEqual: @"uttcdoc"]);
		CHECK([[found valueForKey: @"localizedDescription"] isEqual: @"UTType test document"]);
		CHECK(typeWithExtension(@"uttcdocx") != nil && [typeWithExtension(@"uttcdocx") isEqual: found]);
		CHECK(UTTypeConformsTo(CFSTR("org.darlinghq.test.uttypeconformance.doc"), CFSTR("public.item")));
	}
	[fm removeItemAtPath: app error: nil];
}

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/Library/Frameworks/UniformTypeIdentifiers.framework/UniformTypeIdentifiers", RTLD_NOW)) {
			printf("FAIL: dlopen: %s\n", dlerror());
			return 1;
		}
		id plainText = UT(@"UTTypePlainText"), text = UT(@"UTTypeText"), item = UT(@"UTTypeItem"), data = UT(@"UTTypeData");
		id image = UT(@"UTTypeImage"), jpeg = UT(@"UTTypeJPEG"), png = UT(@"UTTypePNG"), json = UT(@"UTTypeJSON");
		CHECK(plainText && text && item && data && image && jpeg && png && json);

		// Constants and identifier lookup
		CHECK([[plainText valueForKey: @"identifier"] isEqual: @"public.plain-text"]);
		CHECK([[plainText valueForKey: @"declared"] boolValue]);
		CHECK(![[plainText valueForKey: @"dynamic"] boolValue]);
		CHECK([[plainText valueForKey: @"publicType"] boolValue]);
		CHECK([typeWithIdentifier(@"public.plain-text") isEqual: plainText]);
		CHECK([typeWithIdentifier(@"PUBLIC.PLAIN-TEXT") isEqual: plainText]);
		CHECK(typeWithIdentifier(@"org.darlinghq.test.surely-undeclared") == nil);
		CHECK(typeWithIdentifier(@"") == nil);
		CHECK(typeWithIdentifier(@"has space") == nil);

		// Tag lookup
		CHECK([typeWithExtension(@"txt") isEqual: plainText]);
		CHECK([typeWithExtension(@"TXT") isEqual: plainText]);
		CHECK([typeWithExtension(@"json") isEqual: json]);
		CHECK([typeWithExtension(@"jpg") isEqual: jpeg]);
		CHECK([typeWithMIME(@"application/json") isEqual: json]);
		CHECK([typeWithMIME(@"image/png") isEqual: png]);
		CHECK([[plainText valueForKey: @"preferredFilenameExtension"] isEqual: @"txt"]);
		CHECK([[plainText valueForKey: @"preferredMIMEType"] isEqual: @"text/plain"]);
		CHECK([[[jpeg valueForKey: @"tags"] objectForKey: @"public.filename-extension"] containsObject: @"jpg"]);
		CHECK([[[jpeg valueForKey: @"tags"] objectForKey: @"public.mime-type"] containsObject: @"image/jpeg"]);
		id jpegViaImage = sendTag(NSClassFromString(@"UTType"), @selector(typeWithTag:tagClass:conformingToType:), @"jpg", @"public.filename-extension", image);
		CHECK([jpegViaImage isEqual: jpeg]);
		NSArray *all = sendTag(NSClassFromString(@"UTType"), @selector(typesWithTag:tagClass:conformingToType:), @"jpg", @"public.filename-extension", nil);
		CHECK([all count] >= 1 && [[all objectAtIndex: 0] isEqual: jpeg]);

		// Conformance, in both directions and through both APIs
		CHECK(sendBool(plainText, @selector(conformsToType:), plainText));
		CHECK(sendBool(plainText, @selector(conformsToType:), text));
		CHECK(sendBool(plainText, @selector(conformsToType:), data));
		CHECK(sendBool(plainText, @selector(conformsToType:), item));
		CHECK(!sendBool(text, @selector(conformsToType:), plainText));
		CHECK(!sendBool(plainText, @selector(conformsToType:), image));
		CHECK(sendBool(jpeg, @selector(conformsToType:), item));
		CHECK(sendBool(item, @selector(isSupertypeOfType:), jpeg));
		CHECK(sendBool(jpeg, @selector(isSubtypeOfType:), image));
		CHECK(!sendBool(jpeg, @selector(isSubtypeOfType:), jpeg));
		CHECK(UTTypeConformsTo(CFSTR("public.jpeg"), CFSTR("public.item")) == YES);
		CHECK(UTTypeConformsTo(CFSTR("public.jpeg"), CFSTR("public.jpeg")) == YES);
		CHECK(UTTypeConformsTo(CFSTR("PUBLIC.JPEG"), CFSTR("public.image")) == YES);
		CHECK(UTTypeConformsTo(CFSTR("public.image"), CFSTR("public.jpeg")) == NO);
		CHECK(UTTypeConformsTo(CFSTR("org.darlinghq.test.surely-undeclared"), CFSTR("org.darlinghq.test.surely-undeclared")) == YES);
		CHECK(UTTypeConformsTo(CFSTR("org.darlinghq.test.surely-undeclared"), CFSTR("public.item")) == NO);

		// Supertypes: transitive, without the type itself
		NSSet *supers = [png valueForKey: @"supertypes"];
		CHECK([supers containsObject: image]);
		CHECK([supers containsObject: item]);
		CHECK(![supers containsObject: png]);

		// Unknown tags give dynamic types
		id dyn = typeWithExtension(@"uttestnosuchext");
		CHECK(dyn != nil);
		CHECK([[dyn valueForKey: @"dynamic"] boolValue]);
		CHECK(![[dyn valueForKey: @"declared"] boolValue]);
		CHECK([dyn valueForKey: @"localizedDescription"] == nil);
		CHECK([[[dyn valueForKey: @"tags"] objectForKey: @"public.filename-extension"] containsObject: @"uttestnosuchext"]);
		CHECK(UTTypeIsDynamic((CFStringRef) [dyn valueForKey: @"identifier"]));
		CHECK(typeWithIdentifier([dyn valueForKey: @"identifier"]) != nil);
		id dynText = sendTag(NSClassFromString(@"UTType"), @selector(typeWithTag:tagClass:conformingToType:), @"uttestnosuchext", @"public.filename-extension", text);
		CHECK(dynText != nil && sendBool(dynText, @selector(conformsToType:), text));
		CHECK(!sendBool(dyn, @selector(conformsToType:), text));

		// The form of dynamic identifiers follows macOS: UTType's carries conformance to public.data,
		// LaunchServices' carries only the conformance that was asked for. Extension and MIME tags are
		// case-insensitive; OS type tags are not.
		id dynData = typeWithExtension(@"zzqq");
		CHECK([[dynData valueForKey: @"identifier"] isEqual: @"dyn.ah62d4rv4ge81y8xvse"]);
		CHECK(sendBool(dynData, @selector(conformsToType:), data));
		CHECK(sendBool(dynData, @selector(conformsToType:), item));
		CHECK([[typeWithExtension(@"ZZQQ") valueForKey: @"identifier"] isEqual: @"dyn.ah62d4rv4ge81y8xvse"]);
		CHECK([[typeWithMIME(@"text/x-zzqq") valueForKey: @"identifier"] isEqual: @"dyn.ah62d4rv4gq81k3p2su11upp4tm21c"]);
		CHECK([[typeWithIdentifier(@"dyn.ah62d4rv4ge81y8xvse") valueForKey: @"dynamic"] boolValue]);
		CHECK([[[typeWithIdentifier(@"dyn.ah62d4rv4ge81y8xvse") valueForKey: @"tags"] objectForKey: @"public.filename-extension"] containsObject: @"zzqq"]);
		struct { CFStringRef tagClass, tag, conforming; const char *expected; } forms[] = {
			{ kUTTagClassFilenameExtension, CFSTR("zzqq"), NULL, "dyn.age81y8xvse" },
			{ kUTTagClassFilenameExtension, CFSTR("ZzQq"), NULL, "dyn.age81y8xvse" },
			{ kUTTagClassFilenameExtension, CFSTR("zzqq"), CFSTR("public.data"), "dyn.ah62d4rv4ge81y8xvse" },
			{ kUTTagClassFilenameExtension, CFSTR("zzqq"), CFSTR("public.image"), "dyn.ah62d4uv4ge81y8xvse" },
			{ kUTTagClassFilenameExtension, CFSTR("zzqq"), CFSTR("public.content"), "dyn.ah62d4qmxhk2x48x4sf2u" },
			{ kUTTagClassFilenameExtension, CFSTR("zzqq"), CFSTR("public.png"), "dyn.ah62d46dzqm0gw23ssb1gssvvhz7hy6pv" },
			{ kUTTagClassFilenameExtension, CFSTR("zzqq"), CFSTR("com.Example.Undeclared"), "dyn.ah62d425try1gn8dbrz2g23mssz1gk3pdrvu1e3pehk2x48x4sf2u" },
			{ kUTTagClassFilenameExtension, CFSTR("a"), NULL, "dyn.age80c" },
			{ kUTTagClassFilenameExtension, CFSTR("zzzzzz"), NULL, "dyn.age81y8x4tm7hy" },
			{ kUTTagClassMIMEType, CFSTR("a/b"), NULL, "dyn.agq80cp5c" },
			{ kUTTagClassMIMEType, CFSTR("Text/X-ZZQQ"), NULL, "dyn.agq81k3p2su11upp4tm21c" },
			{ kUTTagClassOSType, CFSTR("zzqq"), NULL, "dyn.agk81y8xvse" },
			{ kUTTagClassOSType, CFSTR("ZZQQ"), NULL, "dyn.agk8zy0wvne" },
		};
		for (size_t i = 0; i < sizeof(forms) / sizeof(forms[0]); i++) {
			CFStringRef made = UTTypeCreatePreferredIdentifierForTag(forms[i].tagClass, forms[i].tag, forms[i].conforming);
			BOOL same = made != NULL && [(NSString *) made isEqual: [NSString stringWithUTF8String: forms[i].expected]];
			if (!same)
				printf("form %zu: got %s, expected %s\n", i, made ? [(NSString *) made UTF8String] : "(null)", forms[i].expected);
			CHECK(same);
			if (made)
				CFRelease(made);
		}
		// What a dynamic identifier says about itself, from LaunchServices.
		CFStringRef dynExt = UTTypeCopyPreferredTagWithClass(CFSTR("dyn.age81y8xvse"), kUTTagClassFilenameExtension);
		CHECK(dynExt != NULL && [(NSString *) dynExt isEqual: @"zzqq"]);
		if (dynExt)
			CFRelease(dynExt);
		CHECK(UTTypeIsDynamic(CFSTR("dyn.age81y8xvse")));
		CHECK(!UTTypeConformsTo(CFSTR("dyn.age81y8xvse"), CFSTR("public.data")));
		CHECK(UTTypeConformsTo(CFSTR("dyn.ah62d4rv4ge81y8xvse"), CFSTR("public.data")));
		CHECK(UTTypeConformsTo(CFSTR("dyn.ah62d4rv4ge81y8xvse"), CFSTR("public.item")));
		CHECK(UTTypeConformsTo(CFSTR("dyn.ah62d4qmxhk2x48x4sf2u"), CFSTR("public.content")));
		CHECK(UTTypeConformsTo(CFSTR("dyn.ah62d425try1gn8dbrz2g23mssz1gk3pdrvu1e3pehk2x48x4sf2u"), CFSTR("com.example.undeclared")));
		CHECK(UTTypeCopyDeclaration(CFSTR("dyn.age81y8xvse")) == NULL);

		// quirk_exported_undeclared_type: a runtime-declared type that no bundle declares reports itself as
		// declared, and conforms to nothing but itself even when a supertype is requested.
		id undeclared = sendId2(NSClassFromString(@"UTType"), @selector(exportedTypeWithIdentifier:conformingToType:), @"org.darlinghq.test.surely-undeclared", plainText);
		CHECK(undeclared != nil);
		CHECK([[undeclared valueForKey: @"declared"] boolValue]);
		CHECK(!sendBool(undeclared, @selector(conformsToType:), text));
		CHECK(!sendBool(undeclared, @selector(conformsToType:), item));
		CHECK(sendBool(undeclared, @selector(conformsToType:), undeclared));
		CHECK([[undeclared valueForKey: @"supertypes"] count] == 0);
		CHECK([undeclared valueForKey: @"localizedDescription"] == nil);

		// NSSecureCoding
		NSData *archived = [NSKeyedArchiver archivedDataWithRootObject: jpeg requiringSecureCoding: YES error: nil];
		id decoded = [NSKeyedUnarchiver unarchivedObjectOfClass: NSClassFromString(@"UTType") fromData: archived error: nil];
		CHECK([decoded isEqual: jpeg]);
		CHECK([[jpeg copy] isEqual: jpeg]);

		// quirk_device_model_code: +[UTType _typeWithDeviceModelCode:] resolves declared device types
		// for known model codes, falls back to the declared com.apple.device type for unknown or empty
		// codes (never nil and never dynamic), and raises NSInternalInconsistencyException for nil.
		Class utClass = NSClassFromString(@"UTType");
		SEL devModelSel = @selector(_typeWithDeviceModelCode:);
		id publicDevice = typeWithIdentifier(@"public.device");
		CHECK(publicDevice != nil);
		CHECK([utClass respondsToSelector: devModelSel]);
		if ([utClass respondsToSelector: devModelSel]) {
			id mac = sendId(utClass, devModelSel, @"Macintosh");
			id macByTag = sendTag(utClass, @selector(typeWithTag:tagClass:conformingToType:), @"Macintosh", @"com.apple.device-model-code", publicDevice);
			CHECK(macByTag != nil && [[macByTag valueForKey: @"declared"] boolValue]);
			CHECK(mac != nil);
			CHECK([[mac valueForKey: @"declared"] boolValue]);
			CHECK(![[mac valueForKey: @"dynamic"] boolValue]);
			CHECK(sendBool(mac, @selector(conformsToType:), publicDevice));
			CHECK([mac isEqual: macByTag]);
			CHECK(![[mac valueForKey: @"identifier"] isEqual: @"com.apple.device"]);

			id unknown = sendId(utClass, devModelSel, @"UnknownModel99,1");
			CHECK(unknown != nil);
			CHECK([[unknown valueForKey: @"identifier"] isEqual: @"com.apple.device"]);
			CHECK([[unknown valueForKey: @"declared"] boolValue]);
			CHECK(![[unknown valueForKey: @"dynamic"] boolValue]);
			CHECK(sendBool(unknown, @selector(conformsToType:), publicDevice));

			id unknownPublic = sendTag(utClass, @selector(typeWithTag:tagClass:conformingToType:), @"UnknownModel99,1", @"com.apple.device-model-code", publicDevice);
			CHECK(unknownPublic != nil);
			CHECK(![[unknownPublic valueForKey: @"declared"] boolValue]);
			CHECK([[unknownPublic valueForKey: @"dynamic"] boolValue]);
			CHECK(sendBool(unknownPublic, @selector(conformsToType:), publicDevice));

			id empty = sendId(utClass, devModelSel, @"");
			CHECK(empty != nil);
			CHECK([[empty valueForKey: @"identifier"] isEqual: @"com.apple.device"]);
			CHECK([[empty valueForKey: @"declared"] boolValue]);
			CHECK(![[empty valueForKey: @"dynamic"] boolValue]);
			CHECK(sendBool(empty, @selector(conformsToType:), publicDevice));
			CHECK(sendTag(utClass, @selector(typeWithTag:tagClass:conformingToType:), @"", @"com.apple.device-model-code", publicDevice) == nil);

			BOOL raised = NO;
			NSString *excName = nil;
			NSString *excReason = nil;
			@try {
				(void) sendId(utClass, devModelSel, nil);
			} @catch (NSException *e) {
				raised = YES;
				excName = [e name];
				excReason = [e reason];
			}
			CHECK(raised);
			CHECK([excName isEqual: NSInternalInconsistencyException]);
			CHECK([excReason isEqual: @"Invalid parameter not satisfying: modelCode != nil"]);
		}

		testBundleDeclaredType();
	}

	if (g_failures) {
		printf("FAILED: %d\n", g_failures);
		return 1;
	}
	printf("OK\n");
	return 0;
}
