/* SPDX-License-Identifier: GPL-3.0-only */
/* The input file of LaunchCFMApp: a PEF container, bare or as the data fork of a MacBinary file (GUESS L13), read into
   guest memory so that the fragment initialization block can say where it is. */
#ifndef CFM_FILE_H
#define CFM_FILE_H

#include <stddef.h>
#include <stdint.h>

#include "cfm_host.h"

struct cfm_file {
	const uint8_t *data;  /* the complete data fork, past a MacBinary header if there is one */
	size_t length;
	uint32_t address;     /* the guest address of data */
	const uint8_t *fork;  /* the resource fork of a MacBinary file, in the same region; NULL if the file has none */
	size_t fork_length;
	int wrapped;          /* the file is a MacBinary file: its resource fork is in it (fork), whether or not it has one */
	int unpacked;         /* the File Manager presents the forks of the MacBinary file at path (cfm_unpack.h) */
	int regular;          /* path is an existing regular file, empty or read, and not a truncated MacBinary file */
};

/* Reads the file at path into a region of host (rounded up to whole pages; it is never unmapped). 0 and a sentence in
   err (at most cap bytes, with no file name) if it cannot be opened or read, is not a regular file, is empty, is too large
   for the guest, cannot be mapped, or is neither a PEF container nor a MacBinary file, or is a MacBinary file that ends inside its
   resource fork. A bare container has no fork here: its own is the host's to find (cfm_resfork.h). */
int cfm_file_load(const char *path, const struct cfm_host *host, struct cfm_file *out, char *err, size_t cap);

/* Also retain an unwrapped, non-PEF data fork while the launcher checks
   its application resource for an embedded PEF. The fork is not executable
   until a valid fragment has been selected and prepared. */
int cfm_file_load_application(const char *path, const struct cfm_host *host, struct cfm_file *out, char *err, size_t cap);

#endif
