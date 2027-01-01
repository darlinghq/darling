// SPDX-License-Identifier: GPL-3.0-only
// The provider's log. Every line of the provider and of every kind goes through dh_log or one of its two limited forms, never through fprintf(stderr)
// (tests/log.sh greps for it), because stderr may be a pipe that nobody reads or that a guest has filled itself: a write to it then waits for ever.
// Writing waits on a thread of its own; the callers never do.
//
// The promise of all three functions, dh_log, dh_log_guest and dh_log_policy:
//   - They may be called from ANY thread (engine threads, blocks of VideoToolbox, a worker of CoreAudio) and while the caller holds any lock of its
//     own. They never wait for the writer or for the reader of stderr, take only a short lock of their own, call nothing back and never run on
//     or sync to the main queue or any other queue.
//   - They must NOT be called from a real-time audio callback (they format, and they take a lock), from a signal handler, or in a forked child
//     before exec.
//   - The line is formatted into a buffer of 512 bytes (longer text is cut and ends in "[cut]"). Every control character in it, a newline in the middle
//     too, becomes '?', so that guest text in a %s cannot forge a line; only the newline at the end of the format is kept. At most 256 lines wait for
//     the writer; more are dropped and counted, and the writer prints "N log lines lost" at the place where they were lost.
//   - No allocation after the first call (the queue is a static array); the first call starts the writer thread. The writer sleeps while there is
//     nothing to write and nothing counted.
//   - A program that is not the provider but includes dh_pbell.h (or anything else that calls dh_log) links provider/dh_log.c; dh_provider.c already
//     includes it, so a program that links the provider's object must not link it again. Tests of a kind: build with the provider object.
#ifndef DH_LOG_H
#define DH_LOG_H
#include <stddef.h>

#define DH_LOG_LINE 512 // bytes of a line, the newline included
#define DH_LOG_QUEUE 256 // lines waiting for the writer

// A line of ours that no guest can cause at will (start, end, a fault of a kind, stats).
__attribute__((format(printf, 1, 2))) void dh_log(const char *fmt, ...);
// A line that a guest can cause at will (a reconnect loop, refused or bad rights, a message to the service port): a token bucket of DH_LOG_BURST lines
// refilled DH_LOG_PER_SEC a second. What it drops is counted, and the writer prints "N messages of guests not logged" within about a second, also
// when the flood has stopped.
__attribute__((format(printf, 1, 2))) void dh_log_guest(const char *fmt, ...);
// The same for a policy disconnect, with a bucket of its own (DH_LOG_POLICY_BURST), so that one guest's flood does not hide another's disconnect.
__attribute__((format(printf, 1, 2))) void dh_log_policy(const char *fmt, ...);
// Waits until the queue is written, at most ms. 1 if it is, 0 if the time ran out. For the end of the process, before _exit.
int dh_log_flush(unsigned ms);
// Tests only (--test-log-burst): the burst of both buckets.
void dh_log_set_burst(double lines);
#endif
