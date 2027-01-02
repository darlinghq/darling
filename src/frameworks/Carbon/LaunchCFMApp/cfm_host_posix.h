/* SPDX-License-Identifier: GPL-3.0-only */
/* The cfm_host of the launcher: guest memory from mmap, libraries from dlopen and dlsym, transition vectors from a page of
   its own, termination routines from atexit. It is portable C. In the 32-bit PowerPC guest every address the system gives is
   below 4 GiB, so a host address is a guest address; on a 64-bit machine (the host tests) a hint puts the maps low, and an
   address that does not fit 32 bits is refused, not truncated. The call itself is the PowerPC thunk (cfm_call.s), which the
   launcher passes in. */
#ifndef CFM_HOST_POSIX_H
#define CFM_HOST_POSIX_H

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

#include "cfm_gate.h"
#include "cfm_host.h"

struct cfm_posix_term;

struct cfm_posix {
	/* Where the next map is tried: 0 lets the system choose (unwindowed guest) or uses the first page (windowed), else maps
	   go at hint and then one after the other. A map that does not land there is undone and fails. */
	uintptr_t next;
	/* The low memory that cfm_posix_reserve_low holds, or both 0: maps placed there replace its pages, and unmap puts
	   zero-filled ones back. Guest addresses, with a window too. */
	uintptr_t low_start, low_end;
	/* When window_size is nonzero, guest address a maps to host address guest_base + a inside a PROT_NONE reservation of
	   window_size bytes (up to 4 GiB). When 0, guest addresses equal host addresses below 4 GiB. */
	uintptr_t guest_base;
	uint64_t window_size;
	int mapped;  /* with a window: something has been mapped in it */
	/* With a window that holds the low memory and was given no hint: where the maps above that memory go on once it is
	   full, and whether place_low has moved next into it. Else 0. */
	uintptr_t high;
	int placed;
	uint32_t (*call)(uint32_t tvect, uint32_t arg);  /* cfm_call.s: calls the vector with r3 = arg and returns r3 */
	uint8_t *tvect_page;  /* the page the transition vectors are cut from */
	uint32_t tvect_address, tvect_used;
	/* guards next and the tvect fields: callers under different locks allocate from any thread */
	pthread_mutex_t lock;
	struct cfm_posix_term *terms;  /* termination routines still to run, the last registered first */
	const struct cfm_host *host;   /* the host that cfm_posix_init made: the gate's code goes through it */
	struct cfm_gate gate;          /* the bridge routines, once cfm_posix_set_bridge has run */
	struct cfm_codepool frames;      /* the entries of frame_wrap */
	pthread_mutex_t frames_lock;
	char library_error[512];       /* dlerror's text for the last image that open_library could not load, or "" */
};

/* Sets up p and out, the host over it: p->next is hint, p->call is call. p and out must outlive the process: the atexit
   handler keeps a pointer to p, and the gate and the descriptor pool a pointer to out. One p per process. The host has no
   bridge routines until cfm_posix_set_bridge. */
void cfm_posix_init(struct cfm_posix *p, uintptr_t hint, uint32_t (*call)(uint32_t tvect, uint32_t arg), struct cfm_host *out);

/* Holds [CFM_POSIX_LOW_START, CFM_POSIX_LOW_END) as zero-filled readable and writable memory: the RAM below 16 MiB of
   the computer a classic program ran on, which it may read and write at any address above the system's globals (a pointer
   it never initialized commonly points there). LaunchCFMApp is linked above the range (CMakeLists.txt). Call it before
   anything else is mapped; a range that is not wholly free is left alone. With a window, the range is in it: nothing
   happens in a window of 16 MiB or less, or after the first map. Without a hint, maps then go above the range until
   place_low. */
#define CFM_POSIX_LOW_START 0x00010000u  /* below are the system's globals, served as the low-memory window */
#define CFM_POSIX_LOW_END 0x01000000u
void cfm_posix_reserve_low(struct cfm_posix *p);

/* Same as cfm_posix_init, but reserves a PROT_NONE guest window of window_size bytes (1..2^32, rounded up to host page size)
   at any host address and places guest allocations at guest offsets starting at hint (page-aligned, < window_size; hint 0
   starts at guest offset page). One more PROT_NONE page follows the window, at guest_base + window_size, as a guard: map
   never places anything there and unmap and protect never touch it, so an access just past the end faults. For a 4 GiB
   window that page is where the PPC backend puts its own guard, so it may be treated as the caller's
   (darling_ppc_set_guest_base with caller_owns_guard 1); for a smaller window it may not. p must be uninitialized or
   previously destroyed with cfm_posix_destroy_window.
   Returns 1 on success, 0 on invalid arguments or mmap failure. */
int cfm_posix_init_window(struct cfm_posix *p, uint64_t window_size, uint32_t hint,
	uint32_t (*call)(uint32_t tvect, uint32_t arg), struct cfm_host *out);

/* Releases the guest window reserved by cfm_posix_init_window and its trailing guard page, destroys its mutex, and clears
   window, low memory, next, and tvect fields.
   No-op when unwindowed. Call single-threaded with no concurrent or subsequent host calls: the host, whose guest_base is still the
   window's, is not to be used after it. */
void cfm_posix_destroy_window(struct cfm_posix *p);

/* Translates host pointer ptr into a 32-bit guest address in p (delegates to cfm_posix_guest_address when unwindowed).
   Returns 1 on success, 0 if ptr is outside the window or above 32 bits. */
int cfm_posix_host_to_guest(const struct cfm_posix *p, const void *ptr, uint32_t *address);

/* Translates 32-bit guest address into a host pointer in p (identity when unwindowed). Returns NULL if outside window. */
uint8_t *cfm_posix_guest_to_host(const struct cfm_posix *p, uint32_t address);

/* Gives p's host the bridge routines of cfm_bridge.h through the gate of cfm_gate.h: env is where they run, and dispatch the
   guest address of cfm_gate_dispatch, which the entry of every routine calls. In the PowerPC process that is the address of
   the function itself (cfm_posix_guest_address). env must outlive the process. */
void cfm_posix_set_bridge(struct cfm_posix *p, const struct cfm_bridge_env *env, uint32_t dispatch);

/* Stores the guest address of host address p in *address. 0 if it does not fit 32 bits. */
int cfm_posix_guest_address(const void *p, uint32_t *address);

/* What atexit runs for each at_exit: pops the termination routine registered last and calls it with no argument (with
   m68k_call0, if it came from at_exit_m68k). Does nothing if there is none left. Public so a test can run it without exiting. */
void cfm_posix_run_term(void);

#endif
