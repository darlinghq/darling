/* SPDX-License-Identifier: APSL-2.0 */
/* Portions Copyright (c) Darling contributors. Licensed under the Apple Public Source License Version 2.0 (https://www.opensource.apple.com/apsl/). */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CRASHREPORTER_ANNOTATIONS_SECTION "__crash_info"
#define CRASHREPORTER_ANNOTATIONS_VERSION 5
struct crashreporter_annotations_t {
	uint64_t version, message, signature_string, backtrace, message2, thread, dialog_mode, abort_cause;
};
extern struct crashreporter_annotations_t gCRAnnotations;
static inline void CRSetCrashLogMessage(const char *text) { (void)text; }
static inline void CRSetCrashLogMessage2(const char *text) { (void)text; }
static inline const char *CRGetCrashLogMessage(void) { return 0; }
#ifdef __cplusplus
}
#endif
