// CFLAGS: -framework Foundation -fno-objc-arc
//
// The private Mac Catalyst classes of MediaPlayer and AVKit that Podcasts and Books link.
// Also passes on macOS 26.7.3. Prints PASS, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int failures;

// Superclass, and the protocols among copying (C), mutable copying (M) and secure coding (S)
static const char *const media[][3] = {
	{ "MPArtworkCatalog", "NSObject", "" },
	{ "MPAVEndpointRoute", "MPAVRoute", "S" },
	{ "MPAVEndpointRoutingDataSource", "MPAVRoutingDataSource", "" },
	{ "MPAVRoute", "NSObject", "S" },
	{ "MPAVRoutingController", "NSObject", "" },
	{ "MPCloudController", "NSObject", "" },
	{ "MPEmptyPlaybackQueue", "MPRemotePlaybackQueue", "S" },
	{ "MPGenericTracklistPlaybackQueue", "MPRemotePlaybackQueue", "S" },
	{ "MPIdentifierSet", "NSObject", "CS" },
	{ "MPLocalMediaQueryRemotePlaybackQueue", "MPRemotePlaybackQueue", "S" },
	{ "MPModelPodcastChapter", "MPModelObject", "CS" },
	{ "MPModelPodcastEpisode", "MPModelObject", "CS" },
	{ "MPNowPlayingContentItem", "MPContentItem", "C" },
	{ "MPPropertySet", "NSObject", "CMS" },
	{ "MPRemoteCommandStatus", "NSObject", "C" },
	{ "MPRequestResponseController", "NSObject", "" },
	{ "MPTranscriptAlignment", "NSObject", "" },
	{ "MPVolumeController", "NSObject", "" },
	{ "MPVolumeHardwareButtonController", "NSObject", "" },
};

static void *open_library(const char *name)
{
	char path[256];
	snprintf(path, sizeof(path), "/System/iOSSupport/System/Library/Frameworks/%s.framework/%s", name, name);
	void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (!library) {
		printf("FAIL %s: %s\n", name, dlerror());
		failures++;
	}
	return library;
}

static Class find(void *library, const char *name)
{
	char symbol[128];
	snprintf(symbol, sizeof(symbol), "OBJC_CLASS_$_%s", name);
	Class class = library ? (Class)dlsym(library, symbol) : Nil;
	if (!class) {
		printf("FAIL %s: missing\n", name);
		failures++;
	}
	return class;
}

int main(void)
{
	@autoreleasepool {
		void *library = open_library("MediaPlayer");
		for (size_t i = 0; i < sizeof(media) / sizeof(*media); i++) {
			Class class = find(library, media[i][0]);
			if (!class)
				continue;
			char protocols[4] = "";
			if ([class conformsToProtocol: @protocol(NSCopying)])
				strcat(protocols, "C");
			if ([class conformsToProtocol: @protocol(NSMutableCopying)])
				strcat(protocols, "M");
			if ([class conformsToProtocol: @protocol(NSSecureCoding)])
				strcat(protocols, "S");
			if (strcmp(class_getName(class_getSuperclass(class)), media[i][1]) != 0 || strcmp(protocols, media[i][2]) != 0) {
				printf("FAIL %s: superclass %s, protocols %s\n", media[i][0], class_getName(class_getSuperclass(class)), protocols);
				failures++;
			}
		}
		Class window = find(library, "MPModalPresentationWindow"), background = find(open_library("AVKit"), "AVBackgroundView");
		if (![window isSubclassOfClass: NSClassFromString(@"UIWindow")] || class_getSuperclass(background) != NSClassFromString(@"UIView")) {
			printf("FAIL views: superclass %s and %s\n", class_getName(class_getSuperclass(window)), class_getName(class_getSuperclass(background)));
			failures++;
		}

		// Usable as a dictionary key
		id identifiers = [[find(library, "MPIdentifierSet") new] autorelease];
		id copy = [[identifiers copy] autorelease];
		if (!identifiers || ![copy isEqual: identifiers] || ![[@{ identifiers: @"found" } objectForKey: identifiers] isEqual: @"found"]) {
			printf("FAIL copy\n");
			failures++;
		}
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
