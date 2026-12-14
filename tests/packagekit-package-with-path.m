// Copyright (C) 2026 Lubos Dolezel
//
// +[PKPackage packageWithPath:] exists, returns nil for a missing path and a package that remembers
// its path otherwise; unimplemented messages to the class and instances do not raise; the exported
// constants Xcode links against are defined.
//   clang -fno-objc-arc -framework Foundation -o /tmp/packagekit-package-with-path tests/packagekit-package-with-path.m
//   (run inside Darling; any arch)
// Exits non-zero on failure.
#import <Foundation/Foundation.h>
#include <dlfcn.h>

@interface NSObject (PackageKitProbe)
+ (id)packageWithPath:(NSString *)path;
- (NSString *)path;
- (id)unimplementedProbeMessage;
+ (id)unimplementedProbeClassMessage;
@end

static int fail;

static void expect(BOOL ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

int main(void)
{
	@autoreleasepool {
		void* h = dlopen("/System/Library/PrivateFrameworks/PackageKit.framework/PackageKit", RTLD_NOW);
		expect(h != NULL, "PackageKit loads");
		if (!h)
			return 1;

		Class pkg = NSClassFromString(@"PKPackage");
		expect(pkg != Nil, "PKPackage exists");
		expect([pkg respondsToSelector:@selector(packageWithPath:)], "PKPackage responds to +packageWithPath:");
		expect([pkg packageWithPath:@"/nonexistent/probe.pkg"] == nil, "missing path gives nil");
		expect([pkg packageWithPath:nil] == nil, "nil path gives nil");
		id p = [pkg packageWithPath:@"/"];
		expect(p != nil && [[p path] isEqualToString:@"/"], "existing path gives a package that keeps its path");
		BOOL raised = NO;
		@try {
			[p unimplementedProbeMessage];
			[pkg unimplementedProbeClassMessage];
		} @catch (NSException* e) {
			raised = YES;
		}
		expect(!raised, "unimplemented instance and class messages do not raise");

		const char* classes[] = {"PKBundleCodeSigning", "PKCoreShove", "PKTrie", "PKURLSession", "_PKURLSessionDelegate", "PKURLTransport"};
		for (unsigned i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
			Class c = NSClassFromString([NSString stringWithUTF8String:classes[i]]);
			expect(c != Nil && [[c new] isKindOfClass:[NSObject class]], classes[i]);
		}
		const NSInteger* maxVersion = dlsym(h, "kPackageInfoMaximumSupportedFormatVersion");
		expect(maxVersion != NULL && *maxVersion == 2, "kPackageInfoMaximumSupportedFormatVersion is the integer 2");
		NSString* const* mime = dlsym(h, "PKDistributionResourceMIMEType");
		expect(mime != NULL && [*mime isEqualToString:@"mime-type"], "PKDistributionResourceMIMEType is mime-type");
		const char* receiptNames[] = {"PKReceiptStandardReceiptsPath", "PKReceiptSystemContentReceiptsPath", "PKReceiptSystemDataContentReceiptsPath"};
		NSString* receiptValues[] = {@"private/var/db/receipts", @"System/Library/Receipts", @"Library/Apple/System/Library/Receipts"};
		for (unsigned i = 0; i < 3; i++) {
			NSString* const* v = dlsym(h, receiptNames[i]);
			expect(v != NULL && [*v isEqualToString:receiptValues[i]], receiptNames[i]);
		}
		expect(dlsym(h, "PKDistributionChoiceTitle") != NULL, "PKDistributionChoiceTitle exported");
		expect(dlsym(h, "PKInstallErrorDomain") != NULL, "PKInstallErrorDomain exported");
		expect(dlsym(h, "PKInstallRequestItemDate") != NULL, "PKInstallRequestItemDate exported");
		expect(dlsym(h, "PKInstallClientWillRetryFailedPackageExtractionNotification") != NULL,
			"PKInstallClientWillRetryFailedPackageExtractionNotification exported");
	}
	return fail;
}
