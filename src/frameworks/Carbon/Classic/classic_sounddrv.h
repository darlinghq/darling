/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Sound Driver of a 68k application (Inside Macintosh volume II, "The Sound Driver"; volume III, the sound buffers): the driver ".Sound",
   always in the unit table as reference number -4, takes the synthesizer records of the square-wave, four-tone and free-form synthesizers
   with a write call, and the Device Manager's control, status and kill calls. Like the hardware it stands for, it plays through the main sound
   buffer, 370 words that the sound hardware reads once for every tick of 60.15 Hz (the 8-bit unsigned sample is the high byte of each
   word, 0x80 is silence): each tick the driver puts the next 370 samples of the sound it is playing there, and the hardware takes whatever
   the buffer holds, so a program that fills the buffer itself through SoundBase is heard too. The hardware's output goes to a sink: the Sound
   Manager's (classic_sound.c) in a launched program.

   The sound of a call is rendered when the call is made (classic_sd_render), then played a tick at a time by the thread that stands for the
   hardware. A write call is asynchronous when it is made through the Async trap: ioResult is 1 while the sound plays, the completion routine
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
#define CLASSIC_SD_SILENCE 0x80

/* Where a synthesizer record keeps its parts: the mode word of the first two bytes (swMode -1, ftMode 1, ffMode 0) */
enum { CLASSIC_SD_SW_MODE = -1, CLASSIC_SD_FF_MODE = 0, CLASSIC_SD_FT_MODE = 1 };

/* The memory of the program: the host's bytes at guest address (the wave tables of the four-tone record), or NULL when the range is not there */
struct classic_sd_mem {
	const uint8_t *(*ptr)(void *ctx, uint32_t guest, uint32_t length);
	void *ctx;
};

/* Renders a synthesizer record (record, length bytes: the call's ioBuffer and ioReqCount) as unsigned 8-bit samples at CLASSIC_SD_RATE, in a
   buffer from malloc that the caller frees (*pcm, *count; *count may be 0 with *pcm NULL for a record that plays nothing). 0 or the OSErr:
   paramErr (-50) for a mode that is not one of the three or a record that is too short for its mode. */
int16_t classic_sd_render(const uint8_t *record, uint32_t length, const struct classic_sd_mem *mem, uint8_t **pcm, size_t *count);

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
/* The vertical retrace as the hardware's clock. A program that fills the main buffer itself does it from a VBL task, and on a Macintosh
   the task and the hardware's reading of the buffer are both timed by the video beam, so no tick's page is read before the task has had its
   turn. While on, the thread that runs the VBL tasks calls classic_sd_retrace() after the tasks of each tick, and the driver's own thread
   stands by: it takes over only when no retrace has come for CLASSIC_SD_STALL_TICKS ticks. */
void classic_sd_set_retrace(int on);
void classic_sd_retrace(void);
/* The hardware thread's turn: a tick, or nothing while the retrace drives the hardware (a test calls it by hand) */
void classic_sd_timer_tick(void);
/* Half a second: a VBL task that does not return must not end all sound (a synchronous write waits for the hardware) */
#define CLASSIC_SD_STALL_TICKS 30

/* The Device Manager calls on the driver (pb is the parameter block, 68k layout). Write: the record of ioBuffer and ioReqCount; with async != 0 the call
   returns at once with ioResult 1 and the sound plays; else it returns when the sound has played. Control: csCode 1 (killIO) ends the sound and csCode 2 sets the
   volume (the first word of csParam, 0 to 7, which goes to SdVolume); Status: csParam word 0 is 1 while a sound plays. Each answers the OSErr, which is also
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
