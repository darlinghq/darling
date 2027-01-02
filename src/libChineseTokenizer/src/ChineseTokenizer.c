/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <stddef.h>

#ifndef CHINESETOKENIZER_EXPORT
#define CHINESETOKENIZER_EXPORT __attribute__((visibility("default")))
#define CHINESETOKENIZER_EXPORT_LOCAL
#endif

/* Rung 3 symbol names; real signatures/semantics UNKNOWN; conservative GUESS link/symbol stubs (zero -1) */
CHINESETOKENIZER_EXPORT int ChineseTokenizerAdvanceToNextToken(void) { return 0; }
CHINESETOKENIZER_EXPORT void *ChineseTokenizerCreate(void) { return NULL; }
CHINESETOKENIZER_EXPORT void ChineseTokenizerGetCurrentTokenRange(void) {}
CHINESETOKENIZER_EXPORT int ChineseTokenizerGoToTokenAtIndex(void) { return 0; }
CHINESETOKENIZER_EXPORT void ChineseTokenizerRelease(void) {}
CHINESETOKENIZER_EXPORT void ChineseTokenizerSetCustomWordCheckBlock(void) {}
CHINESETOKENIZER_EXPORT void ChineseTokenizerSetDynamicLexicon(void) {}
CHINESETOKENIZER_EXPORT void ChineseTokenizerSetString(void) {}

#ifdef CHINESETOKENIZER_EXPORT_LOCAL
#undef CHINESETOKENIZER_EXPORT
#undef CHINESETOKENIZER_EXPORT_LOCAL
#endif
