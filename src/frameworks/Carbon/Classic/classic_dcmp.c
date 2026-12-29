/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_dcmp.h"

#include <stdint.h>
#include <string.h>

#ifdef CLASSIC_LATE_BIND

#include "classic_be.h"
#include "classic_callable.h"
#include "classic_glue.h"
#include "classic_late.h"
#include "classic_mem.h"

CLASSIC_LATE(void *, GetResource, (uint32_t type, int16_t id), (type, id))
CLASSIC_LATE(int32_t, GetHandleSize, (void *handle), (handle))
CLASSIC_LATE_VOID(_ResourceManagerSetDecompressor, (void *decompressor), (decompressor))
CLASSIC_LATE_VOID(_ResourceManagerSetLoader, (void *loader), (loader))
CLASSIC_LATE_VOID(ReallocateHandle, (void *handle, int32_t size), (handle, size))

void classic_resource_loader_install(void (*loader)(void *handle))
{
	_ResourceManagerSetLoader((void *)loader);
}

void classic_resource_set(void *destination, const void *bytes, int32_t size)
{
	ReallocateHandle(destination, size);
	if (*(void **)destination != NULL)
		memcpy(*(void **)destination, bytes, (size_t)size);
}

void classic_resource_copy(void *destination, void *source)
{
	classic_resource_set(destination, *(void **)source, GetHandleSize(source));
}

enum {
	CANT_DECOMPRESS = -186,
	DCMP_TYPE = 0x64636D70,          /* 'dcmp' */
	HEADER = 18,
	/* a Pascal procedure of four long parameters and no result, as Mixed Mode describes it */
	PROC_INFO = 0x3FC0,
	SLACK = 1024,
};

static uint32_t round_up_4(uint32_t n)
{
	return (n + 3u) & ~3u;
}

/* QUIRK: how a 'dcmp' is called, which Apple has not documented. Evidence: the one public description, src/ResourceCompression.cc of
   https://github.com/fuzziqersoftware/resource_dasm (MIT; its README says it is based on reverse engineering), used with the
   maintainer's approval as facts only (tier 4). The routine is at the start of the resource when its bytes 4 to 7 are 'dcmp', else at
   the offset the word at 2 gives. It is a Pascal procedure: for header type 8 (source, destination, working buffer, source length),
   the source past the header; for type 9 (source length, source past the header, destination, header). Test:
   tests/m68k-classic/dcmp1. */
static int16_t decompress(int16_t id, const uint8_t *packed, size_t packed_length, uint8_t *out, size_t out_length)
{
	const struct classic_glue_env *env = classic_callable_enter();
	struct classic_mem *m = classic_mem_peek();
	struct classic_carbon seam;
	int16_t status = CANT_DECOMPRESS;
	const uint8_t *const *code;
	uint32_t code_length, entry, source_length, packed_at, out_at, work_at, work_length, total, result = 0, args[4];
	uint8_t *block;

	if (env == NULL)
		return status;
	code = GetResource(DCMP_TYPE, id);
	if (env->call68k == NULL || m == NULL || code == NULL || *code == NULL || GetHandleSize((void *)code) < 10
			|| packed_length < HEADER || packed_length > 0xFFFFFF || out_length > 0xFFFFFF)
		goto done;
	code_length = (uint32_t)GetHandleSize((void *)code);
	entry = memcmp(*code + 4, "dcmp", 4) == 0 ? 0 : classic_get16(*code + 2);
	if (entry >= code_length)
		goto done;
	source_length = (uint32_t)packed_length - HEADER;
	/* one block of the program's memory: the routine, the stored bytes, the result and the working buffer, whose size the header of
	   type 8 gives only as a fraction: twice the larger of the two lengths is more than any fraction of them */
	packed_at = round_up_4(code_length);
	out_at = packed_at + round_up_4((uint32_t)packed_length) + SLACK;
	work_at = out_at + round_up_4((uint32_t)out_length) + SLACK;
	work_length = 2 * (uint32_t)(out_length > packed_length ? out_length : packed_length) + SLACK;
	total = work_at + work_length;
	classic_mem_seam(m, &seam);
	block = seam.new_ptr(seam.ctx, (int32_t)total, 1);
	if (block == NULL) {
		status = -108;  /* memFullErr */
		goto done;
	}
	memcpy(block, *code, code_length);
	memcpy(block + packed_at, packed, packed_length);
	if (packed[6] == 8) {
		args[0] = cg_guest(env, block + packed_at + HEADER);
		args[1] = cg_guest(env, block + out_at);
		args[2] = cg_guest(env, block + work_at);
		args[3] = source_length;
	} else {
		args[0] = source_length;
		args[1] = cg_guest(env, block + packed_at + HEADER);
		args[2] = cg_guest(env, block + out_at);
		args[3] = cg_guest(env, block + packed_at);
	}
	if (env->call68k(env->call_ctx, cg_guest(env, block) + entry, PROC_INFO, args, NULL, 0, &result) == NULL) {
		memcpy(out, block + out_at, out_length);
		status = 0;
	}
	seam.dispose_ptr(seam.ctx, block);
done:
	classic_callable_leave();
	return status;
}

void classic_dcmp_install(void)
{
	_ResourceManagerSetDecompressor((void *)decompress);
}

#else

/* a host test of the run loop has no Resource Manager to give the routine to */
void classic_dcmp_install(void)
{
}

void classic_resource_loader_install(void (*loader)(void *handle))
{
	(void)loader;
}

void classic_resource_set(void *destination, const void *bytes, int32_t size)
{
	(void)destination;
	(void)bytes;
	(void)size;
}

void classic_resource_copy(void *destination, void *source)
{
	(void)destination;
	(void)source;
}

#endif
