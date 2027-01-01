// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names and texts of the private ScreenReaderCore framework that VoiceOver Utility imports, as on macOS 26.
// On a Mac: clang -fno-objc-arc screenreadercore.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

// For a framework of ours that was built on a Mac: ROOT is its folder.
#ifndef ROOT
#define ROOT ""
#endif

static const char *const classes[][2] = {
	{ "SCRCComposedCharacter", "NSObject" },
	{ "SCRCConfiguration", "SCRCUserDefaultsBase" },
	{ "SCRCIndexMap", "NSObject" },
	{ "SCRCPunctuationVerboseness", "NSObject" },
	{ "SCRCTargetSelectorTimer", "SCRCTargetSelector" },
	{ "SCRCUserDefaults", "SCRCUserDefaultsBase" },
	{ "SCRCWeakReferenceContainer", "NSObject" },
	{ "SCRKeyboardKey", "NSObject" },
};

// NULL if the text is not known
static const char *const texts[][2] = {
	{ "kSCRCategorySystemWide", "SCRCategorySystemWide" },
	{ "kSCRCCommandRequiresBrailleDisplay", "SCRCommandRequiresBrailleDisplay" },
	{ "kSCRCConfigurationAnyApplicationKey", "SCRAnyApplication" },
	{ "kSCRCConfigurationBrailleCategoryOrder", "SCRBrailleCategoryOrder" },
	{ "kSCRCConfigurationBrailleVerbosityLevel", "SCRBrailleVerbosityLevel" },
	{ "kSCRCConfigurationCategoryOrder", "SCRCategoryOrder" },
	{ "kSCRCConfigurationCommandFamilies", "SCRCommandFamilies" },
	{ "kSCRCConfigurationCommands", "SCRCommands" },
	{ "kSCRCConfigurationGestureCommander", "SCRGestureCommander" },
	{ "kSCRCConfigurationKeyboardCommander", "SCRKeyboardCommander" },
	{ "kSCRCConfigurationKeyboardKeyToCommands", "SCRCConfigurationKeyboardKeyToCommands" },
	{ "kSCRCConfigurationNumPadCommander", "SCRNumPadCommander" },
	{ "kSCRCConfigurationPrimaryKey", "SCRPrimaryKey" },
	{ "kSCRCConfigurationQuickNavSingleLetterCommander", "SCRQuickNavSingleLetterCommander" },
	{ "kSCRCConfigurationVerbosity", "SCRVerbosity" },
	{ "kSCRCConfigurationVerbosityAvailable", "SCRVerbosityAvailable" },
	{ "kSCRCConfigurationVerbosityCustom", "SCRVerbosityCustom" },
	{ "kSCRCConfigurationVerbosityHigh", "SCRVerbosityHigh" },
	{ "kSCRCConfigurationVerbosityLevel", "SCRVerbosityLevel" },
	{ "kSCRCConfigurationVerbosityLow", "SCRVerbosityLow" },
	{ "kSCRCConfigurationVerbosityMedium", "SCRVerbosityMedium" },
	{ "kSCRCConfigurationVOModifierCapsLock", "SCRVOModifierCapsLock" },
	{ "kSCRCConfigurationVOModifierControlOption", "SCRVOModifierControlOption" },
	{ "kSCRCConfigurationVOModifierControlOptionOrCapsLock", "SCRVOModifierControlOptionOrCapsLock" },
	{ "kSCRCUserDefaultsAllProfiles", "allProfiles" },
	{ "kSCRCUserDefaultsAnnounceQuickNavType", "SCRCUserDefaultsAnnounceQuickNavType" },
	{ "kSCRCUserDefaultsArchiveFileExtension", "voprefs" },
	{ "kSCRCUserDefaultsAudioDuckingDisabledDuckLevel", "SCRCUserDefaultsAudioDuckingDisabledDuckLevel" },
	{ "kSCRCUserDefaultsAudioDuckingDuckLevel", "SCRCUserDefaultsAudioDuckingDuckLevel" },
	{ "kSCRCUserDefaultsAudioDuckingEnabled", "SCRCUserDefaultsAudioDuckingEnabled" },
	{ "kSCRCUserDefaultsAudioDuckingRampIn", "SCRCUserDefaultsAudioDuckingRampIn" },
	{ "kSCRCUserDefaultsAudioDuckingRampOut", "SCRCUserDefaultsAudioDuckingRampOut" },
	{ "kSCRCUserDefaultsBrailleAlertTimeoutInSeconds", "SCRCUserDefaultsBrailleAlertTimeoutInSeconds" },
	{ "kSCRCUserDefaultsBrailleAlwaysUseNemethForEquations", "SCRCUserDefaultsBrailleAlwaysUseNemethForEquations" },
	{ "kSCRCUserDefaultsBrailleAutoAdvanceDuration", "SCRCUserDefaultsBrailleAutoAdvanceDuration" },
	{ "kSCRCUserDefaultsBrailleAutomaticTranslationEnabled", "SCRCUserDefaultsBrailleAutomaticTranslationEnabled" },
	{ "kSCRCUserDefaultsBrailleContractionMode", "SCRCUserDefaultsBrailleContractionMode" },
	{ "kSCRCUserDefaultsBrailleDisplayInputAccessMode", "SCRCUserDefaultsBrailleDisplayInputAccessMode" },
	{ "kSCRCUserDefaultsBrailleEightDotMode", "SCRCUserDefaultsBrailleEightDotMode" },
	{ "kSCRCUserDefaultsBrailleInputMode", "SCRCUserDefaultsBrailleInputMode" },
	{ "kSCRCUserDefaultsBrailleKeyDebounceTimeout", "SCRCUserDefaultsBrailleKeyDebounceTimeout" },
	{ "kSCRCUserDefaultsBrailleMasterStatusCellIndex", "SCRCUserDefaultsBrailleMasterStatusCellIndex" },
	{ "kSCRCUserDefaultsBrailleMirrorTables", "SCRCUserDefaultsBrailleMirrorTables" },
	{ "kSCRCUserDefaultsBrailleOutputMode", "SCRCUserDefaultsBrailleOutputMode" },
	{ "kSCRCUserDefaultsBrailleTableGuideItems", "SCRCUserDefaultsBrailleTableGuideItems" },
	{ "kSCRCUserDefaultsBrailleTableIdentifier", "SCRCUserDefaultsBrailleTableIdentifier" },
	{ "kSCRCUserDefaultsBrailleVirtualStatusAlignment", "SCRCUserDefaultsBrailleVirtualStatusAlignment" },
	{ "kSCRCUserDefaultsCategorySystemWide_AudioOutputSelectorDeviceName", "SCRCategories_SCRCategorySystemWide_SCRAudioOutputSelectorDeviceName" },
	{ "kSCRCUserDefaultsCategorySystemWide_DeleteCharacterMode", "SCRCategories_SCRCategorySystemWide_SCRDeleteCharacterMode" },
	{ "kSCRCUserDefaultsCategorySystemWide_DisableSpeech", "SCRCategories_SCRCategorySystemWide_SCRSpeechComponentSettings_SCRDisableSpeech" },
	{ "kSCRCUserDefaultsCategorySystemWide_IndentationLevel", "SCRCategories_SCRCategorySystemWide_SCRIndentationLevel" },
	{ "kSCRCUserDefaultsCategorySystemWide_IndentationWidth", "SCRCategories_SCRCategorySystemWide_SCRIndentationWidth" },
	{ "kSCRCUserDefaultsCategorySystemWide_LinkAttributeDescriptionLevel", "SCRCategories_SCRCategorySystemWide_SCRLinkAttributeDescriptionLevel" },
	{ "kSCRCUserDefaultsCategorySystemWide_MisspelledWordsDescriptionLevel", "SCRCategories_SCRCategorySystemWide_SCRMisspelledWordsDescriptionLevel" },
	{ "kSCRCUserDefaultsCategorySystemWide_NumberMode", "SCRCategories_SCRCategorySystemWide_SCRNumberMode" },
	{ "kSCRCUserDefaultsCategorySystemWide_PunctuationRepeatLimit", "SCRCategories_SCRCategorySystemWide_SCRPunctuationRepeatLimit" },
	{ "kSCRCUserDefaultsCategorySystemWide_PunctuationRepeatMode", "SCRCategories_SCRCategorySystemWide_SCRPunctuationRepeatMode" },
	{ "kSCRCUserDefaultsCategorySystemWide_PunctuationVerbosenessLevel", "SCRCategories_SCRCategorySystemWide_SCRPunctuationVerbosenessLevel" },
	{ "kSCRCUserDefaultsCategorySystemWide_RepeatedSpaces", "SCRCategories_SCRCategorySystemWide_SCRRepeatedSpaces" },
	{ "kSCRCUserDefaultsCategorySystemWide_TableHeadersLevel", "SCRCategories_SCRCategorySystemWide_SCRTableHeadersLevel" },
	{ "kSCRCUserDefaultsCategorySystemWide_TextAttributesDescriptionLevel", "SCRCategories_SCRCategorySystemWide_SCRTextAttributesDescriptionLevel" },
	{ "kSCRCUserDefaultsCategorySystemWide_UpperCaseCharacterMode", "SCRCategories_SCRCategorySystemWide_SCRUpperCaseCharacterMode" },
	{ "kSCRCUserDefaultsCurrentProfile", "currentProfile" },
	{ "kSCRCUserDefaultsCustomKeyBindingCommand", "command" },
	{ "kSCRCUserDefaultsCustomKeyBindingKeyboardKey", "key" },
	{ "kSCRCUserDefaultsCustomKeyBindingRemove", "remove" },
	{ "kSCRCUserDefaultsCustomPunctuationUpdatedNotification", "SCRCUserDefaultsCustomPunctuationUpdatedNotification" },
	{ "kSCRCUserDefaultsDisplayTextEnabled", "SCRDisplayTextEnabled" },
	{ "kSCRCUserDefaultsDisplayTextFontSize", "SCRDisplayTextFontSize" },
	{ "kSCRCUserDefaultsEnableAppleScript", "SCREnableAppleScript" },
	{ "kSCRCUserDefaultsEndToEndWrappingAllowed", "SCREndToEndWrappingAllowed" },
	{ "kSCRCUserDefaultsFastSearchCommandKey", "SCRCUserDefaultsFastSearchCommandKey" },
	{ "kSCRCUserDefaultsFastSearchEnabled", "SCRCUserDefaultsFastSearchEnabled" },
	{ "kSCRCUserDefaultsGestureCommanderDisableEntirely", "SCRCUserDefaultsGestureCommanderDisableEntirely" },
	{ "kSCRCUserDefaultsGestureCommanderReverseScroll", "SCRCUserDefaultsGestureCommanderReverseScroll" },
	{ "kSCRCUserDefaultsGestureCommanderTouchFrameTransparency", "SCRCUserDefaultsGestureCommanderTouchFrameTransparency" },
	{ "kSCRCUserDefaultsGroupingBehaviorGlobal", "SCRCUserDefaultsGroupingBehaviorGlobal" },
	{ "kSCRCUserDefaultsHasPronunciations", "SCRCUserDefaultsHasPronunciations" },
	{ "kSCRCUserDefaultsImageCaptionLastAssetCatalogUpdateCheck", "SCRCUserDefaultsImageCaptionLastAssetCatalogUpdateCheck" },
	{ "kSCRCUserDefaultsKeyBindingsChangeCount", "SCRCUserDefaultsKeyBindingsChangeCount" },
	{ "kSCRCUserDefaultsKeyboardCommanderCommandKey", "SCRCKeyboardCommanderCommandKey" },
	{ "kSCRCUserDefaultsKeyboardCommanderEnabled", "SCRCKeyboardCommanderEnabled" },
	{ "kSCRCUserDefaultsLaunchNotification", "SCRCUserDefaultsLaunchNotification" },
	{ "kSCRCUserDefaultsLeftRightQuickNavBehavior", "SCRCUserDefaultsLeftRightQuickNavBehavior" },
	{ "kSCRCUserDefaultsNumPadCommanderEnabled", "SCRNumPadCommanderEnabled" },
	{ "kSCRCUserDefaultsPortableDeviceModel", "SCRCUserDefaultsPortableDeviceModel" },
	{ "kSCRCUserDefaultsPortableDevicesChangedNotification", "SCRCUserDefaultsPortableDevicesChangedNotification" },
	{ "kSCRCUserDefaultsPortableFullUserName", "SCRCUserDefaultsPortableFullUserName" },
	{ "kSCRCUserDefaultsPortableIconPath", "SCRCUserDefaultsPortableIconPath" },
	{ "kSCRCUserDefaultsPortableIsRemote", "SCRCUserDefaultsPortableIsRemote" },
	{ "kSCRCUserDefaultsPortablePreferencesChangedNotification", "SCRCUserDefaultsPortablePreferencesChangedNotification" },
	{ "kSCRCUserDefaultsPortablePreferencesDetectedNotification", "SCRCUserDefaultsPortablePreferencesDetectedNotification" },
	{ "kSCRCUserDefaultsProfileMask", "profileMask" },
	{ "kSCRCUserDefaultsProfileName", "profileName" },
	{ "kSCRCUserDefaultsProfileSites", "profileSites" },
	{ "kSCRCUserDefaultsProfileTextualContexts", "profileTextualContexts" },
	{ "kSCRCUserDefaultsResetNotification", "SCRCUserDefaultsResetNotification" },
	{ "kSCRCUserDefaultsScreenSharingAutoInteractOut", "SCRScreenSharingAutoInteractOut" },
	{ "kSCRCUserDefaultsScreenSharingChangeCursorColor", "SCRScreenSharingChangeCursorColor" },
	{ "kSCRCUserDefaultsScreenSharingChangePitch", "SCRScreenSharingChangePitch" },
	{ "kSCRCUserDefaultsScreenSharingPassthruAllCommands", "SCRScreenSharingPassthruAllCommands" },
	{ "kSCRCUserDefaultsScreenSharingServerSpeech", "SCRScreenSharingServerSpeech" },
	{ "kSCRCUserDefaultsScreenSharingServerVisuals", "SCRScreenSharingServerVisuals" },
	{ "kSCRCUserDefaultsScreenSharingVoiceRotor", "SCRScreenSharingVoiceRotor" },
	{ "kSCRCUserDefaultsShowDeveloperMenu", "SCRShowDeveloperMenu" },
	{ "kSCRCUserDefaultsUseBuiltinCommandBindings", "SCRCUserDefaultsUseBuiltinCommandBindings" },
	{ "kSCRCUserDefaultsUseImageCaption", "SCRCUserDefaultsUseImageCaption" },
	{ "kSCRCUserDefaultsVerticalWrappingAllowed", "SCRVerticalWrappingAllowed" },
	{ "kSCRCUserDefaultsWebNavigationMethod", "SCRCUserDefaultsWebNavigationMethod" },
	{ "kSCRCUserDefaultsWebRotorOrdering", "SCRCUserDefaultsWebRotorOrdering" },
	{ "kSCRKeysToUseForVOModifier", "SCRKeysToUseForVOModifier" },
	{ "kSCRCConfigurationCategoryCommand", NULL },
	{ "kSCRCConfigurationCategoryName", NULL },
	{ "kSCRCConfigurationCategoryNameContent", NULL },
	{ "kSCRCConfigurationCategoryNameDescription", NULL },
	{ "kSCRCConfigurationCategoryStatus", NULL },
	{ "kSCRCConfigurationCategoryType", NULL },
	{ "kSCRCConfigurationCommandDoNothing", NULL },
	{ "kSCRCConfigurationElementTypesPath", NULL },
	{ "kSCRCConfigurationGroupModeAnnounced", NULL },
	{ "kSCRCConfigurationGroupModeBookend", NULL },
	{ "kSCRCConfigurationGroupModeIgnored", NULL },
	{ "kSCRCConfigurationGroupModeRequireDrill", NULL },
	{ "kSCRCConfigurationPronunciationDomain", NULL },
	{ "kSCRCConfigurationPronunciationIgnoreCase", NULL },
	{ "kSCRCConfigurationPronunciations", NULL },
	{ "kSCRCConfigurationPronunciationSearchText", NULL },
	{ "kSCRCConfigurationPronunciationSubText", NULL },
	{ "kSCRCConfigurationPronunciationSubTextKey", NULL },
	{ "kSCRCTransactionIgnored", NULL },
	{ "kSCRCUserDefaultsArrowKeyQuickNavEnabled", NULL },
	{ "kSCRCUserDefaultsBrailleInputTableIdentifier", NULL },
	{ "kSCRCUserDefaultsBrailleOutputTableIdentifier", NULL },
	{ "kSCRCUserDefaultsCachePortablePreferencesDictionary", NULL },
	{ "kSCRCUserDefaultsCursorTrackingMToVO", NULL },
	{ "kSCRCUserDefaultsCursorTrackingVOToM", NULL },
	{ "kSCRCUserDefaultsDefaultUserCommandSetKey", NULL },
	{ "kSCRCUserDefaultsDomainBrailleInput", NULL },
	{ "kSCRCUserDefaultsDomainCustomKeyBindings", NULL },
	{ "kSCRCUserDefaultsDomainElementDictionary", NULL },
	{ "kSCRCUserDefaultsDomainGestureCommander", NULL },
	{ "kSCRCUserDefaultsDomainHotspots", NULL },
	{ "kSCRCUserDefaultsDomainKeyboardCommander", NULL },
	{ "kSCRCUserDefaultsDomainNumpadCommander", NULL },
	{ "kSCRCUserDefaultsDomainPronunciation", NULL },
	{ "kSCRCUserDefaultsDomainQuickNavSingleLetter", NULL },
	{ "kSCRCUserDefaultsDomainStashedCommandBindings", NULL },
	{ "kSCRCUserDefaultsDomainTrackpads", NULL },
	{ "kSCRCUserDefaultsDomainVerbosity", NULL },
	{ "kSCRCUserDefaultsGestureCommanderCursorTrackingSelectionToVO", NULL },
	{ "kSCRCUserDefaultsGestureCommanderEnabled", NULL },
	{ "kSCRCUserDefaultsGestureCommanderOnlySpeakWhenTouching", NULL },
	{ "kSCRCUserDefaultsKeyboardHelpEnabled", NULL },
	{ "kSCRCUserDefaultsProfileApplications", NULL },
	{ "kSCRCUserDefaultsProfileKey", NULL },
	{ "kSCRCUserDefaultsProgressIndicatorValueUpdate", NULL },
	{ "kSCRCUserDefaultsSingleKeyQuickNavAlwaysAllowTypingEnabled", NULL },
	{ "kSCRCUserDefaultsSingleKeyQuickNavEnabled", NULL },
	{ "kSCRCUserDefaultsStaticTextValueUpdate", NULL },
	{ "kSCRCUserDefaultsSystemBrailleVerbosity", NULL },
	{ "kSCRCUserDefaultsSystemVerbosity", NULL },
	{ "kSCRCUserDefaultsTableRowCountChange", NULL },
	{ "kSCRCUserDefaultsTypingEchoFeedbackOption", NULL },
	{ "kSCRCUserDefaultsWebRotorItemEnabled", NULL },
	{ "kSCRCUserDefaultsWebRotorItemKey", NULL },
};

static int failures;

static void expect(BOOL condition, const char *what)
{
	if (condition) return;
	printf("FAIL: %s\n", what);
	failures++;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		void *handle = dlopen(ROOT "/System/Library/PrivateFrameworks/ScreenReaderCore.framework/ScreenReaderCore", RTLD_NOW);
		if (!handle) {
			printf("FAIL: %s\nFAILED\n", dlerror());
			return 1;
		}
		// The first message to SCRCConfiguration creates the shared object, so this comes before the classes.
		id *shared = dlsym(handle, "SCRCSharedConfiguration");
		expect(shared && !*shared, "no shared configuration at the start");
		Class configuration = [NSClassFromString(@"SCRCConfiguration") class];
		expect(shared && configuration && [*shared isKindOfClass:configuration], "shared configuration");
		expect(dlsym(handle, "SCRCDebugPrint") != NULL, "SCRCDebugPrint");

		for (size_t i = 0; i < sizeof(classes) / sizeof(*classes); i++) {
			Class class = dlsym(handle, [[NSString stringWithFormat:@"OBJC_CLASS_$_%s", classes[i][0]] UTF8String]);
			expect(class && !strcmp(class_getName(class_getSuperclass(class)), classes[i][1]), classes[i][0]);
#ifdef DARLING
			// The classes are stubs here: a message that nobody implements gives nil.
			expect(class && ![(id)class performSelector:@selector(darlingTestMessage)], classes[i][0]);
#endif
		}
		for (size_t i = 0; i < sizeof(texts) / sizeof(*texts); i++) {
			NSString *const *text = dlsym(handle, texts[i][0]);
			expect(text && (texts[i][1] ? [*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]] : [*text length] > 0), texts[i][0]);
		}
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
