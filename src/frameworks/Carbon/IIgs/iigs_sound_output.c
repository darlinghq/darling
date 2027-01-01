// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_host_audio.h"

#include <Carbon/Carbon.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

/* A piece is a hundredth of a second. The Sound Manager can tell of the end of a piece while the device still reads it, so there is room for
 * more of them than are queued. A device that takes nothing for GONE microseconds is not waited for. The channel is given up REST
 * microseconds after the last use of the sound chip, so that the device of the host can sleep. */
enum { PIECE = IIGS_DOC_RATE / 100, PIECES = 24, PIECE_TIME = 10000, LATE = 100000, GONE = 1000000, REST = 30000000 };
/* How many pieces are on their way to the device. All of them delay a sound, and too few leave a gap. A device takes its sound in bites, whose
 * size only it knows, so there are as many pieces as it took between two polls in the last WINDOW to two of them, and SPARE. Before that is
 * known, there are MOST. */
enum { MOST = 8, SPARE = 1, WINDOW = 1000000 };

struct iigs_output {
	struct iigs_sound *sound;
	SndChannelPtr channel;
	SndCallBackUPP callback;
	bool failed;
	bool steady;         /* the device has begun to take sound; until then it gets silence */
	atomic_uint played;  /* counted by the Sound Manager's thread */
	unsigned queued, seen; /* seen: of the played ones, at the last poll */
	uint64_t moved;      /* when the device last played a piece */
	uint64_t used;       /* when the program last used the chip */
	uint64_t window;     /* when the present window began */
	unsigned taken[2];   /* the most pieces between two polls, in the last window and in this one */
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

static unsigned depth(const struct iigs_output *output)
{
	unsigned taken = output->taken[0] > output->taken[1] ? output->taken[0] : output->taken[1];
	return taken + SPARE < MOST ? taken + SPARE : MOST;
}

static void measure(struct iigs_output *output, unsigned taken, uint64_t time)
{
	if (time - output->window >= WINDOW) {
		output->taken[0] = output->taken[1];
		output->taken[1] = 0;
		output->window = time;
	}
	if (taken > output->taken[1])
		output->taken[1] = taken;
}

/* A program that makes no sound does not open the device. With the first use of the sound chip it runs, before there is anything to hear, and
 * then it goes on for a while: to start it again for each sound would delay every one. */
static bool open_or_rest(struct iigs_output *output, uint64_t time)
{
	bool used = iigs_sound_used(output->sound) || iigs_sound_sounds(output->sound);
	if (used)
		output->used = time;
	if (!output->channel && !output->failed && used) {
		open_channel(output);
		output->steady = false;
		output->queued = output->seen = 0;
		atomic_store(&output->played, 0);
		output->moved = output->window = time;
		output->taken[0] = MOST;
		output->taken[1] = 0;
	} else if (output->channel && time - output->used >= REST) {
		close_channel(output);
	}
	return output->channel;
}

/* Keep the device supplied. It sets the pace: when it starts it takes much at once to fill its own buffer, and then nothing for a moment, and
 * pieces that followed a clock would leave gaps. False if there is no device, or it does not play. */
static bool supply(struct iigs_output *output, uint64_t time)
{
	if (!open_or_rest(output, time))
		return false;
	unsigned played = atomic_load(&output->played);
	if (played != output->seen)
		output->moved = time;
	if (output->steady) {
		measure(output, played - output->seen, time);
	} else if (played) {
		output->steady = true;
		output->window = time;
	}
	output->seen = played;
	if (time - output->moved >= GONE)
		return false;
	while (output->channel && output->queued - played < depth(output))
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
