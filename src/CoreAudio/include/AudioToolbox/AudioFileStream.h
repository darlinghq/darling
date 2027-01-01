// Copyright (C) 2026 Lubos Dolezel

#ifndef AUDIOFILESTREAM_H
#define AUDIOFILESTREAM_H

#include <AudioToolbox/AudioFile.h>
#include <AudioToolbox/AudioFormat.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 AudioFileStreamPropertyFlags;
enum {
	kAudioFileStreamPropertyFlag_PropertyIsCached = 1,
	kAudioFileStreamPropertyFlag_CacheProperty = 2
};

typedef UInt32 AudioFileStreamParseFlags;
enum {
	kAudioFileStreamParseFlag_Discontinuity = 1
};

typedef UInt32 AudioFileStreamSeekFlags;
enum {
	kAudioFileStreamSeekFlag_OffsetIsEstimated = 1
};

typedef UInt32 AudioFileStreamPropertyID;
typedef struct OpaqueAudioFileStreamID *AudioFileStreamID;

typedef void (*AudioFileStream_PropertyListenerProc)(
	void *inClientData,
	AudioFileStreamID inAudioFileStream,
	AudioFileStreamPropertyID inPropertyID,
	AudioFileStreamPropertyFlags *ioFlags);

typedef void (*AudioFileStream_PacketsProc)(
	void *inClientData,
	UInt32 inNumberBytes,
	UInt32 inNumberPackets,
	const void *inInputData,
	AudioStreamPacketDescription *inPacketDescriptions);

enum {
	kAudioFileStreamError_UnsupportedFileType = 'typ?',
	kAudioFileStreamError_UnsupportedDataFormat = 'fmt?',
	kAudioFileStreamError_UnsupportedProperty = 'pty?',
	kAudioFileStreamError_BadPropertySize = '!siz',
	kAudioFileStreamError_NotOptimized = 'optm',
	kAudioFileStreamError_InvalidPacketOffset = 'pck?',
	kAudioFileStreamError_InvalidFile = 'dta?',
	kAudioFileStreamError_ValueUnknown = 'unk?',
	kAudioFileStreamError_DataUnavailable = 'more',
	kAudioFileStreamError_IllegalOperation = 'nope',
	kAudioFileStreamError_UnspecifiedError = 'wht?',
	kAudioFileStreamError_DiscontinuityCantRecover = 'dsc!'
};

enum {
	kAudioFileStreamProperty_ReadyToProducePackets = 'redy',
	kAudioFileStreamProperty_FileFormat = 'ffmt',
	kAudioFileStreamProperty_DataFormat = 'dfmt',
	kAudioFileStreamProperty_FormatList = 'flst',
	kAudioFileStreamProperty_MagicCookieData = 'mgic',
	kAudioFileStreamProperty_AudioDataByteCount = 'bcnt',
	kAudioFileStreamProperty_AudioDataPacketCount = 'pcnt',
	kAudioFileStreamProperty_MaximumPacketSize = 'psze',
	kAudioFileStreamProperty_DataOffset = 'doff',
	kAudioFileStreamProperty_ChannelLayout = 'cmap',
	kAudioFileStreamProperty_PacketToFrame = 'pkfr',
	kAudioFileStreamProperty_FrameToPacket = 'frpk',
	kAudioFileStreamProperty_PacketTableInfo = 'pnfo',
	kAudioFileStreamProperty_PacketSizeUpperBound = 'pkub',
	kAudioFileStreamProperty_BitRate = 'brat'
};

extern OSStatus
AudioFileStreamOpen(void *inClientData,
	AudioFileStream_PropertyListenerProc inPropertyListenerProc,
	AudioFileStream_PacketsProc inPacketsProc,
	AudioFileTypeID inFileTypeHint,
	AudioFileStreamID _Nullable * _Nonnull outAudioFileStream);

extern OSStatus
AudioFileStreamParseBytes(AudioFileStreamID inAudioFileStream,
	UInt32 inDataByteSize,
	const void *inData,
	AudioFileStreamParseFlags inFlags);

extern OSStatus
AudioFileStreamSeek(AudioFileStreamID inAudioFileStream,
	SInt64 inPacketOffset,
	SInt64 *outDataByteOffset,
	AudioFileStreamSeekFlags *ioFlags);

extern OSStatus
AudioFileStreamGetPropertyInfo(AudioFileStreamID inAudioFileStream,
	AudioFileStreamPropertyID inPropertyID,
	UInt32 * _Nullable outPropertyDataSize,
	Boolean * _Nullable outWritable);

extern OSStatus
AudioFileStreamGetProperty(AudioFileStreamID inAudioFileStream,
	AudioFileStreamPropertyID inPropertyID,
	UInt32 *ioPropertyDataSize,
	void *outPropertyData);

extern OSStatus
AudioFileStreamSetProperty(AudioFileStreamID inAudioFileStream,
	AudioFileStreamPropertyID inPropertyID,
	UInt32 inPropertyDataSize,
	const void *inPropertyData);

extern OSStatus
AudioFileStreamClose(AudioFileStreamID inAudioFileStream);

#ifdef __cplusplus
}
#endif

#endif
