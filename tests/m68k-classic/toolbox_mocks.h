/* SPDX-License-Identifier: GPL-3.0-only */
/* What the tests of the classic layers over Darling's Toolbox share (K10): guest memory that is a window at another host address, or at base 0
   where a low address is free (cfm_test_guest_memory, with CLASSIC_TEST_WINDOW=1 asking for the window), on it the classic layer's real zone
   heap installed for the layers, and the mocks of Darling's Resource Manager that the first users need. A test links toolbox_mocks.c, and
   answers classic_glue_import with tb_import first.

   Carbon's handle has the size of the host's pointer. The mock of GetResource makes that so: over a base a handle is a record with a host
   pointer (8 bytes), the handle of a program that reads a 4-byte master pointer there reads half of a host address; at base 0 the host is
   the 32-bit process, and a handle is a 4-byte big-endian master pointer in guest memory. The handle of the resource in the zone
   (classic24_GetResource, and the res_ops of the heap) copies the bytes from a host handle of the first kind in both cases. */
#ifndef TOOLBOX_MOCKS_H
#define TOOLBOX_MOCKS_H

#include <stdint.h>

#include "../ppc-cfm/cfm_low_probe.h"
#include "classic_glue.h"
#include "classic_lm.h"
#include "classic_mem.h"

/* The layout of the guest memory from tb.at: the low-memory block, the zone, and a scratch area for what a mock makes. With 24-bit addressing
   (tb.addr24, set before tb_open) it starts at TB_AT24 and ends below 16 MiB, and env.addr_mask is 0x00FFFFFF; the zone then publishes the flags
   of a handle in the top byte of its master pointer, as for the 68k. */
enum {
	TB_AT = 0x30000000u, TB_AT24 = 0x00400000u, TB_LOWMEM = 0, TB_ZONE = 0x10000u, TB_ZONE_SIZE = 0x40000u, TB_PARTITION = 0x30000u,
	TB_SCRATCH = 0x50000u, TB_SCRATCH_SIZE = 0x10000u, TB_SIZE = 0x60000u
};

struct tb {
	struct cfm_posix posix;
	struct cfm_host host;
	int addr24;                    /* 1: 24-bit addressing (set before tb_open) */
	uint32_t at;                   /* the guest address of mem: TB_AT or TB_AT24 */
	uint8_t *mem;                  /* the host address of guest address tb.at */
	struct classic_glue_env env;   /* env.base is NULL at base 0 */
	struct classic_lm lm;
	struct classic_mem heap;
	uint32_t scratch_used;
	unsigned carbon_gets;          /* calls of the mock GetResource (Darling's own handles) */
	unsigned hlocks, hnopurges;    /* calls of the mock HLock and HNoPurge */
	int host_handles;              /* 1: Darling's handles have the host's pointer size also at base 0 (a 64-bit host that a test runs the code on).
	                                  The handles of code resources ('MDEF', 'WDEF', 'CDEF', 'LDEF') keep a 4-byte master pointer there: at base 0 the
	                                  code is read through it, as in the 32-bit process, where it is the host's size. */
};
extern struct tb tb;

/* Opens the guest memory and the zone heap and installs it. 0, or the exit status of a test that cannot run (a message is printed). */
int tb_open(void);
void tb_close(void);
static inline uint8_t *tb_host(uint32_t guest) { return cg_host(&tb.env, guest); }
static inline uint32_t tb_guest(const void *host) { return cg_guest(&tb.env, host); }
/* n bytes of guest memory that a mock makes (zeroed, 16-aligned), NULL when the scratch area is used up */
uint8_t *tb_scratch(uint32_t n);
/* The program's file has a resource, purgeable as code and menus are. Its host handle is made at once. */
void tb_add_resource(uint32_t type, int16_t id, const uint8_t *bytes, int32_t size);
/* The bytes of the resource in guest memory (what Darling's handle names), the guest address of Darling's 4-byte handle of it (its master pointer), and
   whether the mock HLock was given that handle (or the host-size one). NULL, 0, 0 for a resource that is not there. */
const uint8_t *tb_resource_bytes(uint32_t type, int16_t id);
uint32_t tb_resource_handle(uint32_t type, int16_t id);
int tb_resource_locked(uint32_t type, int16_t id);
/* What the Memory Manager does when it needs room: the purgeable blocks that are not locked go, the others are moved together */
void tb_churn(void);
/* Darling's GetResource, GetHandleSize, ReleaseResource, HLock, HNoPurge by name for classic_glue_import; NULL for any other */
void (*tb_import(const char *name))(void);

#endif
