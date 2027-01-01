// Copyright (C) 2026 Lubos Dolezel

#include "VoiceProcessor.h"

#include <speex/speex_echo.h>
#include <speex/speex_preprocess.h>
#include <speex/speex_resampler.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <limits>
#include <stdexcept>

namespace
{
static_assert(ATOMIC_INT_LOCK_FREE == 2 && ATOMIC_BOOL_LOCK_FREE == 2,
	"Audio callbacks require lock-free queue indices and controls");
static_assert(std::numeric_limits<unsigned>::digits >= 32, "Queue indices need 32 bits");

constexpr unsigned maxChannels = 8;
constexpr unsigned maxBlock = 160;
constexpr unsigned chunkFrames = 128;
constexpr unsigned maxConverted = 2 * chunkFrames;
constexpr unsigned wetCapacity = 4096;
// GUESS: Keep about two seconds of reference at 16 kHz to absorb unequal callback sizes.
constexpr unsigned referenceCapacity = 32768;

// GUESS: 10 ms blocks at up to 16 kHz retain speech bandwidth and leave time for overlap-add.
constexpr unsigned blocksPerSecond = 100;
constexpr unsigned maxDeviceRate = 192000;
constexpr unsigned maxDeviceBlock = maxDeviceRate / blocksPerSecond + 1;
// GUESS: 25 ms for the filters and one block of waiting for sound that the speaker is only given later.
constexpr double latencySeconds = 0.035;
constexpr unsigned maxLatency = maxDeviceRate / 1000 * 35;
// GUESS: A 240 ms echo filter leaves room for the early start and a 200 ms room path.
constexpr unsigned tailBlocks = 24;
// GUESS: The filter starts this much before the time stamps say the echo can come, as they are not exact.
constexpr double earlyEcho = 0.003;
// GUESS: Voice quality resampling leaves space for both filter delays in the latency budget.
constexpr int resamplerQuality = SPEEX_RESAMPLER_QUALITY_VOIP;
// GUESS: A 5 ms smooth cross-fade keeps control changes from stepping the output.
constexpr double fadeSeconds = 0.005;
// GUESS: Half-scale PCM leaves headroom for the linear canceller.
constexpr float pcmScale = 16384.0f;

template<class T>
bool isFinite(T value)
{
	return value >= std::numeric_limits<T>::lowest() && value <= std::numeric_limits<T>::max();
}

double magnitude(double value)
{
	return std::max(value, -value);
}

float finiteSample(float sample)
{
	return isFinite(sample) ? sample : 0.0f;
}

float boundedSample(float sample)
{
	return std::clamp(finiteSample(sample), -1.0f, 1.0f);
}

spx_int16_t pcm(float sample)
{
	const double scaled = pcmScale * boundedSample(sample);
	return static_cast<spx_int16_t>(scaled + (scaled < 0.0 ? -0.5 : 0.5));
}

VoiceProcessor::Format checked(VoiceProcessor::Format format)
{
	if (!isFinite(format.sampleRate) || format.sampleRate < 8000
		|| format.sampleRate > 192000 || format.channels < 1 || format.channels > maxChannels)
		throw std::invalid_argument("Unsupported voice processing format");
	return format;
}

// GUESS: Round the library ratio to whole Hz and use the exact device rate for timestamps.
unsigned libraryRate(double rate)
{
	return static_cast<unsigned>(rate + 0.5);
}

using Resampler = std::unique_ptr<SpeexResamplerState, decltype(&speex_resampler_destroy)>;
using Echo = std::unique_ptr<SpeexEchoState, decltype(&speex_echo_state_destroy)>;
using Preprocess = std::unique_ptr<SpeexPreprocessState, decltype(&speex_preprocess_state_destroy)>;

Resampler makeResampler(unsigned channels, unsigned from, unsigned to)
{
	Resampler state(nullptr, speex_resampler_destroy);
	if (from != to)
	{
		state.reset(speex_resampler_init(channels, from, to, resamplerQuality, nullptr));
		if (!state)
			throw std::bad_alloc();
	}
	return state;
}

unsigned inputDelay(const Resampler& state)
{
	return state ? speex_resampler_get_input_latency(state.get()) : 0;
}

unsigned convert(const Resampler& state, unsigned channels, const float* input, unsigned count,
	float* output, unsigned capacity)
{
	if (!state)
	{
		std::copy_n(input, count * channels, output);
		return count;
	}

	// Each output buffer fits the largest possible result of its input chunk.
	spx_uint32_t in = count;
	spx_uint32_t out = capacity;
	speex_resampler_process_interleaved_float(state.get(), input, &in, output, &out);
	return out;
}

void preprocessOption(const Preprocess& state, int option, spx_int32_t value)
{
	speex_preprocess_ctl(state.get(), option, &value);
}

struct MicrophoneChannel
{
	Echo echo{nullptr, speex_echo_state_destroy};
	Preprocess plain{nullptr, speex_preprocess_state_destroy};
	Preprocess automatic{nullptr, speex_preprocess_state_destroy};

	void initialize(int rate, int block)
	{
		echo.reset(speex_echo_state_init(block, block * tailBlocks));
		plain.reset(speex_preprocess_state_init(block, rate));
		automatic.reset(speex_preprocess_state_init(block, rate));
		if (!echo || !plain || !automatic)
			throw std::bad_alloc();

		spx_int32_t samplingRate = rate;
		speex_echo_ctl(echo.get(), SPEEX_ECHO_SET_SAMPLING_RATE, &samplingRate);
		for (const auto* preprocess : {&plain, &automatic})
		{
			// GUESS: Suppress stationary noise and keep residual suppression modest in speech.
			preprocessOption(*preprocess, SPEEX_PREPROCESS_SET_NOISE_SUPPRESS, -20);
			preprocessOption(*preprocess, SPEEX_PREPROCESS_SET_ECHO_SUPPRESS, -35);
			preprocessOption(*preprocess, SPEEX_PREPROCESS_SET_ECHO_SUPPRESS_ACTIVE, -12);
		}
		preprocessOption(automatic, SPEEX_PREPROCESS_SET_AGC, 1);
		preprocessOption(automatic, SPEEX_PREPROCESS_SET_AGC_MAX_GAIN, 12);
	}

	void connectEcho(bool active)
	{
		speex_preprocess_ctl(plain.get(), SPEEX_PREPROCESS_SET_ECHO_STATE, active ? echo.get() : nullptr);
		speex_preprocess_ctl(automatic.get(), SPEEX_PREPROCESS_SET_ECHO_STATE, active ? echo.get() : nullptr);
	}
};

// The time of each frame of a stream, from the host times of its buffers. The frames themselves come at a steady rate, so
// the echo's path only looks steady if single wrong time stamps don't move them.
class SampleClock
{
public:
	// Returns true if the stream was interrupted: position is the first frame after the gap.
	bool observe(double stamp, double position)
	{
		// GUESS: A missing host time leaves the current sample clock running.
		if (!isFinite(stamp))
			return false;
		// GUESS: 12 ms distinguishes a restart from the difference between two jittered calls.
		const bool gap = started && magnitude(stamp - lastStamp - (position - lastPosition)) > 0.012;
		if (!started || gap)
		{
			*this = {};
			started = true;
			firstPosition = position;
			anchor = position;
			anchorTime = stamp;
		}
		lastPosition = position;
		lastStamp = stamp;

		const double elapsed = std::min(position - anchor, 1.0);
		offsets[next++ % offsets.size()] = stamp - position;
		valid = std::min<unsigned>(valid + 1, offsets.size());
		const double expected = at(position);
		const double jump = position + medianOffset(65) - expected;
		anchor = position;
		anchorTime = expected;
		// GUESS: More than 4 ms is a time stamp that was corrected for good. Less is the clocks drifting apart or noise:
		// the rate follows it slowly, critically damped. In the first half second the time is still being found.
		if (magnitude(jump) > (position - firstPosition < 0.5 ? 0.0002 : 0.004))
		{
			anchorTime += jump;
			// The offsets from before it would pull back.
			if (magnitude(jump) > 0.004)
				valid = std::min(valid, 33u);
			scale = 1.0 + drift;
		}
		else
		{
			const double error = position + medianOffset(offsets.size()) - expected;
			drift = std::clamp(drift + error * elapsed / (4 * settling * settling), -0.0005, 0.0005);
			scale = 1.0 + std::clamp(drift + error / settling, -0.0005, 0.0005);
		}
		return gap;
	}

	double at(double position) const
	{
		return anchorTime + interval(position - anchor);
	}

	double interval(double nominal) const { return nominal * scale; }

private:
	// Of the time minus the position in the last buffers, count at most
	double medianOffset(unsigned count) const
	{
		count = std::min(count, valid);
		std::array<double, 257> sorted;
		for (unsigned i = 0; i < count; ++i)
			sorted[i] = offsets[(next - 1 - i) % offsets.size()];
		std::nth_element(sorted.begin(), sorted.begin() + count / 2, sorted.begin() + count);
		return sorted[count / 2];
	}

	// GUESS: seconds
	static constexpr double settling = 10.0;

	bool started = false;
	double scale = 1.0;
	double drift = 0.0;
	double firstPosition = 0.0;
	double lastPosition = 0.0;
	double lastStamp = 0.0;
	double anchor = 0.0;
	double anchorTime = 0.0;
	unsigned next = 0;
	unsigned valid = 0;
	// Time minus position of the last buffers
	std::array<double, 257> offsets{};
};

struct ReferenceSample
{
	double time;
	float value;
};

class ReferenceQueue
{
public:
	void push(const float* block, unsigned count, double time, double step)
	{
		const unsigned end = written.load(std::memory_order_relaxed);
		// Acquire before reusing a slot the consumer has finished copying.
		const unsigned free = referenceCapacity - (end - read.load(std::memory_order_acquire));
		// GUESS: Drop new reference on overflow so the consumer owns unread slots.
		const unsigned accepted = std::min(count, free);
		for (unsigned i = 0; i < accepted; ++i)
			slots[(end + i) % referenceCapacity] = {time + i * step, block[i]};
		// Publish only after the referenced sample and its time have both been stored.
		written.store(end + accepted, std::memory_order_release);
	}

	template<class Consume>
	void drain(Consume consume)
	{
		auto next = read.load(std::memory_order_relaxed);
		// Acquire the published samples. A snapshot bounds the work per drain.
		const auto end = written.load(std::memory_order_acquire);
		for (; next != end; ++next)
			consume(slots[next % referenceCapacity]);
		// Release the slots for reuse once they have all been copied.
		read.store(next, std::memory_order_release);
	}

private:
	// Relaxed loads above read cursors written only by the calling thread.
	std::atomic<unsigned> written{0};
	std::atomic<unsigned> read{0};
	std::array<ReferenceSample, referenceCapacity> slots{};
};

class ReferenceHistory
{
public:
	void append(ReferenceSample sample)
	{
		if (first != end && sample.time <= at(end - 1).time)
			first = end;
		if (end - first == referenceCapacity)
			++first;
		slots[end++ % referenceCapacity] = sample;
	}

	float sample(double time, double period)
	{
		while (end - first >= 3 && at(first + 2).time <= time)
			++first;
		if (first == end || at(first).time > time)
			return 0.0f;
		const unsigned left = first + (end - first >= 2 && at(first + 1).time <= time);
		const auto a = at(left);
		if (end - left < 2)
			return (time - a.time < period * 0.01) ? a.value : 0.0f;

		const auto b = at(left + 1);
		// GUESS: Interpolate sub-sample clock drift, but never interpolate across lost data.
		if (b.time - a.time > 1.5 * period)
			return (time - a.time < period * 0.01) ? a.value : 0.0f;
		const float t = static_cast<float>((time - a.time) / (b.time - a.time));
		if (left == first || end - left < 3)
			return a.value + t * (b.value - a.value);
		const auto before = at(left - 1);
		const auto after = at(left + 2);
		if (a.time - before.time > 1.5 * period || after.time - b.time > 1.5 * period)
			return a.value + t * (b.value - a.value);
		const float m0 = 0.5f * (b.value - before.value);
		const float m1 = 0.5f * (after.value - a.value);
		const float d = b.value - a.value;
		return a.value + t * (m0 + t * ((3.0f * d - 2.0f * m0 - m1) + t * (m0 + m1 - 2.0f * d)));
	}

private:
	const ReferenceSample& at(unsigned index) const { return slots[index % referenceCapacity]; }

	std::array<ReferenceSample, referenceCapacity> slots{};
	unsigned first = 0;
	unsigned end = 0;
};

float advanceMix(float current, bool enabled, float step)
{
	return enabled ? std::min(1.0f, current + step) : std::max(0.0f, current - step);
}

float fadeWeight(float position)
{
	return position * position * (3.0f - 2.0f * position);
}

float mix(float a, float b, float amount)
{
	if (amount == 0.0f)
		return a;
	if (amount == 1.0f)
		return b;
	return a + amount * (b - a);
}
}

struct VoiceProcessor::State
{
	const Format microphone;
	const Format speaker;
	const unsigned micRate;
	const unsigned speakerRate;
	const unsigned channels;
	const unsigned processingRate;
	const unsigned block;
	const Resampler fromMic;
	const Resampler fromSpeaker;
	const Resampler toMic;
	const size_t latency;
	const size_t wetStart;
	const float fadeStep;

	// GUESS: Average the speaker channels and give each microphone its own echo/noise model.
	std::array<MicrophoneChannel, maxChannels> microphones;
	std::atomic<bool> bypass{false};
	std::atomic<bool> gain{true};
	ReferenceQueue reference;

	SampleClock speakerClock;
	uint64_t speakerFrames = 0;
	uint64_t referenceFrames = 0;
	double speakerSegment = 0.0;

	ReferenceHistory history;
	SampleClock micClock;
	uint64_t micFrames = 0;
	uint64_t processedFrames = 0;
	uint64_t writtenWet = 0;
	unsigned filled = 0;
	unsigned tail = 0;
	float dryMix = 0.0f;
	float gainMix = 1.0f;
	std::array<float, maxLatency * maxChannels> dry{};
	std::array<float, wetCapacity * 2 * maxChannels> wet{};
	std::array<spx_int16_t, maxBlock> far{};
	// The block that is processed next, and the one after it that is being filled
	std::array<std::array<spx_int16_t, maxBlock>, maxChannels> near{};
	std::array<std::array<spx_int16_t, maxBlock>, maxChannels> incoming{};
	std::array<float, maxBlock * 2 * maxChannels> processed{};
	std::array<float, maxDeviceBlock * 2 * maxChannels> output{};

	State(Format microphoneFormat, Format speakerFormat)
		: microphone(checked(microphoneFormat)), speaker(checked(speakerFormat)),
		  micRate(libraryRate(microphone.sampleRate)), speakerRate(libraryRate(speaker.sampleRate)),
		  channels(microphone.channels), processingRate(microphone.sampleRate == 8000 ? 8000 : 16000),
		  block(processingRate / blocksPerSecond),
		  fromMic(makeResampler(channels, micRate, processingRate)),
		  fromSpeaker(makeResampler(1, speakerRate, processingRate)),
		  toMic(makeResampler(2 * channels, processingRate, micRate)),
		  latency(static_cast<size_t>(microphone.sampleRate * latencySeconds)),
		  // Reserve the remaining delay for collecting and scheduling a full block.
		  wetStart(latency - static_cast<size_t>(0.5 + inputDelay(fromMic)
			  + (block + inputDelay(toMic)) * (double(micRate) / processingRate))),
		  fadeStep(static_cast<float>(1.0 / (fadeSeconds * microphone.sampleRate)))
	{
		for (unsigned channel = 0; channel < channels; ++channel)
			microphones[channel].initialize(processingRate, block);
	}

	void playback(const float* samples, size_t frames, double stamp)
	{
		const double position = speakerFrames / speaker.sampleRate;
		if (speakerClock.observe(stamp, position))
		{
			speakerSegment = position;
			referenceFrames = 0;
			if (fromSpeaker)
				speex_resampler_reset_mem(fromSpeaker.get());
		}

		const double sampleStep = double(speakerRate) / (processingRate * speaker.sampleRate);
		const double step = speakerClock.interval(sampleStep);
		std::array<float, chunkFrames> mono;
		std::array<float, maxConverted> converted;
		for (size_t offset = 0; offset < frames;)
		{
			const unsigned count = std::min<size_t>(chunkFrames, frames - offset);
			for (unsigned i = 0; i < count; ++i)
			{
				float sum = 0.0f;
				for (unsigned channel = 0; channel < speaker.channels; ++channel)
					sum += boundedSample(samples[(offset + i) * speaker.channels + channel]);
				mono[i] = sum / speaker.channels;
			}

			const unsigned produced = convert(fromSpeaker, 1, mono.data(), count, converted.data(), maxConverted);
			const double first = speakerSegment + referenceFrames * sampleStep
				- inputDelay(fromSpeaker) / speaker.sampleRate;
			reference.push(converted.data(), produced, speakerClock.at(first), step);
			referenceFrames += produced;
			offset += count;
		}
		speakerFrames += frames;
	}

	// Processes the block before the one that has just been filled. By now the speaker has been given what it plays then.
	void processBlock(double step, double delay)
	{
		for (unsigned i = 0; i < block; ++i)
			far[i] = pcm(history.sample(micClock.at((processedFrames - 2 * block + i) * step - delay), 1.0 / processingRate));

		const bool hasReference = std::any_of(far.begin(), far.begin() + block, [](auto v) { return v != 0; });
		const bool wasActive = tail != 0;
		tail = hasReference ? tailBlocks : (wasActive ? tail - 1 : 0);
		const bool active = hasReference || wasActive;
		for (unsigned channel = 0; channel < channels; ++channel)
		{
			auto& filters = microphones[channel];
			std::array<spx_int16_t, maxBlock> plain;
			std::array<spx_int16_t, maxBlock> automatic;
			if (active)
				speex_echo_cancellation(filters.echo.get(), near[channel].data(), far.data(), plain.data());
			else
				std::copy_n(near[channel].data(), block, plain.data());

			filters.connectEcho(active);
			std::copy_n(plain.data(), block, automatic.data());
			// Keep both overlap windows warm so gain can change inside a block.
			speex_preprocess_run(filters.plain.get(), plain.data());
			speex_preprocess_run(filters.automatic.get(), automatic.data());
			for (unsigned i = 0; i < block; ++i)
			{
				processed[(i * 2) * channels + channel] = plain[i] / pcmScale;
				processed[(i * 2 + 1) * channels + channel] = automatic[i] / pcmScale;
			}
			if (wasActive && tail == 0)
				speex_echo_state_reset(filters.echo.get());
		}

		const unsigned produced = convert(toMic, 2 * channels, processed.data(), block,
			output.data(), maxDeviceBlock);
		for (unsigned i = 0; i < produced; ++i, ++writtenWet)
			std::copy_n(output.data() + i * 2 * channels, 2 * channels,
				wet.data() + (writtenWet % wetCapacity) * 2 * channels);
	}

	void capture(float* samples, size_t frames, double stamp)
	{
		if (frames == 0)
			return;

		// Relaxed is enough for the controls because they publish no other state.
		if (micFrames == 0)
		{
			dryMix = bypass.load(std::memory_order_relaxed);
			gainMix = gain.load(std::memory_order_relaxed);
		}
		// GUESS: A capture restart invalidates the learned echo path.
		if (micClock.observe(stamp, micFrames / microphone.sampleRate))
		{
			for (unsigned channel = 0; channel < channels; ++channel)
				speex_echo_state_reset(microphones[channel].echo.get());
			tail = 0;
		}

		const double step = double(micRate) / (processingRate * microphone.sampleRate);
		const double delay = inputDelay(fromMic) / microphone.sampleRate - earlyEcho;
		std::array<float, chunkFrames * maxChannels> clean;
		std::array<float, maxConverted * maxChannels> converted;
		for (size_t offset = 0; offset < frames;)
		{
			reference.drain([this](ReferenceSample sample) { history.append(sample); });
			const unsigned count = std::min<size_t>(chunkFrames, frames - offset);
			float* chunk = samples + offset * channels;
			for (unsigned i = 0; i < count * channels; ++i)
				clean[i] = boundedSample(chunk[i]);
			const unsigned produced = convert(fromMic, channels, clean.data(), count, converted.data(),
				maxConverted);
			for (unsigned i = 0; i < produced; ++i, ++processedFrames)
			{
				if (filled == block)
				{
					if (processedFrames > block)
						processBlock(step, delay);
					near.swap(incoming);
					filled = 0;
				}
				for (unsigned channel = 0; channel < channels; ++channel)
					incoming[channel][filled] = pcm(converted[i * channels + channel]);
				++filled;
			}

			const bool dryEnabled = bypass.load(std::memory_order_relaxed);
			const bool gainEnabled = gain.load(std::memory_order_relaxed);
			for (unsigned i = 0; i < count; ++i, ++micFrames)
			{
				const float dryWeight = fadeWeight(dryMix);
				const float gainWeight = fadeWeight(gainMix);
				float* delayed = dry.data() + (micFrames % latency) * channels;
				const uint64_t wetFrame = micFrames - wetStart;
				const float* ready = micFrames >= wetStart && wetFrame < writtenWet
					? wet.data() + (wetFrame % wetCapacity) * 2 * channels : nullptr;
				for (unsigned channel = 0; channel < channels; ++channel)
				{
					float& sample = chunk[i * channels + channel];
					const float drySample = delayed[channel];
					delayed[channel] = finiteSample(sample);
					const float wetSample = ready ? boundedSample(mix(ready[channel],
						ready[channels + channel], gainWeight)) : 0.0f;
					sample = mix(wetSample, drySample, dryWeight);
				}
				dryMix = advanceMix(dryMix, dryEnabled, fadeStep);
				gainMix = advanceMix(gainMix, gainEnabled, fadeStep);
			}
			offset += count;
		}
	}
};

VoiceProcessor::VoiceProcessor(const Format& microphone, const Format& speaker)
	: m_state(std::make_unique<State>(microphone, speaker))
{
}

VoiceProcessor::~VoiceProcessor() = default;

void VoiceProcessor::playback(const float* samples, size_t frames, double hostSeconds)
{
	if (frames != 0)
		m_state->playback(samples, frames, hostSeconds);
}

void VoiceProcessor::capture(float* samples, size_t frames, double hostSeconds)
{
	m_state->capture(samples, frames, hostSeconds);
}

size_t VoiceProcessor::latencyFrames() const
{
	return m_state->latency;
}

void VoiceProcessor::setBypass(bool bypass)
{
	// Relaxed is enough because the setting publishes no other state.
	m_state->bypass.store(bypass, std::memory_order_relaxed);
}

void VoiceProcessor::setAutomaticGain(bool enabled)
{
	// Relaxed is enough because the setting publishes no other state.
	m_state->gain.store(enabled, std::memory_order_relaxed);
}

void VoiceProcessor::reset()
{
	// GUESS: Reset the stream and filters but keep the caller's controls.
	auto state = std::make_unique<State>(m_state->microphone, m_state->speaker);
	// The endpoints are stopped, so the control copies need no ordering.
	state->bypass.store(m_state->bypass.load(std::memory_order_relaxed), std::memory_order_relaxed);
	state->gain.store(m_state->gain.load(std::memory_order_relaxed), std::memory_order_relaxed);
	m_state.swap(state);
}
