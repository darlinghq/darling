// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#pragma clang diagnostic ignored "-Wextern-initializer"
#define EXPORT extern __attribute__((visibility("default")))

EXPORT NSString *const kSCRCategorySystemWide = @"SCRCategorySystemWide";
EXPORT NSString *const kSCRCCommandRequiresBrailleDisplay = @"SCRCommandRequiresBrailleDisplay";
EXPORT NSString *const kSCRCConfigurationAnyApplicationKey = @"SCRAnyApplication";
EXPORT NSString *const kSCRCConfigurationBrailleCategoryOrder = @"SCRBrailleCategoryOrder";
EXPORT NSString *const kSCRCConfigurationBrailleVerbosityLevel = @"SCRBrailleVerbosityLevel";
EXPORT NSString *const kSCRCConfigurationCategoryOrder = @"SCRCategoryOrder";
EXPORT NSString *const kSCRCConfigurationCommandFamilies = @"SCRCommandFamilies";
EXPORT NSString *const kSCRCConfigurationCommands = @"SCRCommands";
EXPORT NSString *const kSCRCConfigurationGestureCommander = @"SCRGestureCommander";
EXPORT NSString *const kSCRCConfigurationKeyboardCommander = @"SCRKeyboardCommander";
EXPORT NSString *const kSCRCConfigurationKeyboardKeyToCommands = @"SCRCConfigurationKeyboardKeyToCommands";
EXPORT NSString *const kSCRCConfigurationNumPadCommander = @"SCRNumPadCommander";
EXPORT NSString *const kSCRCConfigurationPrimaryKey = @"SCRPrimaryKey";
EXPORT NSString *const kSCRCConfigurationQuickNavSingleLetterCommander = @"SCRQuickNavSingleLetterCommander";
EXPORT NSString *const kSCRCConfigurationVerbosity = @"SCRVerbosity";
EXPORT NSString *const kSCRCConfigurationVerbosityAvailable = @"SCRVerbosityAvailable";
EXPORT NSString *const kSCRCConfigurationVerbosityCustom = @"SCRVerbosityCustom";
EXPORT NSString *const kSCRCConfigurationVerbosityHigh = @"SCRVerbosityHigh";
EXPORT NSString *const kSCRCConfigurationVerbosityLevel = @"SCRVerbosityLevel";
EXPORT NSString *const kSCRCConfigurationVerbosityLow = @"SCRVerbosityLow";
EXPORT NSString *const kSCRCConfigurationVerbosityMedium = @"SCRVerbosityMedium";
EXPORT NSString *const kSCRCConfigurationVOModifierCapsLock = @"SCRVOModifierCapsLock";
EXPORT NSString *const kSCRCConfigurationVOModifierControlOption = @"SCRVOModifierControlOption";
EXPORT NSString *const kSCRCConfigurationVOModifierControlOptionOrCapsLock = @"SCRVOModifierControlOptionOrCapsLock";
EXPORT NSString *const kSCRCUserDefaultsAllProfiles = @"allProfiles";
EXPORT NSString *const kSCRCUserDefaultsAnnounceQuickNavType = @"SCRCUserDefaultsAnnounceQuickNavType";
EXPORT NSString *const kSCRCUserDefaultsArchiveFileExtension = @"voprefs";
EXPORT NSString *const kSCRCUserDefaultsAudioDuckingDisabledDuckLevel = @"SCRCUserDefaultsAudioDuckingDisabledDuckLevel";
EXPORT NSString *const kSCRCUserDefaultsAudioDuckingDuckLevel = @"SCRCUserDefaultsAudioDuckingDuckLevel";
EXPORT NSString *const kSCRCUserDefaultsAudioDuckingEnabled = @"SCRCUserDefaultsAudioDuckingEnabled";
EXPORT NSString *const kSCRCUserDefaultsAudioDuckingRampIn = @"SCRCUserDefaultsAudioDuckingRampIn";
EXPORT NSString *const kSCRCUserDefaultsAudioDuckingRampOut = @"SCRCUserDefaultsAudioDuckingRampOut";
EXPORT NSString *const kSCRCUserDefaultsBrailleAlertTimeoutInSeconds = @"SCRCUserDefaultsBrailleAlertTimeoutInSeconds";
EXPORT NSString *const kSCRCUserDefaultsBrailleAlwaysUseNemethForEquations = @"SCRCUserDefaultsBrailleAlwaysUseNemethForEquations";
EXPORT NSString *const kSCRCUserDefaultsBrailleAutoAdvanceDuration = @"SCRCUserDefaultsBrailleAutoAdvanceDuration";
EXPORT NSString *const kSCRCUserDefaultsBrailleAutomaticTranslationEnabled = @"SCRCUserDefaultsBrailleAutomaticTranslationEnabled";
EXPORT NSString *const kSCRCUserDefaultsBrailleContractionMode = @"SCRCUserDefaultsBrailleContractionMode";
EXPORT NSString *const kSCRCUserDefaultsBrailleDisplayInputAccessMode = @"SCRCUserDefaultsBrailleDisplayInputAccessMode";
EXPORT NSString *const kSCRCUserDefaultsBrailleEightDotMode = @"SCRCUserDefaultsBrailleEightDotMode";
EXPORT NSString *const kSCRCUserDefaultsBrailleInputMode = @"SCRCUserDefaultsBrailleInputMode";
EXPORT NSString *const kSCRCUserDefaultsBrailleKeyDebounceTimeout = @"SCRCUserDefaultsBrailleKeyDebounceTimeout";
EXPORT NSString *const kSCRCUserDefaultsBrailleMasterStatusCellIndex = @"SCRCUserDefaultsBrailleMasterStatusCellIndex";
EXPORT NSString *const kSCRCUserDefaultsBrailleMirrorTables = @"SCRCUserDefaultsBrailleMirrorTables";
EXPORT NSString *const kSCRCUserDefaultsBrailleOutputMode = @"SCRCUserDefaultsBrailleOutputMode";
EXPORT NSString *const kSCRCUserDefaultsBrailleTableGuideItems = @"SCRCUserDefaultsBrailleTableGuideItems";
EXPORT NSString *const kSCRCUserDefaultsBrailleTableIdentifier = @"SCRCUserDefaultsBrailleTableIdentifier";
EXPORT NSString *const kSCRCUserDefaultsBrailleVirtualStatusAlignment = @"SCRCUserDefaultsBrailleVirtualStatusAlignment";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_AudioOutputSelectorDeviceName = @"SCRCategories_SCRCategorySystemWide_SCRAudioOutputSelectorDeviceName";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_DeleteCharacterMode = @"SCRCategories_SCRCategorySystemWide_SCRDeleteCharacterMode";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_DisableSpeech = @"SCRCategories_SCRCategorySystemWide_SCRSpeechComponentSettings_SCRDisableSpeech";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_IndentationLevel = @"SCRCategories_SCRCategorySystemWide_SCRIndentationLevel";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_IndentationWidth = @"SCRCategories_SCRCategorySystemWide_SCRIndentationWidth";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_LinkAttributeDescriptionLevel = @"SCRCategories_SCRCategorySystemWide_SCRLinkAttributeDescriptionLevel";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_MisspelledWordsDescriptionLevel = @"SCRCategories_SCRCategorySystemWide_SCRMisspelledWordsDescriptionLevel";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_NumberMode = @"SCRCategories_SCRCategorySystemWide_SCRNumberMode";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_PunctuationRepeatLimit = @"SCRCategories_SCRCategorySystemWide_SCRPunctuationRepeatLimit";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_PunctuationRepeatMode = @"SCRCategories_SCRCategorySystemWide_SCRPunctuationRepeatMode";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_PunctuationVerbosenessLevel = @"SCRCategories_SCRCategorySystemWide_SCRPunctuationVerbosenessLevel";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_RepeatedSpaces = @"SCRCategories_SCRCategorySystemWide_SCRRepeatedSpaces";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_TableHeadersLevel = @"SCRCategories_SCRCategorySystemWide_SCRTableHeadersLevel";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_TextAttributesDescriptionLevel = @"SCRCategories_SCRCategorySystemWide_SCRTextAttributesDescriptionLevel";
EXPORT NSString *const kSCRCUserDefaultsCategorySystemWide_UpperCaseCharacterMode = @"SCRCategories_SCRCategorySystemWide_SCRUpperCaseCharacterMode";
EXPORT NSString *const kSCRCUserDefaultsCurrentProfile = @"currentProfile";
EXPORT NSString *const kSCRCUserDefaultsCustomKeyBindingCommand = @"command";
EXPORT NSString *const kSCRCUserDefaultsCustomKeyBindingKeyboardKey = @"key";
EXPORT NSString *const kSCRCUserDefaultsCustomKeyBindingRemove = @"remove";
EXPORT NSString *const kSCRCUserDefaultsCustomPunctuationUpdatedNotification = @"SCRCUserDefaultsCustomPunctuationUpdatedNotification";
EXPORT NSString *const kSCRCUserDefaultsDisplayTextEnabled = @"SCRDisplayTextEnabled";
EXPORT NSString *const kSCRCUserDefaultsDisplayTextFontSize = @"SCRDisplayTextFontSize";
EXPORT NSString *const kSCRCUserDefaultsEnableAppleScript = @"SCREnableAppleScript";
EXPORT NSString *const kSCRCUserDefaultsEndToEndWrappingAllowed = @"SCREndToEndWrappingAllowed";
EXPORT NSString *const kSCRCUserDefaultsFastSearchCommandKey = @"SCRCUserDefaultsFastSearchCommandKey";
EXPORT NSString *const kSCRCUserDefaultsFastSearchEnabled = @"SCRCUserDefaultsFastSearchEnabled";
EXPORT NSString *const kSCRCUserDefaultsGestureCommanderDisableEntirely = @"SCRCUserDefaultsGestureCommanderDisableEntirely";
EXPORT NSString *const kSCRCUserDefaultsGestureCommanderReverseScroll = @"SCRCUserDefaultsGestureCommanderReverseScroll";
EXPORT NSString *const kSCRCUserDefaultsGestureCommanderTouchFrameTransparency = @"SCRCUserDefaultsGestureCommanderTouchFrameTransparency";
EXPORT NSString *const kSCRCUserDefaultsGroupingBehaviorGlobal = @"SCRCUserDefaultsGroupingBehaviorGlobal";
EXPORT NSString *const kSCRCUserDefaultsHasPronunciations = @"SCRCUserDefaultsHasPronunciations";
EXPORT NSString *const kSCRCUserDefaultsImageCaptionLastAssetCatalogUpdateCheck = @"SCRCUserDefaultsImageCaptionLastAssetCatalogUpdateCheck";
EXPORT NSString *const kSCRCUserDefaultsKeyBindingsChangeCount = @"SCRCUserDefaultsKeyBindingsChangeCount";
EXPORT NSString *const kSCRCUserDefaultsKeyboardCommanderCommandKey = @"SCRCKeyboardCommanderCommandKey";
EXPORT NSString *const kSCRCUserDefaultsKeyboardCommanderEnabled = @"SCRCKeyboardCommanderEnabled";
EXPORT NSString *const kSCRCUserDefaultsLaunchNotification = @"SCRCUserDefaultsLaunchNotification";
EXPORT NSString *const kSCRCUserDefaultsLeftRightQuickNavBehavior = @"SCRCUserDefaultsLeftRightQuickNavBehavior";
EXPORT NSString *const kSCRCUserDefaultsNumPadCommanderEnabled = @"SCRNumPadCommanderEnabled";
EXPORT NSString *const kSCRCUserDefaultsPortableDeviceModel = @"SCRCUserDefaultsPortableDeviceModel";
EXPORT NSString *const kSCRCUserDefaultsPortableDevicesChangedNotification = @"SCRCUserDefaultsPortableDevicesChangedNotification";
EXPORT NSString *const kSCRCUserDefaultsPortableFullUserName = @"SCRCUserDefaultsPortableFullUserName";
EXPORT NSString *const kSCRCUserDefaultsPortableIconPath = @"SCRCUserDefaultsPortableIconPath";
EXPORT NSString *const kSCRCUserDefaultsPortableIsRemote = @"SCRCUserDefaultsPortableIsRemote";
EXPORT NSString *const kSCRCUserDefaultsPortablePreferencesChangedNotification = @"SCRCUserDefaultsPortablePreferencesChangedNotification";
EXPORT NSString *const kSCRCUserDefaultsPortablePreferencesDetectedNotification = @"SCRCUserDefaultsPortablePreferencesDetectedNotification";
EXPORT NSString *const kSCRCUserDefaultsProfileMask = @"profileMask";
EXPORT NSString *const kSCRCUserDefaultsProfileName = @"profileName";
EXPORT NSString *const kSCRCUserDefaultsProfileSites = @"profileSites";
EXPORT NSString *const kSCRCUserDefaultsProfileTextualContexts = @"profileTextualContexts";
EXPORT NSString *const kSCRCUserDefaultsResetNotification = @"SCRCUserDefaultsResetNotification";
EXPORT NSString *const kSCRCUserDefaultsScreenSharingAutoInteractOut = @"SCRScreenSharingAutoInteractOut";
EXPORT NSString *const kSCRCUserDefaultsScreenSharingChangeCursorColor = @"SCRScreenSharingChangeCursorColor";
EXPORT NSString *const kSCRCUserDefaultsScreenSharingChangePitch = @"SCRScreenSharingChangePitch";
EXPORT NSString *const kSCRCUserDefaultsScreenSharingPassthruAllCommands = @"SCRScreenSharingPassthruAllCommands";
EXPORT NSString *const kSCRCUserDefaultsScreenSharingServerSpeech = @"SCRScreenSharingServerSpeech";
EXPORT NSString *const kSCRCUserDefaultsScreenSharingServerVisuals = @"SCRScreenSharingServerVisuals";
EXPORT NSString *const kSCRCUserDefaultsScreenSharingVoiceRotor = @"SCRScreenSharingVoiceRotor";
EXPORT NSString *const kSCRCUserDefaultsShowDeveloperMenu = @"SCRShowDeveloperMenu";
EXPORT NSString *const kSCRCUserDefaultsUseBuiltinCommandBindings = @"SCRCUserDefaultsUseBuiltinCommandBindings";
EXPORT NSString *const kSCRCUserDefaultsUseImageCaption = @"SCRCUserDefaultsUseImageCaption";
EXPORT NSString *const kSCRCUserDefaultsVerticalWrappingAllowed = @"SCRVerticalWrappingAllowed";
EXPORT NSString *const kSCRCUserDefaultsWebNavigationMethod = @"SCRCUserDefaultsWebNavigationMethod";
EXPORT NSString *const kSCRCUserDefaultsWebRotorOrdering = @"SCRCUserDefaultsWebRotorOrdering";
EXPORT NSString *const kSCRKeysToUseForVOModifier = @"SCRKeysToUseForVOModifier";

// GUESS: the texts are the names. They are different on macOS.
#define NAME(name) EXPORT NSString *const name = @#name;
NAME(kSCRCConfigurationCategoryCommand)
NAME(kSCRCConfigurationCategoryName)
NAME(kSCRCConfigurationCategoryNameContent)
NAME(kSCRCConfigurationCategoryNameDescription)
NAME(kSCRCConfigurationCategoryStatus)
NAME(kSCRCConfigurationCategoryType)
NAME(kSCRCConfigurationCommandDoNothing)
NAME(kSCRCConfigurationElementTypesPath)
NAME(kSCRCConfigurationGroupModeAnnounced)
NAME(kSCRCConfigurationGroupModeBookend)
NAME(kSCRCConfigurationGroupModeIgnored)
NAME(kSCRCConfigurationGroupModeRequireDrill)
NAME(kSCRCConfigurationPronunciationDomain)
NAME(kSCRCConfigurationPronunciationIgnoreCase)
NAME(kSCRCConfigurationPronunciations)
NAME(kSCRCConfigurationPronunciationSearchText)
NAME(kSCRCConfigurationPronunciationSubText)
NAME(kSCRCConfigurationPronunciationSubTextKey)
NAME(kSCRCTransactionIgnored)
NAME(kSCRCUserDefaultsArrowKeyQuickNavEnabled)
NAME(kSCRCUserDefaultsBrailleInputTableIdentifier)
NAME(kSCRCUserDefaultsBrailleOutputTableIdentifier)
NAME(kSCRCUserDefaultsCachePortablePreferencesDictionary)
NAME(kSCRCUserDefaultsCursorTrackingMToVO)
NAME(kSCRCUserDefaultsCursorTrackingVOToM)
NAME(kSCRCUserDefaultsDefaultUserCommandSetKey)
NAME(kSCRCUserDefaultsDomainBrailleInput)
NAME(kSCRCUserDefaultsDomainCustomKeyBindings)
NAME(kSCRCUserDefaultsDomainElementDictionary)
NAME(kSCRCUserDefaultsDomainGestureCommander)
NAME(kSCRCUserDefaultsDomainHotspots)
NAME(kSCRCUserDefaultsDomainKeyboardCommander)
NAME(kSCRCUserDefaultsDomainNumpadCommander)
NAME(kSCRCUserDefaultsDomainPronunciation)
NAME(kSCRCUserDefaultsDomainQuickNavSingleLetter)
NAME(kSCRCUserDefaultsDomainStashedCommandBindings)
NAME(kSCRCUserDefaultsDomainTrackpads)
NAME(kSCRCUserDefaultsDomainVerbosity)
NAME(kSCRCUserDefaultsGestureCommanderCursorTrackingSelectionToVO)
NAME(kSCRCUserDefaultsGestureCommanderEnabled)
NAME(kSCRCUserDefaultsGestureCommanderOnlySpeakWhenTouching)
NAME(kSCRCUserDefaultsKeyboardHelpEnabled)
NAME(kSCRCUserDefaultsProfileApplications)
NAME(kSCRCUserDefaultsProfileKey)
NAME(kSCRCUserDefaultsProgressIndicatorValueUpdate)
NAME(kSCRCUserDefaultsSingleKeyQuickNavAlwaysAllowTypingEnabled)
NAME(kSCRCUserDefaultsSingleKeyQuickNavEnabled)
NAME(kSCRCUserDefaultsStaticTextValueUpdate)
NAME(kSCRCUserDefaultsSystemBrailleVerbosity)
NAME(kSCRCUserDefaultsSystemVerbosity)
NAME(kSCRCUserDefaultsTableRowCountChange)
NAME(kSCRCUserDefaultsTypingEchoFeedbackOption)
NAME(kSCRCUserDefaultsWebRotorItemEnabled)
NAME(kSCRCUserDefaultsWebRotorItemKey)

// Stubs: the methods are not known.
DARLING_STUB_CLASS(SCRCTargetSelector)
DARLING_STUB_CLASS(SCRCUserDefaultsBase)
DARLING_STUB_CLASS(SCRCComposedCharacter)
DARLING_STUB_SUBCLASS(SCRCConfiguration, SCRCUserDefaultsBase)
DARLING_STUB_CLASS(SCRCIndexMap)
DARLING_STUB_CLASS(SCRCPunctuationVerboseness)
DARLING_STUB_SUBCLASS(SCRCTargetSelectorTimer, SCRCTargetSelector)
DARLING_STUB_SUBCLASS(SCRCUserDefaults, SCRCUserDefaultsBase)
DARLING_STUB_CLASS(SCRCWeakReferenceContainer)
DARLING_STUB_CLASS(SCRKeyboardKey)

EXPORT SCRCConfiguration *SCRCSharedConfiguration;
SCRCConfiguration *SCRCSharedConfiguration;

@implementation SCRCConfiguration (Shared)

// The first message to the class creates the shared object.
+ (void)initialize
{
	if (self == [SCRCConfiguration class]) SCRCSharedConfiguration = [self new];
}

@end

// Stub: the arguments are not known.
EXPORT void SCRCDebugPrint(void)
{
	NSLog(@"STUB: SCRCDebugPrint");
}
