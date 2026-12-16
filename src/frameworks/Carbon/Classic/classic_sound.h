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

#endif
