/* SPDX-License-Identifier: GPL-3.0-only */
/* The seam between the host-testable core of LaunchCFMApp and the machine under it. The launcher fills
   it with mmap, mprotect, dlopen/dlsym, malloc and the PowerPC thunk; the tests fill it with fakes.
   Every address that crosses it is a uint32 guest address: in the ppc guest, a host address below 4 GiB. */
#ifndef CFM_HOST_H
#define CFM_HOST_H

#include <stddef.h>
#include <stdint.h>

struct cfm_bridge_routine;
struct cfm_mm68k_ops;

#define CFM_PAGE_SHIFT 12  /* the guest page, src/startup/mldr/emu/emu_guest_alloc32.h */
#define CFM_PAGE_SIZE (1u << CFM_PAGE_SHIFT)

enum cfm_prot { CFM_PROT_READ = 1, CFM_PROT_WRITE = 2, CFM_PROT_EXEC = 4 };

/* What open_resource_file did: made the file the current resource file, found that it has no such fork (no fork, an empty one,
   or one that is not a resource file: the Resource Manager reports all three as the same error), or failed */
enum cfm_resfork_status { CFM_RESFORK_OPENED, CFM_RESFORK_NONE, CFM_RESFORK_FAILED };

/* Any function of the process: to be cast to its real type before a call */
typedef void (*cfm_routine)(void);
/* Result of preparing a 68k native stub for a CFM-68K code/tvect import (m68k-classic C4).
   On CFM_M68K_STUB_CALLBACK, *stub_address receives the 0-based callback parameter index. CFM_M68K_STUB_HOOKED: the engine
   numbers its native stubs for a serve hook, so it has none left for imports. */
enum cfm_m68k_stub_status { CFM_M68K_STUB_OK = 0, CFM_M68K_STUB_UNKNOWN, CFM_M68K_STUB_MEMORY, CFM_M68K_STUB_CALLBACK,
	CFM_M68K_STUB_HOOKED };

struct cfm_fragment;

struct cfm_host {
	void *ctx;
	/* A zeroed, readable and writable region of length bytes (a nonzero multiple of CFM_PAGE_SIZE),
	   page aligned, wholly below 4 GiB. Nonzero on success. */
	int (*map)(void *ctx, uint32_t length, uint8_t **host, uint32_t *address);
	/* Sets the protection (an or of enum cfm_prot) of a region that map returned, or of whole pages inside one (cfm_m68k.c's guard
	   page). Nonzero on success. */
	int (*protect)(void *ctx, uint8_t *host, uint32_t length, unsigned prot);
	/* Whether the Mach-O image at path (absolute, one of the images of a cfm_library_group) can be loaded. Nonzero if
	   so. */
	int (*open_library)(void *ctx, const char *path);
	/* Why the last open_library that failed refused its image, as one line of text (the dynamic loader's own words), or
	   NULL if the host cannot tell. The text stays valid until the next open_library. Optional: may be NULL. */
	const char *(*library_error)(void *ctx);
	/* The guest address of the symbol called name (its C name, with no leading underscore) in the image at
	   path, which open_library accepted. Nonzero if it exists. */
	int (*lookup)(void *ctx, const char *path, const char *name, uint32_t *address);
	/* Eight bytes of guest memory that stay valid until the process ends, for a transition vector. */
	int (*alloc_tvect)(void *ctx, uint8_t **host, uint32_t *address);
	/* Calls the CFM routine whose transition vector is at tvect with r3 = arg and returns r3 (the PowerPC
	   thunk: it saves r2, loads the entry and the new r2 from the vector, calls it and restores r2). */
	uint32_t (*call)(void *ctx, uint32_t tvect, uint32_t arg);
	/* Arranges for the routine at tvect to be called, with no argument, when the process exits normally. */
	void (*at_exit)(void *ctx, uint32_t tvect);
	/* The same for a CFM-68K termination routine, which is called with m68k_call0, not call. cfm_run uses it for a fragment of that
	   architecture when it is set, and at_exit otherwise (a host that runs one architecture). */
	void (*at_exit_m68k)(void *ctx, uint32_t tvect);
	/* The guest address of an entry for the bridge routine (cfm_bridge.h): a guest call to it must run
	   cfm_bridge_call (which runs routine->fn) with the call's r3 to r10 and return its result in r3. Nonzero if the
	   host has it. May be NULL in a host that has no routines. */
	int (*bridge)(void *ctx, const struct cfm_bridge_routine *routine, uint32_t *address);
	/* Makes the guest execute the instructions just stored in [address, address + length): per cache line, dcbst,
	   sync, icbi, sync, isync. An interpreter has nothing to do; required (non-NULL) wherever code is written at
	   run time (cfm_upp.h, cfm_stdclib.h). */
	void (*flush)(void *ctx, uint32_t address, uint32_t length);
	/* Opens the file at path as the Resource Manager of the process does (FSOpenResFile: its resource fork, read only, or with data_fork 2 for writing where it can be; or, with data_fork
	   set, FSOpenResourceFile with the data fork name) and makes it the current resource file, so that the application's
	   GetResource and Get1Resource find what is in it. On CFM_RESFORK_FAILED, err holds a sentence (at most cap bytes). May be
	   NULL in a host that has no Resource Manager; the launch then goes on with no resource file. */
	enum cfm_resfork_status (*open_resource_file)(void *ctx, const char *path, int data_fork, char *err, size_t cap);
	/* Opens the resource file at path (a data fork resource file) without making it the current resource file: Darling's System
	   resources (cfm_resfork.h, cfm_system_resources_open). The launcher calls it before open_resource_file, so that the file
	   ends up after the application's in the resource chain. On CFM_RESFORK_FAILED, err holds a sentence. May be NULL in a host
	   that has no Resource Manager. */
	enum cfm_resfork_status (*open_system_resources)(void *ctx, const char *path, char *err, size_t cap);
	/* Nonzero if call runs the routine on the 68k engine (cfm_m68k.h) instead of the PowerPC thunk, which is what a CFM-68K
	   fragment needs: cfm_prepare refuses one for a host that has 0 here. One host runs one kind of fragment. */
	int runs_m68k;
	/* Gives back a region that map returned. May be NULL in a host that never gives memory back. */
	void (*unmap)(void *ctx, uint8_t *host, uint32_t length);
	/* The routine of the process called name (its C name, no leading underscore) in CarbonCore, where the Resource Manager and the
	   Memory Manager are; NULL if there is none. The classic 68k launch (classic_launch.h) reads its resources and allocates through
	   it. May be NULL in a host that has no CarbonCore. */
	cfm_routine (*find_routine)(void *ctx, const char *name);
	/* Makes the guest addresses [0, length) a low-memory window served by the backing store at the guest address backing, a region
	   that map returned: the guest's loads and stores there reach the backing store, as a classic program's accesses of the
	   system's global variables do (no memory can be mapped at those addresses). Nonzero on success. May be NULL in a host
	   that cannot serve such a window; the launch then goes on without one. */
	int (*register_lowmem)(void *ctx, uint32_t backing, uint32_t length);
	/* For DARLING_PPC_TRACE=calls (cfm_trace.h): the guest address of a thunk that traces the calls of the function at address, which
	   PEF code imports as name from library, and calls it. Nonzero on success; 0 leaves the import untraced. May be NULL. */
	int (*trace_wrap)(void *ctx, const char *library, const char *name, uint32_t address, uint32_t *wrapped);
	/* The guest address of an entry that calls the function at address with a whole parameter area (cfm_gate.h,
	   cfm_gate_frame_words), for a function of Darling that PEF code calls directly. Nonzero on success; 0 leaves the
	   import as it is. May be NULL. */
	int (*frame_wrap)(void *ctx, uint32_t address, uint32_t *wrapped);
	/* Has the Window Manager call observer with the front of its list of windows (a WindowPtr, 0 for none), now and each time the
	   order or the set of windows changes, from whatever thread changed it; observer must not call the Window Manager. Nonzero on
	   success. May be NULL in a host that has no Window Manager. */
	int (*observe_windows)(void *ctx, void (*observer)(uint32_t front));
	/* Has the Event Manager call observer on the main thread each time the program asks it for events, the mouse, the button or the keys, with
	   the global position of the mouse, vertical and horizontal. A nonzero result asks for the cursor to be moved to the position that the
	   observer put there. With NULL the observer only says whether it would ask for that. Nonzero on success. May be NULL. */
	int (*observe_mouse)(void *ctx, int (*observer)(int16_t mouse[2]));
	/* An import library that is not one of the process's own, found in the files of the program (cfm_applibs.h): the fragment
	   prepared from it. current and old_imp are the versions the importer was built against (0 and 0 for a request by name);
	   fresh asks for a copy of its own. NULL with *why NULL when no file has it, with *why a sentence when one has it and it
	   cannot be prepared. NULL in a host that does not look. */
	const struct cfm_fragment *(*app_library)(void *ctx, const char *name, uint32_t current, uint32_t old_imp, int fresh,
		const char **why);
	void *app_libraries;
	/* From now on map places regions at the low end of the address space, from 4 MiB up, as for a 68000 (a classic application that
	   runs with 24-bit addressing reaches no more than 16 MiB). Called before the first map of the application. May be NULL. */
	void (*place_low)(void *ctx);
	/* Allocates or reuses a 68k native stub (ILLEGAL word) for a CFM-68K code/tvect import (library, symbol) backed
	   by target_address (from lookup, or 0 when routine != NULL). May be NULL if the host does not resolve CFM-68K
	   imports (m68k-classic C4). */
	enum cfm_m68k_stub_status (*m68k_stub)(void *ctx, const char *library, const char *symbol,
		uint32_t target_address, const struct cfm_bridge_routine *routine, uint32_t *stub_address);
	/* Nonzero when m68k_stub serves NewRoutineDescriptor, DisposeRoutineDescriptor and CallUniversalProc itself (the classic image does,
	   m68k-classic C6-6): cfm_resolve passes those three on to it instead of refusing them as callbacks. The cfm_m68k host leaves it 0. */
	int m68k_mixedmode;
	/* Context and entry point for CFM-68K calls on single- or dual-architecture hosts (m68k-classic C4). */
	void *m68k_ctx;
	uint32_t (*m68k_call)(void *ctx, uint32_t tvect, uint32_t arg);
	/* Calls a CFM-68K routine that takes no parameter, with nothing pushed for it, and returns D0: a termination routine (IM PPCSoftware-63)
	   and a main (GUESS L3). */
	uint32_t (*m68k_call0)(void *ctx, uint32_t tvect);
	/* A sentence on why the last map call failed, valid until the next call of the host; NULL or "" if there is none. cfm_map_sections
	   quotes it in the error of a failed map. May be NULL. */
	const char *(*map_failure)(void *ctx);
	/* Whether the host has anything of the CFM library called name (the name a fragment imports it by, not an image path). A library it
	   refuses is not found, whatever its images. May be NULL: a library is then found by its images alone. For a host that opens no
	   image (the classic image, whose import stubs stand for the libraries). */
	int (*has_library)(void *ctx, const char *name);
	/* Gives the 68K side of the PowerPC code's Mixed Mode (cfm_mixedmode.h) to ops: a PowerPC routine's CallUniversalProc of a 68K routine, and
	   its NewRoutineDescriptor with kM68kISA, then reach that table instead of the launcher's own engine; NULL gives it back. A classic 68k
	   program that loads PowerPC code (Classic/classic_run.c) routes it to its own engine, where its low memory, A5 world and traps are. ops
	   stays valid until it is routed back. May be NULL in a host that has no Mixed Mode for its PowerPC code. */
	void (*route_mixed_mode_68k)(const struct cfm_mm68k_ops *ops);
	/* The guest address of a routine of the program's own that takes the place of the routine of InterfaceLib called name for PowerPC code, before
	   the bridge routines and the images are asked. Nonzero if there is one: the Memory Manager of a classic 68k program that loads PowerPC code
	   works on the program's zone (Classic/classic_ppcmem.h). May be NULL. */
	int (*program_routine)(void *ctx, const char *name, uint32_t *address);
	/* Says whether the program of the process is one of InterfaceLib and not of CarbonLib, before its imports are bound (cfm_records.h).
	   May be NULL. */
	void (*set_classic_program)(void *ctx, int classic);
	/* The address of a thunk that keeps the program's own window records in step around calls of the routine at address, which PowerPC code imports
	   as name from library, and calls it (cfm_records.h). Nonzero on success; 0 leaves the import as it is. May be NULL. */
	int (*record_wrap)(void *ctx, const char *library, const char *name, uint32_t address, uint32_t *wrapped);
	/* Where a guest address is not a host address (cfm_posix_init_window): the host address of the guest address 0, and the bytes that are
	   reserved from there up, the guard page after the window included. Both 0 where a guest address is a host address. */
	uintptr_t guest_base;
	uint64_t guest_reserved;
};

/* The window ports of a classic application are the main display's memory (Imaging With QuickDraw, "The PixMap Record"): their
   pixel maps start at the display's first pixel, so that a program that writes pixels directly finds a window's at its position on
   the screen. Called by the launch of every classic application but a PowerPC one that is limited to 24-bit addressing, which the
   display's memory (above 16 MiB) is out of the reach of (the 68k launcher puts a 24-bit application's screen below 16 MiB). */
static inline void cfm_host_window_ports_on_screen(const struct cfm_host *host)
{
	if (host->find_routine == NULL)
		return;
	void (*set)(int) = (void (*)(int))host->find_routine(host->ctx, "_QDSetWindowPortsOnScreen");

	if (set != NULL)
		set(1);
}

/* The portBits of a 68k application's window port is the screen's BitMap (Imaging With QuickDraw, "The GrafPort Record"), with
   windows of the window system as on the classic screen: a program compares its base address with qd.screenBits.baseAddr and
   draws through it, and what it writes into the screen's memory shows over its windows. */
static inline void cfm_host_port_bits_on_screen(const struct cfm_host *host)
{
	if (host->find_routine == NULL)
		return;
	void (*set)(int) = (void (*)(int))host->find_routine(host->ctx, "_QDSetPortBitsAreScreen");

	if (set != NULL)
		set(1);
}

/* A classic application is written for Color QuickDraw, which sets the unused byte of the 32-bit pixels of the images it creates to 0
   (Inside Macintosh Volume VI, 17-5); the images that QuickDraw makes of the pictures it draws get that byte for such an
   application, not the 0xFF a Mac OS X program sees. Called by the launch of every classic application. */
static inline void cfm_host_classic_pixels(const struct cfm_host *host)
{
	if (host->find_routine == NULL)
		return;
	void (*set)(int) = (void (*)(int))host->find_routine(host->ctx, "_QDSetUnusedPixelByteZero");

	if (set != NULL)
		set(1);
}

#endif
