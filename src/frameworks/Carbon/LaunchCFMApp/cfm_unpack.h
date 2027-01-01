/* SPDX-License-Identifier: GPL-3.0-only */
/* A program started from a MacBinary file sees its own file as the Finder's unpacked one: a data fork, a resource fork, and the
   type, creator and Finder flags of the header (MacBinary II Standard). */
#ifndef CFM_UNPACK_H
#define CFM_UNPACK_H

#include <stddef.h>

#include "cfm_file.h"
#include "cfm_host.h"

/* For the MacBinary file at path, which file holds: unpacks it into the user's cache (or finds the copy of an earlier start) and tells the
   File Manager to take the content of the file at path from there; its name and folder stay. file->unpacked is set. Where there is no File
   Manager to tell, nothing is done. 0 and a sentence in err if the header is not sound or the copy cannot be written. */
int cfm_unpack(const char *path, struct cfm_file *file, const struct cfm_host *host, char *err, size_t cap);

#endif
