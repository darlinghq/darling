/* SPDX-License-Identifier: GPL-3.0-only */
/* The resource file of the application (GUESS R1): Mac OS X made the application's own file the current resource file before
   it ran, and a classic or Carbon application calls GetResource, Get1Resource and CurResFile on that assumption. Darling's
   Resource Manager does that only for the 'name.rsrc' file of a bundle, so the launcher opens the fork itself, through the
   host (cfm_host.h, open_resource_file). */
#ifndef CFM_RESFORK_H
#define CFM_RESFORK_H

#include <stddef.h>
#include <stdint.h>

#include "cfm_file.h"
#include "cfm_host.h"

/* Makes the application's resource fork the current resource file. Where the fork is depends on the file (NULL means a bare
   file whose data fork was not loaded):
   - a bare file's resource fork is the extended attribute com.apple.ResourceFork of the file at path, which the Resource Manager
     reads itself, or else a regular sidecar file at <path>.rsrc (GUESS R2, tools/macfork sidecar mode) opened as a resource file
     kept in a data fork; a file with neither has no fork;
   - a MacBinary file with no fork has none (its own attributes and any sidecar are not the application's);
   - a MacBinary file with one carries the fork inside it (file->fork): it is written to a temporary file in $TMPDIR (else /tmp), which is
     opened as a resource file kept in a data fork; the file stays, as the path of the open resource file, until the process exits.
   A fork that is read from a sidecar or from a MacBinary file is opened from a copy; the open resource file is then made to stand for
   the application's own file (the host's routine __ResourceFileStandsFor), so that the File Manager describes it, to a program that asks
   PBGetFCBInfo about CurApRefNum, as the application file's resource fork, with that file's name and folder.
   CFM_RESFORK_NONE if there is no fork or the host has no Resource Manager; for a fork carried in the file or in <path>.rsrc that
   is not a resource file, or any other trouble, CFM_RESFORK_FAILED with a sentence in err (at most cap bytes, with no file name). */
enum cfm_resfork_status cfm_resfork_open(const char *path, const struct cfm_file *file, const struct cfm_host *host,
	char *err, size_t cap);

/* The bytes of the application's resource fork as cfm_resfork_open finds them (the same file, MacBinary fork, extended attribute or .rsrc
   sidecar, AppleDouble or not), in memory that the caller frees; NULL if there is none. The classic layer shows them to a program that reads
   its own resource file through the check-load vector (classic_rfork.h). */
uint8_t *cfm_resfork_read(const char *path, const struct cfm_file *file, size_t *length);

/* Removes the temporary files of the forks that cfm_resfork_open opened from memory (they stay while the fork is open, and go at exit); for the tests */
void cfm_resfork_remove_temporaries(void);

/* The fixed place of Darling's System resources (the install directory of src/frameworks/Carbon/Classic/resources) */
#define CFM_SYSTEM_RESOURCES_PATH "/System/Library/Frameworks/Carbon.framework/Versions/A/Resources/ClassicSystem.rsrc"

/* Puts the System resources (ClassicSystem.rsrc: Darling's own PAT#, CURS, ICON, KCHR, itl and DLOG resources, the ones a
   classic program expects from the System file) into the resource chain, opened read-only as a data fork resource file at
   path, which is CFM_SYSTEM_RESOURCES_PATH unless a test says otherwise. It has to be called before cfm_resfork_open: a newly
   opened file goes on top of the chain, so the application's own file, opened after it, is above it and wins, and it is
   the application's that is the current resource file (this one never is: Get1Resource and CurResFile do not see it).
   CFM_RESFORK_NONE if the host has no Resource Manager (err untouched) or the file is not there or not a resource file (err says
   so, and the caller warns); CFM_RESFORK_FAILED with a sentence in err if the Resource Manager refuses it. */
enum cfm_resfork_status cfm_system_resources_open(const char *path, const struct cfm_host *host, char *err, size_t cap);

#endif
