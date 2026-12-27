/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Just enough of Mach, bootstrap and CFRunLoop, with the layout of the Darwin headers, to run
// WKRChannel.c on the host: ports are in-process queues (channel-host.c implements them).

#ifndef WKR_FAKE_MACH_H
#define WKR_FAKE_MACH_H

#include <stddef.h>
#include <stdint.h>

typedef int kern_return_t;
typedef uint32_t mach_port_t;
typedef uint32_t natural_t;
typedef uint32_t mach_msg_size_t;
typedef uint32_t mach_msg_type_name_t;
typedef uint32_t mach_msg_timeout_t;
typedef int mach_msg_option_t;
typedef int mach_msg_id_t;
typedef unsigned int boolean_t;
typedef uintptr_t vm_address_t;
typedef uintptr_t vm_size_t;

#define KERN_SUCCESS 0
#define KERN_RESOURCE_SHORTAGE 6
#define TRUE 1
#define FALSE 0
#define MACH_PORT_NULL 0u
#define MACH_PORT_RIGHT_RECEIVE 1

#define MACH_MSG_SUCCESS 0
#define MACH_SEND_INVALID_DEST 0x10000003
#define MACH_RCV_TIMED_OUT 0x10004003
#define MACH_RCV_TOO_LARGE 0x10004004
#define MACH_RCV_PORT_DIED 0x10004009
#define MACH_SEND_MSG 0x1
#define MACH_RCV_MSG 0x2
#define MACH_RCV_LARGE 0x4
#define MACH_SEND_TIMEOUT 0x10
#define MACH_RCV_TIMEOUT 0x100
#define MACH_MSG_TIMEOUT_NONE 0
#define MACH_MSG_TYPE_MOVE_SEND 17
#define MACH_MSG_TYPE_COPY_SEND 19
#define MACH_MSG_TYPE_MAKE_SEND 20
#define MACH_MSG_TYPE_MAKE_SEND_ONCE 21
#define MACH_MSGH_BITS(remote, local) ((remote) | ((local) << 8))
#define MACH_MSGH_BITS_COMPLEX 0x80000000u
#define MACH_MSG_PORT_DESCRIPTOR 0
#define MACH_MSG_OOL_DESCRIPTOR 1
#define MACH_MSG_VIRTUAL_COPY 1
#define MACH_NOTIFY_PORT_DELETED 65
#define MACH_NOTIFY_DEAD_NAME 72
#define MACH_NOTIFY_SEND_ONCE 71
#define MACH_MSG_TRAILER_FORMAT_0 0
#define MACH_RCV_TRAILER_AUDIT 3
#define MACH_RCV_TRAILER_TYPE(x) (((x) & 0xf) << 28)
#define MACH_RCV_TRAILER_ELEMENTS(x) (((x) & 0xf) << 24)
#define round_msg(x) (((mach_msg_size_t)(x) + sizeof(natural_t) - 1) & ~(sizeof(natural_t) - 1))

#define CPU_TYPE_X86_64 0x01000007
#define CPU_TYPE_I386 7
#define CPU_TYPE_ARM64 0x0100000c
#define CPU_TYPE_POWERPC 18

typedef struct {
	uint32_t msgh_bits;
	mach_msg_size_t msgh_size;
	mach_port_t msgh_remote_port;
	mach_port_t msgh_local_port;
	mach_port_t msgh_voucher_port;
	mach_msg_id_t msgh_id;
} mach_msg_header_t;

typedef struct {
	mach_msg_size_t msgh_descriptor_count;
} mach_msg_body_t;

typedef struct {
	uint8_t pad[11];
	uint8_t type;
} mach_msg_type_descriptor_t;

typedef struct {
	mach_port_t name;
	uint32_t pad1;
	uint16_t pad2;
	uint8_t disposition;
	uint8_t type;
} mach_msg_port_descriptor_t;

typedef struct __attribute__((packed)) {
	void* address;
	uint8_t deallocate;
	uint8_t copy;
	uint8_t pad1;
	uint8_t type;
	mach_msg_size_t size;
} mach_msg_ool_descriptor_t;

typedef struct {
	uint32_t val[8];
} audit_token_t;

typedef struct {
	uint32_t msgh_trailer_type;
	mach_msg_size_t msgh_trailer_size;
	uint32_t msgh_seqno;
	uint32_t msgh_sender[2];
	audit_token_t msgh_audit;
} mach_msg_audit_trailer_t;

#define MAX_TRAILER_SIZE ((mach_msg_size_t) 68)

typedef struct {
	mach_msg_header_t not_header;
	uint8_t NDR[8];
	mach_port_t not_port;
} mach_dead_name_notification_t;

mach_port_t mach_task_self(void);
kern_return_t mach_msg(mach_msg_header_t* msg, mach_msg_option_t option, mach_msg_size_t send_size,
	mach_msg_size_t rcv_size, mach_port_t rcv_name, mach_msg_timeout_t timeout, mach_port_t notify);
void mach_msg_destroy(mach_msg_header_t* msg);
kern_return_t mach_port_allocate(mach_port_t task, int right, mach_port_t* name);
kern_return_t mach_port_deallocate(mach_port_t task, mach_port_t name);
kern_return_t mach_port_mod_refs(mach_port_t task, mach_port_t name, int right, int delta);
kern_return_t mach_port_request_notification(mach_port_t task, mach_port_t name, int msgid, uint32_t sync,
	mach_port_t notify, mach_msg_type_name_t notifyPoly, mach_port_t* previous);
kern_return_t vm_deallocate(mach_port_t task, vm_address_t address, vm_size_t size);

extern mach_port_t bootstrap_port;
kern_return_t bootstrap_check_in(mach_port_t bp, const char* name, mach_port_t* port);
kern_return_t bootstrap_look_up(mach_port_t bp, const char* name, mach_port_t* port);

typedef void* CFRunLoopRef;
typedef struct FakeSource* CFRunLoopSourceRef;
typedef struct {
	long version;
	void* info;
	void (*perform)(void* info);
} CFRunLoopSourceContext;
typedef void* CFBundleRef;
typedef void* CFURLRef;
typedef unsigned char UInt8;
typedef unsigned char Boolean;
#define true 1
#define kCFAllocatorDefault NULL
#define kCFRunLoopCommonModes NULL
CFRunLoopRef CFRunLoopGetMain(void);
CFRunLoopSourceRef CFRunLoopSourceCreate(void* allocator, long order, CFRunLoopSourceContext* context);
void CFRunLoopAddSource(CFRunLoopRef loop, CFRunLoopSourceRef source, const void* mode);
void CFRunLoopSourceSignal(CFRunLoopSourceRef source);
void CFRunLoopWakeUp(CFRunLoopRef loop);
void CFRunLoopSourceInvalidate(CFRunLoopSourceRef source);
void CFRelease(void* object);
CFBundleRef CFBundleGetMainBundle(void);
CFURLRef CFBundleCopyBundleURL(CFBundleRef bundle);
Boolean CFURLGetFileSystemRepresentation(CFURLRef url, Boolean resolve, UInt8* buffer, long length);

#endif
