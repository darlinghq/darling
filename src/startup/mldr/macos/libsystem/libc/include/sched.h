/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal POSIX sched.h for the private libSystem, written from POSIX. */
#ifndef LS_SCHED_H
#define LS_SCHED_H
struct sched_param {
	int sched_priority;
	char __opaque[4];
};
#ifdef __cplusplus
extern "C" {
#endif
int sched_yield(void);
#ifdef __cplusplus
}
#endif
#endif
