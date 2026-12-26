// SPDX-License-Identifier: GPL-3.0-only
// What libsystem_thread.c shares with the thread-local storage code: each thread's block table and destructor list.
#ifndef LIBSYSTEM_THREAD_H
#define LIBSYSTEM_THREAD_H
struct tlv_dtor { void (*fn)(void *); void *arg; struct tlv_dtor *next; };
struct tlv_state { unsigned char **blocks; unsigned n; struct tlv_dtor *dtors; };

__attribute__((visibility("hidden"))) struct tlv_state *libsystem_tlv_state(void); // the calling thread's
__attribute__((visibility("hidden"))) void libsystem_tlv_thread_exit(void);        // libsystem_tlv.c: destructors, then the blocks
#endif
