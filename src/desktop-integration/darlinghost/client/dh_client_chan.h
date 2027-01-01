// SPDX-License-Identifier: GPL-3.0-only
// dh_client_chan: what a kind's client file (client/dh_client_vdec.c and the others) uses for the channels it opens. Internal, hidden.
// It keeps one record per open channel, found by (conn, ch): the regions the kind offers (dh_map, dh_sync, dh_unmap work on them), the channel's
// doorbells, the kind's own state, and a use count. The kind's file adds the record when its open reply has arrived, and removes it when the
// channel closes.
//
// Every call of a kind that touches the channel is bracketed by dh_cchan_enter and dh_cchan_leave. dh_cchan_remove, and dh_disconnect
// for every channel of its connection, mark the record as closing and wake the waiters of both bells. Calls already inside finish; the last one
// to leave unmaps the regions, releases every right and runs free_kind. New calls, and a wait that was woken by the close, get DH_E_HANDLE. So
// closing a channel or disconnecting while another thread is in a call is memory-safe. A mapping from dh_map is gone when the last call
// leaves after a close: the caller must not use the memory after dh_unmap, a close or a disconnect.
//
// After a fork the child has no connection and no channel of the parent's (dh_fork_check in dh_client_call.h): Mach rights are not inherited and the regions are not mapped, so every
// call on a handle of the parent is DH_E_HANDLE, closing included, and nothing is released. The child can dh_connect anew.
// dh_map of a region that is already mapped returns the SAME address and length (the flags must be the same, else DH_E_INVAL) and counts one
// more map; each dh_map needs its own dh_unmap, and the last one unmaps. So two threads may map the same region.
#ifndef DH_CLIENT_CHAN_H
#define DH_CLIENT_CHAN_H
#include "dh_client_call.h"

enum { DH_CCHAN_BELLS = 2, DH_CCHAN_MAX_REGIONS = 32 };
// The kind of a channel, given to dh_cchan_add and asked for again by dh_cchan_enter: one table serves every kind, and a call of one kind on a channel of another must not
// reach its state (a window call on an audio channel). A record of another kind is not found: DH_E_HANDLE. The common calls (dh_map, dh_sync, dh_unmap, dh_doorbell_port)
// take every kind. 0 is not a kind: dh_cchan_add refuses it, like a bad list, taking nothing over.
enum { DH_CK_WINDOW = 1, DH_CK_AUDIO, DH_CK_VDEC, DH_CK_TEST };
// After a fork (dh_client_call.h) the tables of the child are empty: nothing of the parent's is released, and every call on a handle of the parent is DH_E_HANDLE.
DH_HIDDEN void dh_cchan_reset_child(void);
#ifdef DH_TEST_COUNTERS
extern void (*dh_test_lock_hook)(int which); // test only, see dh_client.c
extern void (*dh_test_add_hook)(uint32_t conn); // test only: dh_cchan_add calls it after its mappings, before it links the record
#endif
typedef struct dh_cchan dh_cchan;
// internal 0: dh_map offers the region. internal 1: the kind's own, dh_map and dh_sync say DH_E_UNSUPPORTED; it is mapped ONCE, in dh_cchan_add, with
// prot, and dh_cchan_region gives its address until the last call has left.
typedef struct { uint32_t id; mach_port_t entry; uint32_t size, prot, internal; } dh_cregion_desc; // prot: the largest protection dh_map may ask for

// Registers channel ch (0: the connection queue; the provider's handle for that queue is the kind's business) of connection conn. n may be 0
// (the kind maps what it needs itself with dh_cregion_map and keeps it in its own state). The record takes over, in EVERY case, also when add fails, except one:
// more than DH_CCHAN_MAX_REGIONS regions, or reg NULL with n above 0, is a programming error: add returns DH_E_INVAL at once and takes over NOTHING (the
// caller keeps every entry, bell and the kind's state, and free_kind does not run). Otherwise add takes over:
//   reg[i].entry, a send right to the memory entry;
//   bell_rx[i], a receive right, the channel's doorbell i (dh_cchan_bell_new makes them), or MACH_PORT_NULL; bell_tx[i], a send right to the
//   provider's doorbell i, or MACH_PORT_NULL. The arrays have DH_CCHAN_BELLS entries, or are NULL. Every name that is not NULL must be distinct;
//   kind, your state, and free_kind (may be NULL), called with it exactly once: when the last call has left after the record was closed (also after
//   dh_disconnect), or at once if add fails. It runs on the thread that did the last leave, remove or disconnect, or add itself, and no lock of the
//   table is held then, so it may call anything but dh_cchan_* on this channel.
// Each region: id not 0 and unique, size a non-zero multiple of 16 KiB, prot READ or READ|WRITE, and an entry that really maps with that size and
// protection (tried now, so the open fails, not a later dh_map). At most DH_CCHAN_MAX_REGIONS.
// DH_OK, DH_E_HANDLE (no such connection), DH_E_INVAL (bad description, ch already registered), DH_E_PROVIDER (an entry refused).
DH_HIDDEN int32_t dh_cchan_add(uint32_t conn, uint32_t ch, uint32_t ckind, const dh_cregion_desc *reg, uint32_t n, const mach_port_t *bell_rx, const mach_port_t *bell_tx,
                               void *kind, void (*free_kind)(void *));
// Closes the record of (conn, ch): closing is marked, waiters woken, everything released when the last call leaves. No such record: nothing.
DH_HIDDEN void dh_cchan_remove(uint32_t conn, uint32_t ch);

// NULL (the kind returns DH_E_HANDLE): no such channel, or it is closing. Otherwise a use is taken, and it holds until dh_cchan_leave.
DH_HIDDEN dh_cchan *dh_cchan_enter(uint32_t conn, uint32_t ch, uint32_t ckind);
DH_HIDDEN void dh_cchan_leave(dh_cchan *c);
// Between enter and leave: the kind's pointer, and 1 once the channel is closing (a loop in a kind's call checks it and returns DH_E_HANDLE).
DH_HIDDEN void *dh_cchan_kind(const dh_cchan *c);
DH_HIDDEN int dh_cchan_closing(const dh_cchan *c);
// Between enter and leave: the address of an internal region. DH_E_INVAL: no such region, or one that dh_map offers.
DH_HIDDEN int32_t dh_cchan_region(const dh_cchan *c, uint32_t id, uint64_t *addr);

// Waits for doorbell `which` (0 or 1) like dh_bell_wait (ANY message ends it) and empties it, in slices of 100 ms. After each slice without a
// doorbell it sends a DH_MSG_CONN_PING (timeout 0) to the connection port, so a dead provider ends the wait within one slice (also with
// timeout_us 0 and DH_WAIT_FOREVER). DH_OK, DH_E_TIMEOUT, DH_E_HANDLE (the channel was closed by this process during or before the wait),
// DH_E_DISCONNECTED (the provider ended the connection by policy), DH_E_PROVIDER_GONE (the provider is dead). Every "the connection is gone" result
// comes from dh_conn_check, the one function that says DH_E_DISCONNECTED for a connection the provider closed by policy. DH_E_UNSUPPORTED: no such bell. One waiter per bell: several are
// memory-safe, but they take each other's wake-ups. Two threads may wait on the two bells; each is woken only by its own.
DH_HIDDEN int32_t dh_cchan_wait(dh_cchan *c, uint32_t which, uint32_t timeout_us);
// Rings the provider's doorbell `which` after a publish or release. Never blocks. DH_OK (a full queue counts). The reasons of a wait: DH_E_HANDLE
// (closed by this process), DH_E_DISCONNECTED, DH_E_PROVIDER_GONE, all from dh_conn_check. With a live connection and a dead bell the provider closed
// this channel alone: DH_E_HANDLE too, as the channel no longer exists. For dh_cchan_ring only (darlinghost.h keeps its own meaning of DH_E_HANDLE, which also
// says that the program closed the handle itself): DH_E_HANDLE means that this channel is finished and does not come back, because the provider closed it or is just
// ending. The kernel takes a killed provider's ports down one after another, so the bell can be dead while the connection port still answers: the next request that has a reply
// (a dh_call; another ring may say DH_E_HANDLE again) then says DH_E_PROVIDER_GONE. Only a request with a reply tells the two apart: dh_cchan_ring has already asked dh_conn_check and was told that the connection is fine. DH_E_UNSUPPORTED (no such bell).
DH_HIDDEN int32_t dh_cchan_ring(dh_cchan *c, uint32_t which);

// A guest doorbell: *rx a new receive right (default queue limit: the private libSystem must not grow), *tx a send right to it under the same
// name, which goes into the open request with MOVE_SEND ONLY (a copy would leave our own send right behind for nobody to release).
// DH_E_PROVIDER: both are MACH_PORT_NULL. dh_call and dh_call_port use a MOVE_SEND right up whatever the result, delivered or not, so after the
// call the kind sets tx to MACH_PORT_NULL. dh_cchan_bell_free(&rx, &tx) releases what is not NULL and sets both to NULL: it is the kind's failure
// path, with tx still set only if the request was never sent. Once dh_cchan_add was called, add owns rx (also when it fails) and the kind does not free it.
DH_HIDDEN int32_t dh_cchan_bell_new(mach_port_t *rx, mach_port_t *tx);
DH_HIDDEN void dh_cchan_bell_free(mach_port_t *rx, mach_port_t *tx);

// Called by dh_disconnect, after the connection's handle is stale: closes every record of conn.
DH_HIDDEN void dh_cchan_drop_conn(uint32_t conn);
// 0: conn is a live connection of this process. DH_E_HANDLE: it is not. With ping also the liveness probe every call makes (DH_E_PROVIDER_GONE
// for a dead provider), after it has read the provider's notice, so DH_E_DISCONNECTED for a connection the provider closed by policy. Defined in dh_client.c.
DH_HIDDEN int32_t dh_conn_check(uint32_t conn, int ping);
#endif
