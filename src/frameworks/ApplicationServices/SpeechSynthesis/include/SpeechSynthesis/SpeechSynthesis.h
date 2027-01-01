/*
 This file is part of Darling.

 Copyright (C) 2019, 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _SpeechSynthesis_H_
#define _SpeechSynthesis_H_

#include <CoreFoundation/CoreFoundation.h>
#include <CoreServices/CoreServices.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The classic records are laid out with 2-byte alignment. */
#pragma pack(push, 2)

enum {
	kTextToSpeechSynthType = 'ttsc',
	kTextToSpeechVoiceType = 'ttvd',
	kTextToSpeechVoiceFileType = 'ttvf',
	kTextToSpeechVoiceBundleType = 'ttvb'
};

/* SpeakBuffer control flags */
enum {
	kNoEndingProsody = 1,
	kNoSpeechInterrupt = 2,
	kPreflightThenPause = 4
};

/* StopSpeechAt and PauseSpeechAt boundaries */
enum {
	kImmediate = 0,
	kEndOfWord = 1,
	kEndOfSentence = 2
};

enum {
	kNeuter = 0,
	kMale = 1,
	kFemale = 2
};

/* GetVoiceInfo selectors */
enum {
	soVoiceDescription = 'info',
	soVoiceFile = 'fref'
};

/* GetSpeechInfo and SetSpeechInfo selectors */
enum {
	soStatus = 'stat',
	soErrors = 'erro',
	soInputMode = 'inpt',
	soCharacterMode = 'char',
	soNumberMode = 'nmbr',
	soRate = 'rate',
	soPitchBase = 'pbas',
	soPitchMod = 'pmod',
	soVolume = 'volm',
	soSynthType = 'vers',
	soRecentSync = 'sync',
	soPhonemeSymbols = 'phsy',
	soCurrentVoice = 'cvox',
	soCommandDelimiter = 'dlim',
	soReset = 'rset',
	soCurrentA5 = 'myA5',
	soRefCon = 'refc',
	soTextDoneCallBack = 'tdcb',
	soSpeechDoneCallBack = 'sdcb',
	soSyncCallBack = 'sycb',
	soErrorCallBack = 'ercb',
	soPhonemeCallBack = 'phcb',
	soWordCallBack = 'wdcb',
	soSynthExtension = 'xtnd',
	soSoundOutput = 'sndo',
	soOutputToFileWithCFURL = 'opaf'
};

enum {
	modeText = 'TEXT',
	modePhonemes = 'PHON',
	modeTune = 'TUNE',
	modeNormal = 'NORM',
	modeLiteral = 'LTRL'
};

typedef struct SpeechChannelRecord {
	long data[1];
} SpeechChannelRecord;
typedef SpeechChannelRecord *SpeechChannel;

typedef struct VoiceSpec {
	OSType creator;
	OSType id;
} VoiceSpec;
typedef VoiceSpec *VoiceSpecPtr;

typedef struct VoiceDescription {
	SInt32 length;
	VoiceSpec voice;
	SInt32 version;
	Str63 name;
	Str255 comment;
	SInt16 gender;
	SInt16 age;
	SInt16 script;
	SInt16 language;
	SInt16 region;
	SInt32 reserved[4];
} VoiceDescription;

typedef struct VoiceFileInfo {
	FSSpec fileSpec;
	SInt16 resID;
} VoiceFileInfo;

typedef struct SpeechStatusInfo {
	Boolean outputBusy;
	Boolean outputPaused;
	long inputBytesLeft;
	SInt16 phonemeCode;
} SpeechStatusInfo;

typedef struct SpeechErrorInfo {
	SInt16 count;
	OSErr oldest;
	long oldPos;
	OSErr newest;
	long newPos;
} SpeechErrorInfo;

typedef struct SpeechVersionInfo {
	OSType synthType;
	OSType synthSubType;
	OSType synthManufacturer;
	SInt32 synthFlags;
	NumVersion synthVersion;
} SpeechVersionInfo;

typedef struct PhonemeInfo {
	SInt16 opcode;
	Str15 phStr;
	Str31 exampleStr;
	SInt16 hiliteStart;
	SInt16 hiliteEnd;
} PhonemeInfo;

typedef struct PhonemeDescriptor {
	SInt16 phonemeCount;
	PhonemeInfo thePhonemes[1];
} PhonemeDescriptor;

typedef struct SpeechXtndData {
	OSType synthCreator;
	Byte synthData[2];
} SpeechXtndData;

typedef struct DelimiterInfo {
	Byte startDelimiter[2];
	Byte endDelimiter[2];
} DelimiterInfo;

#pragma pack(pop)

typedef void (*SpeechTextDoneProcPtr)(SpeechChannel chan, SRefCon refCon, const void **nextBuf,
	unsigned long *byteLen, SInt32 *controlFlags);
typedef void (*SpeechDoneProcPtr)(SpeechChannel chan, SRefCon refCon);
typedef void (*SpeechSyncProcPtr)(SpeechChannel chan, SRefCon refCon, OSType syncMessage);
typedef void (*SpeechErrorProcPtr)(SpeechChannel chan, SRefCon refCon, OSErr theError, long bytePos);
typedef void (*SpeechPhonemeProcPtr)(SpeechChannel chan, SRefCon refCon, SInt16 phonemeOpcode);
typedef void (*SpeechWordProcPtr)(SpeechChannel chan, SRefCon refCon, unsigned long wordPos, UInt16 wordLen);
typedef void (*SpeechErrorCFProcPtr)(SpeechChannel chan, SRefCon refCon, CFErrorRef theError);
typedef void (*SpeechWordCFProcPtr)(SpeechChannel chan, SRefCon refCon, CFStringRef aString, CFRange wordRange);

typedef SpeechTextDoneProcPtr SpeechTextDoneUPP;
typedef SpeechDoneProcPtr SpeechDoneUPP;
typedef SpeechSyncProcPtr SpeechSyncUPP;
typedef SpeechErrorProcPtr SpeechErrorUPP;
typedef SpeechPhonemeProcPtr SpeechPhonemeUPP;
typedef SpeechWordProcPtr SpeechWordUPP;

SpeechTextDoneUPP NewSpeechTextDoneUPP(SpeechTextDoneProcPtr userRoutine);
SpeechDoneUPP NewSpeechDoneUPP(SpeechDoneProcPtr userRoutine);
SpeechSyncUPP NewSpeechSyncUPP(SpeechSyncProcPtr userRoutine);
SpeechErrorUPP NewSpeechErrorUPP(SpeechErrorProcPtr userRoutine);
SpeechPhonemeUPP NewSpeechPhonemeUPP(SpeechPhonemeProcPtr userRoutine);
SpeechWordUPP NewSpeechWordUPP(SpeechWordProcPtr userRoutine);
void DisposeSpeechTextDoneUPP(SpeechTextDoneUPP userUPP);
void DisposeSpeechDoneUPP(SpeechDoneUPP userUPP);
void DisposeSpeechSyncUPP(SpeechSyncUPP userUPP);
void DisposeSpeechErrorUPP(SpeechErrorUPP userUPP);
void DisposeSpeechPhonemeUPP(SpeechPhonemeUPP userUPP);
void DisposeSpeechWordUPP(SpeechWordUPP userUPP);
void InvokeSpeechTextDoneUPP(SpeechChannel chan, SRefCon refCon, const void **nextBuf,
	unsigned long *byteLen, SInt32 *controlFlags, SpeechTextDoneUPP userUPP);
void InvokeSpeechDoneUPP(SpeechChannel chan, SRefCon refCon, SpeechDoneUPP userUPP);
void InvokeSpeechSyncUPP(SpeechChannel chan, SRefCon refCon, OSType syncMessage, SpeechSyncUPP userUPP);
void InvokeSpeechErrorUPP(SpeechChannel chan, SRefCon refCon, OSErr theError, long bytePos, SpeechErrorUPP userUPP);
void InvokeSpeechPhonemeUPP(SpeechChannel chan, SRefCon refCon, SInt16 phonemeOpcode, SpeechPhonemeUPP userUPP);
void InvokeSpeechWordUPP(SpeechChannel chan, SRefCon refCon, unsigned long wordPos, UInt16 wordLen,
	SpeechWordUPP userUPP);

NumVersion SpeechManagerVersion(void);
OSErr MakeVoiceSpec(OSType creator, OSType id, VoiceSpec *voice);
OSErr CountVoices(SInt16 *numVoices);
OSErr GetIndVoice(SInt16 index, VoiceSpec *voice);
OSErr GetVoiceDescription(const VoiceSpec *voice, VoiceDescription *info, long infoLength);
OSErr GetVoiceInfo(const VoiceSpec *voice, OSType selector, void *voiceInfo);
OSErr NewSpeechChannel(VoiceSpec *voice, SpeechChannel *chan);
OSErr DisposeSpeechChannel(SpeechChannel chan);
OSErr SpeakString(ConstStr255Param textToBeSpoken);
OSErr SpeakText(SpeechChannel chan, const void *textBuf, unsigned long textBytes);
OSErr SpeakBuffer(SpeechChannel chan, const void *textBuf, unsigned long textBytes, SInt32 controlFlags);
OSErr StopSpeech(SpeechChannel chan);
OSErr StopSpeechAt(SpeechChannel chan, SInt32 whereToStop);
OSErr PauseSpeechAt(SpeechChannel chan, SInt32 whereToPause);
OSErr ContinueSpeech(SpeechChannel chan);
SInt16 SpeechBusy(void);
SInt16 SpeechBusySystemWide(void);
OSErr SetSpeechRate(SpeechChannel chan, Fixed rate);
OSErr GetSpeechRate(SpeechChannel chan, Fixed *rate);
OSErr SetSpeechPitch(SpeechChannel chan, Fixed pitch);
OSErr GetSpeechPitch(SpeechChannel chan, Fixed *pitch);
OSErr SetSpeechInfo(SpeechChannel chan, OSType selector, const void *speechInfo);
OSErr GetSpeechInfo(SpeechChannel chan, OSType selector, void *speechInfo);
OSErr TextToPhonemes(SpeechChannel chan, const void *textBuf, unsigned long textBytes, Handle phonemeBuf,
	long *phonemeBytes);
OSErr UseDictionary(SpeechChannel chan, Handle dictionary);

OSErr SpeakCFString(SpeechChannel chan, CFStringRef aString, CFDictionaryRef options);
OSErr CopySpeechProperty(SpeechChannel chan, CFStringRef property, CFTypeRef *object);
OSErr SetSpeechProperty(SpeechChannel chan, CFStringRef property, CFTypeRef object);
OSErr CopyPhonemesFromText(SpeechChannel chan, CFStringRef text, CFStringRef *phonemes);
OSErr UseSpeechDictionary(SpeechChannel chan, CFDictionaryRef speechDictionary);

/* SpeakCFString options */
extern const CFStringRef kSpeechNoEndingProsody;
extern const CFStringRef kSpeechNoSpeechInterrupt;
extern const CFStringRef kSpeechPreflightThenPause;

/* Properties */
extern const CFStringRef kSpeechStatusProperty;
extern const CFStringRef kSpeechErrorsProperty;
extern const CFStringRef kSpeechInputModeProperty;
extern const CFStringRef kSpeechCharacterModeProperty;
extern const CFStringRef kSpeechNumberModeProperty;
extern const CFStringRef kSpeechRateProperty;
extern const CFStringRef kSpeechPitchBaseProperty;
extern const CFStringRef kSpeechPitchModProperty;
extern const CFStringRef kSpeechVolumeProperty;
extern const CFStringRef kSpeechSynthesizerInfoProperty;
extern const CFStringRef kSpeechRecentSyncProperty;
extern const CFStringRef kSpeechPhonemeSymbolsProperty;
extern const CFStringRef kSpeechCurrentVoiceProperty;
extern const CFStringRef kSpeechCommandDelimiterProperty;
extern const CFStringRef kSpeechResetProperty;
extern const CFStringRef kSpeechOutputToFileURLProperty;
extern const CFStringRef kSpeechRefConProperty;
extern const CFStringRef kSpeechTextDoneCallBack;
extern const CFStringRef kSpeechSpeechDoneCallBack;
extern const CFStringRef kSpeechSyncCallBack;
extern const CFStringRef kSpeechPhonemeCallBack;
extern const CFStringRef kSpeechErrorCFCallBack;
extern const CFStringRef kSpeechWordCFCallBack;

/* Values and dictionary keys of the properties */
extern const CFStringRef kSpeechModeText;
extern const CFStringRef kSpeechModePhoneme;
extern const CFStringRef kSpeechModeNormal;
extern const CFStringRef kSpeechModeLiteral;
extern const CFStringRef kSpeechStatusOutputBusy;
extern const CFStringRef kSpeechStatusOutputPaused;
extern const CFStringRef kSpeechStatusNumberOfCharactersLeft;
extern const CFStringRef kSpeechStatusPhonemeCode;
extern const CFStringRef kSpeechErrorCount;
extern const CFStringRef kSpeechErrorOldest;
extern const CFStringRef kSpeechErrorOldestCharacterOffset;
extern const CFStringRef kSpeechErrorNewest;
extern const CFStringRef kSpeechErrorNewestCharacterOffset;
extern const CFStringRef kSpeechSynthesizerInfoIdentifier;
extern const CFStringRef kSpeechSynthesizerInfoVersion;
extern const CFStringRef kSpeechCommandPrefix;
extern const CFStringRef kSpeechCommandSuffix;
extern const CFStringRef kSpeechVoiceCreator;
extern const CFStringRef kSpeechVoiceID;
extern const CFStringRef kSpeechErrorCallbackSpokenString;
extern const CFStringRef kSpeechErrorCallbackCharacterOffset;

/* Exported for programs that name them. The property keys are refused; kSpeechModeTune
   is accepted as an input mode but does not change playback */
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

#ifdef __cplusplus
}
#endif

#endif
