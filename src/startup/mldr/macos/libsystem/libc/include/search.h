/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal POSIX search.h for the private libSystem, written clean-room from POSIX. */
#ifndef LS_SEARCH_H
#define LS_SEARCH_H

#include <stddef.h>
#include <sys/cdefs.h>

typedef enum { preorder, postorder, endorder, leaf } VISIT;

__BEGIN_DECLS
void insque(void *, void *);
void remque(void *);
void *tsearch(const void *, void **, int (*)(const void *, const void *));
void *tfind(const void *, void *const *, int (*)(const void *, const void *));
void *tdelete(const void *, void **, int (*)(const void *, const void *));
void twalk(const void *, void (*)(const void *, VISIT, int));
__END_DECLS

#endif
