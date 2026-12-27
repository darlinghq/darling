/* SPDX-License-Identifier: GPL-3.0-only */
/* The crash-log message pair objc4 calls (objc-errors.mm sets the message of a fatal error). There is no crash reporter in our guests,
 * so the message is kept in a variable of the including file, where a debugger can still find it. */
#ifndef LS_CRASHREPORTERCLIENT_H
#define LS_CRASHREPORTERCLIENT_H
static const char *ls_crashreporter_message __attribute__((used));
static inline const char *CRSetCrashLogMessage(const char *msg) { ls_crashreporter_message = msg; return msg; }
static inline const char *CRGetCrashLogMessage(void) { return ls_crashreporter_message; }
#endif
