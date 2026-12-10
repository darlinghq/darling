/* SPDX-License-Identifier: GPL-3.0-only */
/* The calls into Darling's Resource Manager (CarbonCore, Resources.cpp and FileManager.cpp) that make a file the current
   resource file, for a process in which the Resource Manager is a library like the application's other imports and a
   routine is called as any function of the process is. Plain C: the tests give it routines of their own. */
#ifndef CFM_RESOURCE_H
#define CFM_RESOURCE_H

#include <stddef.h>

#include "cfm_host.h"

/* Any function of the process: to be cast to its real type before a call */
typedef void (*cfm_rm_fn)(void);

/* A routine of the process by its C name, or NULL if there is none */
typedef cfm_rm_fn (*cfm_rm_find)(void *ctx, const char *name);

/* open_resource_file (cfm_host.h) by FSPathMakeRef and FSOpenResFile (the resource fork, which also makes the file current), or
   FSGetDataForkName, FSOpenResourceFile and UseResFile (the data fork). An error of the Resource Manager is a
   CFM_RESFORK_FAILED with its number in the sentence, except eofErr, which the Resource Manager gives for a fork that is not
   there and which is CFM_RESFORK_NONE; a routine that find does not have is a CFM_RESFORK_FAILED that names it. */
enum cfm_resfork_status cfm_rm_open(cfm_rm_find find, void *ctx, const char *path, int data_fork, char *err, size_t cap);

/* open_system_resources (cfm_host.h): the data fork of path as a resource file, by FSPathMakeRef, FSGetDataForkName and
   FSOpenResourceFile, and no UseResFile: the file joins the top of the resource chain and the current resource file stays
   what it was. The errors are those of cfm_rm_open, and fnfErr (no such file) is CFM_RESFORK_NONE like eofErr. */
enum cfm_resfork_status cfm_rm_open_system(cfm_rm_find find, void *ctx, const char *path, char *err, size_t cap);

#endif
