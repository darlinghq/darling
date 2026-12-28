// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The private ScreenReader framework and two frameworks in it, as VoiceOver Utility uses them on macOS 26.
// On a Mac: clang -fno-objc-arc screenreader.m -framework Foundation -framework CoreGraphics

#import <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <os/log.h>
#include <stdio.h>

// For frameworks of ours that were built on a Mac: ROOT is their folder.
#ifndef ROOT
#define ROOT ""
#endif
#define FRAMEWORK ROOT "/System/Library/PrivateFrameworks/ScreenReader.framework/Versions/A/"

static const char *const paths[] = {
	FRAMEWORK "ScreenReader",
	FRAMEWORK "Frameworks/ScreenReaderOutput.framework/Versions/A/ScreenReaderOutput",
	FRAMEWORK "Frameworks/BrailleTranslation.framework/Versions/A/BrailleTranslation",
};

// Index of the framework, class, superclass
static const struct { int framework; const char *name, *parent; } classes[] = {
	{ 0, "SCRHIDProperties", "NSObject" },
	{ 0, "SCROutputAction", "NSObject" },
	{ 0, "SCROutputManager", "SCROutputThreadedObject" },
	{ 0, "SCROutputRequest", "NSObject" },
	{ 0, "SCROutputSequentialStep", "NSObject" },
	{ 0, "SCRScreenReaderUIServer", "NSObject" },
	{ 0, "SCRSitePattern", "NSObject" },
	{ 0, "SCRWorkspace", "NSObject" },
	{ 1, "SCROBrailleClient", "NSObject" },
	{ 1, "SCROBrailleDisplayInputManager", "NSObject" },
	{ 2, "BRLTTable", "NSObject" },
	{ 2, "BRLTTableEnumerator", "NSObject" },
};

// Index of the framework, constant, text: NULL if it is not known
static const struct { int framework; const char *name, *text; } texts[] = {
	{ 0, "kSCRAudioOutputSelectorDefaultOutput", "SCRAudioOutputSelectorDefaultOutput" },
	{ 0, "kSCRHIDDetectionDeviceConnectedNotification", "SCRHIDDetectionDeviceConnectedNotification" },
	{ 0, "kSCRHIDDetectionDeviceDisconnectedNotification", "SCRHIDDetectionDeviceDisconnectedNotification" },
	{ 0, "kSCRKeyboardModifierKeyLeftCommand", "SCRKeyboardModifierKeyLeftCommand" },
	{ 0, "kSCRKeyboardModifierKeyLeftOption", "SCRKeyboardModifierKeyLeftOption" },
	{ 0, "kSCRKeyboardModifierKeyOption", "SCRKeyboardModifierKeyOption" },
	{ 0, "kSCRKeyboardModifierKeyRightCommand", "SCRKeyboardModifierKeyRightCommand" },
	{ 0, "kSCRKeyboardModifierKeyRightOption", "SCRKeyboardModifierKeyRightOption" },
	{ 0, "kSCRLinkAndAttachmentAttributeDescNone", "SCRLinkAttributeDescNone" },
	{ 0, "kSCRLinkAndAttachmentAttributeDescSpeak", "SCRLinkAttributeDescSpeak" },
	{ 0, "kSCRLinkAndAttachmentAttributeDescUsePitchChange", "SCRLinkAttributeDescUsePitchChange" },
	{ 0, "kSCRLinkAndAttachmentAttributeDescUseSound", "SCRLinkAttributeDescUseSound" },
	{ 0, "kSCRMisspelledWordsDescNone", "SCRMisspelledWordsDescNone" },
	{ 0, "kSCRMisspelledWordsDescPitch", "SCRMisspelledWordsDescPitch" },
	{ 0, "kSCRMisspelledWordsDescSpeakChanges", "SCRMisspelledWordsDescSpeakChanges" },
	{ 0, "kSCRMisspelledWordsDescToneAtChanges", "SCRMisspelledWordsDescToneAtChanges" },
	{ 0, "kSCRNumberModeSpeakDigits", "SCRNumberModeSpeakDigits" },
	{ 0, "kSCRNumberModeWholeWords", "SCRNumberModeWholeWords" },
	{ 0, "kSCROutputSoundBrailleChordClockTick", "SCROutputSoundBrailleChordClockTick" },
	{ 0, "kSCROutputSoundBrailleChordFailed", "SCROutputSoundBrailleChordFailed" },
	{ 0, "kSCROutputSoundBrailleChordMemorized", "SCROutputSoundBrailleChordMemorized" },
	{ 0, "kSCRPunctuationIndentationLevelDoNothing", "SCRIndentationLevelDoNothing" },
	{ 0, "kSCRPunctuationIndentationLevelIndentByLevel", "SCRIndentationLevelIndentByLevel" },
	{ 0, "kSCRPunctuationIndentationLevelIndentByLevelWithSound", "SCRIndentationLevelIndentByLevelWithSound" },
	{ 0, "kSCRPunctuationIndentationLevelSpeakAsSpaces", "SCRIndentationLevelSpeakAsSpaces" },
	{ 0, "kSCRPunctuationRepeatedSpacesDoNothing", "SCRRepeatedSpacesDoNothing" },
	{ 0, "kSCRPunctuationRepeatedSpacesSpeak", "SCRRepeatedSpacesSpeak" },
	{ 0, "kSCRPunctuationRepeatedSpacesTone", "SCRRepeatedSpacesTone" },
	{ 0, "kSCRPunctuationVerbosenessLevelAll", "SCRPunctuationVerbosenessLevel3" },
	{ 0, "kSCRPunctuationVerbosenessLevelMost_Deprecated", "SCRPunctuationVerbosenessLevel2" },
	{ 0, "kSCRPunctuationVerbosenessLevelNone", "SCRPunctuationVerbosenessLevel0" },
	{ 0, "kSCRPunctuationVerbosenessLevelSome", "SCRPunctuationVerbosenessLevel1" },
	{ 0, "kSCRTableHeadersOff", "SCRTableHeadersOff" },
	{ 0, "kSCRTableHeadersOn", "SCRTableHeadersOn" },
	{ 0, "kSCRTextAttributesDescNone", "SCRTextAttributesDescNone" },
	{ 0, "kSCRTextAttributesDescSpeakChanges", "SCRTextAttributesDescSpeakChanges" },
	{ 0, "kSCRTextAttributesDescToneAtChanges", "SCRTextAttributesDescToneAtChanges" },
	{ 0, "kSCRTypingEchoCharacters", "SCRTypingEchoCharacters" },
	{ 0, "kSCRTypingEchoCharactersAndWords", "SCRTypingEchoCharactersAndWords" },
	{ 0, "kSCRTypingEchoNone", "SCRTypingEchoNone" },
	{ 0, "kSCRTypingEchoWords", "SCRTypingEchoWords" },
	{ 0, "kSCRValueDescNone", "SCRValueDescNone" },
	{ 0, "kSCRValueDescSpeakChanges", "SCRValueDescSpeakChanges" },
	{ 0, "kSCRValueDescToneAtChanges", "SCRValueDescToneAtChanges" },
	{ 0, "kSCRVoiceOverDidFinishLaunchingNotification", "com.apple.VoiceOver.didFinishLaunchingNotification" },
	{ 0, "kSCRVoiceOverDidFinishTerminatingNotification", "com.apple.VoiceOver.didFinishTerminatingNotification" },
	{ 0, "kSCRVoiceOverDidStartApplicationManagerNotification", "com.apple.VoiceOver.didStartApplicationManagerNotification" },
	{ 0, "kSCRDeleteCharModeNone", NULL },
	{ 0, "kSCRDeleteCharModePitch", NULL },
	{ 0, "kSCRDeleteCharModeSpeak", NULL },
	{ 0, "kSCRDeleteCharModeTone", NULL },
	{ 0, "kSCROutputComponentSpeech", NULL },
	{ 0, "kSCROutputStringsFilePrefixUnicodeHex", NULL },
	{ 0, "kSCRPunctuationRepeatModeOutputAll", NULL },
	{ 0, "kSCRPunctuationRepeatModeOutputFirstN", NULL },
	{ 0, "kSCRPunctuationRepeatModeOutputWithCount", NULL },
	{ 0, "kSCRUpperCaseCharModeNone", NULL },
	{ 0, "kSCRUpperCaseCharModePitch", NULL },
	{ 0, "kSCRUpperCaseCharModeSpeak", NULL },
	{ 0, "kSCRUpperCaseCharModeTone", NULL },
	{ 1, "kSCROBrailleDisplayBluetoothAddress", "BrailleDisplayBluetoothAddress" },
	{ 1, "kSCROBrailleDisplayBrailleProductName", "SCROBrailleDisplayBrailleProductName" },
	{ 1, "kSCROBrailleDisplayDriverIdentifier", "BrailleDisplayDriverIdentifier" },
	{ 1, "kSCROBrailleDisplayIsPrimary", "BrailleDisplayIsPrimary" },
	{ 1, "kSCROBrailleDisplayMainSize", "BrailleDisplayMainSize" },
	{ 1, "kSCROBrailleDisplayModelIdentifier", "BrailleDisplayModelIdentifier" },
	{ 1, "kSCROBrailleDisplayState", "BrailleDisplayState" },
	{ 1, "kSCROBrailleDisplayStatusSize", "BrailleDisplayStatusSize" },
	{ 1, "kSCROBrailleDisplayToken", "BrailleDisplayToken" },
	{ 1, "kSCROBrailleDisplayTransport", "BrailleDisplayTransport" },
	{ 1, "kSCROBrailleDriverBluetoothSearchDictionary", "BrailleDriverBluetoothSearchDictionary" },
	{ 1, "kSCROBrailleDriverBluetoothSPDUUID16ServiceClass", "BrailleDriverBluetoothSPDUUID16ServiceClass" },
	{ 2, "kBTDuxburyServiceIdentifier", "com.apple.scrod.braille.table.duxbury" },
};

static int failures;

static void expect(BOOL condition, const char *what)
{
	if (condition) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void testFunctions(void *reader, void *output)
{
	// The keys of the number pad. The rest are not.
	static const int pad[] = { 65, 67, 69, 71, 75, 76, 78, 81, 82, 83, 84, 85, 86, 87, 88, 89, 91, 92 };
	bool (*isPad)(CGEventRef) = dlsym(reader, "SCRCGEventIsNumPadKey");
	size_t next = 0;
	for (int key = 0; isPad && key < 128; key++) {
		BOOL expected = next < sizeof(pad) / sizeof(*pad) && pad[next] == key;
		next += expected;
		CGEventRef event = CGEventCreateKeyboardEvent(NULL, key, true);
		expect(event && isPad(event) == expected, [[NSString stringWithFormat:@"number pad, key %d", key] UTF8String]);
		if (event) CFRelease(event);
	}
	CGEventRef up = CGEventCreateKeyboardEvent(NULL, 82, false);
	CGEventRef mouse = CGEventCreateMouseEvent(NULL, kCGEventMouseMoved, CGPointZero, 0);
	expect(isPad && up && isPad(up), "number pad, key up");
	expect(isPad && mouse && !isPad(mouse), "number pad, mouse");
	expect(isPad && !isPad(NULL), "number pad, no event");
	if (up) CFRelease(up);
	if (mouse) CFRelease(mouse);

	static const char *const lookups[] = { "SCRLocalizedStringForKey", "SCRTitleForCommand", "SCRTitleForCommandIfExists" };
	for (int i = 0; i < 3; i++) {
		id (*lookup)(id) = dlsym(reader, lookups[i]);
		expect(lookup && !lookup(@"DarlingUnknown") && !lookup(nil), lookups[i]);
	}
	static const char *const sets[] = { "SCRBrailleCommandFamilies", "SCRCustomCommandKeys" };
	for (int i = 0; i < 2; i++) {
		id (*set)(void) = dlsym(reader, sets[i]);
		expect(set && [set() isKindOfClass:[NSOrderedSet class]], sets[i]);
	}
	int (*compareCommands)(id, id, void *) = dlsym(reader, "SCRCompareCommands");
	int (*compareFamilies)(id, id, void *) = dlsym(reader, "SCRCompareCommandFamilies");
	expect(compareCommands && !compareCommands(nil, nil, NULL), "SCRCompareCommands");
	expect(compareFamilies && !compareFamilies(@"a", @"b", NULL), "SCRCompareCommandFamilies");

	const int *count = dlsym(reader, "SCRDisplayTextFontSizesCount");
	expect(count && *count == 15, "SCRDisplayTextFontSizesCount");
	static const char *const present[] = { "SCRBundleExtrasInitialize", "SCRDisplayTextFontIndexForFontSize", "SCRDisplayTextFontSizes",
		"SCRHIDDetectionDisable", "SCRHIDDetectionEnable", "SCRLocalizedStringForComposedCharacter" };
	for (size_t i = 0; i < sizeof(present) / sizeof(*present); i++) expect(dlsym(reader, present[i]) != NULL, present[i]);

	const double *now = dlsym(output, "kSCROBrailleInputMemorizeNowInterval"), *pulse = dlsym(output, "kSCROBrailleInputMemorizePulseInterval");
	expect(now && *now == 5, "kSCROBrailleInputMemorizeNowInterval");
	expect(pulse && *pulse == 0.25, "kSCROBrailleInputMemorizePulseInterval");
	os_log_t (*log)(void) = dlsym(output, "_SCROD_LOG");
	expect(log && log() && log() == log(), "_SCROD_LOG");
	expect(dlsym(output, "SCROPerformBraillePreferenceConversions") != NULL, "SCROPerformBraillePreferenceConversions");
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		void *handles[3];
		for (int i = 0; i < 3; i++) {
			handles[i] = dlopen(paths[i], RTLD_NOW);
			if (!handles[i]) {
				printf("FAIL: %s\nFAILED\n", dlerror());
				return 1;
			}
		}
		for (size_t i = 0; i < sizeof(classes) / sizeof(*classes); i++) {
			Class class = dlsym(handles[classes[i].framework], [[NSString stringWithFormat:@"OBJC_CLASS_$_%s", classes[i].name] UTF8String]);
			expect(class && !strcmp(class_getName(class_getSuperclass(class)), classes[i].parent), classes[i].name);
#ifdef DARLING
			// The classes are stubs here: a message that nobody implements gives nil.
			expect(class && ![(id)class performSelector:@selector(darlingTestMessage)], classes[i].name);
#endif
		}
		for (size_t i = 0; i < sizeof(texts) / sizeof(*texts); i++) {
			NSString *const *text = dlsym(handles[texts[i].framework], texts[i].name);
			expect(text && (texts[i].text ? [*text isEqualToString:[NSString stringWithUTF8String:texts[i].text]] : [*text length] > 0), texts[i].name);
		}
		testFunctions(handles[0], handles[1]);
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
