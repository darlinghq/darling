/* SPDX-License-Identifier: GPL-3.0-only */
/* The fragments a running program can ask the Code Fragment Manager for by name: GetSharedLibrary and FindSymbol
   (Mac OS Runtime Architectures, chapter 3, "Calling the Code Fragment Manager"; Inside Macintosh: PowerPC System
   Software, chapter 3, "Code Fragment Manager Reference"), on the library table of cfm_libmap.h. A fragment here is
   a CFM library name that the resolver can find, which is one with a group of Mach-O images; its symbols are those of
   the images and the bridge routines of cfm_bridge.h.
   Nothing prepares a PEF file for a name: finding one would need the search of RT chapter 1, "Searching for Import
   Libraries", which is not implemented, so a name outside the library table is not found.

   Plain C on uint32 guest addresses, like the rest of the core. The calls take names as C strings that are not NULL.
   A call holds the table's lock while the host loads a library, so a host's load must not call back in. A fragment's initialization
   routine runs without the lock and may call back in, on its own thread. */
#ifndef CFM_FRAGMENTS_H
#define CFM_FRAGMENTS_H

#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

#include "cfm_launch.h"
#include "cfm_resolve.h"

/* The results, as OSErr values: the result codes of the reference (the same numbers as cfragConnectionIDErr and the
   others of CarbonCore's MacErrors.h). */
enum {
	CFM_FRAG_OK = 0,
	CFM_FRAG_PARAM = -50,           /* paramErr */
	CFM_FRAG_CONNECTION = -2801,    /* fragConnectionIDNotFound: not a connection of this table */
	CFM_FRAG_NO_SYMBOL = -2802,     /* fragSymbolNotFound */
	CFM_FRAG_NO_LIBRARY = -2804,    /* fragLibNotFound */
	CFM_FRAG_NO_MEMORY = -2809,     /* fragNoMem: bookkeeping memory */
	CFM_FRAG_LIB_CONN = -2817,      /* fragLibConnErr: found, but the host cannot load it */
	CFM_FRAG_FORMAT = -2806,        /* fragFragmentFormatErr: not a PEF container the host can prepare */
	CFM_FRAG_ARCHITECTURE = -2823,  /* cfragArchitectureErr: a container of an architecture the caller cannot use */
};

/* The loading options (the findFlags of the reference: kLoadLib, kFindLib, kLoadNewCopy) and the architectures */
enum {
	CFM_LOAD_REFERENCE = 1, CFM_LOAD_FIND = 2, CFM_LOAD_PRIVATE = 5,
	CFM_ARCH_POWERPC = 0x70777063,  /* 'pwpc' */
	CFM_ARCH_M68K = 0x6D36386B,     /* 'm68k' */
	CFM_ARCH_ANY = 0x3F3F3F3F,
};

/* The class FindSymbol reports: a transition vector (the reference says kCodeSymbol is never returned on PowerPC); a fragment's
   data export is PEF_SYMBOL_DATA, 1 */
enum { CFM_SYMBOL_TVECT = 2 };

struct cfm_symbol_cache {
	char *name;
	uint32_t address;
};

struct cfm_connection {
	char *library;
	/* a fragment prepared from a container (cfm_get_mem_fragment), else NULL: a library of the table */
	struct cfm_fragment *fragment;
	uint32_t term;      /* the fragment's termination routine (a transition vector), 0 for none */
	unsigned uses;      /* references to the fragment and not closed (kFindCFrag takes none) */
	int private_copy;   /* made by kPrivateCFragCopy: not found by name afterwards */
	int initializing;   /* its initialization routine is running, on init_thread of the table */
	/* the program itself (cfm_fragments_add_program): fragment is the caller's and stays, with its container, as long as the table */
	const uint8_t *program;
	uint32_t program_length;
	struct cfm_symbol_cache *symbols;
	size_t symbol_count, symbol_capacity;
	/* a fragment of a file of the program (cfm_fragments_add_library): its versions, and until its initialization routine has
	   run the container and, when the file has a specification, where the container is in the file */
	uint32_t current_version, old_def_version;
	int init_pending;
	uint32_t container_at, container_length, container_offset;
	uint8_t *file_spec;
};

/* All connections of the process. */
struct cfm_fragments {
	pthread_mutex_t lock;
	struct cfm_resolve resolve;
	struct pef_resolver resolver;
	struct cfm_connection **connections;
	size_t count, capacity;
	/* For a front end that keeps state per fragment (the classic layer registers its sections); set after cfm_fragments_init, both
	   may be NULL. loaded: a fragment was prepared and is in the table, its initialization routine has not run; the table's lock is
	   held, so it must not call back in. Zero fails the load with CFM_FRAG_NO_MEMORY and the fragment is dropped, with no init call
	   and no released. released: the fragment's last use ended, or its initialization routine failed after loaded succeeded; it runs
	   after the termination routine (which can still use what loaded set up) and before the fragment is freed, with the connection
	   already out of the table. Fragments still open at cfm_fragments_destroy get no released. */
	/* How many initialization and termination routines run, on any thread (they run unlocked, so they can overlap): busy is above 0
	   (cfm_fragments_busy), for a front end that cannot serve every call made meanwhile (cfm_fragments_own_init tells which it can). */
	atomic_int in_routine;
	/* The one thread that is inside initialization routines, and how many deep (a routine can load a fragment with one of its own);
	   under the lock. Until the depth is 0 again, every call of another thread waits on init_done. */
	pthread_t init_thread;
	unsigned init_depth;
	pthread_cond_t init_done;
	/* The sentence for why the last container was refused by preparing it (an import named, a section that does not fit), "" for none */
	char last_error[200];
	void *hook_ctx;
	int (*loaded)(void *hook_ctx, const struct cfm_fragment *fragment);
	void (*released)(void *hook_ctx, const struct cfm_fragment *fragment);
};

/* Nonzero while an initialization or termination routine of a fragment runs, on any thread */
int cfm_fragments_busy(const struct cfm_fragments *f);

/* Nonzero when the routines that run are all initialization routines of the calling thread: a call from inside one of them, which no other
   thread's call can overlap (GUESS G8). Zero on any other thread, with no routine running, and while a termination routine runs anywhere. */
int cfm_fragments_own_init(struct cfm_fragments *f);

/* Nonzero on success. host must stay valid until cfm_fragments_destroy. */
int cfm_fragments_init(struct cfm_fragments *f, const struct cfm_host *host);
void cfm_fragments_destroy(struct cfm_fragments *f);

/* The connection to the program that the process runs, prepared from the length bytes at container: kFindCFrag of
   GetDiskFragment and GetMemFragment with no name finds it for those bytes, and FindSymbol and the symbol calls work
   on it. fragment and container stay the caller's and must outlive the table; closing the connection takes no use and
   frees nothing. Nonzero on success. */
int cfm_fragments_add_program(struct cfm_fragments *f, const struct cfm_fragment *fragment, const uint8_t *container,
	uint32_t length);

/* An import library that was prepared from a file (cfm_applibs.h), with one use; its initialization routine has yet to run
   (cfm_fragments_run_inits). fragment becomes the table's. The caller holds the table's lock, or is its only thread. */
struct cfm_connection *cfm_fragments_add_library(struct cfm_fragments *f, const char *name, struct cfm_fragment *fragment);

/* The connection to the fragment of that name that is not a private copy, NULL if there is none; locking as above */
struct cfm_connection *cfm_fragments_library(struct cfm_fragments *f, const char *name);

/* Runs the initialization routines that the libraries added since the last call wait for, in the order they were added: a
   library that another one imports is added first (Mac OS Runtime Architectures, chapter 1, "The Initialization Function").
   With at_exit, their termination routines are arranged to run when the process ends. 0, or what the routine that failed
   returned; its library and those still waiting are taken out. */
int16_t cfm_fragments_run_inits(struct cfm_fragments *f, int at_exit);

/* GetSharedLibrary: the connection to the library called name, by the rules of the reference (RT p. 1-17, step 1: a
   connection to a library the process already has is used again, GUESS G1). options is CFM_LOAD_REFERENCE (use the
   connection, make it if there is none; one more use of a fragment's), CFM_LOAD_FIND (the existing connection only, no
   use taken; CFM_FRAG_NO_LIBRARY if there is none) or CFM_LOAD_PRIVATE (always a connection of its own, which a later
   request by name does not find); any other value is CFM_FRAG_PARAM. arch is CFM_ARCH_ANY, CFM_ARCH_POWERPC when the host
   runs PowerPC and CFM_ARCH_M68K when it runs 68k (GUESS G6); any other finds nothing. On success *connection is set,
   on any other result it is not. */
int16_t cfm_get_shared_library(struct cfm_fragments *f, const char *name, uint32_t arch, uint32_t options,
	struct cfm_connection **connection);

/* FindSymbol: the guest address of a new or earlier transition vector for the symbol called name of the connection,
   with its class. A symbol of the library behind the connection that the resolver finds (a Mach-O export, a bridge
   routine) is reported as CFM_SYMBOL_TVECT, whatever it is in Mach-O (GUESS G2). The four names of cfm_stdclib.h
   of StdCLib are CFM_FRAG_NO_SYMBOL (GUESS G3). A fragment's own export keeps its class: CFM_SYMBOL_TVECT, or
   PEF_SYMBOL_DATA for data (an export of any other class is not found). On any result but CFM_FRAG_OK the outputs are not written. */
int16_t cfm_find_symbol(struct cfm_fragments *f, const struct cfm_connection *connection, const char *name,
	uint32_t *address, uint8_t *symbol_class);

/* CountSymbols and GetIndSymbol of a fragment made by cfm_get_mem_fragment (a library of the table has no list: CFM_FRAG_PARAM).
   The index is 0 to count - 1 (RT p. 3-7, GUESS C97 of the classic layer); name gets the symbol's name as a C string, at least
   CFM_EXPORT_NAME_MAX bytes. A re-exported import is counted, and its index is CFM_FRAG_NO_SYMBOL, like an index past the count.
   On any result but CFM_FRAG_OK the outputs are not written. */
int16_t cfm_count_symbols(struct cfm_fragments *f, const struct cfm_connection *connection, uint32_t *count);
int16_t cfm_get_ind_symbol(struct cfm_fragments *f, const struct cfm_connection *connection, uint32_t index, char *name,
	uint32_t *address, uint8_t *symbol_class);

/* GetMemFragment: the PEF container in the length bytes at memory is copied into guest memory of the host's, prepared by cfm_prepare_library
   (imports resolved, sections relocated), its initialization routine is called with a fragment initialization block (cfm_initblock.h,
   GUESS L1) and a connection to it is made: name is the fragment's name, options as for cfm_get_shared_library (CFM_LOAD_FIND is an
   existing connection of that name only, and it takes no use; a CFM_LOAD_PRIVATE one is a fragment of its own that a later request by name does
   not find). *main_address is its main transition vector, 0 when it has none. Failures: CFM_FRAG_FORMAT for a
   container libpef refuses, CFM_FRAG_LIB_CONN for the other failures of preparing it, an initialization routine's error code as it is.
   The initialization routine may call this API: its fragment is in the table by then, so it finds its own connection by name (taking
   a use with CFM_LOAD_REFERENCE), finds its exports and loads other fragments. A routine that fails takes its fragment out again
   whatever uses it took. Every call of another thread waits until the routine has returned (GUESS G7 to G9). */
int16_t cfm_get_mem_fragment(struct cfm_fragments *f, const uint8_t *memory, uint32_t length, const char *name, uint32_t options,
	struct cfm_connection **connection, uint32_t *main_address);

/* GetDiskFragment after it has read the file: the same, but the initialization routine is told that the fragment is the length bytes
   from offset of the file of file_spec (kOnDiskFlat, with a copy of the FSSPEC_SIZE bytes of the specification). */
int16_t cfm_get_disk_fragment(struct cfm_fragments *f, const uint8_t *memory, uint32_t length, const uint8_t *file_spec,
	uint32_t offset, const char *name, uint32_t options, struct cfm_connection **connection, uint32_t *main_address);

/* CloseConnection: one use of the connection ends; the last one calls the fragment's termination routine and removes the connection and
   gives the memory of its sections back (Inside Macintosh: PowerPC System Software, CloseConnection). A connection to a library of the table is not changed. CFM_FRAG_CONNECTION for one that is
   not in the table, and for the one use of a fragment whose initialization routine is still running (the load's own). */
int16_t cfm_close_connection(struct cfm_fragments *f, struct cfm_connection *connection);

/* Releases every connection prepared from a container, oldest first, each with its termination routine and the released hook (RT 1-36: the
   closures of a process are released in the order they were prepared). For a front end whose process ends; the PowerPC one does not call it. */
void cfm_fragments_release_all(struct cfm_fragments *f);

#endif
