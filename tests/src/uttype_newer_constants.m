// CFLAGS: -framework Foundation -framework CoreServices
// UTTypeAHAP and the UTType constants of macOS 15 (VibeDarling/darling#861) are set when
// UniformTypeIdentifiers loads, with the documented identifiers and supertypes.
// tests/uttype-newer-constants.py checks the same declarations on the host.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

// The conformances come from the registry, which launchservicesd fills in the background after the start.
static BOOL conforms(NSString *identifier, NSString *supertype, time_t deadline)
{
	while (!UTTypeConformsTo((CFStringRef) identifier, (CFStringRef) supertype)) {
		if (time(NULL) >= deadline)
			return NO;
		usleep(200000);
	}
	return YES;
}

int main(void)
{
	static const struct { const char *name; NSString *identifier; NSString *supertype; } types[] = {
		{ "UTTypeAHAP", @"com.apple.haptics.ahap", @"public.json" },
		{ "UTTypeCSS", @"public.css", @"public.text" },
		{ "UTTypeTarArchive", @"public.tar-archive", @"public.archive" },
		{ "UTTypeHEICS", @"public.heics", @"public.heif-standard" },
		{ "UTTypeEXR", @"com.ilm.openexr-image", @"public.image" },
		{ "UTTypeDNG", @"com.adobe.raw-image", @"public.camera-raw-image" },
		{ "UTTypeJPEGXL", @"public.jpeg-xl", @"public.image" },
		{ "UTTypeGeoJSON", @"public.geojson", @"public.json" },
		{ "UTTypeLinkPresentationMetadata", @"com.apple.linkpresentation.metadata", @"public.data" },
	};
	int failures = 0;
	time_t deadline = time(NULL) + 45;
	@autoreleasepool {
		if (!dlopen("/System/Library/Frameworks/UniformTypeIdentifiers.framework/UniformTypeIdentifiers", RTLD_NOW)) {
			printf("FAIL: %s\n", dlerror());
			return 1;
		}
		for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); i++) {
			void *symbol = dlsym(RTLD_DEFAULT, types[i].name);
			id type = symbol ? *(id *) symbol : nil;
			NSString *identifier = [type valueForKey: @"identifier"];
			if (![identifier isEqualToString: types[i].identifier]
			    || !conforms(identifier, types[i].supertype, deadline)) {
				printf("FAIL: %s is %s, expected %s conforming to %s\n", types[i].name, identifier ? [identifier UTF8String] : "(nil)",
				       [types[i].identifier UTF8String], [types[i].supertype UTF8String]);
				failures++;
			}
		}
	}
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
