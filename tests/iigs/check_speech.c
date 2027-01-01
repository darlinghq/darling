// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The speech synthesizer: that the vowels have the resonances of the table, that all codes sound different, and that the samples have no
// clicks. How a word sounds is for the ear.

#include "iigs_speech.h"
#include "iigs_test.h"

#include <math.h>

static const struct iigs_speech_settings voices[] = {{.volume = 300, .speed = 8, .pitch = 2}, {.volume = 100, .speed = 4, .pitch = 7, .high = true}};
static const char sample_line[] = "3mAHn 1dEY, 3yEHs 2tERdEY.";

static uint32_t random_number(uint32_t *state)
{
	*state ^= *state << 13;
	*state ^= *state >> 17;
	*state ^= *state << 5;
	return *state;
}

static unsigned render(const char *text, const struct iigs_speech_settings *settings, int16_t *pcm, unsigned space)
{
	struct iigs_speech speech;
	iigs_speech_prepare(&speech, (const uint8_t *)text, strlen(text), settings);
	CHECK(speech.frames <= space);
	unsigned count = iigs_speech_render(&speech, pcm, space);
	int16_t extra;
	CHECK(count == speech.frames && !iigs_speech_render(&speech, &extra, 1));
	return count;
}

static double power(const int16_t *samples, unsigned count, unsigned frequency)
{
	double real = 0, imag = 0;
	double delta = 6.28318530718 * frequency / (double)IIGS_SPEECH_RATE;
	for (unsigned i = 0; i < count; ++i) {
		double window = .5 - .5 * cos(6.28318530718 * i / count);
		real += window * samples[i] * cos(delta * i);
		imag += window * samples[i] * sin(delta * i);
	}
	return real * real + imag * imag;
}

static unsigned peak(const int16_t *samples, unsigned target)
{
	double greatest = 0;
	unsigned best = 0;
	for (unsigned hz = target * 72 / 100; hz <= target * 128 / 100; hz += 5) {
		double amplitude = power(samples, 1300, hz);
		if (amplitude > greatest) {
			greatest = amplitude;
			best = hz;
		}
	}
	return best;
}

static double pitch(const int16_t *samples)
{
	double greatest = 0;
	unsigned best = 0;
	for (unsigned lag = 105; lag < 290; ++lag) {
		double xy = 0, xx = 0, yy = 0;
		for (unsigned i = 0; i < 1900; ++i) {
			double x = samples[i], y = samples[i + lag];
			xy += x * y;
			xx += x * x;
			yy += y * y;
		}
		double similarity = xy / sqrt(xx * yy);
		if (similarity > greatest) {
			greatest = similarity;
			best = lag;
		}
		/* Stop at the first pronounced maximum, before its octave. */
		if (greatest > .80 && similarity < greatest - .08)
			break;
	}
	CHECK(best > 0);
	return (double)IIGS_SPEECH_RATE / best;
}

static void check_pcm(const int16_t *pcm, unsigned count)
{
	int64_t sum = 0;
	int peak_level = 0;
	CHECK(count > 40 && !pcm[0] && !pcm[count - 1]);
	for (unsigned i = 0; i < count; ++i) {
		sum += pcm[i];
		const int level = abs(pcm[i]);
		if (level > peak_level)
			peak_level = level;
		if (i && (i < 20 || i > count - 20))
			CHECK(abs(pcm[i] - pcm[i - 1]) <= 600);
	}
	CHECK(peak_level > 100 && peak_level < 30000);
	CHECK(sum == 0);
}

static void synthesis(void)
{
	static int16_t pcm[IIGS_SPEECH_MAX], repeat[IIGS_SPEECH_RATE * 3];
	static const struct { const char *code; unsigned f1, f2; } vowels[] = {
		{"AA", 760, 1120}, {"AE", 680, 1770}, {"AH", 620, 1250}, {"AO", 500, 860},
		{"AX", 460, 1470}, {"AY", 710, 1300}, {"EH", 550, 1850}, {"ER", 480, 1280},
		{"EY", 470, 2010}, {"IH", 390, 1980}, {"IY", 280, 2280}, {"OW", 490, 920},
		{"UH", 420, 1080}, {"UW", 310, 750},
	};
	static const char *const consonants[] = {
		"NG", "SH", "TH", "b", "d", "f", "g", "j", "k", "l", "m", "n",
		"p", "r", "s", "t", "v", "w", "y", "z", "gk", "dd", "ddj",
	};
	uint32_t signatures[sizeof(vowels) / sizeof(*vowels) + sizeof(consonants) / sizeof(*consonants)];
	size_t n = 0;
	for (size_t i = 0; i < sizeof(signatures) / sizeof(*signatures); ++i) {
		bool vowel = i < sizeof(vowels) / sizeof(*vowels);
		const char *code = vowel ? vowels[i].code : consonants[i - sizeof(vowels) / sizeof(*vowels)];
		unsigned count = render(code, &voices[0], pcm, IIGS_SPEECH_MAX);
		check_pcm(pcm, count);
		if (vowel) {
			unsigned f1 = peak(pcm + 400, vowels[i].f1), f2 = peak(pcm + 400, vowels[i].f2);
			if (abs((int)f1 - (int)vowels[i].f1) * 100 > (int)vowels[i].f1 * 15 ||
				abs((int)f2 - (int)vowels[i].f2) * 100 > (int)vowels[i].f2 * 15)
				fprintf(stderr, "%s formants %u/%u Hz, expected %u/%u Hz\n", code, f1, f2, vowels[i].f1, vowels[i].f2);
			CHECK(abs((int)f1 - (int)vowels[i].f1) * 100 <= (int)vowels[i].f1 * 15);
			CHECK(abs((int)f2 - (int)vowels[i].f2) * 100 <= (int)vowels[i].f2 * 15);
		}
		uint32_t signature = 0;
		for (unsigned j = 0; j < count; ++j)
			signature = signature * 31 + (uint16_t)pcm[j];
		for (size_t j = 0; j < n; ++j)
			CHECK(signature != signatures[j]);
		signatures[n++] = signature;
	}
	double fundamental[2];
	for (unsigned voice = 0; voice < 2; ++voice) {
		unsigned count = render(sample_line, &voices[voice], pcm, IIGS_SPEECH_MAX);
		CHECK(count >= IIGS_SPEECH_RATE * 8 / 10 && count <= IIGS_SPEECH_RATE * 5 / 2);
		struct iigs_speech chunks;
		iigs_speech_prepare(&chunks, (const uint8_t *)sample_line, strlen(sample_line), &voices[voice]);
		unsigned filled = 0, block;
		while ((block = iigs_speech_render(&chunks, repeat + filled, 263)) != 0)
			filled += block;
		CHECK(filled == count);
		CHECK(!memcmp(pcm, repeat, count * sizeof(*pcm)));
		check_pcm(pcm, count);
		CHECK(render("AH", &voices[voice], pcm, IIGS_SPEECH_MAX) > 2500);
		fundamental[voice] = pitch(pcm + 300);
	}
	CHECK(fundamental[1] >= 1.4 * fundamental[0]);
	CHECK(!render("", &voices[0], pcm, IIGS_SPEECH_MAX));
	CHECK(!render("[/]???", &voices[0], pcm, IIGS_SPEECH_MAX));
	const char *const boundaries[] = {" ", ".", "&", "\\\\"};
	for (unsigned i = 0; i < sizeof(boundaries) / sizeof(*boundaries); ++i) {
		unsigned count = render(boundaries[i], &voices[0], pcm, IIGS_SPEECH_MAX);
		CHECK(count > 0);
		for (unsigned j = 0; j < count; ++j)
			CHECK(!pcm[j]);
	}
	unsigned shorter = render("0AH", &voices[0], pcm, IIGS_SPEECH_MAX);
	double lower = pitch(pcm + 300);
	CHECK(render("9AH", &voices[0], pcm, IIGS_SPEECH_MAX) > shorter);
	CHECK(pitch(pcm + 300) > lower);
	char longest[256];
	memset(longest, 'w', sizeof(longest) - 1);
	longest[255] = 0;
	CHECK(render(longest, &(struct iigs_speech_settings){0}, pcm, IIGS_SPEECH_MAX) > IIGS_SPEECH_RATE * 20);
	for (unsigned i = 0; i < 254; i += 2) {
		longest[i] = 'A';
		longest[i + 1] = 'Y';
	}
	CHECK(render(longest, &(struct iigs_speech_settings){0}, pcm, IIGS_SPEECH_MAX) == IIGS_SPEECH_MAX);
	check_pcm(pcm, IIGS_SPEECH_MAX);
}

/* Random bytes, half of them characters of codes */
static void random_text(void)
{
	static const char codes[] = "AEHOXYIRUWNGSTbdfgjklmnprstvwyz0123456789 .&\\";
	uint32_t seed = 0x591e7cd2;
	for (unsigned i = 0; i < 3000; ++i) {
		uint8_t text[IIGS_SPEECH_TEXT + 10];
		size_t length = random_number(&seed) % (sizeof(text) + 1);
		for (size_t j = 0; j < length; ++j) {
			uint32_t value = random_number(&seed);
			text[j] = value & 1 ? (uint8_t)codes[(value >> 1) % (sizeof(codes) - 1)] : (uint8_t)(value >> 8);
		}
		struct iigs_speech speech;
		iigs_speech_prepare(&speech, text, length, &(struct iigs_speech_settings){
			random_number(&seed), random_number(&seed) & 0xffff, random_number(&seed) & 0xffff, i & 1});
		CHECK(speech.count <= IIGS_SPEECH_TEXT && speech.frames <= IIGS_SPEECH_MAX);
		int16_t samples[512];
		unsigned made, all = 0;
		while (i % 16 == 0 && (made = iigs_speech_render(&speech, samples, 512)) != 0)
			all += made;
		CHECK(i % 16 || all == speech.frames);
	}
}

int main(void)
{
	synthesis();
	random_text();
	return 0;
}
