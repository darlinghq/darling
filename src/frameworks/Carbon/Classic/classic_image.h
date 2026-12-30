/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic image builder: the guest memory a 68k Mac application starts in. Plain C11 on uint32 guest
   addresses with explicit big-endian accessors, so it builds for the host (ctest) and for the ppc guest
   alike. It decides what is in memory; the engine (libdarling-m68k) runs it and Launch68kApp wires the two.

   Sources: Inside Macintosh, Memory (Memory Manager, global variables), Processes (Segment Manager), and
   the generated tables of tools/classic-gen (Multiversal, MIT) for every address and trap number. */
#ifndef CLASSIC_IMAGE_H
#define CLASSIC_IMAGE_H

#include <stddef.h>
#include <stdint.h>

#include "classic_host.h"

/* The low-memory block the engine redirects accesses below 64 KiB to (plan section 3). */
#define CLASSIC_LOWMEM_SIZE 0x10000u

enum classic_model {
	CLASSIC_MODEL_68000 = 68000,
	CLASSIC_MODEL_68010 = 68010,
	CLASSIC_MODEL_68020 = 68020,
	CLASSIC_MODEL_68030 = 68030,
	CLASSIC_MODEL_68040 = 68040,
};

enum classic_status {
	CLASSIC_OK = 0,
	CLASSIC_ERR_ARG,      /* a bad option: an application name over 31 characters, an unknown model */
	CLASSIC_ERR_HOST,     /* the host could not map a region, or mapped one that is unaligned or above 4 GiB */
	CLASSIC_ERR_TABLE,    /* the generated tables lack an entry the builder needs, or disagree on its size */
	CLASSIC_ERR_RESOURCE, /* a CODE 0, SIZE or cfrg resource that is too short or whose fields contradict each other */
	CLASSIC_ERR_NO_CODE,  /* no CODE 0 for an image builder caller; the launcher supplies an internal one for a DRVR-only desk host */
	CLASSIC_ERR_PPC,      /* the application has a PowerPC fragment: LaunchCFMApp runs it, not this builder */
	CLASSIC_ERR_MODEL,    /* the application needs a newer CPU model than the one configured */
	CLASSIC_ERR_UNSUPPORTED,  /* something this layer does not do: a CFM-68K segment reaching the unpatched _LoadSeg, a _HWPriv selector it does not serve */
};

#define CLASSIC_ERROR_MESSAGE 200

/* message is a sentence ready to print; it is empty for CLASSIC_OK. */
struct classic_error {
	enum classic_status status;
	char message[CLASSIC_ERROR_MESSAGE];
};

#define CLASSIC_FOURCC(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))
#define CLASSIC_RES_CODE CLASSIC_FOURCC('C', 'O', 'D', 'E')
#define CLASSIC_RES_SIZE CLASSIC_FOURCC('S', 'I', 'Z', 'E')
#define CLASSIC_RES_CFRG CLASSIC_FOURCC('c', 'f', 'r', 'g')

/* How the builder reads the application's resource fork: Launch68kApp answers from the Resource Manager, the
   tests from a fixture map. */
struct classic_res {
	void *ctx;
	/* The bytes of the resource of this type and ID, valid until classic_build_image returns. Nonzero if it exists. */
	int (*get)(void *ctx, uint32_t type, int16_t id, const uint8_t **data, uint32_t *length);
};

/* 512 KB: the partition of an application with no SIZE resource (Toolbox Essentials p. 2-30; GUESS C13). */
#define CLASSIC_DEFAULT_PARTITION (512u * 1024)
#define CLASSIC_DEFAULT_STACK (1024u * 1024)  /* GUESS C14 */
/* The address space an application's zone has above its partition, for SetApplLimit (GUESS Z7) */
#define CLASSIC_ZONE_HEADROOM (1024u * 1024u)
/* The part of the stack that SetApplLimit cannot give to a zone under it: the stack of a Mac Plus (Toolbox Essentials p. 2-32) */
#define CLASSIC_STACK_KEPT 0x2000u
/* the end of the memory of a 32-bit application's zone: the RAM of the Macs of its time was below 2 GiB (classic_launch.c) */
#define CLASSIC_RAM_LIMIT (1ull << 31)

struct classic_options {
	enum classic_model model;
	/* The file name as Mac OS Roman bytes, at most 31 of them: CurApName. The caller converts from the host's
	   encoding (Launch68kApp); the builder counts bytes and guesses nothing. */
	const char *app_name;
	int16_t refnum;        /* the application's resource file reference number: CurApRefNum */
	uint32_t stack_size;   /* 0 for CLASSIC_DEFAULT_STACK */
	const struct classic_res *res;
	/* DARLING_M68K_ADDRESSING as given (NULL if unset): "24" or "32", an override of the addressing mode rule (classic_addressing.h) */
	const char *addressing;
	/* the application file's data fork is a PowerPC container (classic_addressing_carries_powerpc): it runs with 32-bit addressing */
	int carries_powerpc;
};

/* The runtime an application is for, from its cfrg 0 (Mac OS Runtime Architectures, chapter 1) and CODE resources. */
enum classic_kind {
	CLASSIC_KIND_PPC,     /* a cfrg with a PowerPC fragment, fat ones included: LaunchCFMApp */
	CLASSIC_KIND_CFM68K,  /* a cfrg with only 68k fragments */
	CLASSIC_KIND_CODE,    /* no cfrg member of either architecture: CODE 0 and the jump table */
	CLASSIC_KIND_DESK,    /* one or more DRVR resources, run by the built-in desk-accessory host */
};

/* Reads only the kind of the application; CLASSIC_ERR_RESOURCE if its cfrg 0 is malformed. */
enum classic_status classic_kind(const struct classic_res *res, enum classic_kind *kind, struct classic_error *err);

/* The exception vectors are at address 0 (VBR = 0); vector 10 is the A-line exception, which every trap goes through.
   Vectors 64 and up are the user interrupt vectors, which classic Mac OS uses for its low-memory globals from 0x100. */
#define CLASSIC_VECTORS 64
#define CLASSIC_LINE_A_VECTOR 10
#define CLASSIC_OS_TABLE 0x400u        /* 256 longs, indexed by the low 8 bits of an OS trap word */
#define CLASSIC_OS_SLOTS 256u
#define CLASSIC_TOOLBOX_TABLE 0xE00u   /* 1024 longs, indexed by the low 10 bits of a Toolbox trap word */
#define CLASSIC_TOOLBOX_SLOTS 1024u

#define CLASSIC_SPARE_SIZE 0x10000u

struct classic_region {
	uint8_t *host;
	uint32_t address, length;
};

/* What a native stub stands for. Stub 0 is the return stub that ends a nested run, stubs 1 to 64 are the exception
   vectors (stub 1 + n for vector n, a report that the app took an exception nobody handles; vector 10's, stub 11, is also
   where the dispatcher ends when the application runs in user mode), and one stub follows
   for every OS and Toolbox trap slot that exists, in table order, and then CLASSIC_IMPORT_STUBS stubs of kind IMPORT (index n: the
   n-th of enum classic_mm_import), the routines that a CFM-68K program imports by name and the engine serves (classic_mm.h). */
enum classic_stub_kind { CLASSIC_STUB_RETURN, CLASSIC_STUB_VECTOR, CLASSIC_STUB_OS, CLASSIC_STUB_TOOLBOX, CLASSIC_STUB_IMPORT };
enum { CLASSIC_IMPORT_STUBS = 46 };  /* the 5 of InterfaceLib, the 30 of AppearanceLib and the 11 of NavigationLib (classic_mm.h); classic_run.c asserts it */

/* The status of a trap in trap-status.tsv (the generator's enum, which traps.c asserts equal). */
enum classic_trap_status {
	CLASSIC_STATUS_UNMAPPED,  /* no line in the file: served like todo */
	CLASSIC_STATUS_ABSENT,    /* not on the reported System: the slot shares _Unimplemented's stub */
	CLASSIC_STATUS_CLASSIC,   /* served by the classic layer */
	CLASSIC_STATUS_DARLING,   /* served by a Darling call */
	CLASSIC_STATUS_TODO,      /* exists, not served yet: the stub reports its name */
};

struct classic_stub {
	uint8_t kind;    /* enum classic_stub_kind */
	uint8_t status;  /* enum classic_trap_status of a trap stub */
	uint16_t index;  /* the vector number, or the slot in its trap table */
	uint16_t word;   /* the trap word of the slot's base entry */
	const char *name;  /* the trap name, or the dispatcher's, for a trap stub; NULL otherwise */
};

/* The most extra regions an image keeps: one stack for each thread that runs a 68k routine called back by the Toolbox */
#define CLASSIC_IMAGE_EXTRA 16

struct classic_image {
	struct classic_region lowmem;  /* address is where the host put the block, not 0 */
	uint64_t address_limit;        /* the end no region may pass: 16 MiB for a 24-bit application (always on a 68000 or 68010), else 4 GiB */
	int addr24;                    /* the application runs with 24-bit addressing (classic_addressing.h) */
	/* The stub page: the 68k dispatcher's region (classic_dispatch.s; `dispatcher` is its entry for the model, the address
	   vector 10 holds),
	   the Darling identity block ROMBase points at, then nstubs stubs of one ILLEGAL word each, stub n at
	   native_base + 2 * n. The engine is created with native_base and nstubs. */
	struct classic_region support;
	struct classic_region spare;  /* CLASSIC_SPARE_SIZE zero-filled bytes whose address is the long at address 0 (classic_traps.c) */
	uint32_t dispatcher, native_base, nstubs;
	uint32_t import_first;       /* the id of the first import stub: the stub of import n is import_first + n */
	struct classic_stub *stubs;  /* nstubs entries, host-side; freed by classic_image_free */
	struct classic_region world;  /* the A5 world: the globals below A5, the application parameters and jump table above */
	struct classic_region stack;
	/* The room of the application heap, directly under the stack: the partition, page rounded, then CLASSIC_ZONE_HEADROOM. ApplLimit is
	   the end of the partition part. Empty when the three regions did not fit below the zone's limit together (classic_world.c). */
	struct classic_region heap;
	struct classic_region app_files;  /* the Finder information, an empty list of files as classic_segload_init maps it */
	uint32_t app_files_bytes;         /* the room classic_segload_init keeps for the Finder information, if more than the empty list's */
	struct classic_region sound;  /* the sound buffers of the Sound Driver: the alternate one, then the main one at the end (classic_lowmem_sound_buffers) */
	struct classic_region extra[CLASSIC_IMAGE_EXTRA];  /* the stacks of the threads that run 68k routines the Toolbox calls back (classic_image_add_region) */
	size_t nextra;
	uint32_t a5, stack_base, appl_limit, jt_offset, jt_length, identity;  /* what the low-memory globals are set from */
	/* The registers the 68k starts with: the first jump table entry, the top of the stack, supervisor mode with the
	   interrupt mask clear (plan section 3); A5 is in a5 and every other register is 0. */
	uint32_t pc, a7;
	uint16_t sr;
	/* From the SIZE resource (or the defaults): flags as in the Rez template (Toolbox Essentials p. 2-116), sizes in bytes. */
	uint16_t size_flags;
	int size_found;  /* there is a SIZE resource: size_flags and the sizes are its, not the defaults */
	uint32_t partition_size, partition_min;
};

static inline uint32_t classic_stub_address(const struct classic_image *img, uint32_t id)
{
	return img->native_base + 2 * id;
}

/* Builds the image. out is zeroed first; on failure it holds whatever was mapped (the caller exits). */
enum classic_status classic_build_image(const struct classic_host *host, const struct classic_options *opt,
	struct classic_image *out, struct classic_error *err);

/* Frees what the builder allocated on the host (the stub list); the guest regions belong to the host seam. */
void classic_image_free(struct classic_image *img);

/* The host pointer for [address, address + length) of the guest as the 68k sees it: addresses below 64 KiB
   are the low-memory block, as in the engine. NULL if the range is not inside one region of img. */
/* Makes the length bytes at host, guest address address, a region of the image (the stack of a thread of its own, which the native traps read the return address
   from); 0 when there is no room for another */
int classic_image_add_region(struct classic_image *img, uint8_t *host, uint32_t address, uint32_t length);

uint8_t *classic_image_at(const struct classic_image *img, uint32_t address, uint32_t length);

#endif
