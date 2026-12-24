/* SPDX-License-Identifier: GPL-3.0-only */
/* Undefines DARLING around upstream os/object_private.h so USE_OBJC=0 does not force OS_OBJECT_HAVE_OBJC2=1. */
#ifndef LS_LD_OS_OBJECT_PRIVATE_H
#define LS_LD_OS_OBJECT_PRIVATE_H

#ifdef DARLING
#undef DARLING
#define _LS_LD_RESTORE_DARLING 1
#endif

#include_next <os/object_private.h>

#ifdef _LS_LD_RESTORE_DARLING
#define DARLING 1
#undef _LS_LD_RESTORE_DARLING
#endif

#endif
