#ifndef AUDIOCONVERTERINTERNAL_H
#define AUDIOCONVERTERINTERNAL_H
#include "AudioConverter.h"
#include <stdint.h>

#if !defined(DARLING_NO_FFMPEG) || !DARLING_NO_FFMPEG
#include "ConsumableBuffer.h"
#include <fstream>
#include <vector>

extern "C" {
#include <libswresample/swresample.h>
#include <libavcodec/avcodec.h>
}
#endif

class PCMConverter;

class __attribute__((visibility("hidden"))) AudioConverter
{
	AudioConverter(const AudioStreamBasicDescription* inSourceFormat, const AudioStreamBasicDescription* inDestinationFormat);
public:
	static OSStatus create(const AudioStreamBasicDescription* inSourceFormat, const AudioStreamBasicDescription* inDestinationFormat, AudioConverter** out);
	~AudioConverter();

	void flush();
	// The callback of AudioConverterFillBuffer ended a read inside a packet: more data after that would be misaligned
	bool m_splitInput = false;
	UInt32 frameSize() const { return m_sourceFormat.mBytesPerFrame; }

	// Linear PCM to linear PCM is converted without FFmpeg
	PCMConverter* nativeConverter() const { return m_pcm; }
	
	OSStatus fillComplex(AudioConverterComplexInputDataProc dataProc, void* opaque, UInt32* ioOutputDataPacketSize, AudioBufferList *outOutputData, AudioStreamPacketDescription* outPacketDescription);
	
	OSStatus setProperty(AudioConverterPropertyID inPropertyID, UInt32 inPropertyDataSize, const void *inPropertyData);
	OSStatus getProperty(AudioConverterPropertyID inPropertyID, UInt32 *ioPropertyDataSize, void *outPropertyData);
	OSStatus getPropertyInfo(AudioConverterPropertyID inPropertyID, UInt32 *outSize, Boolean *outWritable);
#if !defined(DARLING_NO_FFMPEG) || !DARLING_NO_FFMPEG
private:
	static enum AVCodecID CACodecToAV(const AudioStreamBasicDescription* desc);
	static enum AVSampleFormat CACodecSampleFormat(const AudioStreamBasicDescription* desc);
	static uint32_t CAChannelCountToLayout(UInt32 numChannels);
	
	// Requests more data from the input callback
	OSStatus feedInput(AudioConverterComplexInputDataProc dataProc, void* opaque, UInt32& numDataPackets);
	
	// Setups the resampler context based on the PCM format in the frame
	void setupResampler(const AVFrame* frame);
	
	void allocateBuffers();
	void initEncoder();
	
	OSStatus feedDecoder(AudioConverterComplexInputDataProc dataProc, void* opaque, AVFrame* srcaudio);
	bool feedEncoder();
	void drainDecoder();
	int resample(const uint8_t** input, int samples);
#endif
private:
	AudioStreamBasicDescription m_sourceFormat, m_destinationFormat;
	PCMConverter* m_pcm = nullptr;
#if !defined(DARLING_NO_FFMPEG) || !DARLING_NO_FFMPEG
	UInt32 m_inputChannelLayout, m_outputChannelLayout;
	AVSampleFormat m_targetFormat;
	AVCodecContext* m_decoder;
	AVCodecContext* m_encoder;
	AVPacket m_avpkt, m_avpktOut;
	UInt32 m_avpktOutUsed = 0;

	AVFrame* m_audioFrame = nullptr;
	ConsumableBuffer m_audioFramePrebuf;

	SwrContext* m_resampler = nullptr;
	UInt32 m_outBitRate = 128000;
	bool m_decoderNeedsCookie = false;
	// Formats whose decoder takes one packet per call (QDesign Music): the packet size, and the rest of the data of the
	// input callback not yet handed over
	UInt32 m_inputPacketBytes = 0;
	const uint8_t* m_inputPending = nullptr;
	size_t m_inputPendingSize = 0;
	std::vector<uint8_t> m_inputPacket;
	bool m_encoderInitialized = false;
	bool m_inputEnded = false;
	bool m_encoderDraining = false;
	const AVCodec* m_codecIn = nullptr;
	const AVCodec* m_codecOut = nullptr;

#ifdef DEBUG_AUDIOCONVERTER
	std::ofstream m_resamplerInput, m_resamplerOutput, m_encoderOutput;
#endif
#endif
};

#endif


