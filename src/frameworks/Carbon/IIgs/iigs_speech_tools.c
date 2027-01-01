// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The two speech tool sets, $32 and $33. No manual at hand has them, so everything beyond functions 1 to 6, which each tool set has
// (Toolbox Reference 2, table A-3), is in this file and rests on what a program does.

#include "iigs_sound.h"
#include "iigs_tools_internal.h"

enum { FIRST = 0x32, STARTED = 1, BAD_TEXT, NOT_STARTED, BUSY };

/* GUESS: function $09 speaks a text of phoneme codes. One public third-party program asks for both tool sets with LoadTools and calls
 * functions $02 and $03, without parameters, and $09 of each. $09 gets three words, then a pointer to a Pascal string, and has no
 * result. The words were always $0150, $0008 and $0002 for $32, and $0050, $0004 and $0007 for $33.
 * Assumed are that the first word is the volume, the second one the speed and the third one the pitch; that $32 is the low voice
 * and $33 the high one; that the call returns when the text is spoken; the errors, which are 1 for a set that is started, 2 for a string
 * that cannot be read, 3 for a set that is not started and 4 while another text is spoken; and version 1.0.
 * Test: iigs_sound_speech.
 */
static struct iigs_speech_settings settings_of(const uint32_t *words, unsigned voice)
{
	/* iigs_speech_prepare limits each of them. */
	return (struct iigs_speech_settings){.volume = words[0], .speed = words[1], .pitch = words[2], .high = voice == 1};
}

static uint16_t speak(struct iigs_invocation *call, unsigned voice)
{
	struct iigs_sound *sound = call->context;
	uint32_t address = call->arguments[3] & 0xffffff;
	uint8_t length, text[IIGS_SPEECH_TEXT];
	if (sound->speech.playing)
		return BUSY;
	if (!iigs_guest_read(sound->memory, address, &length, 1) || (length && !iigs_guest_read(sound->memory, address + 1, text, length)))
		return BAD_TEXT;
	struct iigs_speech_settings settings = settings_of(call->arguments, voice);
	iigs_speech_prepare(&sound->speech.text, text, length, &settings);
	if (!sound->speech.text.frames)
		return 0;
	sound->speech.playing = sound->speech.waits = true;
	sound->speech.voice = voice;
	sound->speech.stack = call->cpu->s;
	call->dispatch->result.stop = IIGS_DISPATCH_SPEECH;
	return 0;
}

static uint16_t speech_call(struct iigs_invocation *call)
{
	struct iigs_sound *sound = call->context;
	unsigned function = call->report->number >> 8, voice = (call->report->number & 0xff) - FIRST;
	uint16_t base = (uint16_t)(call->report->number << 8), error = 0;
	switch (function) {
	case 0x02:
		error = sound->speech.started[voice] ? STARTED : 0;
		sound->speech.started[voice] = sound->speech.used = true;
		break;
	case 0x06:
		call->value = sound->speech.started[voice] ? 0xffff : 0;
		break;
	case 0x09:
		/* The processor makes the call again until the text is spoken. A routine that interrupts it may shut the set down. */
		if (sound->speech.waits && sound->speech.voice == voice && sound->speech.stack == call->cpu->s) {
			if (sound->speech.playing)
				call->dispatch->result.stop = IIGS_DISPATCH_SPEECH;
			else
				sound->speech.waits = false;
			break;
		}
		error = sound->speech.started[voice] ? speak(call, voice) : NOT_STARTED;
		break;
	default: /* BootInit, ShutDown and Reset */
		sound->speech.started[voice] = false;
		if (sound->speech.voice == voice)
			sound->speech.playing = false;
	}
	return error ? base | error : 0;
}

static const iigs_handler functions[] = {
	[0x01] = speech_call, [0x02] = speech_call, [0x03] = speech_call, [0x05] = speech_call, [0x06] = speech_call, [0x09] = speech_call,
};
static const struct iigs_handler_table handlers = IIGS_HANDLER_TABLE(functions);

bool iigs_speech_register(struct iigs_sound *sound, struct iigs_dispatch *dispatch)
{
	const struct iigs_toolset set = {.version = 0x0100, .handlers = &handlers, .context = sound};
	return iigs_dispatch_register(dispatch, FIRST, set) && iigs_dispatch_register(dispatch, FIRST + 1, set);
}

void iigs_speech_mix(struct iigs_sound *sound, int16_t *sample)
{
	int16_t voice;
	if (!sound->speech.playing)
		return;
	if (!iigs_speech_render(&sound->speech.text, &voice, 1)) {
		sound->speech.playing = false;
		return;
	}
	int sum = *sample + voice;
	*sample = (int16_t)(sum > INT16_MAX ? INT16_MAX : sum < INT16_MIN ? INT16_MIN : sum);
}
