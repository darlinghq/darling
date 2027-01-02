/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The records of windows in the program's storage (cfm_records.h) for a build without the classic layer: there are none. */
#include "cfm_records.h"

void cfm_records_set_classic(void *ctx, int classic) { (void)ctx; (void)classic; }
cfm_routine cfm_records_routine(const char *name) { (void)name; return NULL; }
int cfm_records_wrap(const struct cfm_host *host, const char *library, const char *name, uint32_t target, uint32_t *wrapped)
{
	(void)host; (void)library; (void)name; (void)target; (void)wrapped;
	return 0;
}
uint32_t cfm_records_callback_entry(const struct cfm_host *host) { (void)host; return 0; }
uint32_t cfm_records_guest(uint32_t window) { return window; }
void cfm_records_before(struct cfm_records_signature *signature, const char *name, uint32_t args[8]) { (void)signature; (void)name; (void)args; }
uint32_t cfm_records_after(const struct cfm_records_signature *signature, const uint32_t args[8], uint32_t result)
{
	(void)signature; (void)args;
	return result;
}
void cfm_records_trap_before(void) {}
void cfm_records_trap_after(void) {}
uint32_t cfm_records_enter(struct cfm_records_frame *frame) { (void)frame; return 0; }
void cfm_records_leave(struct cfm_records_frame *frame) { (void)frame; }
