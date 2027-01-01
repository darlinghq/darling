// Copyright (C) 2026 Lubos Dolezel

#include "../VoiceProcessor.h"

#include <speex/speex_echo.h>
#include <speex/speex_preprocess.h>
#include <speex/speex_resampler.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <limits>
#include <new>
#include <stdexcept>
#include <thread>
#include <vector>

namespace
{
thread_local bool inCallback = false;
thread_local unsigned allocations = 0;

void allocated()
{
	if (inCallback)
		++allocations;
}
}

extern "C"
{
void* __real_malloc(size_t);
void* __real_calloc(size_t, size_t);
void* __real_realloc(void*, size_t);
void* __real_aligned_alloc(size_t, size_t);
int __real_posix_memalign(void**, size_t, size_t);

void* __wrap_malloc(size_t bytes)
{
	allocated();
	return __real_malloc(bytes);
}

void* __wrap_calloc(size_t count, size_t bytes)
{
	allocated();
	return __real_calloc(count, bytes);
}

void* __wrap_realloc(void* ptr, size_t bytes)
{
	allocated();
	return __real_realloc(ptr, bytes);
}

void* __wrap_aligned_alloc(size_t alignment, size_t bytes)
{
	allocated();
	return __real_aligned_alloc(alignment, bytes);
}

int __wrap_posix_memalign(void** ptr, size_t alignment, size_t bytes)
{
	allocated();
	return __real_posix_memalign(ptr, alignment, bytes);
}
}

// Wrap the host's C++ allocation symbols without replacing sanitizer interceptors.
#define NEW_SYMBOL(prefix, kind, size, suffix) prefix##_##Z##kind##size##suffix
#define NEW_NAME(prefix, kind, size, suffix) NEW_SYMBOL(prefix, kind, size, suffix)
#define WRAP_NEW(kind, suffix, extraParameters, extraArguments) \
	extern "C" void* NEW_NAME(__real_, kind, VP_NEW_SIZE_CODE, suffix)(size_t extraParameters); \
	extern "C" void* NEW_NAME(__wrap_, kind, VP_NEW_SIZE_CODE, suffix)(size_t bytes extraParameters) \
	{ \
		allocated(); \
		return NEW_NAME(__real_, kind, VP_NEW_SIZE_CODE, suffix)(bytes extraArguments); \
	}

#define PARAM_ALIGN , std::align_val_t alignment
#define ARG_ALIGN , alignment
#define PARAM_NOTHROW , const std::nothrow_t& nothrow
#define ARG_NOTHROW , nothrow
#define PARAM_ALIGN_NOTHROW PARAM_ALIGN PARAM_NOTHROW
#define ARG_ALIGN_NOTHROW ARG_ALIGN ARG_NOTHROW

WRAP_NEW(nw, , , )
WRAP_NEW(na, , , )
WRAP_NEW(nw, St11align_val_t, PARAM_ALIGN, ARG_ALIGN)
WRAP_NEW(na, St11align_val_t, PARAM_ALIGN, ARG_ALIGN)
WRAP_NEW(nw, RKSt9nothrow_t, PARAM_NOTHROW, ARG_NOTHROW)
WRAP_NEW(na, RKSt9nothrow_t, PARAM_NOTHROW, ARG_NOTHROW)
WRAP_NEW(nw, St11align_val_tRKSt9nothrow_t, PARAM_ALIGN_NOTHROW, ARG_ALIGN_NOTHROW)
WRAP_NEW(na, St11align_val_tRKSt9nothrow_t, PARAM_ALIGN_NOTHROW, ARG_ALIGN_NOTHROW)

namespace
{
constexpr double pi = 3.14159265358979323846;
constexpr double epoch = 82310.25;
constexpr unsigned maxCall = 8192;
int failures = 0;

void check(bool passed, const char* expression, double value, const char* file, int line)
{
	if (!passed)
	{
		std::fprintf(stderr, "%s:%d: %s measured %.9g\n", file, line, expression, value);
		++failures;
	}
}

#define CHECK(expression, measured) check((expression), #expression, (measured), __FILE__, __LINE__)

struct CountAllocations
{
	CountAllocations() { inCallback = true; }
	~CountAllocations() { inCallback = false; }
};

void play(VoiceProcessor& processor, const float* samples, size_t count, double time)
{
	CountAllocations guard;
	processor.playback(samples, count, epoch + time);
}

void record(VoiceProcessor& processor, float* samples, size_t count, double time)
{
	CountAllocations guard;
	processor.capture(samples, count, epoch + time);
}

struct Random
{
	uint32_t state;

	uint32_t next()
	{
		state ^= state << 13;
		state ^= state >> 17;
		state ^= state << 5;
		return state;
	}

	double bipolar() { return double(next() >> 8) * (1.0 / 8388608.0) - 1.0; }
};

double db(double ratio)
{
	return 10.0 * std::log10(std::max(ratio, 1e-30));
}

double power(const std::vector<float>& sound, size_t start, size_t count)
{
	double sum = 0.0;
	for (size_t i = start; i < start + count; ++i)
		sum += double(sound[i]) * sound[i];
	return sum / count;
}

void normalize(std::vector<float>& sound, double level)
{
	const float gain = static_cast<float>(std::pow(10.0, level / 20) / std::sqrt(power(sound, 0, sound.size())));
	for (auto& sample : sound)
		sample *= gain;
}

std::vector<float> speech(unsigned rate, double seconds, uint32_t seed, double level)
{
	struct Resonator
	{
		double gain, feedback, decay, last = 0.0, previous = 0.0;

		double tick(double x)
		{
			const double y = gain * x + feedback * last - decay * previous;
			previous = last;
			last = y;
			return y;
		}
	};

	std::vector<float> sound(static_cast<size_t>(seconds * rate));
	Random noise{seed};
	const std::array<double, 4> centers{430, 1060, 2050, 2850};
	const std::array<double, 4> widths{95, 155, 210, 265};
	std::array<Resonator, 4> formants{};
	for (size_t i = 0; i < formants.size(); ++i)
	{
		const double radius = std::exp(-pi * widths[i] / rate);
		const double center = centers[i] * (1.0 + 0.1 * noise.bipolar());
		const double angle = 2.0 * pi * center / rate;
		formants[i] = {(1.0 - radius) * std::sin(angle) / (1.0 + 0.65 * i),
			2.0 * radius * std::cos(angle), radius * radius};
	}

	double envelope = 0.0;
	double duration = 0.0;
	double syllablePhase = 1.0;
	for (auto& sample : sound)
	{
		if (syllablePhase >= 1.0)
		{
			envelope = 0.7 + 0.3 * noise.bipolar();
			duration = 0.20 + 0.07 * noise.bipolar();
			syllablePhase = 0.0;
		}
		const double accent = std::sin(pi * std::min(syllablePhase / 0.85, 1.0));
		const double excitation = noise.bipolar();
		double voiced = 0.0;
		for (auto& formant : formants)
			voiced += formant.tick(excitation);
		sample = static_cast<float>(voiced * envelope * accent * accent);
		syllablePhase += 1.0 / (duration * rate);
	}

	normalize(sound, level);
	return sound;
}

std::vector<float> noise(unsigned rate, double seconds, double level)
{
	std::vector<float> sound(static_cast<size_t>(seconds * rate));
	Random random{0x40120396};
	for (auto& value : sound)
		value = static_cast<float>(random.bipolar());
	normalize(sound, level);
	return sound;
}

using Complex = std::complex<double>;

void fft(std::vector<Complex>& x, bool inverse)
{
	const auto n = x.size();
	for (size_t i = 1, reversed = 0; i < n; ++i)
	{
		size_t bit = n / 2;
		for (; reversed & bit; bit /= 2)
			reversed ^= bit;
		reversed ^= bit;
		if (i < reversed)
			std::swap(x[i], x[reversed]);
	}
	for (size_t width = 2; width <= n; width *= 2)
	{
		const Complex root = std::polar(1.0, (inverse ? 2 : -2) * pi / width);
		for (size_t start = 0; start < n; start += width)
		{
			Complex rotate = 1.0;
			for (size_t j = 0; j < width / 2; ++j)
			{
				const Complex even = x[start + j];
				const Complex odd = rotate * x[start + j + width / 2];
				x[start + j] = even + odd;
				x[start + j + width / 2] = even - odd;
				rotate *= root;
			}
		}
	}
}

// Use overlap-add to generate the full random room response in bounded time.
std::vector<float> room(const std::vector<float>& far, unsigned rate, uint32_t seed)
{
	const unsigned response = rate / 10;
	const unsigned delay = rate * 4 / 100;
	size_t fftLength = 1;
	while (fftLength < 2 * response)
		fftLength *= 2;
	const size_t chunk = fftLength - response + 1;
	std::vector<Complex> kernel(fftLength);
	std::vector<Complex> buffer(fftLength);
	Random random{seed};
	for (unsigned i = 0; i < response; ++i)
		kernel[i] = random.bipolar() * std::exp(-5.0 * i / response) * (3.0 / std::sqrt(response));
	kernel[0] += 0.7;
	fft(kernel, false);

	std::vector<float> echo(far.size());
	for (size_t start = 0; start + delay < far.size(); start += chunk)
	{
		const size_t count = std::min(chunk, far.size() - start);
		std::copy_n(far.data() + start, count, buffer.data());
		std::fill(buffer.begin() + count, buffer.end(), Complex{});
		fft(buffer, false);
		for (size_t i = 0; i < fftLength; ++i)
			buffer[i] *= kernel[i];
		fft(buffer, true);
		const size_t result = std::min(count + response - 1, far.size() - start - delay);
		for (size_t i = 0; i < result; ++i)
			echo[start + delay + i] += static_cast<float>(buffer[i].real() / fftLength);
	}
	return echo;
}

float atTime(const std::vector<float>& samples, double frame)
{
	const auto i = static_cast<size_t>(frame);
	if (i < 1 || i + 2 >= samples.size())
		return i < samples.size() ? samples[i] : 0.0f;

	const float a = samples[i], b = samples[i + 1];
	const float m0 = 0.5f * (b - samples[i - 1]);
	const float m1 = 0.5f * (samples[i + 2] - a);
	const float t = static_cast<float>(frame - i);
	return a + t * (m0 + t * (3.0f * (b - a) - 2.0f * m0 - m1
		+ t * (m0 + m1 - 2.0f * (b - a))));
}

struct Scene
{
	unsigned rate;
	double duration;
	std::vector<float> far;
	std::vector<float> echo;
	std::vector<float> near;
	double stop = 0.0;
	double resume = 0.0;

	Scene(unsigned captureRate, double seconds, bool doubleTalk = false,
		double changeRoom = 0.0, double stopTime = 0.0, double resumeTime = 0.0,
		double startTime = 0.0)
		: rate(captureRate), duration(seconds), far(speech(rate, seconds, 0x510ff123, -22.0)),
		  stop(stopTime), resume(resumeTime)
	{
		std::fill_n(far.begin(), static_cast<size_t>(startTime * rate), 0.0f);
		if (stop != 0.0)
			std::fill(far.begin() + size_t(stop * rate), far.begin() + size_t(resume * rate), 0.0f);
		echo = room(far, rate, 0x69be1023);
		if (changeRoom != 0.0)
		{
			const auto changed = room(far, rate, 0x12234988);
			std::copy(changed.begin() + size_t(changeRoom * rate), changed.end(),
				echo.begin() + size_t(changeRoom * rate));
		}
		if (doubleTalk)
		{
			near = speech(rate, seconds, 0xc5435dae, db(power(echo, 0, echo.size())));
			// Give the canceller an echo-only interval before near speech starts.
			std::fill_n(near.begin(), rate * 5, 0.0f);
			const size_t compared = size_t(seconds * rate) - rate * 5;
			const float adjustment = static_cast<float>(std::sqrt(power(echo, rate * 5, compared)
				/ power(near, rate * 5, compared)));
			for (auto& sample : near)
				sample *= adjustment;
		}
	}
};

struct Result
{
	std::vector<float> samples;
	size_t delay;
};

Result runScene(const Scene& scene, unsigned renderRate, unsigned renderChannels,
	double jitter = 0.0, double drift = 0.0, double renderStart = 0.0, bool captureFirst = false)
{
	VoiceProcessor processor({double(scene.rate), 1}, {double(renderRate), renderChannels});
	processor.setAutomaticGain(false);
	Result result{scene.echo, processor.latencyFrames()};
	if (!scene.near.empty())
	{
		for (size_t i = 0; i < result.samples.size(); ++i)
			result.samples[i] += scene.near[i];
	}

	std::array<float, maxCall * 2> render;
	Random renderSizes{0x98345678}, captureSizes{0x87654321};
	Random renderStamps{0x67671234}, micStamps{0xf3120089};
	const double actualRate = renderRate * (1.0 + drift);
	double start = renderStart;
	double end = scene.stop == 0.0 ? scene.duration : scene.stop;
	size_t renderFrame = 0;
	for (size_t i = 0; i < result.samples.size();)
	{
		const double captureTime = double(i) / scene.rate;
		const size_t count = std::min<size_t>(1 + captureSizes.next() % (scene.rate / 80), result.samples.size() - i);
		const double available = captureFirst ? captureTime : double(i + count) / scene.rate;
		for (;;)
		{
			const double renderTime = start + renderFrame / actualRate;
			if (renderTime >= end)
			{
				if (end == scene.duration)
					break;
				start = scene.resume;
				end = scene.duration;
				renderFrame = 0;
				continue;
			}
			if (renderTime >= available)
				break;
			const unsigned span = start == scene.resume && scene.resume > 0.0 ? 120 : 85;
			const size_t remaining = static_cast<size_t>(std::ceil((end - start) * actualRate)) - renderFrame;
			const size_t playing = std::min<size_t>(1 + renderSizes.next() % (renderRate / span), remaining);
			for (size_t j = 0; j < playing; ++j)
			{
				const float signal = atTime(scene.far, (start + (renderFrame + j) / actualRate) * scene.rate);
				render[j * renderChannels] = renderChannels == 1 ? signal : 1.25f * signal;
				if (renderChannels == 2)
					render[j * 2 + 1] = 0.75f * signal;
			}
			play(processor, render.data(), playing, renderTime + jitter * renderStamps.bipolar());
			renderFrame += playing;
		}
		record(processor, result.samples.data() + i, count, captureTime + jitter * micStamps.bipolar());
		i += count;
	}
	return result;
}

struct RawResults
{
	Result echoOnly;
	Result withPreprocess;
};

RawResults rawSpeex(const Scene& scene)
{
	const unsigned rate = 16000, block = rate / 100;
	const size_t samples = scene.far.size() * rate / scene.rate;
	auto input = scene.echo;
	if (!scene.near.empty())
	{
		for (size_t i = 0; i < input.size(); ++i)
			input[i] += scene.near[i];
	}
	std::vector<float> micSignal(samples), farSignal(samples);
	unsigned delay = 0;
	using ResamplerPtr = std::unique_ptr<SpeexResamplerState, decltype(&speex_resampler_destroy)>;
	ResamplerPtr resampler(nullptr, speex_resampler_destroy);
	if (scene.rate != rate)
	{
		resampler.reset(speex_resampler_init(2, scene.rate, rate, SPEEX_RESAMPLER_QUALITY_VOIP, nullptr));
		delay = speex_resampler_get_output_latency(resampler.get());
		spx_uint32_t in = input.size(), out = samples;
		speex_resampler_process_float(resampler.get(), 0, input.data(), &in, micSignal.data(), &out);
		CHECK(out == samples, out);
		in = scene.far.size();
		out = samples;
		speex_resampler_process_float(resampler.get(), 1, scene.far.data(), &in, farSignal.data(), &out);
		CHECK(out == samples, out);
	}
	else
	{
		micSignal = std::move(input);
		farSignal = scene.far;
	}
	RawResults result{{std::vector<float>(samples), delay}, {std::vector<float>(samples), delay + block}};
	using EchoPtr = std::unique_ptr<SpeexEchoState, decltype(&speex_echo_state_destroy)>;
	using PrePtr = std::unique_ptr<SpeexPreprocessState, decltype(&speex_preprocess_state_destroy)>;
	EchoPtr echo(speex_echo_state_init(block, block * 24), speex_echo_state_destroy);
	PrePtr preprocess(speex_preprocess_state_init(block, rate), speex_preprocess_state_destroy);
	spx_int32_t samplingRate = rate, noiseDb = -20, echoDb = -35, echoActiveDb = -12;
	speex_echo_ctl(echo.get(), SPEEX_ECHO_SET_SAMPLING_RATE, &samplingRate);
	speex_preprocess_ctl(preprocess.get(), SPEEX_PREPROCESS_SET_NOISE_SUPPRESS, &noiseDb);
	speex_preprocess_ctl(preprocess.get(), SPEEX_PREPROCESS_SET_ECHO_SUPPRESS, &echoDb);
	speex_preprocess_ctl(preprocess.get(), SPEEX_PREPROCESS_SET_ECHO_SUPPRESS_ACTIVE, &echoActiveDb);
	speex_preprocess_ctl(preprocess.get(), SPEEX_PREPROCESS_SET_ECHO_STATE, echo.get());

	std::array<spx_int16_t, block> mic{}, ref{}, cancelled{};
	for (size_t base = 0; base + block <= samples; base += block)
	{
		for (size_t i = 0; i < block; ++i)
		{
			mic[i] = static_cast<spx_int16_t>(std::round(16384.0f * std::clamp(micSignal[base + i], -1.0f, 1.0f)));
			ref[i] = static_cast<spx_int16_t>(std::round(16384.0f * std::clamp(farSignal[base + i], -1.0f, 1.0f)));
		}
		speex_echo_cancellation(echo.get(), mic.data(), ref.data(), cancelled.data());
		for (size_t i = 0; i < block; ++i)
			result.echoOnly.samples[base + i] = cancelled[i] / 16384.0f;
		speex_preprocess_run(preprocess.get(), cancelled.data());
		for (size_t i = 0; i < block; ++i)
			result.withPreprocess.samples[base + i] = cancelled[i] / 16384.0f;
	}
	return result;
}

double echoReduction(const Scene& scene, const Result& result, double from, double to, unsigned resultRate)
{
	const size_t begin = static_cast<size_t>(from * resultRate);
	const size_t end = std::min(static_cast<size_t>(to * resultRate), result.samples.size() - result.delay);
	const double seconds = double(end - begin) / resultRate;
	const double after = power(result.samples, begin + result.delay, end - begin);
	const double before = power(scene.echo, static_cast<size_t>(from * scene.rate),
		static_cast<size_t>(seconds * scene.rate));
	return db(before / after);
}

void checkEcho(const char* label, const Scene& scene, const Result& result, const RawResults& raw,
	double from, double to, double threshold)
{
	const double reduced = echoReduction(scene, result, from, to, scene.rate);
	const double baseline = echoReduction(scene, raw.echoOnly, from, to, 16000);
	const double combined = echoReduction(scene, raw.withPreprocess, from, to, 16000);
	std::printf("%s %.3f dB; raw echo %.3f dB; raw with preprocess %.3f dB\n", label, reduced, baseline, combined);
	CHECK(reduced >= threshold, reduced);
}

struct Similarity
{
	double correlation;
	double level;
};

Similarity compare(const std::vector<float>& clean, const Result& result, unsigned rate,
	double from, double to, unsigned decimation = 1)
{
	const size_t start = static_cast<size_t>(from * rate);
	const size_t end = std::min(static_cast<size_t>(to * rate), result.samples.size() - result.delay);
	double dot = 0.0, cleanPower = 0.0, resultPower = 0.0;
	for (size_t i = start; i < end; ++i)
	{
		const double a = clean[i * decimation];
		const double b = result.samples[i + result.delay];
		dot += a * b;
		cleanPower += a * a;
		resultPower += b * b;
	}
	return {dot / std::sqrt(cleanPower * resultPower), db(resultPower / cleanPower)};
}

void echoTests()
{
	const Scene room48(48000, 10.025);
	const RawResults raw48 = rawSpeex(room48);
	checkEcho("T1 48k mono", room48, runScene(room48, 48000, 1), raw48, 5, 10, 25);
	checkEcho("T1 44.1k stereo to 48k mono", room48, runScene(room48, 44100, 2), raw48, 5, 10, 20);
	checkEcho("T1 independent 5 ms jitter", room48, runScene(room48, 48000, 1, 0.005), raw48, 5, 10, 20);

	const Scene room16(16000, 10.025);
	checkEcho("T1 16k mono", room16, runScene(room16, 16000, 1), rawSpeex(room16), 5, 10, 20);

}

void driftTest(bool jittered)
{
	const Scene longRoom(48000, 60.025);
	const auto raw = rawSpeex(longRoom);
	if (jittered)
	{
		const auto result = runScene(longRoom, 48000, 1, 0.005, -0.0002);
		checkEcho("P2 jitter with 200 ppm drift seconds 5–60", longRoom, result, raw, 5, 60, 20);
		checkEcho("P2 jitter with 200 ppm drift seconds 55–60", longRoom, result, raw, 55, 60, 20);
	}
	else
	{
		const auto result = runScene(longRoom, 48000, 1, 0.0, 0.0002);
		checkEcho("T1 200 ppm drift seconds 5–60", longRoom, result, raw, 5, 60, 20);
		checkEcho("T1 200 ppm drift seconds 55–60", longRoom, result, raw, 55, 60, 20);
	}
}

void talkAndRestartTests()
{
	const Scene talk(48000, 12.025, true);
	const auto similarity = compare(talk.near, runScene(talk, 48000, 1), 48000, 5, 12);
	const auto aligned = rawSpeex(talk);
	const auto rawTalk = compare(talk.near, aligned.withPreprocess, 16000, 5, 12, 3);
	const double inputBalance = db(power(talk.near, 5 * talk.rate, 7 * talk.rate)
		/ power(talk.echo, 5 * talk.rate, 7 * talk.rate));
	std::printf("T2 r %.4f, level %+.3f dB; raw with preprocess r %.4f, level %+.3f dB; input balance %+.3f dB\n",
		similarity.correlation, similarity.level, rawTalk.correlation, rawTalk.level, inputBalance);
	CHECK(similarity.correlation >= 0.85, similarity.correlation);
	CHECK(std::abs(similarity.level) <= 4.0, similarity.level);

	const Scene changing(48000, 24.025, false, 6.0, 13.017, 15.017, 0.014);
	const auto changed = runScene(changing, 48000, 1, 0.0, 0.0, 0.014, true);
	const auto rawChanged = rawSpeex(changing);
	checkEcho("T5 changed room before 8 s", changing, changed, rawChanged, 12, 13, 20);
	checkEcho("T5 restart before 5 s", changing, changed, rawChanged, 19.017, 20.017, 20);
}

Result micOnly(const std::vector<float>& source, unsigned rate, bool gain, bool silentSpeaker = false)
{
	VoiceProcessor processor({double(rate), 1}, {double(rate), 1});
	processor.setAutomaticGain(gain);
	Result result{source, processor.latencyFrames()};
	std::array<float, 480> silence{};
	for (size_t i = 0; i < source.size(); i += silence.size())
	{
		const size_t count = std::min(silence.size(), source.size() - i);
		if (silentSpeaker)
			play(processor, silence.data(), count, double(i) / rate);
		record(processor, result.samples.data() + i, count, double(i) / rate);
	}
	return result;
}

void micTests()
{
	const unsigned rate = 48000;
	const auto near = speech(rate, 7.1, 0xa39d1196, -23.0);
	const auto plain = micOnly(near, rate, false);
	const auto silence = micOnly(near, rate, false, true);
	const auto similarity = compare(near, plain, rate, 2, 7);
	std::printf("T3 r %.4f, level %+.3f dB\n", similarity.correlation, similarity.level);
	CHECK(similarity.correlation >= 0.9, similarity.correlation);
	CHECK(std::abs(similarity.level) <= 2.0, similarity.level);
	const bool same = std::memcmp(plain.samples.data(), silence.samples.data(), near.size() * sizeof(float)) == 0;
	CHECK(same, same);

	const auto stationary = noise(rate, 6.1, -45.0);
	const auto filtered = micOnly(stationary, rate, false);
	const auto reduced = db(power(stationary, rate * 3, rate * 3) /
		power(filtered.samples, rate * 3 + filtered.delay, rate * 3));
	std::printf("T4 noise reduction %.3f dB\n", reduced);
	CHECK(reduced >= 10.0, reduced);

	const auto quiet = speech(rate, 10.1, 0x7a460759, -40.0);
	const auto quietPlain = micOnly(quiet, rate, false);
	const auto quietLouder = micOnly(quiet, rate, true);
	const auto plainLevel = compare(quiet, quietPlain, rate, 2, 10).level;
	const auto quietLevel = compare(quiet, quietLouder, rate, 2, 10).level;
	std::vector<float> loud(static_cast<size_t>(9.1 * rate));
	for (size_t i = 0; i < loud.size(); ++i)
		loud[i] = static_cast<float>((0.7 + 0.3 * std::sin(2.0 * pi * 7.0 * i / rate))
			* std::sin(2.0 * pi * 763.0 * i / rate));
	normalize(loud, -6.0);
	const auto loudOutput = micOnly(loud, rate, true);
	const auto floor = noise(rate, 9.025, -60.0);
	const auto floorOutput = micOnly(floor, rate, true);
	const auto floorLevel = compare(floor, floorOutput, rate, 2, 9).level;
	float peak = 0.0f, inputPeak = 0.0f;
	for (size_t i = 0; i < loudOutput.samples.size(); ++i)
	{
		inputPeak = std::max(inputPeak, std::abs(loud[i]));
		peak = std::max(peak, std::abs(loudOutput.samples[i]));
	}
	CHECK(inputPeak < 1.0, inputPeak);
	std::printf("T9 gain off speech %+.3f dB; quiet with AGC %+.3f dB (%+.3f dB vs off); loud peak %.6f; noise %+.3f dB\n",
		plainLevel, quietLevel, quietLevel - plainLevel, peak, floorLevel);
	CHECK(std::abs(similarity.level) <= 1.0, similarity.level);
	CHECK(quietLevel > 0.0 && quietLevel > plainLevel, quietLevel);
	CHECK(peak < 1.0, peak);
	CHECK(floorLevel <= 12.0, floorLevel);
}

void bypassTests()
{
	Random random{0xaadd2357};
	double maxLatency = 0.0;
	size_t totalFrames = 0;
	size_t mismatches = 0;
	for (unsigned rate : {8000u, 11025u, 16000u, 22050u, 44100u, 48000u, 96000u, 192000u})
	{
		for (unsigned channels : {1u, 2u, 8u})
		{
			VoiceProcessor processor({double(rate), channels}, {44100, 2});
			processor.setBypass(true);
			const size_t delay = processor.latencyFrames();
			maxLatency = std::max(maxLatency, 1000.0 * delay / rate);
			CHECK(1000 * delay <= 35 * rate, double(delay) * 1000 / rate);
			const size_t count = 2 * delay + 2 * maxCall;
			std::vector<float> original(count * channels);
			for (auto& sample : original)
				sample = static_cast<float>(random.bipolar());
			original[13] = -0.0f;
			original[28] = std::numeric_limits<float>::denorm_min();
			auto actual = original;
			for (size_t i = 0; i < count;)
			{
				const size_t n = std::min<size_t>(1 + random.next() % maxCall, count - i);
				record(processor, actual.data() + i * channels, n, double(i) / rate);
				i += n;
			}
			const float zero = 0.0f;
			for (size_t i = 0; i < delay * channels; ++i)
				mismatches += std::memcmp(&actual[i], &zero, sizeof(float)) != 0;
			for (size_t i = delay * channels; i < count * channels; ++i)
				mismatches += std::memcmp(&actual[i], &original[i - delay * channels], sizeof(float)) != 0;
			totalFrames += count;

			processor.reset();
			auto sample = 0.25f;
			record(processor, &sample, 0, 0);
			std::array<float, 8> resetOutput{};
			resetOutput.fill(0.25f);
			record(processor, resetOutput.data(), 1, 0);
			CHECK(std::all_of(resetOutput.begin(), resetOutput.begin() + channels,
				[](float v) { return v == 0.0f; }), resetOutput[0]);
		}
	}
	std::printf("T6 %zu frames, %zu bit mismatches, maximum latency %.3f ms\n", totalFrames, mismatches, maxLatency);
	CHECK(mismatches == 0, mismatches);

	constexpr unsigned rate = 48000;
	VoiceProcessor processor({rate, 1}, {rate, 1});
	auto wave = speech(rate, 5.025, 0x61210021, -32.0);
	auto control = wave;
	auto baseline = micOnly(wave, rate, true);
	auto withoutGain = micOnly(wave, rate, false);
	const auto stepAt = [](const auto& samples, size_t i) { return double(samples[i]) - samples[i - 1]; };
	const std::array<size_t, 4> switches{96083, 110119, 124357, 188797};
	size_t offset = 0;
	for (size_t change = 0; change <= switches.size(); ++change)
	{
		const auto end = change < switches.size() ? switches[change] : wave.size();
		for (; offset < end;)
		{
			const auto n = std::min<size_t>(maxCall, end - offset);
			record(processor, control.data() + offset, n, double(offset) / rate);
			offset += n;
		}
		if (change < 2)
			processor.setBypass(change == 0);
		else
			processor.setAutomaticGain(change != 2);
	}

	double excess = 0.0;
	for (size_t change = 0; change < switches.size(); ++change)
	{
		const auto i = switches[change];
		const double ungainedStep = stepAt(withoutGain.samples, i);
		const double dryStep = stepAt(wave, i - processor.latencyFrames());
		const double automaticStep = stepAt(baseline.samples, i);
		const double normalStep = std::max({std::abs(ungainedStep), std::abs(dryStep), std::abs(automaticStep)});
		const double changeStep = std::abs(stepAt(control, i));
		excess = std::max(excess, changeStep - normalStep);
		CHECK(changeStep <= normalStep, changeStep - normalStep);
	}
	const double defaultDifference = db(power(baseline.samples, rate, rate) /
		power(withoutGain.samples, rate, rate));
	std::printf("T6 largest excess step at control changes %.6f; T9 default gain increase %.3f dB\n",
		excess, defaultDifference);
	CHECK(defaultDifference > 0.0, defaultDifference);
	CHECK(std::memcmp(control.data() + rate, baseline.samples.data() + rate, rate * sizeof(float)) == 0,
		defaultDifference);
}

void extremeTests()
{
	unsigned peakCount = 0;
	float peak = 0.0f;
	size_t differences = 0;
	for (const auto& formats : {std::array<unsigned, 4>{192000, 8000, 8, 8},
		std::array<unsigned, 4>{8000, 192000, 1, 8}, std::array<unsigned, 4>{11025, 22050, 2, 1},
		std::array<unsigned, 4>{48000, 48000, 1, 1}})
	{
		const auto mic = formats[0], speaker = formats[1], mics = formats[2], speakers = formats[3];
		VoiceProcessor processor({double(mic), mics}, {double(speaker), speakers});
		VoiceProcessor finite({double(mic), mics}, {double(speaker), speakers});
		std::vector<float> far(maxCall * speakers), near(maxCall * mics);
		auto cleanFar = far;
		auto cleanNear = near;
		size_t position = 0;
		size_t played = 0;
		for (const size_t count : {size_t(1), size_t(8192), size_t(1), size_t(8192)})
		{
			while (double(played) / speaker < double(position + count) / mic)
			{
				const size_t rendered = played == 0 ? 1 : maxCall;
				for (size_t i = 0; i < rendered * speakers; ++i)
					far[i] = cleanFar[i] = ((played + i / speakers) / 61) % 2 ? -1.0f : 1.0f;
				far[0] = std::numeric_limits<float>::quiet_NaN();
				far[rendered * speakers - 1] = -std::numeric_limits<float>::infinity();
				cleanFar[0] = cleanFar[rendered * speakers - 1] = 0.0f;
				play(processor, far.data(), rendered, double(played) / speaker);
				play(finite, cleanFar.data(), rendered, double(played) / speaker);
				played += rendered;
			}
			for (size_t i = 0; i < count * mics; ++i)
				near[i] = cleanNear[i] = ((position + i / mics) / 39) % 2 ? -1.0f : 1.0f;
			near[0] = std::numeric_limits<float>::infinity();
			near[count * mics - 1] = std::numeric_limits<float>::quiet_NaN();
			cleanNear[0] = cleanNear[count * mics - 1] = 0.0f;
			record(processor, near.data(), count, double(position) / mic);
			record(finite, cleanNear.data(), count, double(position) / mic);
			for (size_t i = 0; i < count * mics; ++i)
			{
				peakCount += !std::isfinite(near[i]) || std::abs(near[i]) > 1.0f;
				peak = std::max(peak, std::abs(near[i]));
				differences += near[i] != cleanNear[i];
			}
			position += count;
		}
	}
	std::printf("T7 peak %.6f, out of range %u, differences from explicit silence %zu\n", peak, peakCount, differences);
	CHECK(peakCount == 0, peakCount);
	CHECK(differences == 0, differences);

	unsigned validRejected = 0;
	for (const auto invalid : {VoiceProcessor::Format{7999, 1}, {192001, 1}, {48000, 0}, {48000, 9},
		{std::numeric_limits<double>::quiet_NaN(), 1}})
	{
		try
		{
			VoiceProcessor rejected({48000, 1}, invalid);
			++validRejected;
		}
		catch (const std::invalid_argument&)
		{
		}
	}
	CHECK(validRejected == 0, validRejected);
}

void channelTest()
{
	constexpr double rate = 44100.25;
	constexpr unsigned count = 44100;
	constexpr unsigned channels = 8;
	auto active = speech(44100, 1, 0x34a7de61, -20.0);
	std::vector<float> mic(count * channels);
	for (unsigned i = 0; i < count; ++i)
	{
		mic[i * channels + 1] = active[i];
		mic[i * channels + 6] = -active[i] * 0.5f;
	}
	VoiceProcessor processor({rate, channels}, {22050.5, 3});
	processor.setAutomaticGain(false);
	for (unsigned i = 0; i < count; i += 1103)
		record(processor, mic.data() + i * channels, std::min(1103u, count - i), i / rate);
	float bleed = 0.0f;
	double sum1 = 0.0, sum6 = 0.0, dot = 0.0;
	for (unsigned i = 0; i < count; ++i)
	{
		for (unsigned channel = 0; channel < channels; ++channel)
		{
			if (channel != 1 && channel != 6)
				bleed = std::max(bleed, std::abs(mic[i * channels + channel]));
		}
		const double a = mic[i * channels + 1], b = mic[i * channels + 6];
		sum1 += a * a;
		sum6 += b * b;
		dot += a * b;
	}
	const double correlation = dot / std::sqrt(sum1 * sum6);
	std::printf("P3 eight-channel isolation peak %.6f; opposite-channel correlation %.6f\n", bleed, correlation);
	CHECK(bleed == 0.0f, bleed);
	CHECK(correlation <= -0.98, correlation);
}

void queueTest()
{
	const unsigned rate = 16000;
	const Scene scene(rate, 10.025);
	const auto raw = rawSpeex(scene);
	VoiceProcessor processor({rate, 1}, {rate, 1});
	processor.setAutomaticGain(false);
	Result result{scene.echo, processor.latencyFrames()};
	// Fill the queue before the consumer starts, then give capture time to catch up.
	constexpr unsigned preload = 3 * rate;
	for (size_t i = 0; i < preload; i += 8000)
		play(processor, scene.far.data() + i, 8000, double(i) / rate);
	for (size_t i = 0; i < result.samples.size(); i += 160)
	{
		const auto count = std::min<size_t>(160, result.samples.size() - i);
		if (i >= preload)
			play(processor, scene.far.data() + i, count, double(i) / rate);
		if (i < 7 * rate || i >= 7 * rate + 640)
			record(processor, result.samples.data() + i, count, double(i) / rate);
	}
	checkEcho("T8 queue overflow and capture timestamp restart", scene, result, raw, 9, 10, 20);
}

void threadTest()
{
	constexpr unsigned rate = 48000;
	constexpr size_t frames = 5 * rate;
	VoiceProcessor processor({rate, 2}, {44100, 8});
	const auto start = std::chrono::steady_clock::now() + std::chrono::milliseconds(30);
	unsigned renderAllocs = 0, captureAllocs = 0, invalid = 0;
	std::thread renderer([&] {
		Random random{0x11a3b2fb};
		std::array<float, maxCall * 8> samples{};
		constexpr unsigned renderRate = 44100;
		for (size_t i = 0; i < 5 * renderRate;)
		{
			const size_t n = std::min<size_t>(1 + random.next() % maxCall, 5 * renderRate - i);
			for (size_t j = 0; j < n * 8; ++j)
				samples[j] = static_cast<float>(0.12 * random.bipolar());
			std::this_thread::sleep_until(start + std::chrono::microseconds(1000000 * i / renderRate));
			processor.setAutomaticGain(random.next() & 1);
			processor.setBypass(random.next() & 1);
			play(processor, samples.data(), n, double(i) / renderRate);
			i += n;
		}
		renderAllocs = allocations;
	});
	std::thread recorder([&] {
		Random random{0x19743245};
		std::array<float, maxCall * 2> samples{};
		for (size_t i = 0; i < frames;)
		{
			const size_t n = std::min<size_t>(1 + random.next() % maxCall, frames - i);
			for (size_t j = 0; j < n * 2; ++j)
				samples[j] = static_cast<float>(0.15 * random.bipolar());
			std::this_thread::sleep_until(start + std::chrono::microseconds(1000000 * i / rate));
			record(processor, samples.data(), n, double(i) / rate);
			for (size_t j = 0; j < n * 2; ++j)
				invalid += !std::isfinite(samples[j]) || std::abs(samples[j]) > 1.0f;
			i += n;
		}
		captureAllocs = allocations;
	});
	renderer.join();
	recorder.join();
	std::this_thread::sleep_until(start + std::chrono::seconds(5));
	std::printf("T8 5 s concurrent callbacks; allocation hooks playback %u, capture %u; invalid samples %u\n",
		renderAllocs, captureAllocs, invalid);
	CHECK(renderAllocs == 0, renderAllocs);
	CHECK(captureAllocs == 0, captureAllocs);
	CHECK(invalid == 0, invalid);
}

void cpuTest()
{
	constexpr unsigned rate = 48000;
	constexpr unsigned block = 480;
	const auto far = speech(rate, 10, 0x2329384d, -23.0);
	auto mic = room(far, rate, 0x762381ef);
	VoiceProcessor processor({rate, 1}, {rate, 1});
	const auto cpuStart = std::clock();
	const auto wallStart = std::chrono::steady_clock::now();
	for (size_t i = 0; i < far.size(); i += block)
	{
		play(processor, far.data() + i, block, double(i) / rate);
		record(processor, mic.data() + i, block, double(i) / rate);
	}
	const double cpu = double(std::clock() - cpuStart) / CLOCKS_PER_SEC;
	const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - wallStart).count();
	std::printf("T9 10 s of 48k mono CPU %.6f s, wall %.6f s\n", cpu, wall);
#if !defined(VP_SANITIZER_BUILD)
	CHECK(cpu <= 0.5, cpu);
#endif
}
}

int main(int argc, char** argv)
{
	std::setvbuf(stdout, nullptr, _IOLBF, 0);
	const char* suite = argc == 1 ? "all" : argv[1];
	const auto run = [suite](const char* name) { return std::strcmp(suite, "all") == 0 || std::strcmp(suite, name) == 0; };
	const unsigned before = allocations;
	{
		CountAllocations guard;
		std::free(__wrap_calloc(5, 6));
		void* (*volatile allocate)(size_t) = ::operator new;
		::operator delete(allocate(32));
	}
	const unsigned hookHits = allocations - before;
	CHECK(hookHits == 2, hookHits);
	allocations = before;

	if (run("echo"))
		echoTests();
	if (run("drift"))
		driftTest(false);
	if (run("jitter-drift"))
		driftTest(true);
	if (run("talk-restart"))
		talkAndRestartTests();
	if (run("mic"))
		micTests();
	if (run("edges"))
	{
		bypassTests();
		extremeTests();
		channelTest();
		queueTest();
	}
	if (run("threads"))
		threadTest();
	if (run("cpu"))
		cpuTest();
	const bool valid = run("echo") || run("drift") || run("jitter-drift") || run("talk-restart")
		|| run("mic") || run("edges") || run("threads") || run("cpu");
	CHECK(valid, argc);
	std::printf("Main-thread callback allocations %u; allocation hook self-check %u/2\n", allocations, hookHits);
	CHECK(allocations == 0, allocations);
	return failures == 0 ? 0 : 1;
}
