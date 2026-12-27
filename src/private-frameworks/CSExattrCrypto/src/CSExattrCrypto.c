/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <CSExattrCrypto/CSExattrCrypto.h>
#include <stddef.h>

#ifndef CSEXATTRCRYPTO_EXPORT
#define CSEXATTRCRYPTO_EXPORT __attribute__((visibility("default")))
#define CSEXATTRCRYPTO_EXPORT_LOCAL
#endif

/* All 4 signatures/semantics UNKNOWN; conservative GUESS link/symbol stubs (zero -1) */
CSEXATTRCRYPTO_EXPORT void *_MDItemCopyXattrsForURL(void) { return NULL; }
CSEXATTRCRYPTO_EXPORT void *_MDItemDecrypt(void) { return NULL; }
CSEXATTRCRYPTO_EXPORT void *_MDItemFetchPrivateAttributesForURL(void) { return NULL; }
CSEXATTRCRYPTO_EXPORT int _MDItemSetPrivateAttributesForURL(void) { return 0; }

#ifdef CSEXATTRCRYPTO_EXPORT_LOCAL
#undef CSEXATTRCRYPTO_EXPORT
#undef CSEXATTRCRYPTO_EXPORT_LOCAL
#endif
