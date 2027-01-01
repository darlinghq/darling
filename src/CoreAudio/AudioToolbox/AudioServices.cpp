/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include <AudioToolbox/AudioServices.h>
#include <AudioToolbox/AudioQueue.h>
#include <AudioToolbox/ExtendedAudioFile.h>
#include <CarbonCore/MacErrors.h>
#include <CoreAudio/CoreAudioTypes.h>
#include <limits.h>
#include <unistd.h>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>
#ifdef __BLOCKS__
#include <Block.h>
#include <dispatch/dispatch.h>
#endif

namespace {

struct Sound {
	AudioStreamBasicDescription format = {};
	std::vector<SInt16> samples;
};

struct Completion {
	CFRunLoopRef loop;
	CFRunLoopSourceRef source;
	AudioServicesSystemSoundCompletionProc proc;
	void* data;
	uintptr_t token;
	size_t ready = 0;
};

struct Sounds {
	std::mutex lock;
	std::unordered_map<SystemSoundID, std::shared_ptr<Sound>> files;
	std::unordered_map<SystemSoundID, Completion> completions;
	SystemSoundID nextID = kSystemSoundID_UserPreferredAlert + 1;
	uintptr_t nextToken = 0;
	bool alertPlaying = false;
};

Sounds& sounds()
{
	// Playback can outlive the thread that requested it.
	static auto* state = new Sounds;
	return *state;
}

AudioStreamBasicDescription pcmFormat(Float64 rate, UInt32 channels)
{
	AudioStreamBasicDescription format = {};
	format.mSampleRate = rate;
	format.mFormatID = kAudioFormatLinearPCM;
	format.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked | kAudioFormatFlagsNativeEndian;
	format.mBytesPerPacket = format.mBytesPerFrame = channels * sizeof(SInt16);
	format.mFramesPerPacket = 1;
	format.mChannelsPerFrame = channels;
	format.mBitsPerChannel = 16;
	return format;
}

std::shared_ptr<Sound> alertSound()
{
	// This is the falling two-note alert used by the Sound Manager.
	const unsigned rate = 22050, noteFrames = rate * 15 / 100;
	auto sound = std::make_shared<Sound>();
	sound->format = pcmFormat(rate, 1);
	sound->samples.resize(2 * noteFrames);
	for (unsigned i = 0; i < sound->samples.size(); ++i) {
		double position = i % noteFrames;
		double frequency = i < noteFrames ? 880.0 : 660.0;
		double level = 0.4 * (1.0 - position / noteFrames);
		sound->samples[i] = static_cast<SInt16>(32767 * level * std::sin(2 * M_PI * frequency * position / rate));
	}
	return sound;
}

bool isAudioFile(ExtAudioFileRef file)
{
	AudioFileID audioFile = nullptr;
	UInt32 size = sizeof(audioFile);
	if (ExtAudioFileGetProperty(file, kExtAudioFileProperty_AudioFile, &size, &audioFile) != noErr)
		return false;
	AudioFileTypeID type = 0;
	size = sizeof(type);
	OSStatus status = AudioFileGetProperty(audioFile, kAudioFilePropertyFileFormat, &size, &type);
	return status == noErr && (type == kAudioFileAIFFType || type == kAudioFileAIFCType || type == kAudioFileWAVEType ||
		type == kAudioFileCAFType);
}

bool readSamples(ExtAudioFileRef file, Sound& sound)
{
	AudioStreamBasicDescription format = {};
	UInt32 size = sizeof(format);
	// macOS 10.14.4 registers 6 channels and 384 kHz (black-box observation). GUESS: the upper limits.
	if (ExtAudioFileGetProperty(file, kExtAudioFileProperty_FileDataFormat, &size, &format) != noErr ||
		format.mChannelsPerFrame < 1 || format.mChannelsPerFrame > 8 ||
		!std::isfinite(format.mSampleRate) || format.mSampleRate < 1 || format.mSampleRate > 384000)
		return false;

	// System sounds are short clips. Check both the reported and decoded frame counts.
	sound.format = pcmFormat(format.mSampleRate, format.mChannelsPerFrame);
	SInt64 maxFrames = 30 * format.mSampleRate, reportedFrames = 0;
	size = sizeof(reportedFrames);
	if (ExtAudioFileGetProperty(file, kExtAudioFileProperty_FileLengthFrames, &size, &reportedFrames) == noErr &&
		reportedFrames > maxFrames)
		return false;
	if (ExtAudioFileSetProperty(file, kExtAudioFileProperty_ClientDataFormat, sizeof(sound.format),
		&sound.format) != noErr)
		return false;

	UInt32 channels = sound.format.mChannelsPerFrame;
	std::vector<SInt16> samples(4096 * channels);
	// Bound the memory of one sound, which a 32-bit process has to be able to hold.
	const size_t maxSamples = 32 * 1024 * 1024;
	for (;;) {
		UInt32 frames = 4096;
		AudioBufferList buffer = { 1, { { channels, frames * channels * static_cast<UInt32>(sizeof(SInt16)), samples.data() } } };
		if (ExtAudioFileRead(file, &frames, &buffer) != noErr ||
			frames > 4096 || sound.samples.size() / channels + frames > static_cast<UInt64>(maxFrames) ||
			sound.samples.size() + frames * channels > maxSamples)
			return false;
		if (!frames)
			return !sound.samples.empty();
		sound.samples.insert(sound.samples.end(), samples.begin(), samples.begin() + frames * channels);
	}
}

void returnedBuffer(void*, AudioQueueRef, AudioQueueBufferRef)
{
	// Each playback enqueues one buffer. The queue drains it without a refill.
}

void playSamples(const Sound& sound)
{
	AudioQueueRef queue;
	if (AudioQueueNewOutput(&sound.format, returnedBuffer, nullptr, nullptr, nullptr, 0, &queue) != noErr)
		return;
	UInt32 bytes = sound.samples.size() * sizeof(SInt16);
	AudioQueueBufferRef buffer;
	if (AudioQueueAllocateBuffer(queue, bytes, &buffer) == noErr) {
		std::memcpy(buffer->mAudioData, sound.samples.data(), bytes);
		buffer->mAudioDataByteSize = bytes;
		if (AudioQueueEnqueueBuffer(queue, buffer, 0, nullptr) == noErr &&
			AudioQueueStart(queue, nullptr) == noErr && AudioQueueStop(queue, false) == noErr) {
			auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(35);
			UInt32 running = 0, size = sizeof(running);
			while (AudioQueueGetProperty(queue, kAudioQueueProperty_IsRunning, &running, &size) == noErr &&
				running && std::chrono::steady_clock::now() < deadline)
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
	}
	AudioQueueDispose(queue, true);
}

void performCompletion(void* context)
{
	auto& state = sounds();
	auto token = reinterpret_cast<uintptr_t>(context);
	std::unique_lock<std::mutex> lock(state.lock);
	for (auto& entry : state.completions) {
		auto& callback = entry.second;
		if (callback.token != token || !callback.ready)
			continue;
		if (--callback.ready) {
			CFRunLoopSourceSignal(callback.source);
			CFRunLoopWakeUp(callback.loop);
		}
		auto proc = callback.proc;
		auto id = entry.first;
		auto data = callback.data;
		lock.unlock();
		proc(id, data);
		return;
	}
}

void finishSound(SystemSoundID id, uintptr_t token)
{
	auto& state = sounds();
	std::lock_guard<std::mutex> lock(state.lock);
	if (id == kSystemSoundID_UserPreferredAlert)
		state.alertPlaying = false;
	auto entry = state.completions.find(id);
	if (entry == state.completions.end() || entry->second.token != token)
		return;
	auto& callback = entry->second;
	++callback.ready;
	CFRunLoopSourceSignal(callback.source);
	CFRunLoopWakeUp(callback.loop);
}

void playSound(SystemSoundID id, std::function<void()> completed = {})
{
	auto& state = sounds();
	std::shared_ptr<Sound> file;
	uintptr_t token = 0;
	bool alert = id == kSystemSoundID_UserPreferredAlert;
	{
		std::lock_guard<std::mutex> lock(state.lock);
		auto entry = state.files.find(id);
		if (entry != state.files.end())
			file = entry->second;
		if (alert && !state.alertPlaying)
			state.alertPlaying = true;
		else
			alert = false;
		auto callback = state.completions.find(id);
		if (callback != state.completions.end())
			token = callback->second.token;
	}

	if (file || alert) {
		try {
			std::thread([id, token, file, completed] {
				try {
					playSamples(file ? *file : *alertSound());
				} catch (const std::bad_alloc&) {
				}
				finishSound(id, token);
				if (completed)
					completed();
			}).detach();
			return;
		} catch (const std::exception&) {
			finishSound(id, token);
		}
	}
	if (completed)
		completed();
}

void invalidateCompletion(const Completion& completion)
{
	if (!completion.source)
		return;
	CFRunLoopSourceInvalidate(completion.source);
	CFRelease(completion.source);
	CFRelease(completion.loop);
}

}

OSStatus AudioServicesAddSystemSoundCompletion(SystemSoundID id, CFRunLoopRef loop, CFStringRef mode,
	AudioServicesSystemSoundCompletionProc proc, void* data)
{
	if (!proc)
		return paramErr;
	if (!loop)
		loop = CFRunLoopGetMain();
	if (!mode)
		mode = kCFRunLoopDefaultMode;

	auto& state = sounds();
	std::lock_guard<std::mutex> lock(state.lock);
	if (id != kSystemSoundID_UserPreferredAlert && !state.files.count(id))
		return kAudioServicesSystemSoundUnspecifiedError;
	// GUESS: One run-loop completion is registered per sound.
	if (state.completions.count(id))
		return kAudioServicesSystemSoundUnspecifiedError;

	CFRunLoopSourceContext context = {};
	uintptr_t token = ++state.nextToken;
	context.info = reinterpret_cast<void*>(token);
	context.perform = performCompletion;
	CFRunLoopSourceRef source = CFRunLoopSourceCreate(nullptr, 0, &context);
	if (!source)
		return memFullErr;
	try {
		state.completions.emplace(id, Completion { loop, source, proc, data, token });
	} catch (const std::bad_alloc&) {
		CFRelease(source);
		return memFullErr;
	}
	CFRetain(loop);
	CFRunLoopAddSource(loop, source, mode);
	return noErr;
}

OSStatus AudioServicesCreateSystemSoundID(CFURLRef url, SystemSoundID* out)
{
	// The output is written only on success.
	if (!out || !url || CFGetTypeID(url) != CFURLGetTypeID())
		return paramErr;

	CFStringRef scheme = CFURLCopyScheme(url);
	bool local = scheme && CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
	if (scheme)
		CFRelease(scheme);
	if (!local)
		return kAudioServicesSystemSoundUnspecifiedError;
	// A file that can be read but is not a sound is 'typ?', as on macOS 10.14.4.
	ExtAudioFileRef file;
	if (ExtAudioFileOpenURL(url, &file) != noErr) {
		UInt8 path[PATH_MAX];
		bool readable = CFURLGetFileSystemRepresentation(url, true, path, sizeof(path)) &&
			access(reinterpret_cast<const char*>(path), R_OK) == 0;
		return readable ? kAudioFileUnsupportedFileTypeError : kAudioServicesSystemSoundUnspecifiedError;
	}
	// The decoder owns the file until registration has finished.
	std::unique_ptr<std::remove_pointer<ExtAudioFileRef>::type, decltype(&ExtAudioFileDispose)> guard(file,
		ExtAudioFileDispose);
	try {
		auto sound = std::make_shared<Sound>();
		if (!isAudioFile(file))
			return kAudioFileUnsupportedFileTypeError;
		if (!readSamples(file, *sound))
			return kAudioServicesSystemSoundUnspecifiedError;
		auto& state = sounds();
		std::lock_guard<std::mutex> lock(state.lock);
		SystemSoundID id;
		do {
			id = state.nextID++;
			if (state.nextID <= kSystemSoundID_UserPreferredAlert)
				state.nextID = kSystemSoundID_UserPreferredAlert + 1;
		} while (state.files.count(id));
		state.files.emplace(id, sound);
		*out = id;
		return noErr;
	} catch (const std::bad_alloc&) {
		return memFullErr;
	}
}

OSStatus AudioServicesDisposeSystemSoundID(SystemSoundID id)
{
	auto& state = sounds();
	Completion completion = {};
	{
		std::lock_guard<std::mutex> lock(state.lock);
		if (!state.files.erase(id))
			return kAudioServicesSystemSoundUnspecifiedError;
		auto entry = state.completions.find(id);
		if (entry != state.completions.end()) {
			completion = entry->second;
			state.completions.erase(entry);
		}
	}
	invalidateCompletion(completion);
	return noErr;
}

void AudioServicesPlayAlertSound(SystemSoundID id)
{
	AudioServicesPlaySystemSound(id);
}

void AudioServicesPlaySystemSound(SystemSoundID id)
{
	playSound(id);
}

#ifdef __BLOCKS__
void AudioServicesPlaySystemSoundWithCompletion(SystemSoundID id, void (^completion)(void))
{
	if (!completion) {
		playSound(id);
		return;
	}
	auto block = Block_copy(completion);
	playSound(id, [block] {
		dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), block);
		Block_release(block);
	});
}

void AudioServicesPlayAlertSoundWithCompletion(SystemSoundID id, void (^completion)(void))
{
	AudioServicesPlaySystemSoundWithCompletion(id, completion);
}
#endif

void AudioServicesRemoveSystemSoundCompletion(SystemSoundID id)
{
	auto& state = sounds();
	Completion completion = {};
	{
		std::lock_guard<std::mutex> lock(state.lock);
		auto entry = state.completions.find(id);
		if (entry == state.completions.end())
			return;
		completion = entry->second;
		state.completions.erase(entry);
	}
	invalidateCompletion(completion);
}

// Darling has no system sound server, so no Audio Services property (e.g. the user's alert
// volume or sound effect preferences) is available; callers keep their defaults.
OSStatus AudioServicesGetPropertyInfo(AudioServicesPropertyID inPropertyID, UInt32 inSpecifierSize, const void *inSpecifier, UInt32 *outPropertyDataSize, Boolean *outWritable)
{
    return kAudioServicesUnsupportedPropertyError;
}

OSStatus AudioServicesGetProperty(AudioServicesPropertyID inPropertyID, UInt32 inSpecifierSize, const void *inSpecifier, UInt32 *ioPropertyDataSize, void *outPropertyData)
{
    return kAudioServicesUnsupportedPropertyError;
}

OSStatus AudioServicesSetProperty(AudioServicesPropertyID inPropertyID, UInt32 inSpecifierSize, const void *inSpecifier, UInt32 inPropertyDataSize, const void *inPropertyData)
{
    return kAudioServicesUnsupportedPropertyError;
}

// Not in the public headers, so its parameters are unknown and none is read.
// GUESS: the result is an OSStatus. Darling has no spatializer to configure, so no mode can be set.
extern "C" OSStatus AudioSetSpatializationMode(void)
{
    return kAudio_UnimplementedError;
}
