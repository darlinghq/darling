/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_sound.h. */
#include "classic_sound.h"

#include <stdint.h>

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

/* The command with its header address cleaned of the flag bits, as a copy: the program's record stays as it was. */
static void clean(const struct snd_command *in, struct snd_command *out)
{
	unsigned cmd = in->cmd & ~(unsigned) DATA_OFFSET_FLAG;

	*out = *in;
	if (sound_env != NULL && sound_env->addr_mask != 0 && (cmd == SOUND_CMD || cmd == BUFFER_CMD) && !(in->cmd & DATA_OFFSET_FLAG))
		out->param2 = (int32_t) ((uint32_t) in->param2 & sound_env->addr_mask);
}

int16_t classic_SndDoCommand(void *chan, void *cmd, uint8_t noWait)
{
	struct snd_command copy;

	if (cmd == NULL)
		return SndDoCommand(chan, NULL, noWait);
	clean((const struct snd_command *) cmd, &copy);
	return SndDoCommand(chan, &copy, noWait);
}

int16_t classic_SndDoImmediate(void *chan, void *cmd)
{
	struct snd_command copy;

	if (cmd == NULL)
		return SndDoImmediate(chan, NULL);
	clean((const struct snd_command *) cmd, &copy);
	return SndDoImmediate(chan, &copy);
}
