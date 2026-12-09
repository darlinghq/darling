/* SPDX-License-Identifier: GPL-3.0-only */
/* The resource file of the application (GUESS R1): Mac OS X made the application's own file the current resource file before
   it ran, and a classic or Carbon application calls GetResource, Get1Resource and CurResFile on that assumption. Darling's
   Resource Manager does that only for the 'name.rsrc' file of a bundle, so the launcher opens the fork itself, through the
   host (cfm_host.h, open_resource_file). */
#ifndef CFM_RESFORK_H
#define CFM_RESFORK_H

#include <stddef.h>

#include "cfm_file.h"
#include "cfm_host.h"

/* Makes the application's resource fork the current resource file. Where the fork is depends on the file (NULL means a bare
   file whose data fork was not loaded):
   - a bare file's resource fork is the extended attribute com.apple.ResourceFork of the file at path, which the Resource Manager
     reads itself, or else a regular sidecar file at <path>.rsrc (GUESS R2, tools/macfork sidecar mode) opened as a resource file
     kept in a data fork; a file with neither has no fork;
   - a MacBinary file with no fork has none (its own attributes and any sidecar are not the application's);
   - a MacBinary file with one carries the fork inside it (file->fork): it is written to a temporary file in $TMPDIR (else /tmp), which is
     opened as a resource file kept in a data fork and deleted again at once (the Resource Manager has read it by then).
   CFM_RESFORK_NONE if there is no fork or the host has no Resource Manager; for a fork carried in the file or in <path>.rsrc that
   is not a resource file, or any other trouble, CFM_RESFORK_FAILED with a sentence in err (at most cap bytes, with no file name). */
enum cfm_resfork_status cfm_resfork_open(const char *path, const struct cfm_file *file, const struct cfm_host *host,
	char *err, size_t cap);

#endif
