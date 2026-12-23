/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The bottleneck procedures of a 68k application's port (Inside Macintosh: Imaging With QuickDraw, "Customizing QuickDraw Operations").

   Darling's QuickDraw (QD, QDProcs.c) draws through the QDProcs or CQDProcs record that a port's grafProcs field points at, with native
   function pointers, for every caller. A 68k application stores the address of a record of 68k routines in the same field of a port
   record (a window's port is the CGrafPort record itself), so the classic layer translates that record for QD: a native record of the
   same shape, each field either the standard procedure of QD (the field holds the address of the trap SetStdProcs gave it) or a native
   thunk that runs the 68k routine on the engine (classic_callback.h). The port's field holds the native record while Darling runs, which is
   from the start of a trap to its end, and the application's address while the 68k code runs, so what it reads back is what it stored.

   The routines a 68k application installs call the standard procedures through the Std* traps, which the generated glue serves with QD's
   own StdRect, StdText and the others. */
#ifndef CLASSIC_QDPROCS_H
#define CLASSIC_QDPROCS_H

#include <stdint.h>

#include "classic_glue.h"

enum classic_qdproc {
	CLASSIC_QDPROC_TEXT, CLASSIC_QDPROC_LINE, CLASSIC_QDPROC_RECT, CLASSIC_QDPROC_RRECT, CLASSIC_QDPROC_OVAL, CLASSIC_QDPROC_ARC,
	CLASSIC_QDPROC_POLY, CLASSIC_QDPROC_RGN, CLASSIC_QDPROC_BITS, CLASSIC_QDPROC_COMMENT, CLASSIC_QDPROC_TXMEAS, CLASSIC_QDPROC_GETPIC,
	CLASSIC_QDPROC_PUTPIC, CLASSIC_QDPROC_OPCODE, CLASSIC_QDPROC_COUNT
};

/* What the classic layer needs of Darling's QuickDraw: the native standard procedure of each kind, and whether a port is still valid. */
struct classic_qdprocs_host {
	void *std[CLASSIC_QDPROC_COUNT];
	int (*port_valid)(void *port);
	/* optional: the port draws through the native record procs from now on; NULL: the standard procedures (SetPortGrafProcs) */
	void (*set_port_procs)(void *port, const void *procs);
};

void classic_qdprocs_install(const struct classic_qdprocs_host *host);

/* Called when a trap begins: the port (a record port that is current, or NULL) and the ports seen with procedures before get their native
   record. Called when it ends: the application's address goes back, once the outermost trap is over (a routine called back from QD
   makes traps of its own, which must leave the native record in place). */
void classic_qdprocs_enter(const struct classic_glue_env *env, uint8_t *current_port);
void classic_qdprocs_leave(void);

/* The procedures of a port whose record is the program's own storage (OpenPort, OpenCPort): the record's grafProcs field, at guest address
   record (0: none), is what every drawing into the port goes through (Inside Macintosh: Imaging With QuickDraw, "Customizing QuickDraw
   Operations"), so the Carbon port behind it gets the native record of it. */
void classic_qdprocs_port(const struct classic_glue_env *env, void *port, uint32_t record, int color);

/* The native record made for the 68k record at guest address guest (NULL if none), for QD to call through. */
const void *const *classic_qdprocs_native_record(uint32_t guest);

/* SetStdProcs and SetStdCProcs: the record at procs (host address of a 52 or 80 byte 68k record) gets the address of the standard
   procedure of each kind, which is the stub of its Std* trap. */
void classic_SetStdProcs(void *procs);
void classic_SetStdCProcs(void *procs);

#endif
