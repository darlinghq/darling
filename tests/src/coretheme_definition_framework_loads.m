// CFLAGS: -framework Foundation
// Copyright (C) 2026 Lubos Dolezel
//
// CoreThemeDefinition is a private framework that Xcode's asset catalog code (IBFoundation) links against; a missing
// framework or one of the symbols it imports makes loading Xcode's plug-ins fail in dyld. This test checks that the
// framework can be loaded, that it binds its Foundation dependency (loading must not fail on Foundation's constants),
// and that it provides the error domain constant and the classes that IBFoundation imports.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		void *handle = dlopen("/System/Library/PrivateFrameworks/CoreThemeDefinition.framework/CoreThemeDefinition", RTLD_NOW);
		if (handle == NULL) {
			printf("FAIL: dlopen: %s\n", dlerror());
			return 1;
		}

		NSString *const *domain = dlsym(handle, "CoreThemeDefinitionErrorDomain");
		if (domain == NULL || *domain == nil) {
			printf("FAIL: CoreThemeDefinitionErrorDomain is missing\n");
			failures++;
		} else if (![*domain isEqualToString:@"CoreThemeDefinitionErrorDomain"]) {
			printf("FAIL: CoreThemeDefinitionErrorDomain is '%s'\n", [*domain UTF8String]);
			failures++;
		}

		for (NSString *name in @[ @"CoreThemeDocument", @"TDDistiller", @"TDNamedAssetImportInfo", @"TDThemeBitSource" ]) {
			Class cls = NSClassFromString(name);
			if (cls == Nil) {
				printf("FAIL: class %s is missing\n", [name UTF8String]);
				failures++;
			} else if (![[[cls alloc] init] isKindOfClass:[NSObject class]]) {
				printf("FAIL: class %s does not create an NSObject\n", [name UTF8String]);
				failures++;
			}
		}
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
