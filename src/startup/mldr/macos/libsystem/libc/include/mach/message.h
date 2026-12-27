/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach message.h for the private libSystem, written clean-room from public Mach message ABI layouts. */
#ifndef LS_MACH_MESSAGE_H
#define LS_MACH_MESSAGE_H

#include <sys/cdefs.h>
#include <mach/port.h>

#define MACH_MSGH_BITS_ZERO     0x00000000u
#define MACH_MSGH_BITS_REMOTE_MASK 0x0000001fu
#define MACH_MSGH_BITS_LOCAL_MASK  0x00001f00u
#define MACH_MSGH_BITS_VOUCHER_MASK 0x001f0000u
#define MACH_MSGH_BITS_COMPLEX  0x80000000u

#define MACH_MSGH_BITS_PORTS_MASK \
	(MACH_MSGH_BITS_REMOTE_MASK | MACH_MSGH_BITS_LOCAL_MASK | MACH_MSGH_BITS_VOUCHER_MASK)
#define MACH_MSGH_BITS(remote, local) ((remote) | ((local) << 8))
#define MACH_MSGH_BITS_SET(remote, local, voucher, other) \
	(((remote) & 0x1fu) | (((local) & 0x1fu) << 8) | (((voucher) & 0x1fu) << 16) | ((other) & ~MACH_MSGH_BITS_PORTS_MASK))
#define MACH_MSGH_BITS_REMOTE(bits) ((bits) & MACH_MSGH_BITS_REMOTE_MASK)
#define MACH_MSGH_BITS_LOCAL(bits)  (((bits) & MACH_MSGH_BITS_LOCAL_MASK) >> 8)
#define MACH_MSGH_BITS_VOUCHER(bits) (((bits) & MACH_MSGH_BITS_VOUCHER_MASK) >> 16)
#define MACH_MSGH_BITS_OTHER(bits) ((bits) & ~MACH_MSGH_BITS_PORTS_MASK)
#define MACH_MSGH_BITS_IS_COMPLEX(bits) (((bits) & MACH_MSGH_BITS_COMPLEX) != 0)

#define MACH_MSG_TYPE_MOVE_RECEIVE   16
#define MACH_MSG_TYPE_MOVE_SEND      17
#define MACH_MSG_TYPE_MOVE_SEND_ONCE 18
#define MACH_MSG_TYPE_COPY_SEND      19
#define MACH_MSG_TYPE_MAKE_SEND      20
#define MACH_MSG_TYPE_MAKE_SEND_ONCE 21

#define MACH_MSG_PORT_DESCRIPTOR           0
#define MACH_MSG_OOL_DESCRIPTOR            1
#define MACH_MSG_OOL_PORTS_DESCRIPTOR      2
#define MACH_MSG_OOL_VOLATILE_DESCRIPTOR   3
#define MACH_MSG_GUARDED_PORT_DESCRIPTOR   4

#define MACH_MSG_PHYSICAL_COPY 0
#define MACH_MSG_VIRTUAL_COPY  1

#define MACH_MSG_OPTION_NONE 0x00000000u
#define MACH_SEND_MSG        0x00000001u
#define MACH_RCV_MSG         0x00000002u
#define MACH_RCV_LARGE       0x00000004u
#define MACH_RCV_LARGE_IDENTITY 0x00000008u
#define MACH_SEND_TIMEOUT    0x00000010u
#define MACH_SEND_INTERRUPT  0x00000040u
#define MACH_SEND_CANCEL     0x00000000u
#define MACH_SEND_NOTIFY     0x00000080u
#define MACH_SEND_TRAILER    0x00020000u
#define MACH_SEND_NOIMPORTANCE 0x00040000u
#define MACH_SEND_OVERRIDE   0x00000020u
#define MACH_SEND_SYNC_OVERRIDE 0x00100000u
#define MACH_SEND_PROPAGATE_QOS 0x00200000u
#define MACH_SEND_SYNC_USE_THRPRI MACH_SEND_PROPAGATE_QOS
#define MACH_RCV_TIMEOUT     0x00000100u
#define MACH_MSG_STRICT_REPLY 0x00000200u
#define MACH_RCV_NOTIFY      0x00000000u
#define MACH_RCV_INTERRUPT   0x00000400u
#define MACH_RCV_VOUCHER     0x00000800u
#define MACH_RCV_OVERWRITE   0x00000000u
#define MACH_RCV_GUARDED_DESC 0x00001000u
#define MACH_RCV_SYNC_WAIT   0x00004000u
#define MACH_RCV_TRAILER_NULL    0
#define MACH_RCV_TRAILER_SEQNO   1
#define MACH_RCV_TRAILER_SENDER  2
#define MACH_RCV_TRAILER_AUDIT   3
#define MACH_RCV_TRAILER_CTX     4
#define MACH_RCV_TRAILER_AV      7
#define MACH_MSG_TRAILER_FORMAT_0 0
#define MACH_RCV_TRAILER_TYPE(x) (((x) & 0xf) << 28)
#define MACH_RCV_TRAILER_ELEMENTS(x) (((x) & 0xf) << 24)

#define MACH_MSG_TIMEOUT_NONE ((mach_msg_timeout_t)0)

#define MACH_MSG_SUCCESS          0x00000000u
#define MACH_SEND_INVALID_DEST    0x10000003u
#define MACH_SEND_TIMED_OUT       0x10000004u
#define MACH_SEND_INVALID_VOUCHER 0x10000005u
#define MACH_SEND_INTERRUPTED     0x10000007u
#define MACH_SEND_INVALID_REPLY   0x10000009u
#define MACH_SEND_INVALID_NOTIFY  0x1000000bu
#define MACH_SEND_INVALID_DATA    0x10000002u
#define MACH_RCV_IN_PROGRESS      0x10004001u
#define MACH_RCV_INVALID_NAME     0x10004002u
#define MACH_RCV_TIMED_OUT        0x10004003u
#define MACH_RCV_TOO_LARGE        0x10004004u
#define MACH_RCV_INTERRUPTED      0x10004005u
#define MACH_RCV_PORT_CHANGED     0x10004006u
#define MACH_RCV_INVALID_NOTIFY   0x10004007u
#define MACH_RCV_INVALID_DATA     0x10004008u
#define MACH_RCV_PORT_DIED        0x10004009u
#define MACH_RCV_BODY_ERROR       0x1000400cu

#define MACH_NOTIFY_FIRST             64
#define MACH_NOTIFY_PORT_DELETED      65
#define MACH_NOTIFY_SEND_POSSIBLE     66
#define MACH_NOTIFY_PORT_DESTROYED    69
#define MACH_NOTIFY_NO_SENDERS        70
#define MACH_NOTIFY_SEND_ONCE         71
#define MACH_NOTIFY_DEAD_NAME         72

typedef int mach_msg_filter_id;
typedef integer_t mach_msg_options_t;
typedef unsigned int mach_msg_priority_t;
#define MACH_MSG_PRIORITY_UNSPECIFIED ((mach_msg_priority_t)0)

#define msgh_reserved msgh_voucher_port

typedef struct {
	mach_msg_bits_t msgh_bits;
	mach_msg_size_t msgh_size;
	mach_port_t msgh_remote_port;
	mach_port_t msgh_local_port;
	mach_port_name_t msgh_voucher_port;
	mach_msg_id_t msgh_id;
} mach_msg_header_t;

typedef struct {
	mach_msg_header_t header;
} mach_msg_empty_send_t;

typedef struct {
	mach_msg_size_t msgh_descriptor_count;
} mach_msg_body_t;

typedef struct {
	mach_port_t name;
	mach_msg_size_t pad1;
	unsigned int pad2 : 16;
	mach_msg_type_name_t disposition : 8;
	mach_msg_descriptor_type_t type : 8;
} mach_msg_port_descriptor_t;

#pragma pack(push, 4)
typedef struct {
	natural_t pad1;
	mach_msg_size_t pad2;
	unsigned int pad3 : 24;
	mach_msg_descriptor_type_t type : 8;
} mach_msg_type_descriptor_t;

typedef struct {
	void *address;
	boolean_t deallocate : 8;
	mach_msg_copy_options_t copy : 8;
	unsigned int pad1 : 8;
	mach_msg_descriptor_type_t type : 8;
	mach_msg_size_t size;
} mach_msg_ool_descriptor_t;

typedef struct {
	void *address;
	boolean_t deallocate : 8;
	mach_msg_copy_options_t copy : 8;
	mach_msg_type_name_t disposition : 8;
	mach_msg_descriptor_type_t type : 8;
	mach_msg_size_t count;
} mach_msg_ool_ports_descriptor_t;

typedef struct {
	uint32_t msgh_trailer_type;
	mach_msg_size_t msgh_trailer_size;
} mach_msg_trailer_t;

typedef struct {
	uint32_t val[8];
} audit_token_t;

typedef struct {
	uint32_t val[2];
} security_token_t;

typedef struct {
	uint32_t msgh_trailer_type;
	mach_msg_size_t msgh_trailer_size;
	mach_port_seqno_t msgh_seqno;
	security_token_t msgh_sender;
	audit_token_t msgh_audit;
} mach_msg_audit_trailer_t;

typedef struct {
	uint32_t msgh_trailer_type;
	mach_msg_size_t msgh_trailer_size;
	mach_port_seqno_t msgh_seqno;
	security_token_t msgh_sender;
	audit_token_t msgh_audit;
	mach_port_context_t msgh_context;
} mach_msg_context_trailer_t;

typedef struct {
	uint32_t msgh_trailer_type;
	mach_msg_size_t msgh_trailer_size;
	mach_port_seqno_t msgh_seqno;
	security_token_t msgh_sender;
	audit_token_t msgh_audit;
	mach_port_context_t msgh_context;
	int msgh_ad;
	struct { uint32_t sender; } msgh_labels;
} mach_msg_mac_trailer_t;
#pragma pack(pop)

typedef mach_msg_mac_trailer_t mach_msg_max_trailer_t;
#define MAX_TRAILER_SIZE ((mach_msg_size_t)sizeof(mach_msg_max_trailer_t))

#define round_msg(x) (((mach_msg_size_t)(x) + sizeof(natural_t) - 1) & ~(sizeof(natural_t) - 1))

typedef struct {
	mach_msg_header_t header;
	mach_msg_body_t body;
} mach_msg_base_t;

__BEGIN_DECLS
mach_msg_return_t mach_msg(mach_msg_header_t *, mach_msg_option_t, mach_msg_size_t,
	mach_msg_size_t, mach_port_name_t, mach_msg_timeout_t, mach_port_name_t);
mach_msg_return_t mach_msg_overwrite(mach_msg_header_t *, mach_msg_option_t, mach_msg_size_t,
	mach_msg_size_t, mach_port_name_t, mach_msg_timeout_t, mach_port_name_t,
	mach_msg_header_t *, mach_msg_size_t);
void mach_msg_destroy(mach_msg_header_t *);
__END_DECLS

#endif
