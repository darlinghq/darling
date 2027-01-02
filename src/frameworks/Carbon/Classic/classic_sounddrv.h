/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Sound Driver of a 68k application (Inside Macintosh volume II, "The Sound Driver"; volume III, the sound buffers): the driver ".Sound",
   always in the unit table as reference number -4, takes the synthesizer records of the square-wave, four-tone and free-form synthesizers
   with a write call, and the Device Manager's control, status and kill calls. Like the hardware it stands for, it plays through the main sound
   buffer, 370 words that the sound hardware reads once for every tick of 60.15 Hz (the 8-bit unsigned sample is the high byte of each
   word, 0x80 is silence): each tick the driver puts the next 370 samples of the sound it is playing there, and the hardware takes whatever
   the buffer holds, so a program that fills the buffer itself through SoundBase is heard too. The hardware's output goes to a sink: the Sound
   Manager's (classic_sound.c) in a launched program.

   The samples of a tick are made when the tick comes, from what the program's record then holds: a program plays music by changing the rates of a
   four-tone record that plays (a note is heard within one tick and the run of ticks that the sink gets), and may fill a free-form record
   ahead of the place that plays. A write call is asynchronous when it is made through the Async trap: ioResult is 1 while the sound plays, the completion routine
   is called with the result in D0 and the block in A0, from the hardware's thread, when it ends. */
#ifndef CLASSIC_SOUNDDRV_H
#define CLASSIC_SOUNDDRV_H

#include <stddef.h>
#include <stdint.h>

struct classic_glue_env;

/* The driver's reference number: the Sound Driver is unit 3, and a driver's reference number is the complement of its unit */
#define CLASSIC_SD_REF (-4)
/* The sound hardware: the sampling rate (the Sound Manager's 22254.5454 Hz) and the samples of a tick (the main buffer) */
#define CLASSIC_SD_RATE 22254.5454
#define CLASSIC_SD_TICK_SAMPLES 370
/* the ticks whose samples go to the sink in one run, and the samples of the longest run */
#define CLASSIC_SD_RUN_TICKS 4
#define CLASSIC_SD_MAX_RUN (CLASSIC_SD_RUN_TICKS * CLASSIC_SD_TICK_SAMPLES)
#define CLASSIC_SD_SILENCE 0x80

/* Where a synthesizer record keeps its parts: the mode word of the first two bytes (swMode -1, ftMode 1, ffMode 0) */
enum { CLASSIC_SD_SW_MODE = -1, CLASSIC_SD_FF_MODE = 0, CLASSIC_SD_FT_MODE = 1 };

/* The memory of the program: the host's bytes at guest address (the four-tone record and its wave tables), or NULL when the range is not there */
struct classic_sd_mem {
	uint8_t *(*ptr)(void *ctx, uint32_t guest, uint32_t length);
	void *ctx;
};

/* A sound: the synthesizer record of a write call and the place that plays. The record is the program's, and is read at each tick. */
struct classic_sd_synth {
	const uint8_t *rec;  /* the call's ioBuffer and ioReqCount */
	uint32_t len;
	const struct classic_sd_mem *mem;
	int16_t mode;
	int ended;           /* nothing is left to play */
	uint32_t ticks;      /* square wave: the ticks of the tone that have played; four-tone: 1 after the first */
	uint16_t duration;   /* of the tone, or the four-tone record's when its sound began */
	uint32_t at;         /* square wave: the offset of the tone in the record */
	int32_t amplitude;   /* square wave: what a control call has set for the tone, or -1 */
	uint32_t ft;         /* four-tone: the address of the four-tone record */
	uint32_t phase[4], pos[4];  /* four-tone: the phase last read, the place in the wave (16.16) */
	uint64_t played;     /* free form: the place in the bytes (16.16) */
	uint32_t step;
};

/* Starts a synthesizer record; ended is set when it has nothing to play. 0 or the OSErr: paramErr (-50) for a mode that is not one of the three or a
   record that is too short for its mode. mem is kept. */
int16_t classic_sd_synth_init(struct classic_sd_synth *s, const uint8_t *record, uint32_t length, const struct classic_sd_mem *mem);
/* The next CLASSIC_SD_TICK_SAMPLES samples (unsigned 8-bit at CLASSIC_SD_RATE), silence after the end; returns how many belong to the sound */
unsigned classic_sd_synth_tick(struct classic_sd_synth *s, uint8_t *out);

/* The environment of the program (guest memory, the 68k routines it calls back); the lowmem globals are the program's */
void classic_sd_bind(const struct classic_glue_env *env);
/* Starts the thread that stands for the sound hardware (every tick: the driver's sound into the main buffer, then the buffer to the sink) */
void classic_sd_start(void);
/* The sink of the hardware's output: samples (unsigned 8-bit at CLASSIC_SD_RATE) of a number of ticks, already scaled by SdVolume */
typedef void (*classic_sd_sink_fn)(const uint8_t *samples, size_t count);
void classic_sd_set_sink(classic_sd_sink_fn sink);
/* What ends an asynchronous write whose block has a completion routine: the 68k routine proc is to be called with the result in D0 and the block in A0 (it
   is called from the hardware's thread, so the launcher's hook runs it through the engine, classic_sound.c) */
typedef void (*classic_sd_done_fn)(uint32_t proc, int16_t result, void *pb);
void classic_sd_set_completion(classic_sd_done_fn fn);
/* One tick of the hardware, which the thread calls and a test calls by hand */
void classic_sd_tick(void);

/* The Device Manager calls on the driver (pb is the parameter block, 68k layout). Write: the record of ioBuffer and ioReqCount; with async != 0 the call
   returns at once with ioResult 1 and the sound plays; else it returns when the sound has played. Control: csCode 1 (killIO) ends the sound and csCode 2 sets the
   volume (the first word of csParam, 0 to 7, which goes to SdVolume), 3 the amplitude of the square wave that plays (the write call's completion
   routine, which the Device Manager would run after that call, is not run: the book has programs give none); Status: csParam word 0 is 1 while a sound plays. Each answers the OSErr, which is also
   in ioResult. */
int16_t classic_sd_write(void *pb, int async);
int16_t classic_sd_control(void *pb);
int16_t classic_sd_status(void *pb);
int16_t classic_sd_kill(void *pb);
/* Whether a reference number is the Sound Driver's */
int classic_sd_is_driver(int16_t ref);
/* PBOpen of a driver named ".Sound" (a Pascal string, compared without regard to case): the reference number -4. 1 when the name is the driver's. */
int classic_sd_open_by_name(const uint8_t *pascal_name, int16_t *ref);

#endif
