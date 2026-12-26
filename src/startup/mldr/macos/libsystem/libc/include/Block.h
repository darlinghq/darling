/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Blocks runtime Block.h for the private libSystem, written clean-room from the public Clang Blocks ABI. */
#ifndef LS_BLOCK_H
#define LS_BLOCK_H

#include <stddef.h>
#include <sys/cdefs.h>

__BEGIN_DECLS
void *_Block_copy(const void *aBlock);
void _Block_release(const void *aBlock);
void _Block_object_assign(void *, const void *, const int);
void _Block_object_dispose(const void *, const int);
__END_DECLS

#define Block_copy(...) ((__typeof__(__VA_ARGS__))_Block_copy((const void *)(__VA_ARGS__)))
#define Block_release(...) _Block_release((const void *)(__VA_ARGS__))

#endif
