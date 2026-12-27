/* SPDX-License-Identifier: GPL-3.0-only */
/* The private libSystem's Block.h plus BLOCK_EXPORT, which Block_private.h uses to declare the runtime's data symbols. */
#ifndef LS_OBJC_BLOCK_H
#define LS_OBJC_BLOCK_H
#include_next <Block.h>
#ifndef BLOCK_EXPORT
#ifdef __cplusplus
#define BLOCK_EXPORT extern "C"
#else
#define BLOCK_EXPORT extern
#endif
#endif
#endif
