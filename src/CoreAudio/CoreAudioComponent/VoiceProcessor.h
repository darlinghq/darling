// Copyright (C) 2026 Lubos Dolezel
//
// Processing of microphone sound for calls: echo cancellation, noise reduction and automatic gain.
// Knows nothing of audio units or devices. All samples are native float32, interleaved.

#ifndef VOICEPROCESSOR_H
#define VOICEPROCESSOR_H

#include <cstddef>
#include <cstdint>
#include <memory>

class VoiceProcessor
{
public:
	struct Format
	{
		double sampleRate;
		uint32_t channels;
	};

	// The format of the microphone's sound and of what the speaker plays; they may differ.
	// Allocates everything the other calls need. Throws std::invalid_argument for a format it can't process.
	VoiceProcessor(const Format& microphone, const Format& speaker);
	~VoiceProcessor();
	VoiceProcessor(const VoiceProcessor&) = delete;
	VoiceProcessor& operator=(const VoiceProcessor&) = delete;

	// Sound handed to the speaker. hostSeconds is when its first frame is heard, on the clock that capture() uses.
	void playback(const float* samples, size_t frames, double hostSeconds);

	// Processes frames of the microphone in place. hostSeconds is when the first frame was recorded.
	void capture(float* samples, size_t frames, double hostSeconds);

	// The delay capture() adds, in frames of the microphone. Constant for the life of the object.
	size_t latencyFrames() const;

	// Any thread, any time. Bypass gives the microphone's sound unchanged with the same delay.
	void setBypass(bool bypass);
	void setAutomaticGain(bool enabled);

	// Forgets what it learnt about the room and the sound that is under way. Not while the other calls run.
	void reset();

private:
	struct State;
	std::unique_ptr<State> m_state;
};

#endif
