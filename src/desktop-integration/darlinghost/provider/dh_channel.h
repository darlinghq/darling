// SPDX-License-Identifier: GPL-3.0-only
// dh_channel: the interface between the provider core and a channel kind (audio, vdec, window). Provider-internal.
//
// Threads. open, control and close run on the control queue, which serves every guest, so none of them may block:
// slow work goes to the kind's own threads. "Any thread" below marks the only calls a kind's thread may make.
// Bodies. Every reply body starts with int32_t status; an open reply continues with uint32_t handle. The core writes both.
// Every reply has the exact size and descriptor count of its schema row, on success and on error; unused fields are 0.
// Every control and destroy request body starts with uint32_t handle; the core resolves it against the sending connection. A handle is
// never 0 and never used twice while the provider runs, also when open() fails; when they run out, an open gets DH_E_LIMIT and open() is not
// called. That takes 2^32 opens that reached open(): a request refused before it (a bad right, no live reply right, a cap) uses none.
#ifndef DH_CHANNEL_H
#define DH_CHANNEL_H
#include <stddef.h>
#include "dh_proto.h"

enum { DH_CHAN_MAX_DESC = DH_REPLY_MAX_DESC, DH_CHAN_MAX_BODY = DH_REPLY_MAX_BODY, DH_CHAN_MAX_PER_CONN = 32, DH_CHAN_MAX_TOTAL = 256, DH_CHAN_MAX_PER_PROC = 64 };
// Over either channel cap: DH_E_LIMIT, open() is not called. A channel counts, like its reserved bytes, until
// dh_chan_closed(), not until close(): teardown can take longer than a guest needs to create the next one, so counting
// only live channels would let a create/destroy loop pile up threads. The total also stops a loop that reconnects to
// get a fresh per-connection count. A kind with caps of its own must count the same way. A create right after a destroy
// can therefore get DH_E_LIMIT; the caller retries after a short wait.

// The core's record of one open channel. It and its byte accounting stay valid until dh_chan_closed(), even when the
// connection is already gone (a guest that dies mid-decode).
typedef struct dh_chan dh_chan;

// A checked request. It reaches the kind only with exactly the size, complex bit and descriptor count of its schema row (no
// descriptors at all for a row with 0) and only send rights in the descriptors; anything else is dropped without a reply.
// The core answers DH_E_INVAL, before open() or control(), if a right is MACH_PORT_NULL or MACH_PORT_DEAD, or names a port
// whose receive right the provider holds: a client could otherwise hand in its own connection port and keep the connection
// alive after its death. A right can still die at any later moment.
// Each entry of ports is one user reference: release it with one mach_port_deallocate. The same port sent twice, or the
// client's own port, has one name with several references, some of them the core's or another channel's. So never destroy
// such a name, and never request a notification on it: that would replace the core's. A right may be to any port the guest serves: never
// make a call that waits with it, and send to it with MACH_SEND_TIMEOUT 0 only.
typedef struct {
	int32_t id;
	uint32_t conn_id;          // stable for the life of the connection, never 0, not reused while the provider runs
	uint32_t conn_flags;       // DH_OFFSCREEN: the client asked for it or the provider runs offscreen, so nothing may reach the screen or a device.
	                           // DH_TEST: granted to this connection
	uint32_t provider_mode;    // DH_MODE_TEST, DH_MODE_OFFSCREEN of the running provider
	const void *body;          // starts after the descriptors; valid only during the call; only 4-byte aligned
	uint32_t body_size, n_ports; // body_size excludes header and descriptors
	const mach_port_t *ports;
} dh_req;

// The reply being built, zeroed by the core. Unset ports stay MACH_PORT_NULL; the descriptor count is fixed by the schema. A name in
// ports that is no such right is a bug in the kind: the client gets DH_E_PROVIDER, and a channel just opened is closed again. After
// control() returned DH_OK the channel still owns q->ports then.
typedef struct {
	struct { mach_port_t name; mach_msg_type_name_t disposition; } ports[DH_CHAN_MAX_DESC]; // MOVE_SEND, COPY_SEND or MAKE_SEND
	uint32_t body[DH_CHAN_MAX_BODY / 4]; // body[0] is the status; in an open reply body[1] is the handle. The kind fills the rest, sent unchanged
} dh_rsp;

typedef struct {
	const char *name;
	int32_t first_id, last_id;       // the kind's id block
	int32_t open_id, destroy_id;     // both handled by the core: open() and close() are called for them
	int32_t big_id; uint32_t big_max; // 0, or the one request without a fixed size, no descriptors: its row has the smallest, big_max the largest (at most DH_BIG_MAX); control() checks the rest
	const dh_msg_schema *schema;     // rows for requests and replies of this block
	uint32_t n_schema;
	// The most channels of this kind that one client process may hold, 0 for none beyond the general limits. The general limits per process
	// are DH_CHAN_MAX_PER_PROC channels and a quarter of the provider's memory cap, over all its connections. A process is
	// its pid and pidversion, as the audit trailer of its CONNECT gives them. Channels that are still closing count, also those of
	// connections that have ended. Over the channel count of the process or the maximum of the kind the core answers DH_E_LIMIT before it calls
	// open(), and no handle is used up. The memory of the process is checked in dh_chan_reserve, so inside open() or control(): a refused
	// reserve in open() fails the open, and that open has used its handle.
	uint32_t max_per_process;

	// Creates a channel. DH_OK: *state is set and the channel owns every right in q->ports. Any other status: the channel
	// has released all it made, the core destroys q->ports, ignores *r, and sends the full-size reply with the status, handle 0 and every
	// descriptor MACH_PORT_NULL. If the reply cannot be delivered after DH_OK, the core first releases every unsent
	// MOVE_SEND right in r->ports and every right the kernel hands back, whatever its disposition, and then calls close(). A reply right
	// that dies after the core checked it is not noticed: the kernel takes the reply, and the channel lives until its connection ends.
	// The channel must not release those again; a name it passed as COPY_SEND or MAKE_SEND is still its own.
	int32_t (*open)(dh_chan *ch, const dh_req *q, dh_rsp *r, void **state);

	// Any other request of the block. Returns the status to reply with. To answer later, take the right with
	// dh_take_reply(): the core then sends nothing, ignores the return value and *r, and the channel owns every right in
	// q->ports. Otherwise, also when dh_take_reply() gave MACH_PORT_NULL, *r is sent with any status, and the status decides
	// about the rights in q->ports as for open(). Not told to the kind: a reply that could not be delivered; its rights are
	// released as for open() and the channel lives on. The client's dh_call drops the words of a reply with an error status.
	// The core does not limit the replies a channel holds: the kind caps them per channel and answers DH_E_LIMIT above its cap.
	int32_t (*control)(dh_chan *ch, void *state, const dh_req *q, dh_rsp *r);

	// Called exactly once per opened channel: destroy request, disconnect or client death (also the exit or exec of the
	// process that sent the CONNECT, whoever holds its ports). The handle is already invalid for the client (dh_chan_handle still gives it)
	// and no further call is made on the channel. Must only START the shutdown and return. When every thread but the
	// caller is joined and all memory is freed, call dh_chan_closed(ch). The kind itself answers every reply right it
	// still holds, with dh_late_reply() and DH_E_DISCONNECTED; the core does not. Not called when the provider process exits.
	void (*close)(dh_chan *ch, void *state);

	// Optional, NULL for none. Called on the control queue for the provider's stats line, only with --test. Writes
	// "key=value key=value" into buf like snprintf and returns its length. Must not block.
	int (*stats)(char *buf, size_t n);
} dh_channel_ops;

// Test only, defined in DH_TEST_KIND builds (DH_MODE_TEST providers, else nothing): counts the channel's connection as another pid and pidversion from now on, as if a pid had been reused or another process had its pidversion.
void dh_chan_test_relabel(dh_chan *ch, int32_t pid, uint32_t pidversion); // pid 0: keep the pid

// A kind is added to the kinds[] table in dh_channel.c. Requests use first_id..first_id + 99 and each has a reply row at its
// id + 100. The provider checks the rows at start-up and refuses to run with a bad one.

// Control queue only, from open() or control(). Rounds up to 16 KiB and charges the connection, the client process and the provider;
// DH_E_LIMIT if any cap would be exceeded. Calls add up. The core gives it all back on a failed open or at dh_chan_closed(), and only
// then: bytes reserved in a control() that then fails stay charged, so reserve last or reuse them.
int32_t dh_chan_reserve(dh_chan *ch, uint64_t bytes);

// Only inside control(). Gives the reply right once. MACH_PORT_NULL if the sender attached no send-once right, or the right was already dead when the request arrived: then nothing was taken,
// and the return value of control() counts as usual. A second call also gives MACH_PORT_NULL and changes nothing.
mach_port_t dh_take_reply(dh_chan *ch);

// Any thread, the control queue included: never blocks (MACH_SEND_TIMEOUT 0). Sends {status, extra words} with no
// descriptors and always consumes the right. The caller guarantees one call per right. The size must match the schema row
// of reply_id; a mismatch is a bug in the kind: it is logged and the right destroyed, so the client sees DH_E_PROVIDER_GONE.
void dh_late_reply(mach_port_t reply, int32_t reply_id, int32_t status, const uint32_t *extra, uint32_t n_extra);

// Control queue only, from control(), and only in a --test provider for a request from the attached test driver's connection (q->conn_flags has DH_TEST):
// the live channel of q's own kind whose connection's client has this pidversion and which has this handle, else NULL. So a test driver can reach the channels
// of another client, for window readback and injection. Outside test mode, for any other connection, for another kind, for a closing channel, for handle 0: NULL.
// The channel and its state are valid until the control queue next returns; the kind's own rules for its threads apply.
dh_chan *dh_chan_find_test(const dh_req *q, uint32_t client_pidversion, uint32_t handle);
void *dh_chan_state(const dh_chan *ch); // control queue only: what open() stored in *state

// Any thread, from open() until dh_chan_closed(): the handle the client gets in the reply to the open, known to open() already. Never 0.
uint32_t dh_chan_handle(const dh_chan *ch);

// Any thread, from open() until the kind calls dh_chan_closed(ch), close() included; not during or after dh_chan_closed(ch). Ends the whole
// connection by policy: on the control queue the client gets a one-way notice (one try, it never waits) and the connection is torn down like
// for any other reason, and the reason is logged. Never blocks and allocates nothing itself (it queues one job with dispatch_async_f). Idempotent; no effect on a connection that is already
// ending, and none on one that has ended. From open() it takes effect after open() has returned. The client learns of it when a call fails:
// DH_E_DISCONNECTED. If the notice was lost (the client's queue was full) it sees DH_E_PROVIDER_GONE.
void dh_chan_disconnect(dh_chan *ch, int32_t reason);

// Any thread, exactly once after close() was called, and may be called from inside close(). ch is invalid afterwards. A second call is
// a bug the core cannot always catch: the slot may already belong to another channel, which would then be ended.
void dh_chan_closed(dh_chan *ch);

#endif
