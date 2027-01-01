// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Why a program came to its end, told once for the line on stderr and for the alert. Nothing here needs a window system.
#ifndef IIGS_END_H
#define IIGS_END_H

#include "iigs_dispatch.h"

enum iigs_end_kind {
	IIGS_END_NORMAL,
	/* The program wants something that is not supported. */
	IIGS_END_FIRMWARE,     /* a routine in the ROM */
	IIGS_END_CALL,         /* a call that is not there and could not be refused */
	IIGS_END_DISK,         /* the registers of the disk port */
	IIGS_END_TAKEOVER,     /* another system is started */
	IIGS_END_OTHER_SYSTEM, /* found out before the start */
	IIGS_END_CRASH,
	IIGS_END_OWN_FAILURE,  /* the program gave up and said so */
	IIGS_END_GAVE_UP       /* it quit at its start without a word, after something was refused */
};

enum { IIGS_END_NAMES = 4, IIGS_END_NAME = 64 };

struct iigs_end {
	enum iigs_end_kind kind;
	const char *what;             /* a phrase of ours that completes the sentence of the kind; may be NULL */
	char name[IIGS_END_NAME];     /* of the routine or call, clean text */
	bool has_address, write;
	uint32_t address;             /* the entry, register or memory address */
	const char *nearest;          /* the known routine of the ROM before an unknown address */
	uint32_t nearest_address;
	bool has_from;
	uint32_t from;                /* the instruction of the program */
	char segment[IIGS_END_NAME];  /* of the load file that holds it; empty when not known */
	uint32_t offset;
	bool has_cpu, emulation;
	uint16_t a, x, y, s, d, code;
	uint8_t b, p;
	char message[256];            /* the program's own */
	unsigned long refused;        /* calls answered with an error before */
	unsigned refused_names;
	char refused_name[IIGS_END_NAMES][IIGS_END_NAME];
};

struct iigs_end_text {
	char title[256], body[640], details[1536];
};

/* The banks $FC to $FE hold ROM on some machines, and the library knows only the entries of $FF and of bank 0. An instruction that is
   fetched there asks iigs_end_entry, which fills in the end. */
void iigs_end_watch(struct iigs_memory *memory);
bool iigs_end_entry(struct iigs_end *end, const struct iigs_cpu *cpu);
void iigs_end_disk(struct iigs_end *end, const struct iigs_cpu *cpu, uint32_t address, bool write);
void iigs_end_crash(struct iigs_end *end, const char *what, const struct iigs_cpu *cpu, const uint32_t *address);
/* A software break: its place is in the frame on the stack. */
void iigs_end_break(struct iigs_end *end, const struct iigs_cpu *cpu);
/* The program quit before it had begun to work with its user, although something it asked for was refused before. */
void iigs_end_gave_up(struct iigs_end *end, const struct iigs_cpu *cpu);
/* What the dispatcher stopped with, for all but a normal end */
void iigs_end_stopped(struct iigs_end *end, const struct iigs_dispatch_result *result, const struct iigs_cpu *cpu);
/* Whether a file brings a system of its own: a program of ProDOS 8, or the image of a disk. name is that in the host's folder. */
bool iigs_end_launch(struct iigs_end *end, const char *name, const uint8_t *bytes, size_t size);
/* Adds the segment that the instruction is in. */
void iigs_end_locate(struct iigs_end *end, const struct iigs_dispatch *dispatch);

/* Whether there is something to tell the user */
static inline bool iigs_end_told(const struct iigs_end *end)
{
	return end->kind != IIGS_END_NORMAL;
}
/* Clean UTF-8 of any bytes: no control characters, no marks that turn the direction of text, and never cut inside a character */
void iigs_end_clean(char *to, size_t room, const void *from, size_t size);
/* program is any host name. The text is UTF-8. */
void iigs_end_text(const struct iigs_end *end, const char *program, struct iigs_end_text *text);

#endif
