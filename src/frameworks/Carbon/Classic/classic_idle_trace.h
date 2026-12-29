/* SPDX-License-Identifier: GPL-3.0-only */
/* Counts how a classic program polls, printed to stderr every 5 s when DARLING_CLASSIC_IDLE_TRACE is set (ENVIRONMENT.md) */
#ifndef CLASSIC_IDLE_TRACE_H
#define CLASSIC_IDLE_TRACE_H

#include <stdint.h>

/* program_is_waiting (classic_windows.c): each reason that holds for answering no, how often it waited, and the polls with no reason that
   were still too few in a row (classic screen) or too soon after the last activity (windows of the window system). OWN_WORK and AFTER_WAIT
   are the polls that would have waited but for the program's own time since the last poll, or since the last wait */
enum classic_idle_count { CLASSIC_IDLE_DIRECT_WRITE, CLASSIC_IDLE_SCREEN_CHECK, CLASSIC_IDLE_PORT_FLUSH, CLASSIC_IDLE_BETWEEN_POLLS,
	CLASSIC_IDLE_EVENT, CLASSIC_IDLE_WAITED, CLASSIC_IDLE_STREAK, CLASSIC_IDLE_OWN_WORK, CLASSIC_IDLE_AFTER_WAIT, CLASSIC_IDLE_COUNTS };

/* Callers test this and call the rest only when it is set */
extern int classic_idle_traced;

void classic_idle_trace_init(void);
/* Prints what was counted since the last report */
void classic_idle_trace_end(void);
/* Around each trap of the application's thread; name may be NULL */
void classic_idle_trace_enter(const char *name);
void classic_idle_trace_exit(void);
/* WaitNextEvent is counted here, with its sleep time, and not by name. This and _count ignore other threads than init's */
void classic_idle_trace_wne(int32_t sleep);
void classic_idle_trace_count(enum classic_idle_count which);
/* The CPU time the program used itself between two polls of GetNextEvent */
void classic_idle_trace_own(uint64_t ns);

#endif
