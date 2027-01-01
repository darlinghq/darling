// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The classes of small private frameworks with their superclasses, and the text of their string constants, as on macOS
// 26.7.3. Build on a Mac: clang private_stub_names.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static const char *const classes[][3] = {
	{ "ApplePushService", "APSConnection", "NSObject" },
	{ "AskPermission", "APRequestHandler", "NSObject" },
	{ "AskPermission", "PRRequestQueue", "NSObject" },
	{ "CoreSuggestions", "SGMailIntelligenceAttachmentProperties", "NSObject" },
	{ "CoreSuggestions", "SGMailIntelligenceMissingAttachmentWarning", "SGMailIntelligenceComposeWarning" },
	{ "CoreSuggestions", "SGMailIntelligenceMissingRecipientWarning", "SGMailIntelligenceComposeWarning" },
	{ "CoreSuggestions", "SGPreferenceStorage", "NSObject" },
	{ "CoreSuggestions", "SGRecordId", "NSObject" },
	{ "CoreSuggestions", "SGSuggestionsService", "NSObject" },
	{ "FamilyCircle", "FAFamilyMember", "NSObject" },
	{ "FamilyCircle", "FAFamilySettings", "FAFamilyCircleRequest" },
	{ "FamilyCircle", "FAFetchFamilyCircleRequest", "FAFamilyCircleRequest" },
	{ "FamilyCircle", "FAFetchFamilyPhotoRequest", "FAFamilyCircleRequest" },
	{ "ChronoServices", "CHSTimelineController", "NSObject" },
	{ "ContactsAutocomplete", "CNAutocompleteFetchContext", "NSObject" },
	{ "ContactsAutocomplete", "CNAutocompleteFetchRequest", "NSObject" },
	{ "ContactsAutocomplete", "CNAutocompleteResult", "NSObject" },
	{ "ContactsAutocomplete", "CNAutocompleteStore", "NSObject" },
	{ "SocialAppsCore", "SOBlockListController", "NSObject" },
	{ "SocialAppsCore", "SOBlockListItem", "NSObject" },
	{ "SocialAppsCore", "SOIDSListener", "NSObject" },
	{ "PhotosFormats", "PFAssetBundle", "NSObject" },
	{ "PhotosFormats", "PFImageMetadata", "NSObject" },
	{ "PhotosFormats", "PFImageMetadataBuilder", "PFMetadataBuilder" },
	{ "PhotosFormats", "PFImageMetadataChangePolicyDefault", "PFImageMetadataChangePolicy" },
	{ "PhotosFormats", "PFMediaUtilities", "NSObject" },
	{ "PhotosFormats", "PFMetadata", "NSObject" },
	{ "PhotosFormats", "PFMetadataIdentifier", "NSObject" },
	{ "PhotosFormats", "PFMetadataUtilities", "NSObject" },
	{ "PhotosFormats", "PFSharingUtilities", "NSObject" },
	{ "PhotosFormats", "PFSlowMotionUtilities", "NSObject" },
	{ "PhotosFormats", "PFUniformTypeUtilities", "NSObject" },
	{ "PhotosFormats", "PFVideoAdjustments", "PFAssetAdjustments" },
	{ "PhotosFormats", "PFVideoAVObjectBuilder", "NSObject" },
	{ "PhotosFormats", "PFVideoComplement", "NSObject" },
	{ "PhotosFormats", "PFVideoMetadata", "NSObject" },
	{ "PhotosFormats", "PFVideoMetadataBuilder", "PFMetadataBuilder" },
	{ "PhotosFormats", "PFXMPMetadataBuilder", "PFMetadataBuilder" },
	{ "BiomeLibrary", "BMAppInFocus", "BMEventBase" },
	{ "BiomeLibrary", "BMAppWebUsage", "BMEventBase" },
	{ "BiomeLibrary", "BMDiscoverabilitySignals", "BMEventBase" },
	{ "BiomeLibrary", "BMFindMyContactActivity", "BMEventBase" },
	{ "BiomeLibrary", "BMSystemSettingsSearchTerms", "BMEventBase" },
	{ "BiomeLibrary", "BMSystemSettingsSearchTermsSearchResultClickedOn", "BMEventBase" },
	{ "IntlPreferences", "IntlUtility", "NSObject" },
	{ "SystemDesktopAppearance", "SystemDesktopAppearance", "NSObject" },
};

static const char *const strings[][3] = {
	{ "ApplePushService", "APSEnvironmentDevelopment", "development" },
	{ "ApplePushService", "APSEnvironmentProduction", "production" },
	{ "AskPermission", "kPRRequestQueueiTunesStoreIdentifier", "com.apple.askpermission.itunesstoreclient" },
	{ "SocialAppsCore", "SOBlockListControllerListDidChangeNotification", "SOBlockListControllerListDidChangeNotification" },
	{ "PhotosFormats", "PFApertureLibraryExtension", "aplibrary" },
	{ "PhotosFormats", "PFApertureVaultExtension", "apvault" },
	{ "PhotosFormats", "PFiPhotoLibraryExtension", "photolibrary" },
	{ "PhotosFormats", "PFPhotoLibraryExtension", "photoslibrary" },
	{ "IntlPreferences", "NSPersonNamePreferencesDidChangeNotification", "NSPersonNamePreferencesDidChangeNotification" },
};

static void *address(const char *framework, const char *prefix, const char *name)
{
	char path[256], symbol[128];

	snprintf(path, sizeof(path), "/System/Library/PrivateFrameworks/%s.framework/%s", framework, framework);
	snprintf(symbol, sizeof(symbol), "%s%s", prefix, name);
	void *handle = dlopen(path, RTLD_NOW);
	return handle ? dlsym(handle, symbol) : NULL;
}

int main(void)
{
	int failures = 0;

	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		Class class = (__bridge Class)address(classes[i][0], "OBJC_CLASS_$_", classes[i][1]);
		const char *parent = class ? class_getName(class_getSuperclass(class)) : "missing";
		if (strcmp(parent, classes[i][2])) {
			printf("FAIL: the superclass of %s is %s\n", classes[i][1], parent);
			failures++;
		}
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil.
		id object = [[class alloc] init];
		if (!object || [object performSelector:@selector(darlingTestMessage)] || [class performSelector:@selector(darlingTestMessage)]) {
			printf("FAIL: %s does not answer an unknown message with nil\n", classes[i][1]);
			failures++;
		}
#endif
	}
	for (size_t i = 0; i < sizeof(strings) / sizeof(strings[0]); i++) {
		NSString *const *value = (NSString *const *)address(strings[i][0], "", strings[i][1]);
		const char *text = value ? [*value UTF8String] : "missing";
		if (strcmp(text, strings[i][2])) {
			printf("FAIL: %s is %s\n", strings[i][1], text);
			failures++;
		}
	}

	id (*library)(void) = (id (*)(void))address("BiomeLibrary", "", "BiomeLibrary");
	if (!library || !library() || library() != library() || strcmp(class_getName([library() class]), "_BMRootLibraryNode")) {
		puts("FAIL: BiomeLibrary() is not always the same _BMRootLibraryNode");
		failures++;
	}
	int (*state)(CFStringRef) = (int (*)(CFStringRef))address("ApplicationFirewall", "", "AFGetAppStateByBundleID");
	if (!state || state(CFSTR("org.example.missing"))) {
		puts("FAIL: the firewall has a state for an unknown application");
		failures++;
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
