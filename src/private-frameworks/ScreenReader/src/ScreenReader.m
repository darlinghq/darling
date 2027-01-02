// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>
#include <CoreGraphics/CoreGraphics.h>

#pragma clang diagnostic ignored "-Wextern-initializer"
#define EXPORT extern __attribute__((visibility("default")))

EXPORT NSString *const kSCRAudioOutputSelectorDefaultOutput = @"SCRAudioOutputSelectorDefaultOutput";
EXPORT NSString *const kSCRHIDDetectionDeviceConnectedNotification = @"SCRHIDDetectionDeviceConnectedNotification";
EXPORT NSString *const kSCRHIDDetectionDeviceDisconnectedNotification = @"SCRHIDDetectionDeviceDisconnectedNotification";
EXPORT NSString *const kSCRKeyboardModifierKeyLeftCommand = @"SCRKeyboardModifierKeyLeftCommand";
EXPORT NSString *const kSCRKeyboardModifierKeyLeftOption = @"SCRKeyboardModifierKeyLeftOption";
EXPORT NSString *const kSCRKeyboardModifierKeyOption = @"SCRKeyboardModifierKeyOption";
EXPORT NSString *const kSCRKeyboardModifierKeyRightCommand = @"SCRKeyboardModifierKeyRightCommand";
EXPORT NSString *const kSCRKeyboardModifierKeyRightOption = @"SCRKeyboardModifierKeyRightOption";
EXPORT NSString *const kSCRLinkAndAttachmentAttributeDescNone = @"SCRLinkAttributeDescNone";
EXPORT NSString *const kSCRLinkAndAttachmentAttributeDescSpeak = @"SCRLinkAttributeDescSpeak";
EXPORT NSString *const kSCRLinkAndAttachmentAttributeDescUsePitchChange = @"SCRLinkAttributeDescUsePitchChange";
EXPORT NSString *const kSCRLinkAndAttachmentAttributeDescUseSound = @"SCRLinkAttributeDescUseSound";
EXPORT NSString *const kSCRMisspelledWordsDescNone = @"SCRMisspelledWordsDescNone";
EXPORT NSString *const kSCRMisspelledWordsDescPitch = @"SCRMisspelledWordsDescPitch";
EXPORT NSString *const kSCRMisspelledWordsDescSpeakChanges = @"SCRMisspelledWordsDescSpeakChanges";
EXPORT NSString *const kSCRMisspelledWordsDescToneAtChanges = @"SCRMisspelledWordsDescToneAtChanges";
EXPORT NSString *const kSCRNumberModeSpeakDigits = @"SCRNumberModeSpeakDigits";
EXPORT NSString *const kSCRNumberModeWholeWords = @"SCRNumberModeWholeWords";
EXPORT NSString *const kSCROutputSoundBrailleChordClockTick = @"SCROutputSoundBrailleChordClockTick";
EXPORT NSString *const kSCROutputSoundBrailleChordFailed = @"SCROutputSoundBrailleChordFailed";
EXPORT NSString *const kSCROutputSoundBrailleChordMemorized = @"SCROutputSoundBrailleChordMemorized";
EXPORT NSString *const kSCRPunctuationIndentationLevelDoNothing = @"SCRIndentationLevelDoNothing";
EXPORT NSString *const kSCRPunctuationIndentationLevelIndentByLevel = @"SCRIndentationLevelIndentByLevel";
EXPORT NSString *const kSCRPunctuationIndentationLevelIndentByLevelWithSound = @"SCRIndentationLevelIndentByLevelWithSound";
EXPORT NSString *const kSCRPunctuationIndentationLevelSpeakAsSpaces = @"SCRIndentationLevelSpeakAsSpaces";
EXPORT NSString *const kSCRPunctuationRepeatedSpacesDoNothing = @"SCRRepeatedSpacesDoNothing";
EXPORT NSString *const kSCRPunctuationRepeatedSpacesSpeak = @"SCRRepeatedSpacesSpeak";
EXPORT NSString *const kSCRPunctuationRepeatedSpacesTone = @"SCRRepeatedSpacesTone";
EXPORT NSString *const kSCRPunctuationVerbosenessLevelAll = @"SCRPunctuationVerbosenessLevel3";
EXPORT NSString *const kSCRPunctuationVerbosenessLevelMost_Deprecated = @"SCRPunctuationVerbosenessLevel2";
EXPORT NSString *const kSCRPunctuationVerbosenessLevelNone = @"SCRPunctuationVerbosenessLevel0";
EXPORT NSString *const kSCRPunctuationVerbosenessLevelSome = @"SCRPunctuationVerbosenessLevel1";
EXPORT NSString *const kSCRTableHeadersOff = @"SCRTableHeadersOff";
EXPORT NSString *const kSCRTableHeadersOn = @"SCRTableHeadersOn";
EXPORT NSString *const kSCRTextAttributesDescNone = @"SCRTextAttributesDescNone";
EXPORT NSString *const kSCRTextAttributesDescSpeakChanges = @"SCRTextAttributesDescSpeakChanges";
EXPORT NSString *const kSCRTextAttributesDescToneAtChanges = @"SCRTextAttributesDescToneAtChanges";
EXPORT NSString *const kSCRTypingEchoCharacters = @"SCRTypingEchoCharacters";
EXPORT NSString *const kSCRTypingEchoCharactersAndWords = @"SCRTypingEchoCharactersAndWords";
EXPORT NSString *const kSCRTypingEchoNone = @"SCRTypingEchoNone";
EXPORT NSString *const kSCRTypingEchoWords = @"SCRTypingEchoWords";
EXPORT NSString *const kSCRValueDescNone = @"SCRValueDescNone";
EXPORT NSString *const kSCRValueDescSpeakChanges = @"SCRValueDescSpeakChanges";
EXPORT NSString *const kSCRValueDescToneAtChanges = @"SCRValueDescToneAtChanges";
EXPORT NSString *const kSCRVoiceOverDidFinishLaunchingNotification = @"com.apple.VoiceOver.didFinishLaunchingNotification";
EXPORT NSString *const kSCRVoiceOverDidFinishTerminatingNotification = @"com.apple.VoiceOver.didFinishTerminatingNotification";
EXPORT NSString *const kSCRVoiceOverDidStartApplicationManagerNotification = @"com.apple.VoiceOver.didStartApplicationManagerNotification";

// GUESS: the texts are the names. They are different on macOS.
#define NAME(name) EXPORT NSString *const name = @#name;
NAME(kSCRDeleteCharModeNone)
NAME(kSCRDeleteCharModePitch)
NAME(kSCRDeleteCharModeSpeak)
NAME(kSCRDeleteCharModeTone)
NAME(kSCROutputComponentSpeech)
NAME(kSCROutputStringsFilePrefixUnicodeHex)
NAME(kSCRPunctuationRepeatModeOutputAll)
NAME(kSCRPunctuationRepeatModeOutputFirstN)
NAME(kSCRPunctuationRepeatModeOutputWithCount)
NAME(kSCRUpperCaseCharModeNone)
NAME(kSCRUpperCaseCharModePitch)
NAME(kSCRUpperCaseCharModeSpeak)
NAME(kSCRUpperCaseCharModeTone)

// Stubs: the methods are not known.
DARLING_STUB_CLASS(SCROutputThreadedObject)
DARLING_STUB_CLASS(SCRHIDProperties)
DARLING_STUB_CLASS(SCROutputAction)
DARLING_STUB_SUBCLASS(SCROutputManager, SCROutputThreadedObject)
DARLING_STUB_CLASS(SCROutputRequest)
DARLING_STUB_CLASS(SCROutputSequentialStep)
DARLING_STUB_CLASS(SCRScreenReaderUIServer)
DARLING_STUB_CLASS(SCRSitePattern)
DARLING_STUB_CLASS(SCRWorkspace)

#define STUB() NSLog(@"STUB: %s", __func__)

// GUESS: the type and the sizes. macOS has 15 sizes too, but which ones is not known.
EXPORT const double SCRDisplayTextFontSizes[] = { 9, 10, 11, 12, 14, 16, 18, 20, 24, 28, 32, 36, 48, 64, 72 };
// GUESS: the type. Read as an int it is 15 on macOS, and here as an int and as a long.
EXPORT const long SCRDisplayTextFontSizesCount = sizeof(SCRDisplayTextFontSizes) / sizeof(*SCRDisplayTextFontSizes);

// Stub: the argument is not known.
EXPORT int SCRDisplayTextFontIndexForFontSize(void)
{
	STUB();
	return 0;
}

// The event of a key of the number pad, up or down. The flags do not matter.
EXPORT bool SCRCGEventIsNumPadKey(CGEventRef event)
{
	if (!event) return false;
	CGEventType type = CGEventGetType(event);
	if (type != kCGEventKeyDown && type != kCGEventKeyUp) return false;
	switch (CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode)) {
	case 65: case 67: case 69: case 71: case 75: case 76: case 78: // . * + clear / enter -
	case 81: // =
	case 82 ... 89: case 91: case 92: // 0 to 7, 8, 9
		return true;
	default:
		return false;
	}
}

// Stubs.
EXPORT NSString *SCRLocalizedStringForComposedCharacter(id character) { STUB(); return nil; }
// An unknown key or command gives nil on macOS too.
EXPORT NSString *SCRLocalizedStringForKey(NSString *key) { STUB(); return nil; }
EXPORT NSString *SCRTitleForCommand(NSString *command) { STUB(); return nil; }
EXPORT NSString *SCRTitleForCommandIfExists(NSString *command) { STUB(); return nil; }

EXPORT NSOrderedSet *SCRBrailleCommandFamilies(void) { STUB(); return [NSOrderedSet orderedSet]; }
EXPORT NSOrderedSet *SCRCustomCommandKeys(void) { STUB(); return [NSOrderedSet orderedSet]; }
EXPORT NSInteger SCRCompareCommands(id first, id second, void *context) { STUB(); return NSOrderedSame; }
EXPORT NSInteger SCRCompareCommandFamilies(id first, id second, void *context) { STUB(); return NSOrderedSame; }
EXPORT void SCRBundleExtrasInitialize(void) { STUB(); }
EXPORT void SCRHIDDetectionEnable(void) { STUB(); }
EXPORT void SCRHIDDetectionDisable(void) { STUB(); }
