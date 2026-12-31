// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_host_audio.h"

#include <Carbon/Carbon.h>
#include <stdatomic.h>
#include <stdlib.h>

/* A piece is a hundredth of a second. Eight of them are ahead of what is heard, and the rest is for a poll that comes late. */
enum { PIECE = IIGS_DOC_RATE / 100, PIECES = 12, AHEAD = 80000, LATE = 100000, PIECE_TIME = 10000 };

struct iigs_output {
	struct iigs_sound *sound;
	SndChannelPtr channel;
	SndCallBackUPP callback;
	bool failed;
	atomic_uint played;  /* counted by the Sound Manager's thread */
	unsigned queued;
	uint64_t made;       /* until when there is sound, in microseconds */
	struct {
		ExtSoundHeader header;
		int16_t samples[PIECE];
	} pieces[PIECES];
};

static pascal void piece_done(SndChannelPtr channel, SndCommand *command)
{
	(void)command;
	atomic_fetch_add(&((struct iigs_output *)channel->userInfo)->played, 1);
}

static uint64_t now(void)
{
	UnsignedWide time;
	Microseconds(&time);
	return (uint64_t)time.hi << 32 | time.lo;
}

struct iigs_output *iigs_output_create(struct iigs_sound *sound)
{
	struct iigs_output *output = calloc(1, sizeof(*output));
	if (!output)
		return NULL;
	output->sound = sound;
	atomic_init(&output->played, 0);
	return output;
}

static void close_channel(struct iigs_output *output)
{
	if (output->channel)
		SndDisposeChannel(output->channel, true);
	if (output->callback)
		DisposeSndCallBackUPP(output->callback);
	output->channel = NULL;
	output->callback = NULL;
}

void iigs_output_close(struct iigs_output *output)
{
	if (output) {
		close_channel(output);
		free(output);
	}
}

static bool open_channel(struct iigs_output *output)
{
	if (output->channel)
		return true;
	output->callback = NewSndCallBackUPP(piece_done);
	if (output->callback && SndNewChannel(&output->channel, sampledSynth, 0, output->callback) == noErr) {
		output->channel->userInfo = (long)output;
		return true;
	}
	output->channel = NULL;
	return false;
}

static void make_piece(struct iigs_output *output)
{
	unsigned waiting = output->queued - atomic_load(&output->played);
	bool silent = !iigs_sound_sounds(output->sound) && !waiting;
	int16_t unused[PIECE];
	unsigned slot = output->queued % PIECES;
	/* A device that is behind loses a piece, and the notes do not wait for it. */
	bool full = waiting >= PIECES, heard = !silent && !full && !output->failed;
	int16_t *samples = heard ? output->pieces[slot].samples : unused;
	iigs_sound_render(output->sound, samples, PIECE);
	if (!heard)
		return;
	output->pieces[slot].header = (ExtSoundHeader){
		.samplePtr = (Ptr)samples, .numChannels = 1, .sampleRate = (UnsignedFixed)IIGS_DOC_RATE << 16, .encode = extSH,
		.baseFrequency = kMiddleC, .numFrames = PIECE, .sampleSize = 16,
	};
	SndCommand play = {.cmd = bufferCmd, .param2 = (long)&output->pieces[slot].header}, tell = {.cmd = callBackCmd};
	if (open_channel(output) && SndDoCommand(output->channel, &play, true) == noErr &&
		SndDoCommand(output->channel, &tell, true) == noErr) {
		++output->queued;
	} else {
		/* It may have the piece and not the command to tell of its end, so it is not used any more. */
		close_channel(output);
		output->failed = true;
	}
}

void iigs_output_poll(struct iigs_output *output)
{
	uint64_t time = now();
	if (output->made + LATE < time)
		output->made = time;
	for (; output->made < time + AHEAD; output->made += PIECE_TIME)
		make_piece(output);
}
