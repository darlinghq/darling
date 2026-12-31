// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_host_audio.h"

#include <Carbon/Carbon.h>
#include <stdatomic.h>
#include <stdlib.h>

/* A piece is a hundredth of a second. Eight of them are ahead of what is heard. In a rest of a tune the channel goes on with silence for
 * REST pieces, so that the next note comes in time. A device can take nothing for more than half a second when it starts: the machine's
 * sounds then wait for it at PIECES pieces, for GONE microseconds at most. */
enum { PIECE = IIGS_DOC_RATE / 100, PIECES = 20, AHEAD = 80000, LATE = 100000, PIECE_TIME = 10000, LEAD = 8 * PIECE, REST = 200,
	GONE = 1000000 };

struct iigs_output {
	struct iigs_sound *sound;
	SndChannelPtr channel;
	SndCallBackUPP callback;
	bool failed, held;
	unsigned silent;     /* pieces since the last sound */
	atomic_uint played;  /* counted by the Sound Manager's thread */
	unsigned queued, seen; /* seen: of the played ones, at the last poll */
	uint64_t moved;      /* when the device last played a piece, or there was none to play */
	uint64_t made;       /* until when there is sound, in microseconds */
	struct {
		ExtSoundHeader header;
		int16_t samples[PIECE];
	} pieces[PIECES];
	ExtSoundHeader lead;
};

static const int16_t silence[LEAD];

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
	output->silent = REST;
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

static void make_header(ExtSoundHeader *header, const int16_t *samples, unsigned count)
{
	*header = (ExtSoundHeader){
		.samplePtr = (Ptr)samples, .numChannels = 1, .sampleRate = (UnsignedFixed)IIGS_DOC_RATE << 16, .encode = extSH,
		.baseFrequency = kMiddleC, .numFrames = count, .sampleSize = 16,
	};
}

static bool command(struct iigs_output *output, unsigned short cmd, const ExtSoundHeader *header)
{
	SndCommand next = {.cmd = cmd, .param2 = (long)header};
	return SndDoCommand(output->channel, &next, true) == noErr;
}

/* The channel begins to play with its first command and stops when it has nothing more. With only one piece it would do both at once, and
 * the sound would begin with a gap. So it waits until this poll has made its pieces, and silence goes before them. */
static bool begin(struct iigs_output *output)
{
	SndCommand hold = {.cmd = pauseCmd};
	if (!open_channel(output) || SndDoImmediate(output->channel, &hold) != noErr)
		return false;
	output->held = true;
	make_header(&output->lead, silence, LEAD);
	return command(output, bufferCmd, &output->lead);
}

static void go_on(struct iigs_output *output)
{
	SndCommand resume = {.cmd = resumeCmd};
	output->held = false;
	if (output->channel)
		(void)SndDoImmediate(output->channel, &resume);
}

static void make_piece(struct iigs_output *output)
{
	unsigned waiting = output->queued - atomic_load(&output->played);
	output->silent = iigs_sound_sounds(output->sound) ? 0 : output->silent < REST ? output->silent + 1 : REST;
	int16_t unused[PIECE];
	unsigned slot = output->queued % PIECES;
	/* A device that is gone loses the piece. */
	bool full = waiting >= PIECES, heard = output->silent < REST && !full && !output->failed;
	int16_t *samples = heard ? output->pieces[slot].samples : unused;
	iigs_sound_render(output->sound, samples, PIECE);
	if (!heard)
		return;
	make_header(&output->pieces[slot].header, samples, PIECE);
	if ((waiting || begin(output)) && command(output, bufferCmd, &output->pieces[slot].header) &&
		command(output, callBackCmd, NULL)) {
		++output->queued;
	} else {
		/* It may have the piece and not the command to tell of its end, so it is not used any more. */
		close_channel(output);
		output->failed = true;
	}
}

/* Whether the pieces have to wait for the device */
static bool behind(struct iigs_output *output, uint64_t time)
{
	unsigned played = atomic_load(&output->played), waiting = output->queued - played;
	if (!waiting || played != output->seen)
		output->moved = time;
	output->seen = played;
	return waiting >= PIECES && time - output->moved < GONE;
}

void iigs_output_poll(struct iigs_output *output)
{
	uint64_t time = now();
	if (output->made + LATE < time)
		output->made = time;
	while (output->made < time + AHEAD) {
		if (behind(output, time)) {
			output->made = time + AHEAD;
			break;
		}
		make_piece(output);
		output->made += PIECE_TIME;
	}
	if (output->held) {
		go_on(output);
		/* The machine stands still while the device is opened. */
		output->made += now() - time;
	}
}
