/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CSEXATTRCRYPTO_H
#define CSEXATTRCRYPTO_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CSEXATTRCRYPTO_EXPORT
#define CSEXATTRCRYPTO_EXPORT __attribute__((visibility("default")))
#define CSEXATTRCRYPTO_EXPORT_LOCAL
#endif

/* Pure-C functions (all 4 signatures/semantics UNKNOWN; conservative GUESS stubs) */
CSEXATTRCRYPTO_EXPORT void *_MDItemCopyXattrsForURL(void);
CSEXATTRCRYPTO_EXPORT void *_MDItemDecrypt(void);
CSEXATTRCRYPTO_EXPORT void *_MDItemFetchPrivateAttributesForURL(void);
CSEXATTRCRYPTO_EXPORT int _MDItemSetPrivateAttributesForURL(void);

#ifdef CSEXATTRCRYPTO_EXPORT_LOCAL
#undef CSEXATTRCRYPTO_EXPORT
#undef CSEXATTRCRYPTO_EXPORT_LOCAL
#endif

#ifdef __cplusplus
}
#endif

#endif /* CSEXATTRCRYPTO_H */
