// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_host_audio.h"

#include <Carbon/Carbon.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

/* A piece is a hundredth of a second. DEPTH of them are on their way to the device: enough for a poll that comes late, and little enough that
 * a sound follows what causes it. The Sound Manager can tell of the end of a piece while the device still reads it, so there is room for
 * PIECES. A device that takes nothing for GONE microseconds is not waited for. */
enum { PIECE = IIGS_DOC_RATE / 100, DEPTH = 8, PIECES = 24, LATE = 100000, PIECE_TIME = 10000, GONE = 1000000 };

struct iigs_output {
	struct iigs_sound *sound;
	SndChannelPtr channel;
	SndCallBackUPP callback;
	bool failed;
	bool steady;         /* the device has begun to play */
	atomic_uint played;  /* counted by the Sound Manager's thread */
	unsigned queued, seen; /* seen: of the played ones, at the last poll */
	uint64_t moved;      /* when the device last played a piece */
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

static bool command(struct iigs_output *output, unsigned short cmd, const ExtSoundHeader *header)
{
	SndCommand next = {.cmd = cmd, .param2 = (long)header};
	return SndDoCommand(output->channel, &next, true) == noErr;
}

/* The next piece: of the machine's sound, or of silence */
static void queue_piece(struct iigs_output *output, bool sound)
{
	unsigned slot = output->queued % PIECES;
	int16_t *samples = output->pieces[slot].samples;
	if (sound)
		iigs_sound_render(output->sound, samples, PIECE);
	else
		memset(samples, 0, PIECE * sizeof(*samples));
	output->pieces[slot].header = (ExtSoundHeader){
		.samplePtr = (Ptr)samples, .numChannels = 1, .sampleRate = (UnsignedFixed)IIGS_DOC_RATE << 16, .encode = extSH,
		.baseFrequency = kMiddleC, .numFrames = PIECE, .sampleSize = 16,
	};
	if (command(output, bufferCmd, &output->pieces[slot].header) && command(output, callBackCmd, NULL)) {
		++output->queued;
	} else {
		/* It may have the piece and not the command to tell of its end, so it is not used any more. */
		close_channel(output);
		output->failed = true;
	}
}

static void open_channel(struct iigs_output *output)
{
	output->callback = NewSndCallBackUPP(piece_done);
	if (output->callback && SndNewChannel(&output->channel, sampledSynth, 0, output->callback) == noErr) {
		output->channel->userInfo = (long)output;
	} else {
		output->channel = NULL;
		close_channel(output);
		output->failed = true;
	}
}

/* Keep the device supplied. It sets the pace: when it starts it takes much at once to fill its own buffer, and then nothing for a moment, and
 * pieces that followed a clock would leave gaps. False if there is no device, or it does not play. */
static bool supply(struct iigs_output *output, uint64_t time)
{
	/* A program that makes no sound does not open the device. With the first use of the sound chip it runs, before there is anything to
	 * hear, and then it goes on: to start it again for each sound would delay every one. */
	if (!output->channel && !output->failed && iigs_sound_used(output->sound)) {
		open_channel(output);
		output->moved = time;
	}
	if (!output->channel)
		return false;
	unsigned played = atomic_load(&output->played);
	if (played != output->seen)
		output->moved = time;
	output->seen = played;
	if (played >= DEPTH)
		output->steady = true;
	if (time - output->moved >= GONE)
		return false;
	while (output->channel && output->queued - played < DEPTH)
		queue_piece(output, output->steady);
	return output->channel;
}

void iigs_output_poll(struct iigs_output *output)
{
	uint64_t time = now();
	if (supply(output, time)) {
		output->made = time;
		return;
	}
	/* The time of the notes goes on without anybody who hears them. */
	if (output->made + LATE < time)
		output->made = time;
	for (int16_t unused[PIECE]; output->made < time; output->made += PIECE_TIME)
		iigs_sound_render(output->sound, unused, PIECE);
}
