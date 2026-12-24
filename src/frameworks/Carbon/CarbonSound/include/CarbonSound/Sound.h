/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

#ifndef _CARBONSOUND_SOUND_H
#define _CARBONSOUND_SOUND_H

#include <CoreServices/MacTypes.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Components.h>
#include <CarbonCore/FixMath.h>
#include <HIToolbox/Dialogs.h>

#ifdef __cplusplus
extern "C" {
#endif

// The Sound Manager structures use 2-byte packing, as in the public Sound.h.
#pragma pack(push, 2)

#define twelfthRootTwo 1.05946309435

enum {
  soundListRsrc                 = 'snd ',
  kSoundCodecInfoResourceType   = 'snfo'
};
enum {
  kSimpleBeepID                 = 1
};
enum {
  rate48khz                     = (int)0xBB800000,
  rate44khz                     = (int)0xAC440000,
  rate32khz                     = 0x7D000000,
  rate22050hz                   = 0x56220000,
  rate22khz                     = 0x56EE8BA3,
  rate16khz                     = 0x3E800000,
  rate11khz                     = 0x2B7745D1,
  rate11025hz                   = 0x2B110000,
  rate8khz                      = 0x1F400000
};
enum {
  sampledSynth                  = 5
};
enum {
  kMiddleC                      = 60
};
enum {
  kNoVolume                     = 0,
  kFullVolume                   = 0x0100
};
enum {
  stdQLength                    = 128
};
enum {
  dataOffsetFlag                = 0x8000
};
enum {
  kUseOptionalOutputDevice      = -1
};
enum {
  notCompressed                 = 0,
  fixedCompression              = -1,
  variableCompression           = -2
};
enum {
  twoToOne                      = 1,
  eightToThree                  = 2,
  threeToOne                    = 3,
  sixToOne                      = 4,
  sixToOnePacketSize            = 8,
  threeToOnePacketSize          = 16
};
enum {
  stateBlockSize                = 64,
  leftOverBlockSize             = 32
};
enum {
  firstSoundFormat              = 0x0001,
  secondSoundFormat             = 0x0002
};
enum {
  sysBeepDisable                = 0x0000,
  sysBeepEnable                 = (1 << 0),
  sysBeepSynchronous            = (1 << 1)
};
enum {
  unitTypeNoSelection           = 0xFFFF,
  unitTypeSeconds               = 0x0000
};
enum {
  stdSH                         = 0x00,
  extSH                         = 0xFF,
  cmpSH                         = 0xFE
};
enum {
  nullCmd                       = 0,
  quietCmd                      = 3,
  flushCmd                      = 4,
  reInitCmd                     = 5,
  waitCmd                       = 10,
  pauseCmd                      = 11,
  resumeCmd                     = 12,
  callBackCmd                   = 13,
  syncCmd                       = 14,
  availableCmd                  = 24,
  versionCmd                    = 25,
  volumeCmd                     = 46,
  getVolumeCmd                  = 47,
  clockComponentCmd             = 50,
  getClockComponentCmd          = 51,
  scheduledSoundCmd             = 52,
  linkSoundComponentsCmd        = 53,
  soundCmd                      = 80,
  bufferCmd                     = 81,
  rateMultiplierCmd             = 86,
  getRateMultiplierCmd          = 87
};
enum {
  initChanLeft                  = 0x0002,
  initChanRight                 = 0x0003,
  initNoInterp                  = 0x0004,
  initNoDrop                    = 0x0008,
  initMono                      = 0x0080,
  initStereo                    = 0x00C0,
  initMACE3                     = 0x0300,
  initMACE6                     = 0x0400,
  initPanMask                   = 0x0003,
  initSRateMask                 = 0x0030,
  initStereoMask                = 0x00C0,
  initCompMask                  = 0xFF00
};
enum {
  siActiveChannels              = 'chac',
  siActiveLevels                = 'lmac',
  siAGCOnOff                    = 'agc ',
  siAsync                       = 'asyn',
  siAVDisplayBehavior           = 'avdb',
  siChannelAvailable            = 'chav',
  siCompressionAvailable        = 'cmav',
  siCompressionFactor           = 'cmfa',
  siCompressionHeader           = 'cmhd',
  siCompressionNames            = 'cnam',
  siCompressionParams           = 'evaw',
  siCompressionSampleRate       = 'cprt',
  siCompressionChannels         = 'cpct',
  siCompressionOutputSampleRate = 'cort',
  siCompressionInputRateList    = 'crtl',
  siCompressionType             = 'comp',
  siCompressionConfiguration    = 'ccfg',
  siContinuous                  = 'cont',
  siDecompressionParams         = 'wave',
  siDecompressionConfiguration  = 'dcfg',
  siDeviceBufferInfo            = 'dbin',
  siDeviceConnected             = 'dcon',
  siDeviceIcon                  = 'icon',
  siDeviceName                  = 'name',
  siEQSpectrumBands             = 'eqsb',
  siEQSpectrumLevels            = 'eqlv',
  siEQSpectrumOnOff             = 'eqlo',
  siEQSpectrumResolution        = 'eqrs',
  siEQToneControlGain           = 'eqtg',
  siEQToneControlOnOff          = 'eqtc',
  siHardwareBalance             = 'hbal',
  siHardwareBalanceSteps        = 'hbls',
  siHardwareBass                = 'hbas',
  siHardwareBassSteps           = 'hbst',
  siHardwareBusy                = 'hwbs',
  siHardwareFormat              = 'hwfm',
  siHardwareMute                = 'hmut',
  siHardwareMuteNoPrefs         = 'hmnp',
  siHardwareTreble              = 'htrb',
  siHardwareTrebleSteps         = 'hwts',
  siHardwareVolume              = 'hvol',
  siHardwareVolumeSteps         = 'hstp',
  siHeadphoneMute               = 'pmut',
  siHeadphoneVolume             = 'pvol',
  siHeadphoneVolumeSteps        = 'hdst',
  siInputAvailable              = 'inav',
  siInputGain                   = 'gain',
  siInputSource                 = 'sour',
  siInputSourceNames            = 'snam',
  siLevelMeterOnOff             = 'lmet',
  siModemGain                   = 'mgai',
  siMonitorAvailable            = 'mnav',
  siMonitorSource               = 'mons',
  siNumberChannels              = 'chan',
  siOptionsDialog               = 'optd',
  siOSTypeInputSource           = 'inpt',
  siOSTypeInputAvailable        = 'inav',
  siOutputDeviceName            = 'onam',
  siPlayThruOnOff               = 'plth',
  siPostMixerSoundComponent     = 'psmx',
  siPreMixerSoundComponent      = 'prmx',
  siQuality                     = 'qual',
  siRateMultiplier              = 'rmul',
  siRecordingQuality            = 'qual',
  siSampleRate                  = 'srat',
  siSampleRateAvailable         = 'srav',
  siSampleSize                  = 'ssiz',
  siSampleSizeAvailable         = 'ssav',
  siSetupCDAudio                = 'sucd',
  siSetupModemAudio             = 'sumd',
  siSlopeAndIntercept           = 'flap',
  siSoundClock                  = 'sclk',
  siUseThisSoundClock           = 'sclc',
  siSpeakerMute                 = 'smut',
  siSpeakerVolume               = 'svol',
  siSSpCPULoadLimit             = '3dll',
  siSSpLocalization             = '3dif',
  siSSpSpeakerSetup             = '3dst',
  siStereoInputGain             = 'sgai',
  siSubwooferMute               = 'bmut',
  siTerminalType                = 'ttyp',
  siTwosComplementOnOff         = 'twos',
  siVendorProduct               = 'vpro',
  siVolume                      = 'volu',
  siVoxRecordInfo               = 'voxr',
  siVoxStopInfo                 = 'voxs',
  siWideStereo                  = 'wide',
  siSupportedExtendedFlags      = 'exfl',
  siRateConverterRollOffSlope   = 'rcdb',
  siOutputLatency               = 'olte',
  siHALAudioDeviceID            = 'hlid',
  siHALAudioDeviceUniqueID      = 'huid',
  siClientAcceptsVBR            = 'cvbr',
  siSourceIsExhausted           = 'srcx',
  siMediaContextID              = 'uuid',
  siCompressionMaxPacketSize    = 'cmxp',
  siAudioCodecPropertyValue     = 'spva',
  siAudioCodecPropertyInfo      = 'spin'
};
enum {
  siCloseDriver                 = 'clos',
  siInitializeDriver            = 'init',
  siPauseRecording              = 'paus',
  siUserInterruptProc           = 'user'
};
enum {
  kInvalidSource                = (int)0xFFFFFFFF,
  kNoSource                     = 'none',
  kCDSource                     = 'cd  ',
  kExtMicSource                 = 'emic',
  kSoundInSource                = 'sinj',
  kRCAInSource                  = 'irca',
  kTVFMTunerSource              = 'tvfm',
  kDAVInSource                  = 'idav',
  kIntMicSource                 = 'imic',
  kMediaBaySource               = 'mbay',
  kModemSource                  = 'modm',
  kPCCardSource                 = 'pcm ',
  kZoomVideoSource              = 'zvpc',
  kDVDSource                    = 'dvda',
  kMicrophoneArray              = 'mica'
};
enum {
  kNoSoundComponentType         = '****',
  kSoundComponentType           = 'sift',
  kSoundComponentPPCType        = 'nift',
  kRate8SubType                 = 'ratb',
  kRate16SubType                = 'ratw',
  kConverterSubType             = 'conv',
  kSndSourceSubType             = 'sour',
  kMixerType                    = 'mixr',
  kMixer8SubType                = 'mixb',
  kMixer16SubType               = 'mixw',
  kSoundInputDeviceType         = 'sinp',
  kWaveInSubType                = 'wavi',
  kWaveInSnifferSubType         = 'wisn',
  kSoundOutputDeviceType        = 'sdev',
  kClassicSubType               = 'clas',
  kASCSubType                   = 'asc ',
  kDSPSubType                   = 'dsp ',
  kAwacsSubType                 = 'awac',
  kGCAwacsSubType               = 'awgc',
  kSingerSubType                = 'sing',
  kSinger2SubType               = 'sng2',
  kWhitSubType                  = 'whit',
  kSoundBlasterSubType          = 'sbls',
  kWaveOutSubType               = 'wavo',
  kWaveOutSnifferSubType        = 'wosn',
  kDirectSoundSubType           = 'dsnd',
  kDirectSoundSnifferSubType    = 'dssn',
  kUNIXsdevSubType              = 'un1x',
  kUSBSubType                   = 'usb ',
  kBlueBoxSubType               = 'bsnd',
  kHALCustomComponentSubType    = 'halx',
  kSoundCompressor              = 'scom',
  kSoundDecompressor            = 'sdec',
  kAudioComponentType           = 'adio',
  kAwacsPhoneSubType            = 'hphn',
  kAudioVisionSpeakerSubType    = 'telc',
  kAudioVisionHeadphoneSubType  = 'telh',
  kPhilipsFaderSubType          = 'tvav',
  kSGSToneSubType               = 'sgs0',
  kSoundEffectsType             = 'snfx',
  kEqualizerSubType             = 'eqal',
  kSSpLocalizationSubType       = 'snd3'
};
enum {
  kSoundNotCompressed           = 'NONE',
  k8BitOffsetBinaryFormat       = 'raw ',
  k16BitBigEndianFormat         = 'twos',
  k16BitLittleEndianFormat      = 'sowt',
  kFloat32Format                = 'fl32',
  kFloat64Format                = 'fl64',
  k24BitFormat                  = 'in24',
  k32BitFormat                  = 'in32',
  k32BitLittleEndianFormat      = '23ni',
  kMACE3Compression             = 'MAC3',
  kMACE6Compression             = 'MAC6',
  kCDXA4Compression             = 'cdx4',
  kCDXA2Compression             = 'cdx2',
  kIMACompression               = 'ima4',
  kULawCompression              = 'ulaw',
  kALawCompression              = 'alaw',
  kMicrosoftADPCMFormat         = 0x6D730002,
  kDVIIntelIMAFormat            = 0x6D730011,
  kMicrosoftGSMCompression      = 0x6D730031,
  kDVAudioFormat                = 'dvca',
  kQDesignCompression           = 'QDMC',
  kQDesign2Compression          = 'QDM2',
  kQUALCOMMCompression          = 'Qclp',
  kOffsetBinary                 = k8BitOffsetBinaryFormat,
  kTwosComplement               = k16BitBigEndianFormat,
  kLittleEndianFormat           = k16BitLittleEndianFormat,
  kMPEGLayer3Format             = 0x6D730055,
  kFullMPEGLay3Format           = '.mp3',
  kVariableDurationDVAudioFormat = 'vdva',
  kMPEG4AudioFormat             = 'mp4a'
};
enum {
  k8BitRawIn                    = (1 << 0),
  k8BitTwosIn                   = (1 << 1),
  k16BitIn                      = (1 << 2),
  kStereoIn                     = (1 << 3),
  k8BitRawOut                   = (1 << 8),
  k8BitTwosOut                  = (1 << 9),
  k16BitOut                     = (1 << 10),
  kStereoOut                    = (1 << 11),
  kReverse                      = (1L << 16),
  kRateConvert                  = (1L << 17),
  kCreateSoundSource            = (1L << 18),
  kVMAwareness                  = (1L << 21),
  kHighQuality                  = (1L << 22),
  kNonRealTime                  = (1L << 23)
};
enum {
  kSoundCodecInfoFixedCompression = (1L << 0),
  kSoundCodecInfoVariableCompression = (1L << 1),
  kSoundCodecInfoHasRestrictedInputRates = (1L << 2),
  kSoundCodecInfoCanChangeOutputRate = (1L << 3),
  kSoundCodecInfoRequiresExternalFraming = (1L << 4),
  kSoundCodecInfoVariableDuration = (1L << 5)
};
enum {
  kSourcePaused                 = (1 << 0),
  kPassThrough                  = (1L << 16),
  kNoSoundComponentChain        = (1L << 17)
};
enum {
  kNoMixing                     = (1 << 0),
  kNoSampleRateConversion       = (1 << 1),
  kNoSampleSizeConversion       = (1 << 2),
  kNoSampleFormatConversion     = (1 << 3),
  kNoChannelConversion          = (1 << 4),
  kNoDecompression              = (1 << 5),
  kNoVolumeConversion           = (1 << 6),
  kNoRealtimeProcessing         = (1 << 7),
  kScheduledSource              = (1 << 8),
  kNonInterleavedBuffer         = (1 << 9),
  kNonPagingMixer               = (1 << 10),
  kSoundConverterMixer          = (1 << 11),
  kPagingMixer                  = (1 << 12),
  kVMAwareMixer                 = (1 << 13),
  kExtendedSoundData            = (1 << 14)
};
enum {
  kBestQuality                  = (1 << 0)
};
enum {
  kInputMask                    = 0x000000FF,
  kOutputMask                   = 0x0000FF00,
  kOutputShift                  = 8,
  kActionMask                   = 0x00FF0000,
  kSoundComponentBits           = 0x00FFFFFF
};
enum {
  kAudioFormatAtomType          = 'frma',
  kAudioEndianAtomType          = 'enda',
  kAudioVBRAtomType             = 'vbra',
  kAudioTerminatorAtomType      = 0
};
enum {
  kAVDisplayHeadphoneRemove     = 0,
  kAVDisplayHeadphoneInsert     = 1,
  kAVDisplayPlainTalkRemove     = 2,
  kAVDisplayPlainTalkInsert     = 3
};
enum {
  audioAllChannels              = 0,
  audioLeftChannel              = 1,
  audioRightChannel             = 2,
  audioUnmuted                  = 0,
  audioMuted                    = 1,
  audioDoesMono                 = (1L << 0),
  audioDoesStereo               = (1L << 1),
  audioDoesIndependentChannels  = (1L << 2)
};
enum {
  siCDQuality                   = 'cd  ',
  siBestQuality                 = 'best',
  siBetterQuality               = 'betr',
  siGoodQuality                 = 'good',
  siNoneQuality                 = 'none'
};
enum {
  siDeviceIsConnected           = 1,
  siDeviceNotConnected          = 0,
  siDontKnowIfConnected         = -1,
  siReadPermission              = 0,
  siWritePermission             = 1
};
enum {
  kSoundConverterDidntFillBuffer = (1 << 0),
  kSoundConverterHasLeftOverData = (1 << 1)
};
enum {
  kExtendedSoundSampleCountNotValid = 1L << 0,
  kExtendedSoundBufferSizeValid = 1L << 1,
  kExtendedSoundFrameSizesValid = 1L << 2,
  kExtendedSoundCommonFrameSizeValid = 1L << 3,
  kExtendedSoundExtensionsValid = 1L << 4,
  kExtendedSoundBufferFlagsValid = 1L << 5
};
enum {
  kExtendedSoundBufferIsDiscontinuous = 1L << 0,
  kExtendedSoundBufferIsFirstBuffer = 1L << 1
};
enum {
  kScheduledSoundDoScheduled    = 1 << 0,
  kScheduledSoundDoCallBack     = 1 << 1,
  kScheduledSoundExtendedHdr    = 1 << 2
};

enum {
	emptyCmd = 15
};

enum {
	squareWaveSynth = 1,
	waveTableSynth = 3,
	MACE3snthID = 11,
	MACE6snthID = 13
};

enum {
	initChan0 = 0x04,
	initChan1 = 0x05,
	initChan2 = 0x06,
	initChan3 = 0x07,
	waveInitChannelMask = 0x07,
	waveInitChannel0 = 0x04,
	waveInitChannel1 = 0x05,
	waveInitChannel2 = 0x06,
	waveInitChannel3 = 0x07
};

enum {
	k16BitNativeEndianFormat = 'sowt',
	k16BitNonNativeEndianFormat = 'twos'
};

typedef struct SndCommand SndCommand;
typedef struct SndChannel SndChannel;
typedef SndChannel* SndChannelPtr;

typedef void (*SndCallBackProcPtr)(SndChannelPtr chan, SndCommand* cmd);
typedef SndCallBackProcPtr SndCallBackUPP;

// Double buffering (SndPlayDoubleBuffer): the application's buffers of samples, which the Sound Manager plays one after the other,
// calling the application's double-back routine each time one has been played, so that it can fill that buffer again.
enum {
	dbBufferReady = 0x00000001,
	dbLastBuffer = 0x00000004
};

typedef struct SndDoubleBuffer SndDoubleBuffer;
typedef SndDoubleBuffer* SndDoubleBufferPtr;

typedef void (*SndDoubleBackProcPtr)(SndChannelPtr inSP, SndDoubleBufferPtr inDoubleBufferPtr);
typedef SndDoubleBackProcPtr SndDoubleBackUPP;

struct SndDoubleBuffer {
	SInt32 dbNumFrames; // frames of samples in dbSoundData
	SInt32 dbFlags; // dbBufferReady, dbLastBuffer
	SInt32 dbUserInfo[2]; // the application's own
	SInt8 dbSoundData[1];
};

struct SndDoubleBufferHeader {
	short dbhNumChannels; // 1 or 2
	short dbhSampleSize; // 8 (unsigned) or 16 (signed, big-endian) bits
	short dbhCompressionID; // 0: not compressed
	short dbhPacketSize;
	UnsignedFixed dbhSampleRate;
	SndDoubleBufferPtr dbhBufferPtr[2];
	SndDoubleBackUPP dbhDoubleBack;
};
typedef struct SndDoubleBufferHeader SndDoubleBufferHeader;
typedef SndDoubleBufferHeader* SndDoubleBufferHeaderPtr;

// The header of Sound Manager 3.0 and later for a dbhCompressionID of fixedCompression (or variableCompression)
struct SndDoubleBufferHeader2 {
	short dbhNumChannels;
	short dbhSampleSize;
	short dbhCompressionID;
	short dbhPacketSize;
	UnsignedFixed dbhSampleRate;
	SndDoubleBufferPtr dbhBufferPtr[2];
	SndDoubleBackUPP dbhDoubleBack;
	OSType dbhFormat;
};
typedef struct SndDoubleBufferHeader2 SndDoubleBufferHeader2;
typedef SndDoubleBufferHeader2* SndDoubleBufferHeader2Ptr;

struct SndCommand {
	unsigned short cmd;
	short param1;
	SInt32 param2;
};

struct SndChannel {
	SndChannelPtr nextChan;
	Ptr firstMod; // reserved for the Sound Manager
	SndCallBackUPP callBack;
	long userInfo;
	long wait; // internal use
	SndCommand cmdInProgress; // internal use
	short flags; // internal use
	short qLength;
	short qHead; // internal use
	short qTail; // internal use
	SndCommand queue[stdQLength];
};

struct SoundHeader {
	Ptr samplePtr; // NULL when the samples follow in sampleArea
	UInt32 length; // number of samples (bytes of 8-bit mono sound)
	UnsignedFixed sampleRate;
	UInt32 loopStart;
	UInt32 loopEnd;
	UInt8 encode;
	UInt8 baseFrequency;
	UInt8 sampleArea[1];
};
typedef struct SoundHeader SoundHeader;
typedef SoundHeader* SoundHeaderPtr;

typedef struct StateBlock {
	short stateVar[stateBlockSize];
} StateBlock;
typedef StateBlock* StateBlockPtr;

typedef struct LeftOverBlock {
	UInt32 count;
	SInt8 sampleArea[leftOverBlockSize];
} LeftOverBlock;
typedef LeftOverBlock* LeftOverBlockPtr;

struct CmpSoundHeader {
	Ptr samplePtr;
	UInt32 numChannels;
	UnsignedFixed sampleRate;
	UInt32 loopStart;
	UInt32 loopEnd;
	UInt8 encode;
	UInt8 baseFrequency;
	UInt32 numFrames;
	extended80 AIFFSampleRate;
	Ptr markerChunk;
	OSType format;
	UInt32 futureUse2;
	StateBlockPtr stateVars;
	LeftOverBlockPtr leftOverSamples;
	short compressionID;
	unsigned short packetSize;
	unsigned short snthID;
	unsigned short sampleSize;
	UInt8 sampleArea[1];
};
typedef struct CmpSoundHeader CmpSoundHeader;
typedef CmpSoundHeader* CmpSoundHeaderPtr;

struct ExtSoundHeader {
	Ptr samplePtr;
	UInt32 numChannels;
	UnsignedFixed sampleRate;
	UInt32 loopStart;
	UInt32 loopEnd;
	UInt8 encode;
	UInt8 baseFrequency;
	UInt32 numFrames;
	extended80 AIFFSampleRate;
	Ptr markerChunk;
	Ptr instrumentChunks;
	Ptr AESRecording;
	UInt16 sampleSize;
	UInt16 futureUse1;
	UInt32 futureUse2;
	UInt32 futureUse3;
	UInt32 futureUse4;
	UInt8 sampleArea[1];
};
typedef struct ExtSoundHeader ExtSoundHeader;
typedef ExtSoundHeader* ExtSoundHeaderPtr;

union SoundHeaderUnion {
	SoundHeader stdHeader;
	CmpSoundHeader cmpHeader;
	ExtSoundHeader extHeader;
};
typedef union SoundHeaderUnion SoundHeaderUnion;

struct SCStatus {
	UnsignedFixed scStartTime;
	UnsignedFixed scEndTime;
	UnsignedFixed scCurrentTime;
	Boolean scChannelBusy;
	Boolean scChannelDisposed;
	Boolean scChannelPaused;
	Boolean scUnused;
	UInt32 scChannelAttributes;
	long scCPULoad;
};
typedef struct SCStatus SCStatus;
typedef SCStatus* SCStatusPtr;

struct SMStatus {
	short smMaxCPULoad;
	short smNumChannels;
	short smCurCPULoad;
};
typedef struct SMStatus SMStatus;
typedef SMStatus* SMStatusPtr;

struct ModRef {
	unsigned short modNumber;
	long modInit;
};
typedef struct ModRef ModRef;

// The sound resource ("snd ") formats 1 and 2, in memory.
struct SndListResource {
	short format;
	short numModifiers;
	ModRef modifierPart[1];
	short numCommands;
	SndCommand commandPart[1];
	UInt8 dataPart[1];
};
typedef struct SndListResource SndListResource;
typedef SndListResource* SndListPtr;
typedef SndListPtr* SndListHandle;
typedef SndListHandle SndListHndl;

struct Snd2ListResource {
	short format;
	short refCount;
	short numCommands;
	SndCommand commandPart[1];
	UInt8 dataPart[1];
};
typedef struct Snd2ListResource Snd2ListResource;
typedef Snd2ListResource* Snd2ListPtr;
typedef Snd2ListPtr* Snd2ListHandle;

struct SoundInfoList {
	short count;
	Handle infoHandle;
};
typedef struct SoundInfoList SoundInfoList;
typedef SoundInfoList* SoundInfoListPtr;

struct AudioSelection {
	SInt32 unitType;
	UnsignedFixed selStart;
	UnsignedFixed selEnd;
};
typedef struct AudioSelection AudioSelection;
typedef AudioSelection* AudioSelectionPtr;

struct SoundComponentData {
	SInt32 flags;
	OSType format;
	short numChannels;
	short sampleSize;
	UnsignedFixed sampleRate;
	SInt32 sampleCount;
	Byte* buffer;
	SInt32 reserved;
};
typedef struct SoundComponentData SoundComponentData;
typedef SoundComponentData* SoundComponentDataPtr;

struct ExtendedSoundComponentData {
	SoundComponentData desc;
	SInt32 recordSize;
	SInt32 extendedFlags;
	SInt32 bufferSize;
	SInt32 frameCount;
	SInt32* frameSizesArray;
	SInt32 commonFrameSize;
	void* extensionsPtr;
	SInt32 extensionsSize;
	UInt32 bufferFlags;
	UInt32 bufferFlagsMask;
};
typedef struct ExtendedSoundComponentData ExtendedSoundComponentData;
typedef ExtendedSoundComponentData* ExtendedSoundComponentDataPtr;

typedef struct SoundParamBlock SoundParamBlock;
typedef SoundParamBlock* SoundParamBlockPtr;
typedef Boolean (*SoundParamProcPtr)(SoundParamBlockPtr* pb);
typedef SoundParamProcPtr SoundParamUPP;

struct SoundParamBlock {
	SInt32 recordSize;
	SoundComponentData desc;
	UnsignedFixed rateMultiplier;
	short leftVolume;
	short rightVolume;
	SInt32 quality;
	ComponentInstance filter;
	SoundParamUPP moreRtn;
	SoundParamUPP completionRtn;
	SInt32 refCon;
	short result;
};

struct CompressionInfo {
	SInt32 recordSize;
	OSType format;
	short compressionID;
	unsigned short samplesPerPacket;
	unsigned short bytesPerPacket;
	unsigned short bytesPerFrame;
	unsigned short bytesPerSample;
	unsigned short futureUse1;
};
typedef struct CompressionInfo CompressionInfo;
typedef CompressionInfo* CompressionInfoPtr;
typedef CompressionInfoPtr* CompressionInfoHandle;

struct SoundSlopeAndInterceptRecord {
	Float64 slope;
	Float64 intercept;
	Float64 minClip;
	Float64 maxClip;
};
typedef struct SoundSlopeAndInterceptRecord SoundSlopeAndInterceptRecord;
typedef SoundSlopeAndInterceptRecord* SoundSlopeAndInterceptPtr;

typedef struct OpaqueSoundConverter* SoundConverter;
typedef Boolean (*SoundConverterFillBufferDataProcPtr)(SoundComponentDataPtr* data, void* refCon);
typedef SoundConverterFillBufferDataProcPtr SoundConverterFillBufferDataUPP;

typedef struct OpaqueSoundSource* SoundSource;
typedef SoundSource* SoundSourcePtr;

struct AudioInfo {
	SInt32 capabilitiesFlags;
	SInt32 reserved;
	unsigned short numVolumeSteps;
};
typedef struct AudioInfo AudioInfo;
typedef AudioInfo* AudioInfoPtr;

struct LevelMeterInfo {
	short numChannels;
	UInt8 leftMeter;
	UInt8 rightMeter;
};
typedef struct LevelMeterInfo LevelMeterInfo;
typedef LevelMeterInfo* LevelMeterInfoPtr;

// Sound input parameter block.
typedef struct SPB SPB;
typedef SPB* SPBPtr;
typedef void (*SIInterruptProcPtr)(SPBPtr inParamPtr, Ptr dataBuffer, short peakAmplitude, long sampleSize);
typedef void (*SICompletionProcPtr)(SPBPtr inParamPtr);
typedef SIInterruptProcPtr SIInterruptUPP;
typedef SICompletionProcPtr SICompletionUPP;

struct SPB {
	long inRefNum;
	UInt32 count;
	UInt32 milliseconds;
	UInt32 bufferLength;
	Ptr bufferPtr;
	SICompletionUPP completionRoutine;
	SIInterruptUPP interruptRoutine;
	long userLong;
	OSErr error;
	long unused1;
};

typedef struct SndInputCmpParam SndInputCmpParam;
typedef SndInputCmpParam* SndInputCmpParamPtr;
typedef void (*SICCompletionProcPtr)(SndInputCmpParamPtr SICParmPtr);
struct SndInputCmpParam {
	SICCompletionProcPtr ioCompletion;
	SIInterruptProcPtr ioInterrupt;
	OSErr ioResult;
	short pad;
	UInt32 ioReqCount;
	UInt32 ioActCount;
	Ptr ioBuffer;
	Ptr ioMisc;
};

#pragma pack(pop)

SndCallBackUPP NewSndCallBackUPP(SndCallBackProcPtr userRoutine);
void DisposeSndCallBackUPP(SndCallBackUPP userUPP);
void InvokeSndCallBackUPP(SndChannelPtr chan, SndCommand* cmd, SndCallBackUPP userUPP);
SndDoubleBackUPP NewSndDoubleBackUPP(SndDoubleBackProcPtr userRoutine);
void DisposeSndDoubleBackUPP(SndDoubleBackUPP userUPP);
void InvokeSndDoubleBackUPP(SndChannelPtr inSP, SndDoubleBufferPtr inDoubleBufferPtr, SndDoubleBackUPP userUPP);
SoundParamUPP NewSoundParamUPP(SoundParamProcPtr userRoutine);
SoundConverterFillBufferDataUPP NewSoundConverterFillBufferDataUPP(SoundConverterFillBufferDataProcPtr userRoutine);
SIInterruptUPP NewSIInterruptUPP(SIInterruptProcPtr userRoutine);
SICompletionUPP NewSICompletionUPP(SICompletionProcPtr userRoutine);
void DisposeSoundParamUPP(SoundParamUPP userUPP);
void DisposeSoundConverterFillBufferDataUPP(SoundConverterFillBufferDataUPP userUPP);
void DisposeSIInterruptUPP(SIInterruptUPP userUPP);
void DisposeSICompletionUPP(SICompletionUPP userUPP);
Boolean InvokeSoundParamUPP(SoundParamBlockPtr* pb, SoundParamUPP userUPP);
Boolean InvokeSoundConverterFillBufferDataUPP(SoundComponentDataPtr* data, void* refCon, SoundConverterFillBufferDataUPP userUPP);
void InvokeSIInterruptUPP(SPBPtr inParamPtr, Ptr dataBuffer, short peakAmplitude, long sampleSize, SIInterruptUPP userUPP);
void InvokeSICompletionUPP(SPBPtr inParamPtr, SICompletionUPP userUPP);

OSErr SndNewChannel(SndChannelPtr* chan, short synth, long init, SndCallBackUPP userRoutine);
OSErr SndDisposeChannel(SndChannelPtr chan, Boolean quietNow);
OSErr SndDoCommand(SndChannelPtr chan, const SndCommand* cmd, Boolean noWait);
OSErr SndDoImmediate(SndChannelPtr chan, const SndCommand* cmd);
OSErr SndChannelStatus(SndChannelPtr chan, short theLength, SCStatus* theStatus);
OSErr SndPlayDoubleBuffer(SndChannelPtr chan, SndDoubleBufferHeaderPtr theParams);

NumVersion SndSoundManagerVersion(void);
OSErr SndManagerStatus(short theLength, SMStatusPtr theStatus);
void SndGetSysBeepState(short* sysBeepState);
OSErr SndSetSysBeepState(short sysBeepState);
// The speaker volume of the Sound Driver's interface, 0 (softest) to 7 (loudest) (Inside Macintosh volume II, the Sound Driver)
void GetSoundVol(short* level);
void SetSoundVol(short level);
OSErr GetSysBeepVolume(long* level);
OSErr SetSysBeepVolume(long level);
OSErr GetDefaultOutputVolume(long* level);
OSErr SetDefaultOutputVolume(long level);
OSErr GetSoundOutputInfo(Component outputDevice, OSType selector, void* infoPtr);
OSErr SetSoundOutputInfo(Component outputDevice, OSType selector, const void* infoPtr);
OSErr SoundManagerGetInfo(OSType selector, void* infoPtr);
OSErr SoundManagerSetInfo(OSType selector, const void* infoPtr);
OSErr SndGetInfo(SndChannelPtr chan, OSType selector, void* infoPtr);
OSErr SndSetInfo(SndChannelPtr chan, OSType selector, const void* infoPtr);
OSErr SndPlay(SndChannelPtr chan, SndListHandle sndHandle, Boolean async);

// Play from disk (Inside Macintosh: Sound, "Playing From Disk")
typedef void (*FilePlayCompletionProcPtr)(SndChannelPtr chan);
typedef FilePlayCompletionProcPtr FilePlayCompletionUPP;
FilePlayCompletionUPP NewFilePlayCompletionUPP(FilePlayCompletionProcPtr userRoutine);
void DisposeFilePlayCompletionUPP(FilePlayCompletionUPP userUPP);
void InvokeFilePlayCompletionUPP(SndChannelPtr chan, FilePlayCompletionUPP userUPP);
OSErr SndStartFilePlay(SndChannelPtr chan, short fRefNum, short resNum, long bufferSize, void* theBuffer, AudioSelectionPtr theSelection, FilePlayCompletionUPP theCompletion, Boolean async);
OSErr SndPauseFilePlay(SndChannelPtr chan);
OSErr SndStopFilePlay(SndChannelPtr chan, Boolean quietNow);
OSErr SndControl(short id, SndCommand* cmd);
OSErr SndAddModifier(SndChannelPtr chan, void* modifier, short id, long init);
OSErr GetSoundHeaderOffset(SndListHandle sndHandle, long* offset);
// Expansion of MACE 3:1 and 6:1 packets to 8-bit offset binary samples (cnt packets of the chosen channel give cnt * 6 bytes);
// the 128-byte state blocks are zeroed to start, may be NULL and inState may equal outState.
void Exp1to3(const void* inBuffer, void* outBuffer, unsigned long cnt, const void* inState, void* outState, unsigned long numChannels, unsigned long whichChannel);
// Compression of 8-bit offset binary samples to MACE 3:1 and 6:1 packets (cnt samples of the chosen channel). The host has no MACE encoder:
// these leave the output and the state blocks untouched, so that a program that imports them loads and a program that compresses gets no data
// (see SoundCompression.cpp).
void Comp3to1(const void* inBuffer, void* outBuffer, unsigned long cnt, const void* inState, void* outState, unsigned long numChannels, unsigned long whichChannel);
void Comp6to1(const void* inBuffer, void* outBuffer, unsigned long cnt, const void* inState, void* outState, unsigned long numChannels, unsigned long whichChannel);
void Exp1to6(const void* inBuffer, void* outBuffer, unsigned long cnt, const void* inState, void* outState, unsigned long numChannels, unsigned long whichChannel);
OSErr GetCompressionInfo(short compressionID, OSType format, short numChannels, short sampleSize, CompressionInfoPtr cp);
OSErr GetCompressionName(OSType compressionType, Str255 compressionName);
OSErr SetSoundPreference(OSType theType, Str255 name, Handle settings);
OSErr GetSoundPreference(OSType theType, Str255 name, Handle settings);
OSErr OpenMixerSoundComponent(SoundComponentDataPtr outputDescription, long outputFlags, ComponentInstance* mixerComponent);
OSErr CloseMixerSoundComponent(ComponentInstance ci);

OSErr SoundConverterOpen(const SoundComponentData* inputFormat, const SoundComponentData* outputFormat, SoundConverter* sc);
OSErr SoundConverterClose(SoundConverter sc);
OSErr SoundConverterGetBufferSizes(SoundConverter sc, unsigned long inputBytesTarget, unsigned long* inputFrames, unsigned long* inputBytes, unsigned long* outputBytes);
OSErr SoundConverterBeginConversion(SoundConverter sc);
OSErr SoundConverterConvertBuffer(SoundConverter sc, const void* inputPtr, unsigned long inputFrames, void* outputPtr, unsigned long* outputFrames, unsigned long* outputBytes);
OSErr SoundConverterEndConversion(SoundConverter sc, void* outputPtr, unsigned long* outputFrames, unsigned long* outputBytes);
OSErr SoundConverterGetInfo(SoundConverter sc, OSType selector, void* infoPtr);
OSErr SoundConverterSetInfo(SoundConverter sc, OSType selector, void* infoPtr);
OSErr SoundConverterFillBuffer(SoundConverter sc, SoundConverterFillBufferDataUPP fillBufferDataUPP, void* fillBufferDataRefCon, void* outputBuffer, unsigned long outputBufferByteSize, unsigned long* bytesWritten, unsigned long* framesWritten, unsigned long* outputFlags);

ComponentResult SoundComponentInitOutputDevice(ComponentInstance ti, long actions);
ComponentResult SoundComponentSetSource(ComponentInstance ti, SoundSource sourceID, ComponentInstance source);
ComponentResult SoundComponentGetSource(ComponentInstance ti, SoundSource sourceID, ComponentInstance* source);
ComponentResult SoundComponentGetSourceData(ComponentInstance ti, SoundComponentDataPtr* sourceData);
ComponentResult SoundComponentSetOutput(ComponentInstance ti, SoundComponentDataPtr requested, SoundComponentDataPtr* actual);
ComponentResult SoundComponentAddSource(ComponentInstance ti, SoundSource* sourceID);
ComponentResult SoundComponentRemoveSource(ComponentInstance ti, SoundSource sourceID);
ComponentResult SoundComponentGetInfo(ComponentInstance ti, SoundSource sourceID, OSType selector, void* infoPtr);
ComponentResult SoundComponentSetInfo(ComponentInstance ti, SoundSource sourceID, OSType selector, void* infoPtr);
ComponentResult SoundComponentStartSource(ComponentInstance ti, short count, SoundSource* sources);
ComponentResult SoundComponentStopSource(ComponentInstance ti, short count, SoundSource* sources);
ComponentResult SoundComponentPauseSource(ComponentInstance ti, short count, SoundSource* sources);
ComponentResult SoundComponentPlaySourceBuffer(ComponentInstance ti, SoundSource sourceID, SoundParamBlockPtr pb, long actions);

NumVersion SPBVersion(void);
OSErr SndRecord(ModalFilterUPP filterProc, Point corner, OSType quality, SndListHandle* sndHandle);
OSErr SPBSignInDevice(short deviceRefNum, ConstStr255Param deviceName);
OSErr SPBSignOutDevice(short deviceRefNum);
OSErr SPBGetIndexedDevice(short count, Str255 deviceName, Handle* deviceIconHandle);
OSErr SPBOpenDevice(ConstStr255Param deviceName, short permission, long* inRefNum);
OSErr SPBCloseDevice(long inRefNum);
OSErr SPBRecord(SPBPtr inParamPtr, Boolean asynchFlag);
OSErr SPBRecordToFile(short fRefNum, SPBPtr inParamPtr, Boolean asynchFlag);
OSErr SndRecordToFile(ModalFilterUPP filterProc, Point corner, OSType quality, short fRefNum);
OSErr SPBPauseRecording(long inRefNum);
OSErr SPBResumeRecording(long inRefNum);
OSErr SPBStopRecording(long inRefNum);
OSErr SPBGetRecordingStatus(long inRefNum, short* recordingStatus, short* meterLevel, unsigned long* totalSamplesToRecord, unsigned long* numberOfSamplesRecorded, unsigned long* totalMsecsToRecord, unsigned long* numberOfMsecsRecorded);
OSErr SPBGetDeviceInfo(long inRefNum, OSType infoType, void* infoData);
OSErr SPBSetDeviceInfo(long inRefNum, OSType infoType, void* infoData);
OSErr SPBMillisecondsToBytes(long inRefNum, long* milliseconds);
OSErr SPBBytesToMilliseconds(long inRefNum, long* byteCount);
OSErr SetupSndHeader(SndListHandle sndHandle, short numChannels, UnsignedFixed sampleRate, short sampleSize, OSType compressionType, short baseNote, unsigned long numBytes, short* headerLen);
OSErr SetupAIFFHeader(short fRefNum, short numChannels, UnsignedFixed sampleRate, short sampleSize, OSType compressionType, unsigned long numBytes, unsigned long numFrames);
OSErr ParseAIFFHeader(short fRefNum, SoundComponentData* sndInfo, unsigned long* numFrames, unsigned long* dataOffset);
OSErr ParseSndHeader(SndListHandle sndHandle, SoundComponentData* sndInfo, unsigned long* numFrames, unsigned long* dataOffset);

ComponentResult SndInputReadAsync(ComponentInstance self, SndInputCmpParamPtr SICParmPtr);
ComponentResult SndInputReadSync(ComponentInstance self, SndInputCmpParamPtr SICParmPtr);
ComponentResult SndInputPauseRecording(ComponentInstance self);
ComponentResult SndInputResumeRecording(ComponentInstance self);
ComponentResult SndInputStopRecording(ComponentInstance self);
ComponentResult SndInputGetStatus(ComponentInstance self, short* recordingStatus, unsigned long* totalSamplesToRecord, unsigned long* numberOfSamplesRecorded);
ComponentResult SndInputGetDeviceInfo(ComponentInstance self, OSType infoType, void* infoData);
ComponentResult SndInputSetDeviceInfo(ComponentInstance self, OSType infoType, void* infoData);
ComponentResult SndInputInitHardware(ComponentInstance self);

// Plays the alert sound and returns at once. The duration is not used.
void SysBeep(short duration);

#ifdef __cplusplus
}
#endif

#endif
