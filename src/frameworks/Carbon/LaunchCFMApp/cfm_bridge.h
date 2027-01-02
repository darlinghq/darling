/* SPDX-License-Identifier: GPL-3.0-only */
/* Routines that LaunchCFMApp provides itself for a CFM library's names, in front of whatever Mach-O images back it
   (cfm_libmap.h): the classic-only calls that Darling's Carbon has no symbol for. The core decides which names are
   bridged (cfm_bridge_find); the host supplies the guest address of a routine (struct cfm_host, bridge) and runs
   its function when the guest calls it, with the arguments of the PowerPC calling convention (Mac OS X ABI
   Function Call Guide, 32-bit PowerPC: r3 to r10). */
#ifndef CFM_BRIDGE_H
#define CFM_BRIDGE_H

#include <stdint.h>

#include "cfm_mixedmode.h"
#include "cfm_qd.h"
#include "cfm_toolbox.h"
#include "cfm_vectors.h"

enum { CFM_BRIDGE_ARGS = CFM_INVOKE_ARGS };  /* r3 to r10: a bridge routine sees what a cfm_invoke passes */

/* The calls that make a port current: SetPort(port), SetGWorld(port, gdh), SetPortWindowPort(window) and
   SetPortDialogPort(dialog) */
enum cfm_port_change { CFM_PORT_SET_PORT, CFM_PORT_SET_GWORLD, CFM_PORT_SET_WINDOW_PORT, CFM_PORT_SET_DIALOG_PORT };

struct classic_tb;
struct cfm_fragments;

/* What a routine reaches: guest memory and the Darling state it maps onto. */
struct cfm_bridge_env {
	void *ctx;
	/* The host address of the length bytes at the guest address, or NULL if they are not all guest memory (a range
	   that wraps past 4 GiB is not) */
	uint8_t *(*guest)(void *ctx, uint32_t address, uint32_t length);
	const struct cfm_qd_source *qd;
	/* Darling's InitCursor */
	void (*init_cursor)(void *ctx);
	/* The routine descriptors of NewRoutineDescriptor and the way to call code as a Mach-O caller does, for
	   CallUniversalProc (cfm_mixedmode.h). Both NULL in an environment that has no Mixed Mode routines. */
	struct cfm_upp *upp;
	cfm_invoke call;
	/* Darling's call for how, with the first argument in a and, for SetGWorld, the device in b (else 0) */
	void (*change_port)(void *ctx, enum cfm_port_change how, uint32_t a, uint32_t b);
	/* The host's storage for the guest address of the application's thePort, which InitGraf records and which stays
	   0 until it runs (cfm_bridge_call keeps the value at that address current) */
	uint32_t *the_port_at;
	/* The host that resolved the imports: an adapter (cfm_adapt.h) looks up the Mach-O function it calls through it. */
	const struct cfm_host *host;
	/* The transition vectors of the Mach-O function pointers that a routine gives to PEF code (cfm_vectors.h); NULL in an environment
	   without them, where such a routine refuses */
	struct cfm_vectors *vectors;
	/* Darling's Carbon, for the classic calls that map onto it (cfm_toolbox.h); NULL in an environment without them */
	const struct cfm_toolbox_source *tb;
	/* The classic layer's state for the classic-only calls (Classic/classic_toolbox.h): the process's one, or a test's; NULL in an
	   environment without it, where those calls refuse */
	struct classic_tb *classic;
	/* The 68K engine's side of Mixed Mode (cfm_mm68k.h), or NULL where there is no engine: a 68K routine is then refused */
	const struct cfm_mm68k_ops *m68k;
	/* The table of code fragment connections (GetMemFragment's), or NULL: CallUniversalProc of a static routine descriptor whose
	   PowerPC fragment needs preparing prepares it there. */
	struct cfm_fragments *fragments;
	/* Whether address is in an image of the process, so that it is a function of Darling and not of the program. NULL in an environment
	   whose calls give no such addresses to the program. */
	int (*is_native)(void *ctx, uint32_t address);
};

/* Runs the routine for one call: args are r3 to r10; *result is r3 on return, set to args[0] first, so a routine
   that returns nothing leaves r3 alone. Returns NULL, or a message that says why the routine cannot go on, which
   the host reports and then ends the process. */
typedef const char *(*cfm_bridge_fn)(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result);

struct cfm_bridge_routine {
	const char *library;  /* the CFM library name that the import names, matched exactly */
	const char *name;
	/* NULL for the exported classic traps (cfm_trap_export.h), which cfm_bridge_call runs through cfm_trap_export_call. */
	cfm_bridge_fn fn;
};

/* Runs routine as above, and then stores Darling's current port in the application's thePort, if InitGraf has said
   where that is: any routine can change the current port (Darling's own code calls SetPort), and the application
   reads thePort directly. A host calls this and not routine->fn for every bridged call, so that the guest sees the
   current port when a bridged call returns. (A call from the host into the guest, such as a callback, is not covered.)
   env->the_port_at must point at storage that starts as 0. Returns what fn does, or a message if
   thePort is no longer guest memory. */
const char *cfm_bridge_call(const struct cfm_bridge_env *env, const struct cfm_bridge_routine *routine,
	const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result);

/* The routine that the thunks of 68K routine descriptors (cfm_mm68k.h) call, in the library "MixedMode": not an import of any program */
#define CFM_BRIDGE_CALL_68K "__call68k"

/* Calls the routine of the process that serves a classic Toolbox call by its C name (the bridge routine of InterfaceLib, else the
   function of InterfaceLib's images), as CallUniversalProc of a trap's descriptor does, and as a trap that 68K code executes does.
   args are r3 to r10. Returns 1 and r3 in *r3; 0 if there is no such routine (nothing was called); -1 with a message in *message if the
   routine refused. */
int cfm_bridge_call_named(const struct cfm_bridge_env *env, const char *name, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *r3,
	const char **message);

/* Prepares the PEF container at a guest address, once, as GetMemFragment does, and gives its main symbol: the routine of a descriptor that
   has kFragmentNeedsPreparing. NULL, or a sentence that says why it could not be done. */
const char *cfm_bridge_prepare_fragment(const struct cfm_bridge_env *env, uint32_t address, uint32_t *vector);

/* The routine for the import called name from library, or NULL if there is none */
const struct cfm_bridge_routine *cfm_bridge_find(const char *library, const char *name);

/* The place of a routine in the table, and the routine at a place (NULL past the end): a host that runs the routines in
   the guest's own process names one by its index (cfm_gate.h). The adapters of cfm_adapt.h follow the table, so that they run
   through the gate too; the index of a routine that is in neither is past the end. */
unsigned cfm_bridge_index(const struct cfm_bridge_routine *routine);
const struct cfm_bridge_routine *cfm_bridge_at(unsigned index);

/* The parameters of a call that are on the stack (the ninth on, as the PowerPC runtime puts them): the gate (cfm_gate.c) tells the bridge where
   the arguments of the call it is running are in its frame, and the parameters after the eighth are in the caller's frame, 24 words after
   them (the linkage area and the parameter area of the eight registers lie between). cfm_bridge_stack_args returns the ninth parameter's
   address for the args of the call that is being run through the gate, and NULL for any other array (a call made by a host or a test, which has no
   caller's frame), so a routine that needs more than eight parameters refuses a call that does not have them. */
void cfm_bridge_set_stack_args(const uint32_t *args);
const uint32_t *cfm_bridge_stack_args(const uint32_t *args);

#endif
