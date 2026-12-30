/* SPDX-License-Identifier: GPL-3.0-only */
/* The documents a classic program is opened with, as the Finder lists them for a program that is opened with files (Inside Macintosh:
   Files, "Introduction to File Management", the Finder information of GetAppParms). The launcher takes them from its command line: the
   paths after the program's own. Resolved once, before the program starts, so that a file that is not there fails the launch, and shared by
   the 68k Segment Loader (classic_segload_set_files) and the PowerPC bridge routines CountAppFiles, GetAppFiles and ClrAppFiles. */
#ifndef CFM_APP_FILES_H
#define CFM_APP_FILES_H

#include <stddef.h>
#include <stdint.h>

#include "cfm_host.h"

/* The most documents a program is given: the 68k loader maps room for that many */
#define CFM_APP_FILES_MAX 64u

struct cfm_app_file {
	const char *path;  /* as given on the command line; the caller keeps it alive */
	int16_t vref;  /* a working directory reference number for the file's folder (the volume's number for its root folder) */
	uint32_t type;  /* the Finder file type, 0 if the file has none */
	uint8_t name[64];  /* the file's name as the File Manager has it, a Pascal string */
};

struct cfm_app_files {
	struct cfm_app_file file[CFM_APP_FILES_MAX];
	unsigned count;
	uint16_t message;  /* appOpen (0) or appPrint (1) */
};

/* Looks the files up through the File Manager of CarbonCore (FSPathMakeRef, FSGetCatalogInfo, found by name through host->find_routine) and
   makes them the documents of this launch. Nonzero on success; 0 with the reason in msg if there are more than CFM_APP_FILES_MAX, a file
   cannot be found, or the host has no File Manager. count 0 succeeds and leaves no documents. */
int cfm_app_files_resolve(const struct cfm_host *host, const char *const *paths, unsigned count, char *msg, size_t msglen);

/* The documents of this launch are to be printed, not opened: the message is appPrint */
void cfm_app_files_to_print(void);

/* The documents of this launch: count 0 if there are none */
const struct cfm_app_files *cfm_app_files_current(void);

/* The Finder information of the documents as the guest holds it, big-endian: the message (appOpen or appPrint), the count, then one AppFile record
   each (vRefNum, fType, versNum, fName: a Pascal string of at most 63 bytes, the record padded to an even length). Its size, and the
   function that writes it into a block of that size. A document that ClrAppFiles cleared has the file type 0. */
uint32_t cfm_app_files_block_size(void);
void cfm_app_files_fill(uint8_t *block);

#endif
