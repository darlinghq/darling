/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_sound.h. */
#include "classic_sound.h"

#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "classic_callable.h"
#include "classic_glue.h"
#include "classic_late.h"
#include "classic_mem.h"
#include "classic_sounddrv.h"

/* CarbonSound's routines (found when first called, as the launcher does not link the framework) */
CLASSIC_LATE(int16_t, SndDoCommand, (void *chan, const void *cmd, uint8_t noWait), (chan, cmd, noWait))
CLASSIC_LATE(int16_t, SndDoImmediate, (void *chan, const void *cmd), (chan, cmd))
CLASSIC_LATE(int16_t, SndNewChannel, (void **chan, int16_t synth, int32_t init, void *callback), (chan, synth, init, callback))
CLASSIC_LATE(int16_t, GetSoundHeaderOffset, (void *sound, void *offset), (sound, offset))
CLASSIC_LATE(int16_t, SetSoundPreference, (int32_t type, void *name, void *settings), (type, name, settings))
CLASSIC_LATE(int16_t, GetSoundPreference, (int32_t type, void *name, void *settings), (type, name, settings))
CLASSIC_LATE(int16_t, SetupSndHeader, (void *sound, int16_t channels, int32_t rate, int16_t sample_size, int32_t compression,
	int16_t base_note, long bytes, void *header_length), (sound, channels, rate, sample_size, compression, base_note, bytes, header_length))
CLASSIC_LATE(int16_t, SndRecord, (void *filter, uint32_t corner, uint32_t quality, void *sound), (filter, corner, quality, sound))
CLASSIC_LATE(int16_t, SndRecordToFile, (void *filter, uint32_t corner, uint32_t quality, int16_t ref_num), (filter, corner, quality, ref_num))
CLASSIC_LATE(void *, NewHandle, (long size), (size))
CLASSIC_LATE(long, GetHandleSize, (void *h), (h))
CLASSIC_LATE_VOID(DisposeHandle, (void *h), (h))

CLASSIC_LATE(int16_t, SndStartFilePlay, (void *chan, int16_t ref, int16_t res, long size, void *buffer, void *selection, void *completion,
	uint8_t async), (chan, ref, res, size, buffer, selection, completion, async))
CLASSIC_LATE(int16_t, SndAddModifier, (void *chan, void *modifier, int16_t id, long init), (chan, modifier, id, init))

/* SndCommand (Inside Macintosh: Sound): the command, a short parameter and a long one */
struct snd_command {
	uint16_t cmd;
	int16_t param1;
	int32_t param2;
};

enum { SOUND_CMD = 80, BUFFER_CMD = 81, DATA_OFFSET_FLAG = 0x8000 };

static const struct classic_glue_env *sound_env;

/* The Sound Driver's hardware (classic_sounddrv.h) plays through the Sound Manager: one sampled-synth channel, opened when the first sound is
   heard, and each run of ticks as a bufferCmd with a standard sound header (samplePtr 0: the samples follow the header) at the sampling rate of
   the sound hardware. The commands are given with noWait, so that the hardware's thread never waits for the channel; a sound that finds the
   queue full is dropped. A machine with no sound output gets no channel (the launcher asks for the Sound Manager's null output, so there is one). */
enum { SAMPLED_SYNTH = 5, INIT_MONO = 0x0080, SND_HEADER_BYTES = 22, MIDDLE_C = 60 };

/* The Sound Manager reads a sound's samples when it plays them, so each run stays in its buffer for as long as it may wait in the channel's
   queue (of 128 commands) */
enum { DRIVER_BUFFERS = 129 };

static uint8_t driver_buffers[DRIVER_BUFFERS][SND_HEADER_BYTES + CLASSIC_SD_MAX_RUN];
static int driver_buffer;
static void *driver_channel;
static int driver_channel_failed;

static void driver_sink(const uint8_t *samples, size_t count)
{
	uint8_t *buf;
	struct snd_command cmd = { BUFFER_CMD, 0, 0 };

	if (driver_channel_failed)
		return;
	if (driver_channel == NULL && SndNewChannel(&driver_channel, SAMPLED_SYNTH, INIT_MONO, NULL) != 0) {
		driver_channel = NULL;
		driver_channel_failed = 1;
		return;
	}
	if (count > CLASSIC_SD_MAX_RUN)
		return;
	buf = driver_buffers[driver_buffer];
	memset(buf, 0, SND_HEADER_BYTES);
	classic_put32(buf + 4, (uint32_t) count);
	classic_put32(buf + 8, (uint32_t) (CLASSIC_SD_RATE * 65536.0));  /* sampleRate, unsigned Fixed */
	buf[20] = 0;  /* encode: stdSH */
	buf[21] = MIDDLE_C;
	memcpy(buf + SND_HEADER_BYTES, samples, count);
	cmd.param2 = (int32_t) (uintptr_t) buf;
	if (SndDoCommand(driver_channel, &cmd, 1) == 0)
		driver_buffer = (driver_buffer + 1) % DRIVER_BUFFERS;
}

/* The completion routine of a write call: a register-based 68k routine, the result a word in D0 and the block's address in A0 (uppIOCompletionProcInfo,
   as classic_files.c calls it), run from the hardware's thread at the interrupt level, as the engine does for a VBL task */
static void driver_done(uint32_t proc, int16_t result, void *pb)
{
	const struct classic_glue_env *e = classic_callable_enter();  /* the run's end waits until this thread has left */
	uint32_t args[2], ret = 0;

	if (e == NULL)
		return;
	args[0] = (uint32_t)(uint16_t)result;
	args[1] = cg_guest(e, pb);
	if (e->call68k_irq != NULL)
		e->call68k_irq(e->call_ctx, proc, 0x131002, args, NULL, 0, &ret, NULL, NULL);
	classic_callable_leave();
}

void classic_sound_bind(const struct classic_glue_env *env)
{
	sound_env = env;
	classic_sd_bind(env);
	classic_sd_set_sink(driver_sink);
	classic_sd_set_completion(driver_done);
	classic_sd_start();
}

/* The bytes of a sound header that the Sound Manager reads (Inside Macintosh: Sound, "Sound Headers"): the standard header is 22 bytes,
   the extended and compressed ones 64. samplePtr is the first long, the encode byte is at 20, and a standard header's length is the second long. */
enum { STD_HEADER = 22, EXT_HEADER = 64, SAMPLE_PTR = 0, LENGTH = 4, ENCODE = 20, STD_SH = 0 };

/* The sound header of a command as a copy whose samplePtr is a host address. samplePtr is a pointer inside the record, so the glue has not
   translated it: a 24-bit program may leave the flag byte of a master pointer on it. A header with no samplePtr has its samples after it, and
   is read where it is. Returns the copy (in buf) or NULL. */
static const uint8_t *host_header(const uint8_t *header, uint8_t *buf)
{
	size_t size;

	if (sound_env == NULL || header == NULL || classic_get32(header + SAMPLE_PTR) == 0)
		return NULL;
	size = header[ENCODE] == STD_SH ? STD_HEADER : EXT_HEADER;
	memcpy(buf, header, size);
	classic_put32(buf + SAMPLE_PTR, (uint32_t)(uintptr_t)cg_ptr(sound_env, classic_get32(header + SAMPLE_PTR)));
	return buf;
}

/* The command with its header address cleaned of the flag bits and the header's own pointer made a host address, as a copy: the program's
   records stay as they were. */
static void clean(const struct snd_command *in, struct snd_command *out, uint8_t *header_copy)
{
	unsigned cmd = in->cmd & ~(unsigned) DATA_OFFSET_FLAG;

	*out = *in;
	if (sound_env != NULL && (cmd == SOUND_CMD || cmd == BUFFER_CMD) && !(in->cmd & DATA_OFFSET_FLAG) && in->param2 != 0) {
		const uint8_t *header = (const uint8_t *) cg_ptr(sound_env, (uint32_t) in->param2);
		const uint8_t *copy = host_header(header, header_copy);

		out->param2 = (int32_t)(uintptr_t) header;
		if (copy != NULL)
			out->param2 = (int32_t)(uintptr_t) copy;
	}
}

int16_t classic_SndDoCommand(void *chan, void *cmd, uint8_t noWait)
{
	struct snd_command copy;
	uint8_t header[EXT_HEADER];

	if (cmd == NULL)
		return SndDoCommand(chan, NULL, noWait);
	clean((const struct snd_command *) cmd, &copy, header);
	return SndDoCommand(chan, &copy, noWait);
}

int16_t classic_SndDoImmediate(void *chan, void *cmd)
{
	struct snd_command copy;
	uint8_t header[EXT_HEADER];

	if (cmd == NULL)
		return SndDoImmediate(chan, NULL);
	clean((const struct snd_command *) cmd, &copy, header);
	return SndDoImmediate(chan, &copy);
}

/* The 68k completion routines of the file plays, by channel. A play that SndStopFilePlay stops never calls its routine; the channel's next play
   takes the entry over. */
enum { FILE_PLAYS = 16, PASCAL_ONE_LONG = 0xC0 };  /* procInfo: Pascal stack based, one 4-byte parameter */

static struct { void *chan; uint32_t proc; } file_plays[FILE_PLAYS];
static pthread_mutex_t file_plays_lock = PTHREAD_MUTEX_INITIALIZER;

/* The routine of one channel, replaced by proc (0: the entry is freed). Returns the previous one. */
static uint32_t set_file_play(void *chan, uint32_t proc)
{
	uint32_t before = 0;
	int i, at = -1;

	pthread_mutex_lock(&file_plays_lock);
	for (i = 0; i < FILE_PLAYS; i++) {
		if (file_plays[i].chan == chan) {
			at = i;
			before = file_plays[i].proc;
			break;
		}
		if (at < 0 && file_plays[i].chan == NULL)
			at = i;
	}
	if (at >= 0) {
		file_plays[at].chan = proc ? chan : NULL;
		file_plays[at].proc = proc;
	}
	pthread_mutex_unlock(&file_plays_lock);
	return before;
}

/* Called from the thread of the file play */
static void file_play_done(void *chan)
{
	uint32_t proc = set_file_play(chan, 0);
	const struct classic_glue_env *e;
	uint32_t args[1], ret = 0;

	if (proc == 0 || (e = classic_callable_enter()) == NULL)
		return;
	args[0] = cg_guest(e, chan);
	if (e->call68k_irq != NULL)
		e->call68k_irq(e->call_ctx, proc, PASCAL_ONE_LONG, args, NULL, 0, &ret, NULL, NULL);
	classic_callable_leave();
}

int16_t classic_SndStartFilePlay(void *chan, int16_t ref, int16_t res, int32_t size, void *buffer, void *selection, uint32_t completion,
	uint8_t async)
{
	/* the routine runs after an asynchronous play only; it is noted before the call, as a short sound can end before the call returns */
	uint32_t proc = async && chan != NULL ? completion : 0;
	uint32_t before = 0;
	int16_t error;

	if (chan != NULL)
		before = set_file_play(chan, proc);
	error = SndStartFilePlay(chan, ref, res, size, buffer, selection, proc ? (void *) file_play_done : NULL, async);
	if (error != 0 && chan != NULL)
		(void) set_file_play(chan, before);  /* a channel that is busy keeps the routine of the play it has */
	return error;
}

int16_t classic_SndAddModifier(void *chan, uint32_t modifier, int16_t id, int32_t init)
{
	return SndAddModifier(chan, (void *) (uintptr_t) modifier, id, init);
}

/* ---- handles of the program's zone ---- */

enum { SOUND_MEM_FULL = -108 };  /* memFullErr */

/* The program's zone, or NULL when its handles are Darling's own */
static struct classic_mem *program_zone(void)
{
	struct classic_mem *m = classic_mem_peek();

	return m != NULL && m->zone != NULL ? m : NULL;
}

/* The block of a handle of the zone (NULL for an empty handle) and its size */
static uint8_t *zone_block(struct classic_mem *m, void *h, long *size)
{
	uint32_t at = classic_zone_deref(m->zone, cg_guest(m->env, h));

	if (at < CLASSIC_GLUE_LOWMEM_SIZE) {
		*size = 0;
		return NULL;
	}
	*size = classic24_GetHandleSize(h);
	return cg_host(m->env, at);
}

/* A handle of Darling's with the bytes of the program's handle, or NULL when there is no memory for it */
static void **darling_copy(struct classic_mem *m, void *h)
{
	long size;
	const uint8_t *from = zone_block(m, h, &size);
	void **copy = (void **)NewHandle(size);

	if (copy != NULL && size > 0)
		memcpy(*copy, from, (size_t)size);
	return copy;
}

/* Puts the bytes of Darling's handle into the program's, resizing it, and returns noErr or memFullErr */
static int16_t copy_back(struct classic_mem *m, void **copy, void *h)
{
	long size = GetHandleSize(copy), now;
	uint8_t *to;

	classic_SetHandleSize(h, (int32_t)size);
	to = zone_block(m, h, &now);
	if (now != size)
		return SOUND_MEM_FULL;
	if (size > 0)
		memcpy(to, *copy, (size_t)size);
	return 0;
}

int16_t classic_GetSoundHeaderOffset(void *sound, void *offset)
{
	struct classic_mem *m = program_zone();
	void **copy;
	int16_t err;

	if (m == NULL || sound == NULL)
		return GetSoundHeaderOffset(sound, offset);
	if ((copy = darling_copy(m, sound)) == NULL)
		return SOUND_MEM_FULL;
	err = GetSoundHeaderOffset(copy, offset);
	DisposeHandle(copy);
	return err;
}

int16_t classic_SetSoundPreference(int32_t type, void *name, void *settings)
{
	struct classic_mem *m = program_zone();
	void **copy;
	int16_t err;

	if (m == NULL || settings == NULL)
		return SetSoundPreference(type, name, settings);
	if ((copy = darling_copy(m, settings)) == NULL)
		return SOUND_MEM_FULL;
	err = SetSoundPreference(type, name, copy);
	DisposeHandle(copy);
	return err;
}

int16_t classic_GetSoundPreference(int32_t type, void *name, void *settings)
{
	struct classic_mem *m = program_zone();
	void **copy;
	int16_t err;

	if (m == NULL || settings == NULL)
		return GetSoundPreference(type, name, settings);
	if ((copy = (void **)NewHandle(0)) == NULL)
		return SOUND_MEM_FULL;
	err = GetSoundPreference(type, name, copy);
	if (err == 0)
		err = copy_back(m, copy, settings);
	DisposeHandle(copy);
	return err;
}

int16_t classic_SetupSndHeader(void *sound, int16_t channels, int32_t rate, int16_t sample_size, int32_t compression, int16_t base_note,
	int32_t bytes, void *header_length)
{
	struct classic_mem *m = program_zone();
	long size;
	void **copy;
	int16_t err;

	/* an empty handle is refused by CarbonSound, as a NULL one is */
	if (m == NULL || sound == NULL || zone_block(m, sound, &size) == NULL)
		return SetupSndHeader(m == NULL ? sound : NULL, channels, rate, sample_size, compression, base_note, bytes, header_length);
	if ((copy = darling_copy(m, sound)) == NULL)
		return SOUND_MEM_FULL;
	err = SetupSndHeader(copy, channels, rate, sample_size, compression, base_note, bytes, header_length);
	if (err == 0)
		err = copy_back(m, copy, sound);
	DisposeHandle(copy);
	return err;
}

/* QUIRK: _SoundDispatch with the selector $00000004 is a function with a LONGINT result and no parameters, and answers 0.
   Not documented: Inside Macintosh: Sound lists no such selector, and self-running presentations call it and need an answer to go
   on. Evidence: inference; the Macintosh emulators Executor (MIT, src/sound/soundIMVI.cpp) returns 0 for it and systemless
   (GPL-3.0-or-later) answers noErr to any selector it does not know (facts only, no code of either is used). What a real Sound
   Manager answers has not been observed; affected system versions unknown. Maintainer approved 2026-12-29.
   This selector only: any other unknown one is still reported as not served.
   Test: tests/m68k-classic/snddisp4 (classic_snddisp4_run), the quirk's result and the caller's stack */
int32_t classic_SoundDispatchSelector4(void)
{
	return 0;
}

int16_t classic_SndRecord(uint32_t filter, uint32_t corner, uint32_t quality, void *sound)
{
	/* CarbonSound shows no dialog, as it cannot record, so the program's filter is not handed to it */
	(void)filter;
	return SndRecord(NULL, corner, quality, sound);
}

int16_t classic_SndRecordToFile(uint32_t filter, uint32_t corner, uint32_t quality, int16_t ref_num)
{
	/* as SndRecord above */
	(void)filter;
	return SndRecordToFile(NULL, corner, quality, ref_num);
}
