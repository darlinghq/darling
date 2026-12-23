// CFLAGS: -framework CoreFoundation -framework ApplicationServices
//
// Copyright (C) 2026 Darling developers
//
// 22 public constants of the Speech Synthesis Manager: properties and dictionary keys.
// Values are what a public-API program printed for each constant on macOS 26.7.3.
// Each constant is declared here, so the program links only if the symbol is exported.
// Prints OK, or one line per failure with a non-zero exit status.

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

extern const CFStringRef kSpeechAudioGraphProperty;
extern const CFStringRef kSpeechAudioOutputFormatProperty;
extern const CFStringRef kSpeechAudioUnitProperty;
extern const CFStringRef kSpeechDictionaryAbbreviations;
extern const CFStringRef kSpeechDictionaryEntryPhonemes;
extern const CFStringRef kSpeechDictionaryEntrySpelling;
extern const CFStringRef kSpeechDictionaryLocaleIdentifier;
extern const CFStringRef kSpeechDictionaryModificationDate;
extern const CFStringRef kSpeechDictionaryPronunciations;
extern const CFStringRef kSpeechModeTune;
extern const CFStringRef kSpeechOutputChannelMapProperty;
extern const CFStringRef kSpeechOutputToAudioDeviceProperty;
extern const CFStringRef kSpeechOutputToExtAudioFileProperty;
extern const CFStringRef kSpeechOutputToFileDescriptorProperty;
extern const CFStringRef kSpeechPhonemeInfoExample;
extern const CFStringRef kSpeechPhonemeInfoHiliteEnd;
extern const CFStringRef kSpeechPhonemeInfoHiliteStart;
extern const CFStringRef kSpeechPhonemeInfoOpcode;
extern const CFStringRef kSpeechPhonemeInfoSymbol;
extern const CFStringRef kSpeechPhonemeOptionsProperty;
extern const CFStringRef kSpeechSynthExtensionProperty;
extern const CFStringRef kSpeechSynthesizerInfoManufacturer;

int main(void)
{
	int failures = 0;
	setvbuf(stdout, NULL, _IONBF, 0);

	const struct { const char *name; CFStringRef value; CFStringRef expected; } rows[] = {
		{ "kSpeechAudioGraphProperty", kSpeechAudioGraphProperty, CFSTR("augr") },
		{ "kSpeechAudioOutputFormatProperty", kSpeechAudioOutputFormatProperty, CFSTR("asbd") },
		{ "kSpeechAudioUnitProperty", kSpeechAudioUnitProperty, CFSTR("aunt") },
		{ "kSpeechDictionaryAbbreviations", kSpeechDictionaryAbbreviations, CFSTR("Abbreviations") },
		{ "kSpeechDictionaryEntryPhonemes", kSpeechDictionaryEntryPhonemes, CFSTR("Phonemes") },
		{ "kSpeechDictionaryEntrySpelling", kSpeechDictionaryEntrySpelling, CFSTR("Spelling") },
		{ "kSpeechDictionaryLocaleIdentifier", kSpeechDictionaryLocaleIdentifier, CFSTR("LocaleIdentifier") },
		{ "kSpeechDictionaryModificationDate", kSpeechDictionaryModificationDate, CFSTR("ModificationDate") },
		{ "kSpeechDictionaryPronunciations", kSpeechDictionaryPronunciations, CFSTR("Pronunciations") },
		{ "kSpeechModeTune", kSpeechModeTune, CFSTR("TUNE") },
		{ "kSpeechOutputChannelMapProperty", kSpeechOutputChannelMapProperty, CFSTR("chnm") },
		{ "kSpeechOutputToAudioDeviceProperty", kSpeechOutputToAudioDeviceProperty, CFSTR("opad") },
		{ "kSpeechOutputToExtAudioFileProperty", kSpeechOutputToExtAudioFileProperty, CFSTR("opax") },
		{ "kSpeechOutputToFileDescriptorProperty", kSpeechOutputToFileDescriptorProperty, CFSTR("opfd") },
		{ "kSpeechPhonemeInfoExample", kSpeechPhonemeInfoExample, CFSTR("Example") },
		{ "kSpeechPhonemeInfoHiliteEnd", kSpeechPhonemeInfoHiliteEnd, CFSTR("HiliteEnd") },
		{ "kSpeechPhonemeInfoHiliteStart", kSpeechPhonemeInfoHiliteStart, CFSTR("HiliteStart") },
		{ "kSpeechPhonemeInfoOpcode", kSpeechPhonemeInfoOpcode, CFSTR("Opcode") },
		{ "kSpeechPhonemeInfoSymbol", kSpeechPhonemeInfoSymbol, CFSTR("Symbol") },
		{ "kSpeechPhonemeOptionsProperty", kSpeechPhonemeOptionsProperty, CFSTR("popt") },
		{ "kSpeechSynthExtensionProperty", kSpeechSynthExtensionProperty, CFSTR("xtnd") },
		{ "kSpeechSynthesizerInfoManufacturer", kSpeechSynthesizerInfoManufacturer, CFSTR("Manufacturer") },
	};
	for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
		if (rows[i].value == NULL || !CFEqual(rows[i].value, rows[i].expected)) {
			printf("FAIL: %s does not have its value\n", rows[i].name);
			failures++;
		}
	}

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
