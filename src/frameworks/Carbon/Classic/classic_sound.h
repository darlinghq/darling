/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Sound Manager's commands for a 68k application. A command's second parameter is the address of a sound header for bufferCmd and soundCmd (Inside
   Macintosh: Sound, "Sound Commands"): a 24-bit program may leave the flag bits of a locked handle's master pointer in its high byte, which the Toolbox
   ignores (classic_glue.h addr_mask); the command goes to CarbonSound with the address cleaned. */
#ifndef CLASSIC_SOUND_H
#define CLASSIC_SOUND_H

#include <stdint.h>

struct classic_glue_env;

/* The environment that says whether the application runs with 24-bit addressing */
void classic_sound_bind(const struct classic_glue_env *env);
int16_t classic_SndDoCommand(void *chan, void *cmd, uint8_t noWait);
int16_t classic_SndDoImmediate(void *chan, void *cmd);
/* SndStartFilePlay with a 68k completion routine (Inside Macintosh: Sound, "Completion Routines": a Pascal procedure that takes the channel) */
int16_t classic_SndStartFilePlay(void *chan, int16_t ref, int16_t res, int32_t size, void *buffer, void *selection, uint32_t completion,
	uint8_t async);
/* SndAddModifier: the modifier is only passed on as NIL or not */
int16_t classic_SndAddModifier(void *chan, uint32_t modifier, int16_t id, int32_t init);

#endif
