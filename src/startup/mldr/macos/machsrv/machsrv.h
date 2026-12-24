// SPDX-License-Identifier: GPL-3.0-only
// machsrv: the guest's bootstrap server. It owns the bootstrap port the guest sees, answers lookups from a private name
// table, and is the guest's parent (it waits for it). Host tool, arm64 macOS.
#ifndef MACHSRV_H
#define MACHSRV_H
#include <mach/mach.h>
#include <stdio.h>
#include <sys/types.h>

enum { MACHSRV_NAMES = 64 /* ours, not an observed limit */, MACHSRV_ALLOW = 64, MACHSRV_NAME_LEN = 128, MACHSRV_BAD_NAME = 1102 /* BOOTSTRAP_UNKNOWN_SERVICE */ };
// Error codes of register and check_in replies: the public bootstrap.h values, but ours and unverified against a real launchd.
enum { MACHSRV_NAME_IN_USE = 1101, MACHSRV_ACTIVE = 1103, MACHSRV_NO_ROOM = 1105 };
enum machsrv_kind { MS_SEND, MS_CHECKIN, MS_CHECKED_IN }; // a send right only / a receive right still to hand out / handed out
enum { MACHSRV_RCV_MAX = 8192 }; // lookups with a name up to the 4096 cap fit; a larger message is dropped by the kernel
enum { MACHSRV_MAX_CHILDREN = 16 };

struct machsrv;
// Called for a message that arrived on a port of the set other than the service port (tests serve an echo port this way).
// It owns the message's reply right: it must use or deallocate it.
typedef void (*machsrv_queue_fn)(struct machsrv *, mach_msg_header_t *);

struct machsrv {
	mach_port_t service, set;
	struct { char name[MACHSRV_NAME_LEN]; mach_port_t port; enum machsrv_kind kind; int owned; /* 1: the table holds the right and drops it */ } table[MACHSRV_NAMES];
	int ntable;
	char allow[MACHSRV_ALLOW][MACHSRV_NAME_LEN]; // names looked up in the real launchd on behalf of the guest
	int nallow;
	machsrv_queue_fn on_queue;
	FILE *log; // one line per request when set
};

int machsrv_init(struct machsrv *);
// Registers name -> a send right the server holds; the right is copied into each ok reply.
int machsrv_add(struct machsrv *, const char *name, mach_port_t send_right);
// Declares a service a guest may check_in: the table creates the receive right and holds a send right to it for lookups.
// Returns the port's name (so tests can inspect it), or MACH_PORT_NULL when the name is too long, taken or the table is full.
mach_port_t machsrv_declare(struct machsrv *, const char *name);
// Puts a receive right into the port set, so on_queue sees its messages.
int machsrv_watch(struct machsrv *, mach_port_t receive_right);
// Reads the allowlist, one name per line ('#' starts a comment). Names not listed are never forwarded. -1 on a read error or an overlong name.
int machsrv_allow_load(struct machsrv *, const char *path);
// A send right from the real launchd for an allowed name, or MACH_PORT_NULL (not allowed, or unknown there). The caller deallocates it.
mach_port_t machsrv_proxy(struct machsrv *, const char *name);
// Spawns argv with the service port as its bootstrap port (it never sees the real one).
int machsrv_spawn(struct machsrv *, char *const argv[], pid_t *pid);
// Receives and answers at most one message, waiting up to ms. Returns the receive's result (MACH_RCV_TIMED_OUT when none came).
kern_return_t machsrv_step(struct machsrv *, unsigned ms);
// Serves until pid exits; *status is its wait status. Returns 0, or -1 on a wait error.
int machsrv_serve(struct machsrv *, pid_t pid, int *status);
// Serves until all count children in pids[] exit; fills statuses[0..count-1].
// If on_reap is non-NULL, it is called with child index while SIGTERM/SIGINT are blocked, before reaping pids[i].
// Returns 0, or -1 on invalid args or wait error.
int machsrv_serve_many(struct machsrv *, const pid_t *pids, int count, int *statuses, void (*on_reap)(int));
#endif
