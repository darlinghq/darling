// SPDX-License-Identifier: GPL-3.0-only
// dh_channel_core: what dh_provider.c (connections) and dh_channel.c (channels) need from each other. Kinds use dh_channel.h only.
#ifndef DH_CHANNEL_CORE_H
#define DH_CHANNEL_CORE_H
#include <mach/mach.h>
#include "dh_channel.h"
#include "dh_log.h"

enum { DH_REQUEST_MAX = 4096 }; // the receive buffer, without the trailer
enum { DH_BIG_MAX = 65536 };    // and the one for the requests that a kind declares as large (dh_channel_ops.big_id)

// The channel side of one connection. n and bytes include channels that are still closing.
// flags: as granted at CONNECT.
typedef struct { uint32_t id, flags, n; uint64_t bytes; uint32_t pidversion; int32_t pid; } dh_chan_owner; // pid, pidversion: the audit pid and pidversion of the CONNECT's sender, together the client process

// dh_channel.c. All on the control queue.
int dh_chan_init(uint32_t provider_mode, uint64_t mem_cap, uint64_t conn_mem_cap, uint64_t proc_mem_cap, uint32_t proc_chans); // 0, or -1 if a kind's rows are wrong (logged)
uint32_t dh_chan_max_size(const dh_msg_schema *s);
uint32_t dh_chan_big(void);                                  // 0: no kind has a large request
const dh_msg_schema *dh_chan_schema(int32_t id);           // the core's rows and every kind's
// A schema-checked request. What it used is cleared in h, the caller destroys the rest. -1: malformed after all (a descriptor of another
// type), nothing was done and the caller ends the connection.
int dh_chan_request(dh_chan_owner *o, mach_msg_header_t *h);
void dh_chan_close_all(dh_chan_owner *o);
int dh_chan_stats(char *buf, size_t n, int hooks);

// dh_provider.c
void dh_conn_idle(dh_chan_owner *o); // the connection's last channel has closed
// Control queue. A policy disconnect: the client gets a header-only notice (one try, never waits), then the connection ends. Nothing for an
// unknown connection or one that is already ending.
void dh_conn_policy_disconnect(uint32_t conn_id, int32_t reason);
int dh_right_alive(mach_port_t p);   // a right whose port has not died. Any thread.
int dh_foreign_right(mach_port_t p); // a received right to a port that is not one of the provider's own, or already dead
// Sends r to a send-once right. 0, or -1 if it was not delivered. Either way r's MOVE_SEND rights and the right are gone,
// unless the kernel found a bad right in r: then some leak rather than being released twice. Any thread.
int dh_send_reply(mach_msg_header_t *r, mach_port_t to, int32_t id, uint32_t size);
// The same to req's reply right, which is cleared in req. -1 if req has no send-once reply right.
int dh_reply_to(mach_msg_header_t *r, mach_msg_header_t *req, int32_t id, uint32_t size);

#endif
