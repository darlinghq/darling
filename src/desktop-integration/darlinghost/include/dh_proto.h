// SPDX-License-Identifier: GPL-3.0-only
// dh_proto: wire schema between libdarlinghost and the provider. Internal, not installed. Control is Mach messages only.
// Host and native arm64 guests only (it includes <mach/message.h>). Messages are native-endian: an emulated guest's bridge
// talks to the provider from the host side.
#ifndef DH_PROTO_H
#define DH_PROTO_H
#include <stdint.h>
#include <mach/message.h>
#include "darlinghost.h"

// Wire id blocks, 200 ids per kind: requests at N..N+99, replies at the request id + 100 (Mach convention).
//   connection (incl. ping, test driver)  1000-1099 / 1100-1199      window  1200-1299 / 1300-1399
//   audio                                 1400-1499 / 1500-1599      vdec    1600-1699 / 1700-1799
//   venc (reserved)                       1800-1899 / 1900-1999      2000 and up: reserved, in 200-id blocks, on request
//   9400-9999: the channel tests' own kinds (tests/test_kind.h), never in a shipped provider
#define DH_ID_CONN_FIRST 1000
#define DH_ID_CONN_LAST 1199
#define DH_ID_WINDOW_FIRST 1200
#define DH_ID_WINDOW_LAST 1399
#define DH_ID_AUDIO_FIRST 1400
#define DH_ID_AUDIO_LAST 1599
#define DH_ID_VDEC_FIRST 1600
#define DH_ID_VDEC_LAST 1799
#define DH_ID_VENC_FIRST 1800 /* reserved */
#define DH_ID_VENC_LAST 1999
#define DH_ID_RESERVED_FIRST 2000
#define DH_MSG_CONNECT 1000        /* to the service port; carries the client's send right */
#define DH_MSG_DISCONNECT 1001     /* to the connection port */
#define DH_MSG_TEST_DRIVER 1002    /* launcher to provider, once, only with --test */
#define DH_MSG_PING 1003           /* empty; the launcher's check that the provider is up */
#define DH_MSG_CONN_PING 1004      /* to the connection port, empty: the client's liveness probe. Without a reply right it is dropped; with a send-once reply right the
                                    * core answers it itself, at once, with DH_MSG_CONN_PING_REPLY, never behind a kind (the client's check that a slow provider still answers) */
#define DH_MSG_DOORBELL 1005       /* to a doorbell port (dh_bell.h), either direction, empty, no reply; not a request: no schema row, no handler */
#define DH_MSG_DISCONNECTED 1190   /* provider to the client's own port, header only: the provider ended the connection by policy */
#define DH_MSG_CONNECT_REPLY 1100  /* carries a send right to the new connection port */
#define DH_MSG_PING_REPLY 1103
#define DH_MSG_CONN_PING_REPLY 1104 /* empty; the answer to a CONN_PING that carried a reply right */

typedef struct { uint32_t api_version, flags; } dh_connect_body;
typedef struct { int32_t status; uint32_t provider_version, provider_mode; } dh_connect_reply_body;
typedef struct { uint32_t driver_pid; } dh_test_driver_body;

#pragma pack(push, 4)
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t client; dh_connect_body body; } dh_msg_connect;
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t conn; dh_connect_reply_body body; } dh_msg_connect_reply;
typedef struct { mach_msg_header_t h; } dh_msg_disconnect;
typedef struct { mach_msg_header_t h; } dh_msg_ping;
typedef struct { mach_msg_header_t h; } dh_msg_ping_reply;
typedef struct { mach_msg_header_t h; } dh_msg_conn_ping;
typedef struct { mach_msg_header_t h; } dh_msg_conn_ping_reply;
typedef struct { mach_msg_header_t h; } dh_msg_doorbell;
typedef struct { mach_msg_header_t h; } dh_msg_disconnected;
typedef struct { mach_msg_header_t h; dh_test_driver_body body; } dh_msg_test_driver;
#pragma pack(pop)

// Sizes exclude the receive trailer. A port descriptor is 12 bytes on every arch, so these hold on i386 to arm64.
DH_STATIC_ASSERT(sizeof(dh_msg_connect) == 48, msg_connect);
DH_STATIC_ASSERT(sizeof(dh_msg_connect_reply) == 52, msg_connect_reply);
DH_STATIC_ASSERT(sizeof(dh_msg_disconnect) == 24, msg_disconnect);
DH_STATIC_ASSERT(sizeof(dh_msg_test_driver) == 28, msg_test_driver);
DH_STATIC_ASSERT(sizeof(dh_msg_disconnected) == 24, msg_disconnected);
DH_STATIC_ASSERT(sizeof(dh_msg_ping) == 24 && sizeof(dh_msg_ping_reply) == 24 && sizeof(dh_msg_conn_ping) == 24 && sizeof(dh_msg_conn_ping_reply) == 24, msg_ping);
DH_STATIC_ASSERT(sizeof(dh_msg_doorbell) == 24, msg_doorbell);

// The largest reply a channel kind can have: header, descriptor count, 24 port descriptors, 256 bytes of body.
enum { DH_REPLY_MAX_DESC = 24, DH_REPLY_MAX_BODY = 256, DH_REPLY_MAX = 24 + 4 + 12 * DH_REPLY_MAX_DESC + DH_REPLY_MAX_BODY };

// Which port an id may arrive on. The provider rejects any reply or client id on any port; only clients receive them.
#define DH_PORT_SERVICE 1u
#define DH_PORT_CONNECTION 2u
#define DH_PORT_REPLY 3u
#define DH_PORT_CLIENT 4u /* the client's own port: no provider port takes it */

// One table for the provider's schema check: port class, exact size, complex bit, descriptor count.
typedef struct { int32_t id; uint32_t port_class, size, complex, n_desc; } dh_msg_schema;
static const dh_msg_schema dh_schema[] = {
	{ DH_MSG_CONNECT, DH_PORT_SERVICE, sizeof(dh_msg_connect), 1, 1 },
	{ DH_MSG_TEST_DRIVER, DH_PORT_SERVICE, sizeof(dh_msg_test_driver), 0, 0 },
	{ DH_MSG_PING, DH_PORT_SERVICE, sizeof(dh_msg_ping), 0, 0 },
	{ DH_MSG_DISCONNECT, DH_PORT_CONNECTION, sizeof(dh_msg_disconnect), 0, 0 },
	{ DH_MSG_CONN_PING, DH_PORT_CONNECTION, sizeof(dh_msg_conn_ping), 0, 0 },
	{ DH_MSG_CONNECT_REPLY, DH_PORT_REPLY, sizeof(dh_msg_connect_reply), 1, 1 },
	{ DH_MSG_PING_REPLY, DH_PORT_REPLY, sizeof(dh_msg_ping_reply), 0, 0 },
	{ DH_MSG_CONN_PING_REPLY, DH_PORT_REPLY, sizeof(dh_msg_conn_ping_reply), 0, 0 },
	{ DH_MSG_DISCONNECTED, DH_PORT_CLIENT, sizeof(dh_msg_disconnected), 0, 0 },
};

// NULL for an unknown id, which the provider rejects like any schema mismatch. That ends the sender's connection, so a client never sends an id
// or a size that the connected provider may lack: once the first PR has merged, every change of ids or sizes needs a new
// DH_API_VERSION (until then all parts are built together and it stays 0.1).
// The first message this will matter for is a CONN_PING with a reply right: a provider from before it drops the message, and the client would
// take the dead reply right for a dead provider. So it needs a minor version of its own on the day all parts are no longer built together.
static inline const dh_msg_schema *dh_schema_find(int32_t id) {
	for (uint32_t i = 0; i < sizeof(dh_schema) / sizeof(dh_schema[0]); i++)
		if (dh_schema[i].id == id) return &dh_schema[i];
	return 0;
}

#endif
