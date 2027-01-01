/* SPDX-License-Identifier: GPL-3.0-only */
/* The private hook through which the PowerPC slice of CarbonCore answers the Code Fragment Manager calls it
   declares (GetSharedLibrary, FindSymbol). CarbonCore has no PEF loader and sits below Carbon, so a program that has
   one, LaunchCFMApp, registers it here at startup; with none registered the calls fail with the errors the
   reference gives for a library or a connection that does not exist (Inside Macintosh: PowerPC System Software,
   chapter 3, "Code Fragment Manager Reference").

   Plain C types only, so that the dispatch (CFMLoaderHook.c) is tested on the build machine
   (tests/ppc-cfm/check_hook.c). Names are NUL-terminated C strings: the Pascal strings of the calls are converted,
   and checked, before the loader sees them. */
#ifndef CARBONCORE_CFM_LOADER_HOOK_H
#define CARBONCORE_CFM_LOADER_HOOK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Each function returns an OSErr. The pointers it is given are never NULL; on a nonzero result it must leave
   *connection, *address and *symbol_class alone. */
struct cfm_fragment_loader {
	void *ctx;
	/* the connection to the library called name (at most 63 bytes), as GetSharedLibrary's archType and options say */
	int16_t (*get_shared_library)(void *ctx, const char *name, uint32_t arch, uint32_t options, void **connection);
	/* the address and class of the symbol called name (at most 255 bytes) of a connection this loader returned */
	int16_t (*find_symbol)(void *ctx, void *connection, const char *name, void **address, uint8_t *symbol_class);
	/* a connection to the fragment whose PEF container is the length bytes at memory (GetMemFragment, and GetDiskFragment after it has read
	   the file): name is the fragment's name or "" for none, options as for get_shared_library. *main_address is the address of the
	   fragment's main transition vector, or 0 when it has none. NULL in a loader that cannot prepare a container. */
	int16_t (*get_mem_fragment)(void *ctx, const void *memory, uint32_t length, const char *name, uint32_t options, void **connection,
		void **main_address);
	/* one use of the connection ends; the last use runs the fragment's termination routine and removes the connection. NULL as above */
	int16_t (*close_connection)(void *ctx, void *connection);
	/* the number of exports of a connection to a fragment prepared from a container, and the one at index (0 to count - 1): name gets a
	   C string of at most 255 bytes. NULL in a loader that cannot list them */
	int16_t (*count_symbols)(void *ctx, void *connection, uint32_t *count);
	int16_t (*get_ind_symbol)(void *ctx, void *connection, uint32_t index, char name[256], void **address, uint8_t *symbol_class);
	/* get_mem_fragment for GetDiskFragment: the container was read from offset of the data fork of the file of file_spec (an FSSpec),
	   which the fragment's initialization routine is told. NULL in a loader that does not tell it */
	int16_t (*get_disk_fragment)(void *ctx, const void *memory, uint32_t length, const void *file_spec, uint32_t offset,
		const char *name, uint32_t options, void **connection, void **main_address);
};

/* Registers loader, which must stay valid until it is replaced; NULL removes it. Not thread safe against calls in
   flight: a program registers once, before it runs anything that uses the calls. */
__attribute__((visibility("default")))
void __cfm_register_fragment_loader(const struct cfm_fragment_loader *loader);

/* The OSErr values the dispatch returns itself (CodeFragments.cpp asserts that they are MacErrors.h's) */
enum {
	CFM_HOOK_PARAM_ERR = -50,           /* paramErr: no name, or a library name that is not a Str63 of C-string bytes */
	CFM_HOOK_CONNECTION_ID_ERR = -2801, /* cfragConnectionIDErr: no loader, so no connection can be valid */
	CFM_HOOK_NO_SYMBOL_ERR = -2802,     /* cfragNoSymbolErr: a symbol name with a NUL in it, which no symbol has */
	CFM_HOOK_NO_LIBRARY_ERR = -2804,    /* cfragNoLibraryErr: no loader, so no library can be found */
};

/* The calls of CodeFragments.cpp, with the arguments of GetSharedLibrary and FindSymbol as plain types: Pascal
   strings as bytes, ConnectionIDs and addresses as pointers. Every pointer but err_message and symbol_class's
   target may not be NULL; outputs are cleared first, err_message holds the library's name after a failure. */
__attribute__((visibility("hidden")))
int16_t __cfm_get_shared_library(const uint8_t *lib_name, uint32_t arch, uint32_t options, void **connection,
	uint8_t *err_message);
__attribute__((visibility("hidden")))
int16_t __cfm_find_symbol(void *connection, const uint8_t *sym_name, void **address, uint8_t *symbol_class);

/* GetMemFragment and CloseConnection through the loader: the same conventions. frag_name is a Pascal string or NULL. */
__attribute__((visibility("hidden")))
int16_t __cfm_get_mem_fragment(const void *memory, uint32_t length, const uint8_t *frag_name, uint32_t options, void **connection,
	void **main_address, uint8_t *err_message);
/* GetDiskFragment through the loader, after the container has been read */
__attribute__((visibility("hidden")))
int16_t __cfm_get_disk_fragment(const void *memory, uint32_t length, const void *file_spec, uint32_t offset, const uint8_t *frag_name,
	uint32_t options, void **connection, void **main_address, uint8_t *err_message);
__attribute__((visibility("hidden")))
int16_t __cfm_close_connection(void *connection);

/* CountSymbols and GetIndSymbol through the loader: sym_name is a Pascal string of 256 bytes. Outputs are written on success only. */
__attribute__((visibility("hidden")))
int16_t __cfm_count_symbols(void *connection, int32_t *count);
__attribute__((visibility("hidden")))
int16_t __cfm_get_ind_symbol(void *connection, int32_t index, uint8_t *sym_name, void **address, uint8_t *symbol_class);

#ifdef __cplusplus
}
#endif

#endif
