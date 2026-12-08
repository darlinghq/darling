/* SPDX-License-Identifier: GPL-3.0-only */
/* The real call thunk of LaunchCFMApp (cfm_call.s), assembled by the ppc toolchain's as and loaded into the guest memory of the
   PowerPC harness (pefrun.c): a cfm_host whose call goes through it, as the launcher's does. Shared by run_thunk.c and
   run_classic.c. One thunk per process (static state). */
#ifndef PEFTHUNK_H
#define PEFTHUNK_H

#include <stdint.h>
#include <string.h>

#include "cfm_host.h"
#include "pefrun.h"
#include "ppc_as.h"

enum { PEFTHUNK_WORDS = 15, PEFTHUNK_NOP = 0x60000000 };

static uint8_t pefthunk_bytes[4 * PEFTHUNK_WORDS];
static uint32_t pefthunk_at;

/* Assembles source (cfm_call.s). If nop_word is not negative, that word of the thunk is replaced by a nop (a mutant).
   1 on success, 0 if there is no assembler, -1 if it failed or the text is not PEFTHUNK_WORDS words. */
static inline int pefthunk_assemble(const char *source, int nop_word)
{
	uint8_t text[512];
	size_t size = 0;
	int rc = ppc_assemble_file(source, text, sizeof text, &size);

	if (rc != 1 || size != sizeof pefthunk_bytes)
		return rc;
	memcpy(pefthunk_bytes, text, size);
	if (nop_word >= 0)
		pefrun_put32(pefthunk_bytes + 4 * nop_word, PEFTHUNK_NOP);
	return 1;
}

static inline uint32_t pefthunk_call(void *ctx, uint32_t tvect, uint32_t arg)
{
	uint32_t args[2] = { tvect, arg };

	(void)ctx;
	return pefrun_call_macho_n(pefthunk_at, args, 2);
}

/* *th is the harness host with its call replaced by the thunk, which is loaded into a page of guest memory that is read and
   execute (after pefrun_reset). 0 if that fails. */
static inline int pefthunk_host(struct cfm_host *th)
{
	const struct cfm_host *h = pefrun_cfm_host();
	uint8_t *page;

	*th = *h;
	th->call = pefthunk_call;
	if (!h->map(h->ctx, CFM_PAGE_SIZE, &page, &pefthunk_at))
		return 0;
	memcpy(page, pefthunk_bytes, sizeof pefthunk_bytes);
	return h->protect(h->ctx, page, CFM_PAGE_SIZE, CFM_PROT_READ | CFM_PROT_EXEC);
}

#endif
