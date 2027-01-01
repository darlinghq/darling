// SPDX-License-Identifier: GPL-3.0-only
// dh_client_call: the request and reply helper for the per-kind client files. Internal; the functions are not exported.
// Each call allocates its own reply receive right and destroys it. Rule A12: never the thread's special reply port, mig_get_reply_port
// or the SYNC options.
#ifndef DH_CLIENT_CALL_H
#define DH_CLIENT_CALL_H
#include "dh_proto.h"
#include <mach/mach.h>

#define DH_HIDDEN __attribute__((visibility("hidden")))

// The largest reply of any kind (vdec's 280-byte create reply included) plus the 52-byte audit trailer.
typedef union { mach_msg_header_t h; char b[DH_REPLY_MAX + sizeof(mach_msg_audit_trailer_t)]; } dh_reply_buf;
DH_STATIC_ASSERT(sizeof(mach_msg_audit_trailer_t) == 52 && sizeof(dh_reply_buf) >= 280 + 52, reply_buf);

// Sends q to port and waits for the reply, at most 10 s in all; signals neither end nor extend that. The caller sets msgh_id, msgh_size, the complex bit, descriptors and body; the
// helper sets the ports. The reply must have id msgh_id + 100, exactly size bytes and n_desc port descriptors (0: not complex), and come
// from the process with this pidversion. DH_OK: *m holds it, and each of its send rights is the caller's to release. Otherwise nothing is
// left in *m. After DH_E_TIMEOUT the request may still run, and what it made ends with the connection. Whatever the result, MOVE_SEND rights in q are used up. DH_E_PROVIDER_GONE: sent, but the provider died or dropped the request.
// DH_CALL_DEAD_PORT, never returned by dh_call: not sent, because the port is dead.
enum { DH_CALL_DEAD_PORT = -1000 };
DH_HIDDEN int32_t dh_call_port(mach_port_t port, uint32_t pidversion, mach_msg_header_t *q, uint32_t size, uint32_t n_desc, dh_reply_buf *m);

// The same on a connection, for replies whose body starts with a status: any status but DH_OK is returned with the reply
// destroyed, words and rights: a caller that needs the words of an error reply uses dh_call_port.
// DH_E_HANDLE if this process closed the connection meanwhile. If it closed only the channel, a waiting call gets DH_E_DISCONNECTED: the
// kind's client file must turn that into DH_E_HANDLE with its own count of the calls in a channel.
DH_HIDDEN int32_t dh_call(uint32_t conn, mach_msg_header_t *q, uint32_t size, uint32_t n_desc, dh_reply_buf *m);
// The same with a time limit of its own in milliseconds (dh_call is this with 10000; audio passes 3000, a kind whose request may honestly wait longer, vdec's START, more).
//
// A provider that HANGS (stopped, or stuck; not dead): a request with a reply that runs into its limit sends a CONN_PING with a reply right and waits for the answer 100 ms (the
// core answers it itself, never behind a kind). Answered: the provider lives and only this request was slow: the caller gets DH_E_TIMEOUT for it alone, the connection is not marked.
// Not answered: the connection is marked as NOT ANSWERING, and from then on every request with a reply, of every thread, returns DH_E_TIMEOUT at once, without a wait. The reply port
// of the PING is kept; every later call first looks there without waiting. The answer has come: the mark is off, the call goes its normal way, and dh_conn_recoveries goes up by one.
// A request that got DH_E_TIMEOUT may still have run (and what it created ends with the connection, or is destroyed when its late answer is seen). Only a request with a reply marks:
// the timeout of a lock in shared memory, of a ring or of a wait with the caller's own time never does, and those calls go on while the connection is marked. A provider that is dead
// gives DH_E_PROVIDER_GONE within milliseconds, also out of the marked state. No lock is held while waiting.
DH_HIDDEN int32_t dh_call_ms(uint32_t conn, mach_msg_header_t *q, uint32_t size, uint32_t n_desc, dh_reply_buf *m, uint32_t ms);
// How many times the connection has come back from the marked state (0 for an unknown or closed connection). Any thread, with or without locks of the caller, never waits and
// never calls back into a kind: one atomic read when the connection is not marked; when it is, a short lock of the connection table's slot (never held while a lock of a kind is taken)
// and a receive with timeout 0 that looks for the answered PING. Not for a real-time callback. A kind that must send its lost state again after a timeout asks this: a new value
// says that the provider answers again.
DH_HIDDEN uint32_t dh_conn_recoveries(uint32_t conn);

// A request that CREATES something (an open): like dh_call_ms, and when it runs into its limit after it was sent, the reply port is KEPT (at most 8 per connection; a ninth gives up the
// oldest, which ends with the connection as before). Every later call on the connection, and dh_conn_recoveries, first looks there without waiting: a reply that arrives with a channel
// is answered by the client itself with a DESTROY (no reply right), and its rights are released, so the channel of a request that got DH_E_TIMEOUT is never left to nobody. The open's
// reply must carry, after its n_desc descriptors, the status and the handle (every kind's does: the core writes them); the kind's DESTROY must be the header, the handle and zeros,
// destroy_size bytes in all (28 to 64, a multiple of 4), with id destroy_id. A request is never sent twice: a program that wants a channel after a timeout opens a new one.
DH_HIDDEN int32_t dh_call_open(uint32_t conn, mach_msg_header_t *q, uint32_t size, uint32_t n_desc, dh_reply_buf *m, uint32_t ms, int32_t destroy_id, uint32_t destroy_size);
// A CLOSE (the kind's DESTROY, at most 64 bytes, no descriptors; the kind fills the header's id and size, and the handle). Not marked: the normal call with ms, its result, except that
// DH_E_TIMEOUT is DH_OK (it was sent and nothing more is needed). Marked: sent AT ONCE with no reply right and no waiting; it lies in the provider's queue (which holds 5 messages
// per connection, the kernel's default) and runs after the recovery, in order, also if the program never makes another call; DH_OK. Only when that queue is full is it kept in the
// connection (at most 32), and goes out first at the next call on the connection or dh_conn_recoveries that finds the queue with room; DH_E_LIMIT if even that is full. So the caller
// drops its own record of the channel before or after the call and need not wait for anything. The provider never gives a handle out twice, so a close that comes twice (kept and sent,
// or sent and kept) meets DH_E_HANDLE (which nobody sees: there is no reply) and never a newer channel. The order to later opens holds: kept closes are sent before any new request.
// The provider dead: DH_E_PROVIDER_GONE, as for a call.
DH_HIDDEN int32_t dh_call_close(uint32_t conn, mach_msg_header_t *q, uint32_t size, uint32_t n_desc, dh_reply_buf *m, uint32_t ms);

// fork. A child has its parent's tables but none of its rights or mappings. Every entry point of the client files calls dh_fork_check BEFORE it takes any lock
// (dh_client.c, dh_client_chan.c do; a kind's file that has locks of its own registers a reset with dh_fork_hook and its entry points reach dh_conn_check first). The first call
// of a process only claims it (owner = its pid, nothing is reset, no hook runs: there is no parent's state). In a later process (another pid, a child of a fork) exactly one thread
// resets everything (fresh locks, no connection, no channel, nothing of the parent's released: the names mean nothing or something else here, and the memory is not mapped), the
// others wait for it. Slot generations are kept, so a handle of the parent is never the handle of a new connection. vfork is not for a child that calls the client (it would reset
// the parent's tables, which it shares); posix_spawn and exec start a new image.
// dh_fork_hook(fn): fn runs in the child after the tables are reset, before any other thread of the child is let in, and only in a real forked child (registering claims the process
// first, so a kind that registers before its first own lock is covered; do it before taking that lock). The same fn twice counts once. At most DH_FORK_HOOKS (8): a ninth
// distinct one is DH_E_LIMIT, which the kind must check. It is cheap and safe from many threads while a fork happens (atomic slots, no lock of its own, a slot is whole or empty
// in the child): a kind calls it EVERY time right before it takes a lock of its own, or at least before the first one, and not with pthread_once (a fork in the middle leaves the
// once unfinished in the child) and not after the first lock (a fork between would leave the child with a locked lock and no hook). fn may call the client (the tables are fresh, only this thread is let through) and must not wait for another thread. fn must not fork: if it does, its child gets a reset of its own at once and the rest of the hooks are not run there.
enum { DH_FORK_HOOKS = 8 };
DH_HIDDEN void dh_fork_check(void);
DH_HIDDEN int32_t dh_fork_hook(void (*fn)(void));

// The body, after the descriptors.
static inline const void *dh_reply_body(const dh_reply_buf *m, uint32_t n_desc) { return m->b + sizeof(mach_msg_header_t) + (n_desc ? 4 + 12 * n_desc : 0); }
// The name in descriptor i: test it with MACH_PORT_VALID, it is MACH_PORT_NULL if the provider set none and MACH_PORT_DEAD if the port has died.
static inline mach_port_t dh_reply_port(const dh_reply_buf *m, uint32_t i) { return ((const mach_msg_port_descriptor_t *)(m->b + sizeof(mach_msg_header_t) + 4))[i].name; }

#endif
