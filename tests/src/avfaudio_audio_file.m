// CFLAGS: -framework Foundation -framework AVFAudio -framework AudioToolbox -framework CoreAudio
// Copyright (C) 2026 Darling Developers
//
// AVAudioFile, as described on its pages (https://developer.apple.com/documentation/avfaudio/avaudiofile):
//  - a file opens in the standard format unless another is asked for, at the file's sample rate;
//  - the type of a new file follows from the extension, and an existing file is overwritten;
//  - a write takes frameLength frames, a read sets frameLength, both move framePosition;
//  - after close, reads and writes fail with kAudio_FileNotFoundError.
// Cases marked GUESS pin choices that the pages leave open (see AVAudioFile.m).
// Prints PASS, or the failures with a non-zero exit status.
#import <AVFAudio/AVFAudio.h>
#import <AudioToolbox/AudioToolbox.h>
#include <math.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { FRAMES = 5000 };

static float sample(int channel, int64_t frame)
{
	return 0.5f * sinf(frame * 0.01f * (channel + 1));
}

static NSURL* fileNamed(NSString* name)
{
	return [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
		[NSString stringWithFormat:@"avaudiofile-%d-%@", getpid(), name]]];
}

static NSDictionary* pcm(int bits, BOOL isFloat)
{
	return @{ AVFormatIDKey: @(kAudioFormatLinearPCM), AVSampleRateKey: @22050, AVNumberOfChannelsKey: @2,
		AVLinearPCMBitDepthKey: @(bits), AVLinearPCMIsFloatKey: @(isFloat) };
}

static BOOL writeFrames(AVAudioFile* file, int from, int count, NSError** error)
{
	AVAudioPCMBuffer* buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:file.processingFormat frameCapacity:count + 10] autorelease];
	buffer.frameLength = count;
	for (int c = 0; c < 2; c++)
		for (int i = 0; i < count; i++)
			buffer.floatChannelData[c][i * buffer.stride] = sample(c, from + i);
	return [file writeFromBuffer:buffer error:error];
}

static BOOL matches(AVAudioPCMBuffer* buffer, int64_t from, float tolerance)
{
	for (int c = 0; c < 2; c++)
		for (AVAudioFrameCount i = 0; i < buffer.frameLength; i++)
			if (!(fabsf(buffer.floatChannelData[c][i * buffer.stride] - sample(c, from + i)) <= tolerance))
			{
				printf("channel %d frame %lld is %f, not %f\n", c, (long long) from + i,
					buffer.floatChannelData[c][i * buffer.stride], sample(c, from + i));
				return NO;
			}
	return YES;
}

static void testRoundTrip(NSString* name, NSDictionary* settings, AudioFileTypeID type, float tolerance)
{
	printf("== %s\n", name.UTF8String);
	NSURL* url = fileNamed(name);
	NSError* error = nil;
	[[NSData dataWithBytes:"old contents" length:12] writeToURL:url atomically:NO];

	AVAudioFile* file = [[AVAudioFile alloc] initForWriting:url settings:settings error:&error];
	CHECK(file != nil && error == nil);
	if (!file)
		return;
	CHECK(file.isOpen);
	CHECK([file.url isEqual:url]);
	CHECK(file.processingFormat.isStandard && file.processingFormat.sampleRate == 22050 && file.processingFormat.channelCount == 2);
	CHECK(file.length == 0 && file.framePosition == 0);
	CHECK(writeFrames(file, 0, 3000, &error));
	CHECK(file.framePosition == 3000);
	CHECK(writeFrames(file, 3000, FRAMES - 3000, &error));
	CHECK(file.framePosition == FRAMES && file.length == FRAMES);
	[file close];
	CHECK(!file.isOpen && file.length == FRAMES);
	error = nil;
	CHECK(!writeFrames(file, 0, 10, &error) && error.code == kAudio_FileNotFoundError);
	[file release];

	AudioFileID raw = NULL;
	AudioFileTypeID actual = 0;
	UInt32 size = sizeof(actual);
	CHECK(AudioFileOpenURL((CFURLRef) url, kAudioFileReadPermission, 0, &raw) == noErr);
	CHECK(AudioFileGetProperty(raw, kAudioFilePropertyFileFormat, &size, &actual) == noErr && actual == type);
	if (raw)
		AudioFileClose(raw);

	file = [[AVAudioFile alloc] initForReading:url error:&error];
	CHECK(file != nil);
	CHECK(file.length == FRAMES && file.framePosition == 0);
	CHECK(file.processingFormat.isStandard);
	CHECK(file.fileFormat.streamDescription->mBitsPerChannel == [settings[AVLinearPCMBitDepthKey] unsignedIntValue]);
	CHECK(file.fileFormat.isInterleaved);

	AVAudioPCMBuffer* buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:file.processingFormat frameCapacity:2000] autorelease];
	int64_t position = 0;
	while (file.framePosition < file.length)
	{
		CHECK([file readIntoBuffer:buffer error:&error]);
		CHECK(buffer.frameLength == (AVAudioFrameCount) MIN(2000, FRAMES - position));
		CHECK(matches(buffer, position, tolerance));
		if (buffer.frameLength == 0)
			break;
		position += buffer.frameLength;
		CHECK(file.framePosition == position);
	}
	CHECK(position == FRAMES);
	// GUESS: a read at the end succeeds and gives nothing.
	CHECK([file readIntoBuffer:buffer error:&error] && buffer.frameLength == 0);

	file.framePosition = 1234;
	CHECK(file.framePosition == 1234);
	CHECK([file readIntoBuffer:buffer frameCount:100 error:&error]);
	CHECK(buffer.frameLength == 100 && file.framePosition == 1334 && matches(buffer, 1234, tolerance));
	[file close];
	error = nil;
	CHECK(![file readIntoBuffer:buffer error:&error] && error.code == kAudio_FileNotFoundError);
	[file release];
	unlink(url.path.fileSystemRepresentation);
}

static void testInterleaved(void)
{
	NSURL* url = fileNamed(@"interleaved.wav");
	NSError* error = nil;
	AVAudioFile* file = [[AVAudioFile alloc] initForWriting:url settings:pcm(16, NO) commonFormat:AVAudioPCMFormatFloat32
		interleaved:YES error:&error];
	CHECK(file.processingFormat.isInterleaved);
	CHECK(writeFrames(file, 0, FRAMES, &error));
	[file release]; // closes the file

	file = [[AVAudioFile alloc] initForReading:url commonFormat:AVAudioPCMFormatFloat32 interleaved:YES error:&error];
	AVAudioPCMBuffer* buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:file.processingFormat frameCapacity:FRAMES] autorelease];
	CHECK([file readIntoBuffer:buffer error:&error] && buffer.frameLength == FRAMES && matches(buffer, 0, 0.0001f));
	[file release];

	file = [[AVAudioFile alloc] initForReading:url commonFormat:AVAudioPCMFormatInt16 interleaved:NO error:&error];
	buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:file.processingFormat frameCapacity:FRAMES] autorelease];
	CHECK([file readIntoBuffer:buffer error:&error] && buffer.frameLength == FRAMES);
	CHECK(abs(buffer.int16ChannelData[1][100] - (int) (sample(1, 100) * 32768)) <= 2);
	[file release];
	unlink(url.path.fileSystemRepresentation);
}

// A processing format's own settings: its byte order is not the one of these files.
static void testNativeSettings(void)
{
	AVAudioFormat* format = [[[AVAudioFormat alloc] initWithCommonFormat:AVAudioPCMFormatInt16 sampleRate:22050 channels:2
		interleaved:NO] autorelease];
	testRoundTrip(@"native.aiff", format.settings, kAudioFileAIFFType, 0.0001f);
	format = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:22050 channels:2] autorelease];
	testRoundTrip(@"native.aifc", format.settings, kAudioFileAIFCType, 0.000001f);
}

static void testChannels(void)
{
	NSURL* url = fileNamed(@"surround.wav");
	NSError* error = nil;
	AudioChannelLayout layout = { kAudioChannelLayoutTag_MPEG_5_1_A };
	NSMutableDictionary* settings = [[pcm(16, NO) mutableCopy] autorelease];
	settings[AVNumberOfChannelsKey] = @6;
	settings[AVChannelLayoutKey] = [NSData dataWithBytes:&layout length:sizeof(layout)];
	AVAudioFile* file = [[AVAudioFile alloc] initForWriting:url settings:settings error:&error];
	CHECK(file.processingFormat.channelCount == 6);
	AVAudioPCMBuffer* buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:file.processingFormat frameCapacity:50] autorelease];
	buffer.frameLength = 50;
	buffer.floatChannelData[5][49] = 0.5f;
	CHECK([file writeFromBuffer:buffer error:&error]);
	[file release];

	file = [[AVAudioFile alloc] initForReading:url error:&error];
	CHECK(file.fileFormat.channelLayout.channelCount == 6);
	CHECK(file.processingFormat.channelLayout.channelCount == 6);
	CHECK(file.fileFormat.channelLayout.layout->mChannelLayoutTag == kAudioChannelLayoutTag_MPEG_5_1_A);
	buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:file.processingFormat frameCapacity:50] autorelease];
	CHECK([file readIntoBuffer:buffer error:&error] && buffer.frameLength == 50);
	CHECK(fabsf(buffer.floatChannelData[5][49] - 0.5f) < 0.0001f && buffer.floatChannelData[4][49] == 0);
	[file release];

	settings = [[pcm(16, NO) mutableCopy] autorelease];
	settings[AVNumberOfChannelsKey] = @1;
	file = [[AVAudioFile alloc] initForWriting:url settings:settings error:&error];
	CHECK(file.processingFormat.channelCount == 1 && file.length == 0);
	buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:file.processingFormat frameCapacity:50] autorelease];
	buffer.frameLength = 50;
	buffer.floatChannelData[0][49] = -0.25f;
	CHECK([file writeFromBuffer:buffer error:&error]);
	[file release];
	file = [[AVAudioFile alloc] initForReading:url error:&error];
	buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:file.processingFormat frameCapacity:50] autorelease];
	CHECK([file readIntoBuffer:buffer error:&error] && buffer.frameLength == 50 && file.length == 50);
	CHECK(fabsf(buffer.floatChannelData[0][49] + 0.25f) < 0.0001f);
	[file release];
	unlink(url.path.fileSystemRepresentation);
}

// A file that cannot be created leaves what was there.
static void testKeepsExisting(NSString* name, NSDictionary* settings, AVAudioCommonFormat common)
{
	NSURL* url = fileNamed(name);
	NSData* old = [NSData dataWithBytes:"old contents" length:12];
	NSError* error = nil;
	[old writeToURL:url atomically:NO];
	CHECK([[AVAudioFile alloc] initForWriting:url settings:settings commonFormat:common interleaved:NO error:&error] == nil && error != nil);
	CHECK([[NSData dataWithContentsOfURL:url] isEqual:old]);
	unlink(url.path.fileSystemRepresentation);
}

static void testErrors(void)
{
	NSError* error = nil;
	CHECK([[AVAudioFile alloc] initForReading:fileNamed(@"missing.wav") error:&error] == nil && error != nil);
	CHECK([[AVAudioFile alloc] initForReading:fileNamed(@"missing.wav") error:NULL] == nil);
	error = nil;
	CHECK([[AVAudioFile alloc] initForWriting:fileNamed(@"x.unknown") settings:pcm(16, NO) error:&error] == nil && error != nil);
	error = nil;
	CHECK([[AVAudioFile alloc] initForWriting:fileNamed(@"x.wav") settings:@{} error:&error] == nil && error != nil);

	testKeepsExisting(@"bits.wav", pcm(20, NO), AVAudioPCMFormatFloat32);
	testKeepsExisting(@"float.aiff", pcm(32, YES), AVAudioPCMFormatFloat32);
	testKeepsExisting(@"common.wav", pcm(16, NO), AVAudioOtherFormat);
	testKeepsExisting(@"type.mp3", pcm(16, NO), AVAudioPCMFormatFloat32);

	NSURL* url = fileNamed(@"errors.caf");
	AVAudioFile* file = [[AVAudioFile alloc] initForWriting:url settings:pcm(32, YES) error:&error];
	AVAudioFormat* other = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:8000 channels:2] autorelease];
	AVAudioPCMBuffer* buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:other frameCapacity:10] autorelease];
	buffer.frameLength = 10;
	error = nil;
	// GUESS: a buffer in another format is an error.
	CHECK(![file writeFromBuffer:buffer error:&error] && error != nil);
	CHECK(file.framePosition == 0);
	[file release];
	unlink(url.path.fileSystemRepresentation);
}

int main(void)
{
	@autoreleasepool {
		testRoundTrip(@"int16.wav", pcm(16, NO), kAudioFileWAVEType, 0.0001f);
		testRoundTrip(@"int8.wav", pcm(8, NO), kAudioFileWAVEType, 0.02f);
		testRoundTrip(@"float.wav", pcm(32, YES), kAudioFileWAVEType, 0.000001f);
		testRoundTrip(@"int24.AIFF", pcm(24, NO), kAudioFileAIFFType, 0.00001f);
		testRoundTrip(@"float.aifc", pcm(32, YES), kAudioFileAIFCType, 0.000001f);
		testRoundTrip(@"float.caf", pcm(32, YES), kAudioFileCAFType, 0.000001f);
		NSMutableDictionary* planar = [[pcm(32, YES) mutableCopy] autorelease];
		planar[AVLinearPCMIsNonInterleaved] = @YES;
		testRoundTrip(@"planar.caf", planar, kAudioFileCAFType, 0.000001f);
		NSMutableDictionary* named = [[pcm(16, NO) mutableCopy] autorelease];
		named[AVAudioFileTypeKey] = @(kAudioFileWAVEType);
		testRoundTrip(@"named.sound", named, kAudioFileWAVEType, 0.0001f);
		testNativeSettings();
		testInterleaved();
		testChannels();
		testErrors();
	}
	printf(g_failures ? "%d failure(s)\n" : "PASS\n", g_failures);
	return g_failures != 0;
}
