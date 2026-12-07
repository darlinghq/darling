// Copyright (C) 2026 Lubos Dolezel
// A freestanding ppc program on the emulation layer of libsystem_kernel (no dyld): Darwin system calls (stat, pipe
// and socketpair among them), darlingserver RPC and Mach messages through it, and a MIG reply with out-of-line memory.
#include <stdint.h>
#include <string.h>
#include <mach/message.h>
#include <mach/port.h>

struct elf_calls;
extern struct elf_calls* _elfcalls;
extern void mach_driver_init(const char** applep);
extern unsigned long long __simple_atoi16(const char*, const char**);
extern int __simple_printf(const char*, ...);
long ppc_kernel_bsd(long nr, long a1, long a2, long a3);
long ppc_kernel_mach(long nr, long a1, long a2, long a3);
extern long sys_pipe(int fd[2]);
extern long sys_socketpair(int domain, int type, int protocol, int sv[2]);
extern int __pipe(int fd[2]);
extern long sys_read(int, void*, int);
extern long sys_exit(int);
extern int clock_gettime(int, void*);
extern mach_msg_return_t mach_msg_overwrite_trap_impl(mach_msg_header_t*, mach_msg_option_t, mach_msg_size_t,
	mach_msg_size_t, mach_port_name_t, mach_msg_timeout_t, mach_port_name_t, mach_msg_header_t*, mach_msg_size_t);
extern kern_return_t _kernelrpc_mach_port_allocate_trap_impl(mach_port_name_t, mach_port_right_t, mach_port_name_t*);
extern kern_return_t mach_port_get_refs(mach_port_name_t, mach_port_name_t, mach_port_right_t, mach_port_urefs_t*);
extern kern_return_t mach_port_set_context(mach_port_name_t, mach_port_name_t, mach_port_context_t);
extern kern_return_t mach_port_get_context(mach_port_name_t, mach_port_name_t, mach_port_context_t*);
extern mach_port_t mach_task_self_;
extern kern_return_t _kernelrpc_mach_port_insert_right_trap_impl(mach_port_name_t, mach_port_name_t, mach_port_name_t, mach_msg_type_name_t);
extern kern_return_t mach_port_names(mach_port_name_t, mach_port_name_t**, mach_msg_type_number_t*, mach_port_type_t**,
	mach_msg_type_number_t*);

static int fails;
// the thread's TSD, which libpthread sets up in a program with libSystem
static void* tsd[256];
extern void sys_thread_set_tsd_base(void* base, int unk);
#define CHECK(x) do { if (!(x)) { __simple_printf("FAIL %d: %s\n", __LINE__, #x); fails++; } } while (0)

void ppc_kernel_main(int argc, const char** argv, const char** envp, const char** applep)
{
	for (int i = 0; applep[i]; i++)
		if (strncmp(applep[i], "elf_calls=", 10) == 0)
			_elfcalls = (struct elf_calls*) (unsigned long) __simple_atoi16(applep[i] + 10, NULL);
	mach_driver_init(applep);

	// the base is read back from SPR 259, as os/tsd.h reads it
	sys_thread_set_tsd_base(tsd, 0);
	void* base;
	__asm__ volatile ("mfspr %0, 259" : "=r" (base));
	CHECK(base == tsd);

	static const char hello[] = "ppc-kernel: BSD write through the dispatcher\n";
	CHECK(ppc_kernel_bsd(4 /* SYS_write */, 1, (long) hello, sizeof(hello) - 1) == sizeof(hello) - 1);
	CHECK(ppc_kernel_bsd(20 /* SYS_getpid */, 0, 0, 0) > 1);

	int fds[2] = { -1, -1 };
	// the pipe call returns the read end, as Darwin's does
	long pr = sys_pipe(fds);
	CHECK(pr == fds[0] && fds[0] >= 0 && fds[0] < 4096 && fds[1] >= 0 && fds[1] < 4096 && fds[0] != fds[1]);
	CHECK(ppc_kernel_bsd(4, fds[1], (long) "ab", 2) == 2);
	char buf[4] = { 0 };
	CHECK(sys_read(fds[0], buf, 2) == 2 && buf[0] == 'a' && buf[1] == 'b');
	// the pipe system call stub, which takes the write end from the second result register
	int sfds[2] = { -1, -1 };
	CHECK(__pipe(sfds) == 0 && sfds[0] >= 0 && sfds[1] >= 0 && sfds[0] != sfds[1]);
	CHECK(ppc_kernel_bsd(4, sfds[1], (long) "cd", 2) == 2);
	CHECK(sys_read(sfds[0], buf, 2) == 2 && buf[0] == 'c' && buf[1] == 'd');
	// socketpair: the two descriptors the kernel stores through the pointer
	int sv[2] = { -1, -1 };
	CHECK(sys_socketpair(1 /* AF_UNIX */, 1 /* SOCK_STREAM */, 0, sv) == 0 && sv[0] >= 0 && sv[0] < 4096 && sv[1] >= 0 && sv[1] < 4096);
	CHECK(ppc_kernel_bsd(4, sv[1], (long) "ef", 2) == 2);
	CHECK(sys_read(sv[0], buf, 2) == 2 && buf[0] == 'e' && buf[1] == 'f');

	// stat (the struct with a 32-bit inode number) and stat64: st_mode is at offset 8 and 4, st_size at 48 and 96
	static const char lib[] = "/usr/lib/libSystem.B.dylib";
	uint32_t st[36];
	memset(st, 0xff, sizeof(st));
	long sr = ppc_kernel_bsd(188 /* SYS_stat */, (long) lib, (long) st, 0);
	CHECK(sr == 0 && (((uint16_t*) st)[4] & 0170000) == 0100000 && st[13] > 0);
	memset(st, 0xff, sizeof(st));
	sr = ppc_kernel_bsd(338 /* SYS_stat64 */, (long) lib, (long) st, 0);
	CHECK(sr == 0 && (((uint16_t*) st)[2] & 0170000) == 0100000 && st[25] > 0);

	struct { long sec, nsec; } ts = { 0, 0 };
	CHECK(clock_gettime(1 /* CLOCK_MONOTONIC */, &ts) == 0 && ts.nsec >= 0 && ts.nsec < 1000000000 && ts.sec >= 0);

	mach_port_name_t task = (mach_port_name_t) ppc_kernel_mach(-28 /* task_self_trap */, 0, 0, 0);
	CHECK(task != 0 && task != (mach_port_name_t) -1 && task < 0x10000000);

	mach_port_name_t port = 0;
	kern_return_t kr = _kernelrpc_mach_port_allocate_trap_impl(task, MACH_PORT_RIGHT_RECEIVE, &port);
	CHECK(kr == KERN_SUCCESS);
	CHECK(port != 0 && port < 0x10000000);
	CHECK(_kernelrpc_mach_port_insert_right_trap_impl(task, port, port, MACH_MSG_TYPE_MAKE_SEND) == KERN_SUCCESS);

	// MIG calls to darlingserver: the request's integers and the reply's go through the NDR conversion
	mach_task_self_ = task;
	mach_port_urefs_t refs = 0;
	CHECK(mach_port_get_refs(task, port, MACH_PORT_RIGHT_SEND, &refs) == KERN_SUCCESS && refs == 1);
	mach_port_context_t context = 0;
	CHECK(mach_port_set_context(task, port, 0x1234abcd) == KERN_SUCCESS);
	CHECK(mach_port_get_context(task, port, &context) == KERN_SUCCESS && context == 0x1234abcd);

	// a reply with out-of-line memory, laid out for a 32-bit task: the task's port names and their types
	mach_port_name_t* names = NULL;
	mach_port_type_t* types = NULL;
	mach_msg_type_number_t name_count = 0, type_count = 0;
	CHECK(mach_port_names(task, &names, &name_count, &types, &type_count) == KERN_SUCCESS);
	CHECK(name_count == type_count && name_count >= 1 && name_count < 4096);
	int listed = 0;
	for (mach_msg_type_number_t i = 0; names && types && i < name_count; i++)
		if (names[i] == port && (types[i] & MACH_PORT_TYPE_RECEIVE))
			listed = 1;
	CHECK(listed);

	struct {
		mach_msg_header_t header;
		mach_msg_body_t body;
		mach_msg_port_descriptor_t desc;
		uint32_t payload[2];
	} msg;
	memset(&msg, 0, sizeof(msg));
	msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | MACH_MSGH_BITS_COMPLEX;
	msg.header.msgh_size = sizeof(msg);
	msg.header.msgh_remote_port = port;
	msg.header.msgh_id = 0x12345678;
	msg.body.msgh_descriptor_count = 1;
	msg.desc.name = task;
	msg.desc.disposition = MACH_MSG_TYPE_COPY_SEND;
	msg.desc.type = MACH_MSG_PORT_DESCRIPTOR;
	msg.payload[0] = 0xdeadbeef;
	msg.payload[1] = 7;
	kr = mach_msg_overwrite_trap_impl(&msg.header, MACH_SEND_MSG, sizeof(msg), 0, 0, 0, 0, NULL, 0);
	CHECK(kr == MACH_MSG_SUCCESS);
	CHECK(msg.header.msgh_id == 0x12345678 && msg.header.msgh_remote_port == port && msg.desc.name == task);

	struct {
		mach_msg_header_t header;
		mach_msg_body_t body;
		mach_msg_port_descriptor_t desc;
		uint32_t payload[2];
		mach_msg_max_trailer_t trailer;
	} rcv;
	memset(&rcv, 0, sizeof(rcv));
	CHECK(mach_msg_overwrite_trap_impl(&rcv.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(rcv), port, 1000, 0, NULL, 0) == MACH_MSG_SUCCESS);
	CHECK(rcv.header.msgh_id == 0x12345678);
	CHECK(rcv.header.msgh_size == sizeof(msg));
	CHECK(rcv.header.msgh_local_port == port);
	CHECK(rcv.body.msgh_descriptor_count == 1);
	CHECK(rcv.desc.type == MACH_MSG_PORT_DESCRIPTOR && rcv.desc.disposition == MACH_MSG_TYPE_PORT_SEND);
	CHECK(rcv.desc.name != 0 && rcv.desc.name < 0x10000000);
	CHECK(rcv.payload[0] == 0xdeadbeef && rcv.payload[1] == 7);
	CHECK(rcv.trailer.msgh_trailer_type == MACH_MSG_TRAILER_FORMAT_0 && rcv.trailer.msgh_trailer_size >= 8);

	__simple_printf("ppc-kernel: %s, %d failures\n", fails ? "FAIL" : "PASS", fails);
	sys_exit(fails ? 1 : 0);
}
