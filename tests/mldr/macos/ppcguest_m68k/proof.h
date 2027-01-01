/* SPDX-License-Identifier: GPL-3.0-only */
/* The proof that a PowerPC guest without the Toolbox runs real 68k code through LaunchCFMApp's 68k host (cfm_m68k.c), the guest
   wrapper (cfm_m68k_stub.c), the bridge and the provider shim. proof.c is the program, the same text for the PowerPC guest
   (proof_ppc.c) and for the host test that runs it against the shim directly (proof_native.c): only `proof_say` and the host
   (map, protect, unmap) differ. */
#ifndef PROOF_H
#define PROOF_H

#include "cfm_m68k.h"

/* Writes a line to standard output. */
void proof_say(const char *text);
/* Runs every check, one PASS or FAIL line each; returns the number of failed ones. */
int proof_run(const struct cfm_host *host);

#endif
