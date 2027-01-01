// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_speech.h"

#include <math.h>

struct sound {
	char code[2];
	uint16_t formants[3], glide[2];
	unsigned ms, closure;
	float voicing, friction;
};

/* The phoneme codes, the frequencies of three formants in Hz, the end of the glide of a diphthong, the time, and how much voice and noise
 * there is.
 * GUESS: chosen by ear and from general phonetics; exact sound of the original unknown. So are the numbers in the functions below. */
static const struct sound sounds[] = {
	{{'A','A'}, {760, 1120, 2520}, {0}, 174, 0, 1, 0},
	{{'A','E'}, {680, 1770, 2550}, {0}, 174, 0, 1, 0},
	{{'A','H'}, {620, 1250, 2540}, {0}, 158, 0, 1, 0},
	{{'A','O'}, {500,  860, 2440}, {0}, 165, 0, 1, 0},
	{{'A','X'}, {460, 1470, 2460}, {0}, 125, 0, 1, 0},
	{{'A','Y'}, {710, 1300, 2590}, {350, 2170}, 205, 0, 1, 0},
	{{'E','H'}, {550, 1850, 2570}, {0}, 153, 0, 1, 0},
	{{'E','R'}, {480, 1280, 1640}, {0}, 166, 0, 1, 0},
	{{'E','Y'}, {470, 2010, 2740}, {300, 2350}, 195, 0, 1, 0},
	{{'I','H'}, {390, 1980, 2680}, {0}, 144, 0, 1, 0},
	{{'I','Y'}, {280, 2280, 2960}, {0}, 157, 0, 1, 0},
	{{'O','W'}, {490,  920, 2530}, {295, 720}, 190, 0, 1, 0},
	{{'U','H'}, {420, 1080, 2300}, {0}, 153, 0, 1, 0},
	{{'U','W'}, {310,  750, 2220}, {0}, 160, 0, 1, 0},
	{{'N','G'}, {275, 1580, 2350}, {0}, 100, 0, .62f, 0},
	{{'S','H'}, {800, 2310, 3300}, {0}, 105, 0, 0, .70f},
	{{'T','H'}, {950, 1860, 3780}, {0},  86, 0, 0, .39f},
	{{'b'}, {440, 1080, 2150}, {0}, 69, 35, .50f, .42f},
	{{'d'}, {520, 1790, 2990}, {0}, 68, 34, .51f, .63f},
	{{'f'}, {900, 1550, 4240}, {0}, 86,  0, 0, .45f},
	{{'g'}, {430, 1450, 2320}, {0}, 73, 38, .52f, .51f},
	{{'j'}, {630, 1980, 3140}, {0}, 98, 26, .38f, .70f},
	{{'k'}, {640, 1560, 2570}, {0}, 79, 45, 0, .79f},
	{{'l'}, {370, 1260, 2630}, {0}, 80,  0, .77f, 0},
	{{'m'}, {260,  920, 2180}, {0}, 85,  0, .58f, 0},
	{{'n'}, {290, 1420, 2520}, {0}, 87,  0, .61f, 0},
	{{'p'}, {650, 1140, 2550}, {0}, 75, 43, 0, .57f},
	{{'r'}, {340, 1190, 1610}, {0}, 80,  0, .79f, 0},
	{{'s'}, {1150, 3230, 4920}, {0}, 92, 0, 0, .85f},
	{{'t'}, {820, 2330, 4080}, {0}, 72, 39, 0, .85f},
	{{'v'}, {650, 1440, 3610}, {0}, 78,  0, .47f, .38f},
	{{'w'}, {320,  815, 2240}, {0}, 78,  0, .80f, 0},
	{{'y'}, {300, 2050, 2780}, {0}, 77,  0, .76f, 0},
	{{'z'}, {940, 3020, 4650}, {0}, 89,  0, .39f, .62f},
};

static const struct sound *find_sound(unsigned first, unsigned second)
{
	for (size_t i = 0; i < sizeof(sounds) / sizeof(*sounds); ++i) {
		const struct sound *sound = &sounds[i];
		if ((unsigned)sound->code[0] == first &&
			(!sound->code[1] || (unsigned)sound->code[1] == second))
			return sound;
	}
	return NULL;
}

static float clamp(float value, float low, float high)
{
	return fminf(fmaxf(value, low), high);
}

static unsigned frames(float ms, float speed)
{
	return (unsigned)(ms * speed * ((float)IIGS_SPEECH_RATE / 1000.0f));
}

void iigs_speech_prepare(struct iigs_speech *speech, const uint8_t *text, size_t length,
	const struct iigs_speech_settings *settings)
{
	/* GUESS: the ranges of the settings */
	float volume = clamp(0.44f + (float)settings->volume * .00068f, .44f, .85f);
	float speed = 1.12f - clamp((float)settings->speed * .018f, 0, .42f); /* a factor of the time */
	float base_pitch = (settings->high ? 172.0f : 103.0f) + clamp((float)settings->pitch * 1.5f, 0, 26);

	*speech = (struct iigs_speech){.volume = volume, .noise = 0xf53a9721u};
	length = length < IIGS_SPEECH_TEXT ? length : IIGS_SPEECH_TEXT;
	int stress = -1;
	for (size_t i = 0; i < length && speech->frames < IIGS_SPEECH_MAX; ++i) {
		unsigned first = text[i], second = i + 1 < length ? text[i + 1] : 0;
		const struct sound *sound = find_sound(first, second);
		struct iigs_speech_phone phone = {0};
		/* GUESS: a digit changes the pitch and the length up to the next vowel or pause. A period, an ampersand and a backslash are
		 * pauses, and before a period the pitch falls. Of two stops in a row the first only closes. */
		if (first >= '0' && first <= '9') {
			stress = (int)first - '0';
			continue;
		}
		if (sound) {
			bool vowel = sound->voicing == 1;
			float emphasis = stress < 0 ? 0 : (float)stress - 3.0f;
			phone = (struct iigs_speech_phone){
				.formants = {sound->formants[0], sound->formants[1], sound->formants[2]},
				.glide = {sound->glide[0], sound->glide[1]},
				.frames = frames((float)sound->ms * (1 + emphasis * (vowel ? .032f : .012f)), speed),
				.closure = frames((float)sound->closure, speed),
				.pitch = base_pitch * (1 + emphasis * .027f),
				.voicing = sound->voicing, .friction = sound->friction,
			};
			if (phone.closure && speech->count) {
				struct iigs_speech_phone *previous = &speech->phones[speech->count - 1];
				if (previous->closure) {
					speech->frames -= previous->frames - previous->closure;
					previous->frames = previous->closure;
				}
			}
			if (vowel)
				stress = -1;
			i += sound->code[1] != 0;
		} else {
			unsigned ms;
			switch (first) {
			case ' ': ms = 32; break;
			case '.': ms = 160; break;
			case '&': ms = 102; break;
			case '\\': ms = 46; break;
			default: continue;
			}
			if (first == '.') {
				for (unsigned j = speech->count; j && speech->phones[j - 1].pitch > 0; --j) {
					if (speech->phones[j - 1].voicing > 0) {
						speech->phones[j - 1].fall = true;
						break;
					}
				}
			}
			phone.frames = frames((float)ms, speed);
			stress = -1;
		}
		unsigned room = IIGS_SPEECH_MAX - speech->frames;
		if (phone.frames > room)
			phone.frames = room;
		speech->frames += phone.frames;
		speech->phones[speech->count++] = phone;
	}
}

static void filter_step(struct iigs_speech *speech, const struct iigs_speech_phone *phone)
{
	const float turn = 6.28318530718f;
	static const float weight[] = {1, .77f, .41f};
	float onset = fminf((float)speech->offset / 230.0f, 1);
	float glide = phone->glide[0] ? clamp((float)speech->offset / (float)phone->frames * 3 - 2, 0, 1) : 0;
	for (unsigned i = 0; i < 3; ++i) {
		float frequency = phone->formants[i];
		if (i < 2)
			frequency += glide * (phone->glide[i] - frequency);
		if (speech->phone && speech->phones[speech->phone - 1].formants[i]) {
			const struct iigs_speech_phone *before = &speech->phones[speech->phone - 1];
			float last = i < 2 && before->glide[i] ? before->glide[i] : before->formants[i];
			frequency = last + (frequency - last) * onset;
		}
		float width = phone->friction * 270 + 70 + (float)i * 26;
		float radius = expf(-.5f * turn * width / (float)IIGS_SPEECH_RATE);
		struct iigs_speech_filter *filter = &speech->filters[i];
		float angle = turn * frequency / (float)IIGS_SPEECH_RATE;
		filter->pole = 2 * radius * cosf(angle);
		filter->decay = radius * radius;
		filter->gain = (1 - radius) * sinf(angle) * weight[i];
	}
}

static int16_t sample(struct iigs_speech *speech, const struct iigs_speech_phone *phone)
{
	if (!phone->formants[0]) {
		for (unsigned i = 0; i < 3; ++i)
			speech->filters[i].previous = speech->filters[i].older = 0;
		speech->pulse = 0;
		return 0;
	}
	unsigned at = speech->offset, left = phone->frames - at;
	if (!(at & 31u))
		filter_step(speech, phone);
	float pitch = phone->pitch;
	if (speech->phone && speech->phones[speech->phone - 1].pitch > 0) {
		const struct iigs_speech_phone *before = &speech->phones[speech->phone - 1];
		float last = before->pitch * (before->fall ? .82f : 1);
		pitch = last + (pitch - last) * fminf((float)at / 450.0f, 1);
	}
	if (phone->fall)
		pitch *= .82f + .18f * fminf((float)left / 1600.0f, 1);
	float pulse = speech->pulse;
	speech->pulse = 0;
	speech->phase += pitch / (float)IIGS_SPEECH_RATE;
	if (speech->phase >= 1) {
		speech->phase -= 1;
		speech->pulse = speech->phase * (float)IIGS_SPEECH_RATE / pitch;
		pulse += 1 - speech->pulse;
	}
	speech->noise = speech->noise * 1664525u + 1013904223u;
	float noise = (float)(speech->noise >> 16) / 32768.0f - 1;
	float voice = phone->voicing, friction = phone->friction;
	if (at < phone->closure) {
		voice *= .18f;
		friction = 0;
	} else if (phone->closure) {
		float release = (float)(at - phone->closure);
		friction *= clamp(release / 66.0f, 0, 1) * clamp(1.3f - release / 480.0f, .15f, 1);
	}
	float excitation = voice * (3.4f * pulse + .12f * noise) + friction * noise;
	float mix = 0;
	for (unsigned i = 0; i < 3; ++i) {
		struct iigs_speech_filter *filter = &speech->filters[i];
		float value = filter->gain * excitation + filter->pole * filter->previous -
			filter->decay * filter->older;
		filter->older = filter->previous;
		filter->previous = value;
		mix += value;
	}
	float attack = fminf((float)at / 170.0f, 1);
	float release = clamp(((float)left - 2) / 170.0f, 0, 1);
	float level = mix * 14 * speech->volume;
	/* The samples are the differences of a value that starts and ends at 0, so the sum of each phone is 0 and there is no click between
	 * two of them. The limiter and the slope of the envelope keep the differences within 16 bits. */
	speech->dc_state = .986f * speech->dc_state + level / (1 + fabsf(level)) * 11000;
	int32_t integral = (int32_t)(speech->dc_state * (attack * attack) * (release * release));
	int32_t result = integral - speech->dc_integral;
	speech->dc_integral = integral;
	return (int16_t)result;
}

unsigned iigs_speech_render(struct iigs_speech *speech, int16_t *samples, unsigned count)
{
	unsigned made = 0;
	while (made < count && speech->phone < speech->count) {
		const struct iigs_speech_phone *phone = &speech->phones[speech->phone];
		samples[made++] = sample(speech, phone);
		if (++speech->offset == phone->frames) {
			++speech->phone;
			speech->offset = 0;
			speech->dc_state = 0;
		}
	}
	speech->played += made;
	return made;
}
