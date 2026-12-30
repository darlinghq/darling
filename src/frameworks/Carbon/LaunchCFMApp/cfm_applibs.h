/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The import libraries that are files of a program's own (Mac OS Runtime Architectures, chapter 1, "Searching for Import
   Libraries"): for a library that the process does not already provide, the fragments that the 'cfrg' 0 resources name in the
   program's file and then in the files of type 'shlb' of its folder. Of those that are compatible with the importer
   ("Checking for Compatible Import Libraries") the newest is taken. A fragment is prepared once and is a connection of the
   process's table (cfm_fragments.h), where GetSharedLibrary finds it.
   Not searched: the folder that 'cfrg' 0 names as the program's library folder, and an Extensions folder (there is none).
   Not loaded: a fragment stored in a resource, and libraries that import each other. */
#ifndef CFM_APPLIBS_H
#define CFM_APPLIBS_H

#include "cfm_fragments.h"

/* Makes host look for the program's import libraries, for the program at path (absolute or relative to the current
   directory). f is the process's table. Both must stay. */
void cfm_applibs_init(struct cfm_host *host, struct cfm_fragments *f, const char *path);

#endif
