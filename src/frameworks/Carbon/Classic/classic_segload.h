/* SPDX-License-Identifier: GPL-3.0-only */
/* The Segment Loader: the native routines behind _LoadSeg and the other traps of Inside Macintosh: Processes, Segment
   Manager (chapter 7) and Mac OS Runtime Architectures (chapter 10, near and far models: plan tasks L3 and L3b). Plain C11
   on uint32 guest addresses and the big-endian accessors of classic_be.h, so it builds for the host (ctest) and for the ppc
   guest alike.

   A routine here is a native stub of the image (classic_image.h). The run loop calls classic_segload_serve with the stub the
   engine stopped at and the engine's register block; the routine reads its arguments from the guest stack, does its work and
   leaves the registers as the trap returns them. */
#ifndef CLASSIC_SEGLOAD_H
#define CLASSIC_SEGLOAD_H

#include <stdint.h>

#include "classic_image.h"

/* What the loader needs from the machine under it. Launch68kApp fills it from the Resource Manager and the Memory Manager;
   the tests fill it with fakes. */
struct classic_segio {
	void *ctx;
	/* The host pointer of [address, address + length) of the guest, as the 68k sees it; NULL if the range is not guest memory. */
	uint8_t *(*at)(void *ctx, uint32_t address, uint32_t length);
	/* Whether the 68k may go on at [address, address + length), which need not be memory the loader knows: a patch of a trap lies in a
	   block of the program's heap. NULL: what at() knows. */
	int (*runs)(void *ctx, uint32_t address, uint32_t length);
	/* Loads the resource CODE id and locks it: guest memory holding its bytes, which does not move or get purged until
	   release. The block lies at or above 64 KiB and below the model's address limit (the image's). Nonzero on success. */
	int (*load)(void *ctx, int16_t id, uint8_t **host, uint32_t *address, uint32_t *length);
	/* Makes CODE id relocatable and purgeable again (UnloadSeg). */
	void (*release)(void *ctx, int16_t id);
};

/* A segment the loader has loaded: where it is, and which jump-table entries are its own (from its header).
   Near-model segments have only near entries (first, count); far-model (0xFFFF) segments may have near and/or far ranges. */
struct classic_seg {
	int16_t id;
	uint8_t loaded;
	uint8_t far_model;
	uint32_t address, length, first, count;
	uint32_t far_first, far_count;
};

struct classic_segloader {
	struct classic_image *img;
	struct classic_segio io;
	const uint8_t *cur_jt_offset;  /* the low-memory global CurJTOffset (a big-endian word) */
	struct classic_seg *segs;  /* the segments that were loaded; grows, as segments need not own entries of their own */
	uint32_t nsegs, capacity;
};

/* What a native routine did; the run loop acts on it. */
enum classic_native {
	CLASSIC_NATIVE_UNHANDLED,  /* the stub is not one of this loader's: nothing was touched */
	CLASSIC_NATIVE_DONE,       /* served: the registers hold the trap's results, run on */
	CLASSIC_NATIVE_EXIT,       /* ExitToShell: the application is done, the registers are as they were */
	CLASSIC_NATIVE_FAILED,     /* refused, with the reason in err (a sentence ready to print): the run loop reports it and exits */
};

/* Registers the loader reads and writes in the engine's register block (struct m68k_regs, big-endian in guest memory). */
#define CLASSIC_REG_D0 0u
#define CLASSIC_REG_A0 32u
#define CLASSIC_REG_A1 36u
#define CLASSIC_REG_A7 60u
#define CLASSIC_REG_PC 64u

/* Sets the loader up over an image built by classic_build_image. Maps one page through the host for the application's
   Finder information (an empty list of files to open or print), records it as img->app_files, and points the low-memory global
   AppParmHandle at it. */
enum classic_status classic_segload_init(struct classic_segloader *sl, const struct classic_host *host, struct classic_image *img,
	const struct classic_segio *io, struct classic_error *err);
/* One document of the Finder information (an AppFile record, Inside Macintosh: Files, "Finder Information"): the volume, the file
   type, the version number and the name as a Pascal string of at most 31 characters. */
struct classic_app_file {
	int16_t vref;
	uint32_t type;
	int16_t version;
	uint8_t name[32];
};

/* The most documents the Finder information holds: they all fit the page classic_segload_init mapped for it. */
#define CLASSIC_MAX_APP_FILES 64u

/* Replaces the empty list of classic_segload_init with message appOpen (0) and count documents, as the Finder hands them to an
   application that is opened with them; GetAppParms and the CountAppFiles and GetAppFiles glue read them from AppParmHandle.
   Fails, leaving the list as it was, if count is over CLASSIC_MAX_APP_FILES or a name is over 31 characters. */
enum classic_status classic_segload_set_files(struct classic_segloader *sl, const struct classic_app_file *files, unsigned count,
	struct classic_error *err);
void classic_segload_free(struct classic_segloader *sl);

/* The loaded code segment that holds pc: 1 with its id and the routine offset of pc in *offset (counted as the jump table counts it: from
   after the header of a near-model segment, from the start of the resource of a far-model one), 0 when pc is in no loaded segment or in a
   segment's header. For the run loop's reports ("CODE 1:0x0204"). */
int classic_segload_locate(const struct classic_segloader *sl, uint32_t pc, int16_t *id, uint32_t *offset);

enum classic_native classic_segload_serve(struct classic_segloader *sl, const struct classic_stub *stub, uint8_t *regs,
	struct classic_error *err);

#endif
