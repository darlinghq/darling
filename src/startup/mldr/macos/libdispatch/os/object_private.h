/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room wrapper around upstream os/object_private.h for USE_OBJC=0 builds.
 * Upstream forces OS_OBJECT_HAVE_OBJC2=1 when DARLING is defined; hide DARLING
 * only while reading os/object_private.h so pure C vtables are selected. */
#ifndef LS_LD_OS_OBJECT_PRIVATE_H
#define LS_LD_OS_OBJECT_PRIVATE_H

#ifdef DARLING
#define LS_LD_RESTORE_DARLING 1
#undef DARLING
#endif
#include_next <os/object_private.h>
#ifdef LS_LD_RESTORE_DARLING
#define DARLING 1
#undef LS_LD_RESTORE_DARLING
#endif

#endif
