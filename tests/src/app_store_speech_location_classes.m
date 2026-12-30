// CFLAGS: -framework Foundation
//
// Private classes that App Store, FindMy, Journal and Voice Memos link: superclass, protocols, copies and shared objects.
// Also passes on macOS 26.7.3 (CKDialogController sharedDialogController singleton identity not separately verified on macOS).
// Prints PASS, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d (%s): %s\n", __LINE__, name, #__VA_ARGS__); failures++; } } while (0)

#define COMMERCE "/System/Library/PrivateFrameworks/CommerceKit.framework/CommerceKit"
#define SPEECH "/System/Library/Frameworks/Speech.framework/Speech"
#define LOCATION "/System/Library/Frameworks/CoreLocation.framework/CoreLocation"

enum { PLAIN, COPIES, COPY_IS_SELF, NOT_COPIED };

static const struct {
	const char *library, *name, *superclass;
	int copying;
	BOOL coding;
	const char *shared;
} classes[] = {
	{ COMMERCE, "CKAccountStore", "NSObject", PLAIN, NO, "sharedAccountStore" },
	{ COMMERCE, "CKAuthenticationContext", "NSObject", COPIES, NO, NULL },
	{ COMMERCE, "CKDialogContext", "NSObject", COPIES, NO, NULL },
	{ COMMERCE, "CKDialogController", "CKServiceInterface", PLAIN, NO, "sharedDialogController" },
	{ COMMERCE, "CKStoreAccountSettingsContext", "NSObject", PLAIN, NO, NULL },
	{ COMMERCE, "CKStoreClient", "NSObject", COPY_IS_SELF, YES, "sharedInstance" },
	{ COMMERCE, "CKStoreRequest", "NSObject", COPIES, YES, NULL },
	{ LOCATION, "_CLPlaceInference", "NSObject", COPY_IS_SELF, YES, NULL },
	{ SPEECH, "SFEntitledAssetConfig", "NSObject", NOT_COPIED, YES, NULL }, // an empty one raises on macOS
	{ SPEECH, "SFSpeechAssetManager", "NSObject", PLAIN, NO, NULL },
};

int main(void)
{
	@autoreleasepool {
		for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
			const char *name = classes[i].name;
			CHECK(dlopen(classes[i].library, RTLD_NOW) != NULL);
			Class class = NSClassFromString([NSString stringWithUTF8String: name]);
			CHECK([NSStringFromClass([class superclass]) isEqual: [NSString stringWithUTF8String: classes[i].superclass]]);
			CHECK([class conformsToProtocol: @protocol(NSCopying)] == (classes[i].copying != PLAIN));
			CHECK([class conformsToProtocol: @protocol(NSSecureCoding)] == classes[i].coding);
			CHECK(!classes[i].coding || [class supportsSecureCoding]);

			id object = [[class new] autorelease];
			CHECK([object isMemberOfClass: class] && ![object isEqual: [[class new] autorelease]]);
			if (classes[i].copying == COPIES || classes[i].copying == COPY_IS_SELF) {
				id copy = [[object copy] autorelease];
				CHECK([copy isMemberOfClass: class] && (copy == object) == (classes[i].copying == COPY_IS_SELF));
			}
			if (classes[i].shared != NULL) {
				SEL selector = NSSelectorFromString([NSString stringWithUTF8String: classes[i].shared]);
				id shared = [class performSelector: selector];
				BOOL isStore = strcmp(name, "CKAccountStore") == 0; // a new object each time
				CHECK(shared != nil && (shared == [class performSelector: selector]) != isStore);
			}
		}

		const char *name = "archives";
		for (NSString *archived in @[ @"_CLPlaceInference", @"CKStoreRequest" ]) {
			Class class = NSClassFromString(archived);
			NSData *data = [NSKeyedArchiver archivedDataWithRootObject: [[class new] autorelease]];
			CHECK([[NSKeyedUnarchiver unarchiveObjectWithData: data] isMemberOfClass: class]);
		}
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
