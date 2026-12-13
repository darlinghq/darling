/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_sound.h. */
#include "classic_sound.h"

#include <stdint.h>
#include <string.h>

#include "classic_glue.h"
#include "classic_late.h"

/* CarbonSound's routines (found when first called, as the launcher does not link the framework) */
CLASSIC_LATE(int16_t, SndDoCommand, (void *chan, const void *cmd, uint8_t noWait), (chan, cmd, noWait))
CLASSIC_LATE(int16_t, SndDoImmediate, (void *chan, const void *cmd), (chan, cmd))

/* SndCommand (Inside Macintosh: Sound): the command, a short parameter and a long one */
struct snd_command {
	uint16_t cmd;
	int16_t param1;
	int32_t param2;
};

enum { SOUND_CMD = 80, BUFFER_CMD = 81, DATA_OFFSET_FLAG = 0x8000 };

static const struct classic_glue_env *sound_env;

void classic_sound_bind(const struct classic_glue_env *env)
{
	sound_env = env;
}

/* The bytes of a sound header that the Sound Manager reads (Inside Macintosh: Sound, "Sound Headers"): the standard header is 22 bytes,
   the extended and compressed ones 64. samplePtr is the first long, the encode byte is at 20, and a standard header's length is the second long. */
enum { STD_HEADER = 22, EXT_HEADER = 64, SAMPLE_PTR = 0, LENGTH = 4, ENCODE = 20, STD_SH = 0 };

/* The sound header of a command as a copy whose samplePtr is a host address. samplePtr is a pointer inside the record, so the glue has not
   translated it: a 24-bit program may leave the flag byte of a master pointer on it, and an address below 64 KiB is low memory, which is
   a block of its own on this host. A header with no samplePtr has its samples after it, and is read where it is. Returns the copy (in buf) or NULL.

   GUESS: a standard header whose samples start in low memory has no more samples than the block has (the length is cut to the end of the
   block): on a Macintosh the sound reads on through the memory that follows, which does not exist here and nothing sensible is in. */
static const uint8_t *host_header(const uint8_t *header, uint8_t *buf)
{
	uint32_t sample_ptr, length, left;
	size_t size;

	if (sound_env == NULL || header == NULL || classic_get32(header + SAMPLE_PTR) == 0)
		return NULL;
	size = header[ENCODE] == STD_SH ? STD_HEADER : EXT_HEADER;
	memcpy(buf, header, size);
	sample_ptr = classic_get32(header + SAMPLE_PTR);
	if (sound_env->addr_mask != 0)
		sample_ptr &= sound_env->addr_mask;
	if (header[ENCODE] == STD_SH && sample_ptr != 0 && sample_ptr < CLASSIC_GLUE_LOWMEM_SIZE) {
		length = classic_get32(header + LENGTH);
		left = CLASSIC_GLUE_LOWMEM_SIZE - sample_ptr;
		if (length > left)
			classic_put32(buf + LENGTH, left);
	}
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
