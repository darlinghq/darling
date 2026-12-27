// Copyright (C) 2026 Lubos Dolezel
// A freestanding ppc program on the emulation layer of libsystem_kernel (no dyld): Darwin system calls (stat, pipe,
// socketpair, the socket calls that pass addresses, lengths and option values through pointers, the calls that take
// I/O vectors, and poll and the ioctls with an int argument among them), darlingserver RPC and Mach messages through
// it, and a MIG reply with out-of-line memory.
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
extern long sys_socket(int domain, int type, int protocol);
extern long sys_bind(int fd, const void* name, int socklen);
extern long sys_listen(int fd, int backlog);
extern long sys_connect_nocancel(int fd, const void* name, int socklen);
extern long sys_accept_nocancel(int fd, void* from, int* socklen);
extern long sys_getsockname(int fd, void* asa, int* socklen);
extern long sys_getpeername(int fd, void* asa, int* socklen);
extern long sys_getsockopt(int fd, int level, int optname, void* optval, int* optlen);
extern long sys_setsockopt(int fd, int level, int optname, const void* optval, int optlen);
extern long sys_sendto_nocancel(int fd, const void* buffer, unsigned long length, int flags, const void* to, int tolen);
extern long sys_recvfrom_nocancel(int fd, void* buf, unsigned long len, int flags, void* from, int* socklen);
extern long sys_poll(void* fds, unsigned int nfds, int timeout);
extern long sys_munmap(void* addr, unsigned long len);
extern long sys_mprotect(void* addr, unsigned long len, int prot);
extern void* sys_mmap(void* start, unsigned long len, int prot, int flags, int fd, long long pos);
extern long sys_select(int nfds, void* rfds, void* wfds, void* efds, void* timeout);
extern long sys_pselect(int nfds, void* rfds, void* wfds, void* efds, const void* timeout, const void* mask);
extern long sys_ioctl(int fd, int cmd, void* arg);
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

// Darwin's struct sockaddr_in
struct darwin_sockaddr_in
{
	uint8_t sin_len, sin_family;
	uint16_t sin_port;
	uint32_t sin_addr;
	uint8_t sin_zero[8];
};
#define DARWIN_AF_INET 2
#define DARWIN_SOL_SOCKET 0xffff
#define DARWIN_SO_RCVBUF 0x1002
#define DARWIN_SO_TYPE 0x1008
#define DARWIN_SO_ERROR 0x1007
#define LOOPBACK 0x7f000001 // network byte order is the ppc's

static void socket_calls(void);
static void poll_and_ioctl(void);
static void select_calls(void);
static void jit_protection(const char** envp);

// Darwin's fd_set (FD_SETSIZE 1024): 32-bit words, descriptor n being bit n % 32 of word n / 32
struct darwin_fdset
{
	uint32_t bits[32];
};
#define FD_SET_BIT(set, n) ((set).bits[(n) / 32] |= 1u << ((n) % 32))
#define FD_TEST_BIT(set, n) (((set).bits[(n) / 32] >> ((n) % 32)) & 1)

// Darwin's struct pollfd and the ioctls with an int argument
struct darwin_pollfd
{
	int fd;
	short events, revents;
};
#define DARWIN_POLLIN 0x0001
#define DARWIN_POLLOUT 0x0004
#define DARWIN_POLLNVAL 0x0020
#define DARWIN_FIONREAD 0x4004667f
#define DARWIN_FIONBIO 0x8004667e

extern long sys_readv_nocancel(int fd, void* iov, unsigned int count);
extern long sys_writev_nocancel(int fd, const void* iov, unsigned int count);
extern long sys_preadv_nocancel(int fd, void* iov, unsigned int count, long long offset);
extern long sys_pwritev_nocancel(int fd, const void* iov, unsigned int count, long long offset);
extern long sys_sendmsg_nocancel(int fd, const void* msg, int flags);
extern long sys_recvmsg_nocancel(int fd, void* msg, int flags);
extern long sys_open_nocancel(const char* path, int flags, unsigned int mode);
extern long sys_unlink(const char* path);
extern long sys_close_nocancel(int fd);

// Darwin's struct iovec and struct msghdr
struct darwin_iovec
{
	void* iov_base;
	unsigned long iov_len;
};
struct darwin_msghdr
{
	void* msg_name;
	uint32_t msg_namelen;
	struct darwin_iovec* msg_iov;
	int msg_iovlen;
	void* msg_control;
	uint32_t msg_controllen;
	int msg_flags;
};
#define DARWIN_EINVAL 22
#define DARWIN_O_RDWR 0x2
#define DARWIN_O_CREAT 0x200
#define DARWIN_O_TRUNC 0x400
// more vectors than are converted on the stack
#define MANY_VECTORS 40

static void iovec_calls(void);
static void byte_order_calls(void);
static void layout_calls(void);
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
	socket_calls();
	poll_and_ioctl();
	select_calls();
	jit_protection(envp);
	iovec_calls();
	byte_order_calls();
	layout_calls();

	// stat (the struct with a 32-bit inode number) and stat64: st_mode is at offset 8 and 4, st_size at 48 and 60
	static const char lib[] = "/usr/lib/libSystem.B.dylib";
	uint32_t st[36];
	memset(st, 0xff, sizeof(st));
	long sr = ppc_kernel_bsd(188 /* SYS_stat */, (long) lib, (long) st, 0);
	CHECK(sr == 0 && (((uint16_t*) st)[4] & 0170000) == 0100000 && st[13] > 0);
	memset(st, 0xff, sizeof(st));
	sr = ppc_kernel_bsd(338 /* SYS_stat64 */, (long) lib, (long) st, 0);
	CHECK(sr == 0 && (((uint16_t*) st)[2] & 0170000) == 0100000 && st[15] == 0 && st[16] > 0);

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

extern long sys_getrusage(int who, void* usage);
extern long sys_getgroups(unsigned int size, int* gidset);
extern long sys_sigprocmask(int how, const uint32_t* set, uint32_t* oldset);
extern long sys_sigpending(uint32_t* set);
extern long sys_kill(int pid, int signum, int posix);
extern long sys_sendfile(int fd, int socket, long long offset, long long* nbytes, void* hdtr, int flags);
extern long sys_write_nocancel(int fd, const void* buf, unsigned long len);

#define DARWIN_TIOCPTYGRANT 0x20007454
#define DARWIN_TIOCPTYUNLK 0x20007452
#define DARWIN_TIOCPTYGNAME 0x40807453
#define DARWIN_SIGUSR1 30
#define DARWIN_SIG_BLOCK 1
#define DARWIN_SOL_SOCKET_LEVEL 0xffff
#define DARWIN_SCM_RIGHTS 1

// Integers that the kernel (or darlingserver) stores through pointers or in structures, which the emulation layer has
// to convert from and to the guest's byte order: the pseudo-terminal number, resource usage, the group list, a pending
// signal mask, sendfile's offset and the descriptors of SCM_RIGHTS. Each is checked with a value that is wrong when
// read in the other order.
static void byte_order_calls(void)
{
	// a pseudo-terminal number other than 0 (the second master): the name that TIOCPTYGNAME builds from TIOCGPTN opens
	int masters[2] = { -1, -1 };
	for (int i = 0; i < 2; i++)
	{
		masters[i] = (int) sys_open_nocancel("/dev/ptmx", DARWIN_O_RDWR, 0);
		CHECK(masters[i] >= 0);
		if (masters[i] < 0)
			continue;
		char name[128] = { 0 };
		CHECK(sys_ioctl(masters[i], DARWIN_TIOCPTYGRANT, NULL) == 0);
		CHECK(sys_ioctl(masters[i], DARWIN_TIOCPTYUNLK, NULL) == 0);
		CHECK(sys_ioctl(masters[i], DARWIN_TIOCPTYGNAME, name) == 0 && strncmp(name, "/dev/pts/", 9) == 0);
		// O_NOCTTY: the slave must not become the controlling terminal, or closing the master hangs the program up
		int slave = (int) sys_open_nocancel(name, DARWIN_O_RDWR | 0x20000 /* O_NOCTTY */, 0);
		CHECK(slave >= 0);
		if (slave >= 0)
			sys_close_nocancel(slave);
	}
	for (int i = 0; i < 2; i++)
		if (masters[i] >= 0)
			sys_close_nocancel(masters[i]);

	// the resource usage of the process: a few KB of resident memory and a short run time, not byte-swapped values
	struct { int32_t utime_sec, utime_usec, stime_sec, stime_usec; int32_t maxrss; int32_t rest[13]; } ru;
	memset(&ru, 0, sizeof(ru));
	CHECK(sys_getrusage(0 /* RUSAGE_SELF */, &ru) == 0);
	CHECK(ru.maxrss > 0 && ru.maxrss < 0x10000000 && ru.utime_sec >= 0 && ru.utime_sec < 100000);

	// the group ids: all of them small
	int gids[16];
	long ngroups = sys_getgroups(16, gids);
	CHECK(ngroups >= 0 && ngroups <= 16);
	for (long i = 0; i < ngroups; i++)
		CHECK(gids[i] >= 0 && gids[i] < 0x1000000);

	// a blocked signal sent to the process is pending: bit 29 of the 32-bit mask
	uint32_t block = 1u << (DARWIN_SIGUSR1 - 1), pending = 0;
	CHECK(sys_sigprocmask(DARWIN_SIG_BLOCK, &block, NULL) == 0);
	CHECK(sys_kill((int) ppc_kernel_bsd(20 /* SYS_getpid */, 0, 0, 0), DARWIN_SIGUSR1, 1) == 0);
	CHECK(sys_sigpending(&pending) == 0 && pending == block);

	// sendfile from an offset: the bytes after it reach the socket, and the count that comes back is right
	int sv[2] = { -1, -1 };
	CHECK(sys_socketpair(1, 1, 0, sv) == 0);
	static const char path[] = "/tmp/ppc-kernel-sendfile.txt";
	int file = (int) sys_open_nocancel(path, DARWIN_O_RDWR | DARWIN_O_CREAT | DARWIN_O_TRUNC, 0600);
	CHECK(file >= 0);
	CHECK(sys_write_nocancel(file, "hello world", 11) == 11);
	long long sent = 0;
	CHECK(sys_sendfile(file, sv[0], 6, &sent, NULL, 0) == 0 && sent == 5);
	char got[8] = { 0 };
	CHECK(sys_read(sv[1], got, 5) == 5 && memcmp(got, "world", 5) == 0);
	sys_close_nocancel(file);
	sys_unlink(path);

	// a descriptor in a control message: a pipe's read end arrives as a descriptor that reads what was written
	int pfd[2];
	CHECK(__pipe(pfd) == 0);
	CHECK(ppc_kernel_bsd(4, pfd[1], (long) "rights", 6) == 6);
	struct { uint32_t len; int level, type; int fd; } cm = { 16, DARWIN_SOL_SOCKET_LEVEL, DARWIN_SCM_RIGHTS, pfd[0] };
	char byte = 'x';
	struct darwin_iovec iov = { &byte, 1 };
	struct darwin_msghdr mh;
	memset(&mh, 0, sizeof(mh));
	mh.msg_iov = &iov;
	mh.msg_iovlen = 1;
	mh.msg_control = &cm;
	mh.msg_controllen = sizeof(cm);
	CHECK(sys_sendmsg_nocancel(sv[0], &mh, 0) == 1);
	struct { uint32_t len; int level, type; int fd; } rcm;
	memset(&rcm, 0, sizeof(rcm));
	byte = 0;
	memset(&mh, 0, sizeof(mh));
	mh.msg_iov = &iov;
	mh.msg_iovlen = 1;
	mh.msg_control = &rcm;
	mh.msg_controllen = sizeof(rcm);
	CHECK(sys_recvmsg_nocancel(sv[1], &mh, 0) == 1 && byte == 'x');
	CHECK(rcm.len == 16 && rcm.level == DARWIN_SOL_SOCKET_LEVEL && rcm.type == DARWIN_SCM_RIGHTS);
	CHECK(rcm.fd >= 0 && rcm.fd < 4096);
	char rbuf[8] = { 0 };
	CHECK(sys_read(rcm.fd, rbuf, 6) == 6 && memcmp(rbuf, "rights", 6) == 0);
	sys_close_nocancel(rcm.fd);
	sys_close_nocancel(pfd[0]);
	sys_close_nocancel(pfd[1]);
	sys_close_nocancel(sv[0]);
	sys_close_nocancel(sv[1]);
}

extern long sys_getattrlist(const char* path, void* alist, void* buf, unsigned long size, unsigned long options);
extern kern_return_t _kernelrpc_mach_port_get_attributes_impl(mach_port_name_t, mach_port_name_t, int, int*, mach_msg_type_number_t*);

// Structures of the kernel and of darlingserver that hold more than bytes: the creation time that getattrlist gets from
// statx (seconds as a 64-bit integer), the receive status of a port, and the scope of an IPv6 address
static void layout_calls(void)
{
	// the creation time of a file made just now: seconds that are close to the current time, in a 32-bit timespec
	static const char path[] = "/tmp/ppc-kernel-crtime.txt";
	int file = (int) sys_open_nocancel(path, DARWIN_O_RDWR | DARWIN_O_CREAT | DARWIN_O_TRUNC, 0600);
	CHECK(file >= 0);
	struct { uint16_t count, reserved; uint32_t common, vol, dir, file, fork; } al = { 5, 0, 0x200 /* ATTR_CMN_CRTIME */, 0, 0, 0, 0 };
	struct { uint32_t length; int32_t sec, nsec; } crtime;
	memset(&crtime, 0, sizeof(crtime));
	struct { long sec, nsec; } now = { 0, 0 };
	clock_gettime(0 /* CLOCK_REALTIME */, &now);
	long ar = sys_getattrlist(path, &al, &crtime, sizeof(crtime), 0);
	CHECK(ar == 0 && crtime.length == sizeof(crtime));
	CHECK(crtime.sec > now.sec - 600 && crtime.sec <= now.sec + 5 && crtime.nsec >= 0 && crtime.nsec < 1000000000);
	sys_close_nocancel(file);
	sys_unlink(path);

	// the receive status of a new port: the default queue limit (5), and no messages
	mach_port_name_t task = (mach_port_name_t) ppc_kernel_mach(-28 /* task_self_trap */, 0, 0, 0);
	mach_port_name_t port = 0;
	CHECK(_kernelrpc_mach_port_allocate_trap_impl(task, MACH_PORT_RIGHT_RECEIVE, &port) == KERN_SUCCESS);
	int status[16];
	memset(status, 0, sizeof(status));
	mach_msg_type_number_t count = 16;
	CHECK(_kernelrpc_mach_port_get_attributes_impl(task, port, MACH_PORT_RECEIVE_STATUS, status, &count) == KERN_SUCCESS);
	// mach_port_status_t: pset, seqno, mscount, qlimit, msgcount, sorights, srights, pdrequest, nsrequest, flags
	CHECK(count == 10 && status[3] == 5 && status[4] == 0 && status[1] == 0);

}

// The socket calls whose addresses (with a 16-bit family in the kernel's byte order), lengths and option values pass
// through pointers: each length and value has to read back as it does on Darwin
static void socket_calls(void)
{
	struct darwin_sockaddr_in sin, peer, local;
	int len, plen, value, vlen;
	char buf[4];

	// bind and getsockname: the family the kernel reads and the length it reads and writes
	long s = sys_socket(DARWIN_AF_INET, 1 /* SOCK_STREAM */, 0);
	CHECK(s >= 0 && s < 4096);
	memset(&sin, 0, sizeof(sin));
	sin.sin_len = sizeof(sin);
	sin.sin_family = DARWIN_AF_INET;
	sin.sin_addr = LOOPBACK;
	CHECK(sys_bind(s, &sin, sizeof(sin)) == 0);
	memset(&local, 0xff, sizeof(local));
	len = sizeof(local);
	CHECK(sys_getsockname(s, &local, &len) == 0);
	CHECK(len == sizeof(local) && local.sin_len == sizeof(local) && local.sin_family == DARWIN_AF_INET);
	CHECK(local.sin_addr == LOOPBACK && local.sin_port != 0);
	CHECK(sys_listen(s, 1) == 0);

	// connect, accept and getpeername
	long c = sys_socket(DARWIN_AF_INET, 1, 0);
	CHECK(c >= 0 && sys_connect_nocancel(c, &local, sizeof(local)) == 0);
	memset(&peer, 0xff, sizeof(peer));
	plen = sizeof(peer);
	long a = sys_accept_nocancel(s, &peer, &plen);
	CHECK(a >= 0 && a < 4096);
	CHECK(plen == sizeof(peer) && peer.sin_family == DARWIN_AF_INET && peer.sin_addr == LOOPBACK && peer.sin_port != 0);
	memset(&sin, 0xff, sizeof(sin));
	len = sizeof(sin);
	CHECK(sys_getpeername(c, &sin, &len) == 0);
	CHECK(len == sizeof(sin) && sin.sin_family == DARWIN_AF_INET && sin.sin_port == local.sin_port);
	// a shorter buffer: the full length is reported, as on Darwin
	len = 4;
	CHECK(sys_getpeername(c, &sin, &len) == 0 && len == sizeof(sin));
	// the accepted socket's peer is the connecting one
	memset(&sin, 0xff, sizeof(sin));
	len = sizeof(sin);
	CHECK(sys_getpeername(a, &sin, &len) == 0 && len == sizeof(sin) && sin.sin_port == peer.sin_port);
	CHECK(ppc_kernel_bsd(4, c, (long) "ij", 2) == 2);
	CHECK(sys_read(a, buf, 2) == 2 && buf[0] == 'i' && buf[1] == 'j');

	// getsockopt and setsockopt: integer values and their lengths
	value = -1;
	vlen = sizeof(value);
	CHECK(sys_getsockopt(c, DARWIN_SOL_SOCKET, DARWIN_SO_TYPE, &value, &vlen) == 0 && value == 1 && vlen == sizeof(value));
	value = -1;
	vlen = sizeof(value);
	CHECK(sys_getsockopt(c, DARWIN_SOL_SOCKET, DARWIN_SO_ERROR, &value, &vlen) == 0 && value == 0 && vlen == sizeof(value));
	value = 65536;
	CHECK(sys_setsockopt(c, DARWIN_SOL_SOCKET, DARWIN_SO_RCVBUF, &value, sizeof(value)) == 0 && value == 65536);
	value = 0;
	vlen = sizeof(value);
	// Linux reports twice the size that was set
	CHECK(sys_getsockopt(c, DARWIN_SOL_SOCKET, DARWIN_SO_RCVBUF, &value, &vlen) == 0 && value >= 65536 && value <= 4 * 65536);
	static const int nodelay = 1; // read-only memory: the value is converted in a copy
	CHECK(sys_setsockopt(c, 6 /* IPPROTO_TCP */, 1 /* TCP_NODELAY */, &nodelay, sizeof(nodelay)) == 0);
	value = 0;
	vlen = sizeof(value);
	CHECK(sys_getsockopt(c, 6, 1, &value, &vlen) == 0 && value != 0 && vlen == sizeof(value));

	// sendto and recvfrom: the sender's address and its length
	long u1 = sys_socket(DARWIN_AF_INET, 2 /* SOCK_DGRAM */, 0), u2 = sys_socket(DARWIN_AF_INET, 2, 0);
	CHECK(u1 >= 0 && u2 >= 0);
	memset(&sin, 0, sizeof(sin));
	sin.sin_len = sizeof(sin);
	sin.sin_family = DARWIN_AF_INET;
	sin.sin_addr = LOOPBACK;
	CHECK(sys_bind(u1, &sin, sizeof(sin)) == 0 && sys_bind(u2, &sin, sizeof(sin)) == 0);
	len = sizeof(local);
	CHECK(sys_getsockname(u1, &local, &len) == 0 && len == sizeof(local));
	len = sizeof(sin);
	CHECK(sys_getsockname(u2, &sin, &len) == 0 && len == sizeof(sin));
	CHECK(sys_sendto_nocancel(u2, "kl", 2, 0, &local, sizeof(local)) == 2);
	memset(&peer, 0xff, sizeof(peer));
	plen = sizeof(peer);
	CHECK(sys_recvfrom_nocancel(u1, buf, sizeof(buf), 0, &peer, &plen) == 2 && buf[0] == 'k' && buf[1] == 'l');
	CHECK(plen == sizeof(peer) && peer.sin_family == DARWIN_AF_INET && peer.sin_port == sin.sin_port && peer.sin_addr == LOOPBACK);
}

// The calls that take I/O vectors (readv, writev, preadv, pwritev and the msg_iov of sendmsg and recvmsg): the data
// has to land where each vector points, in the order of the vectors, as on Darwin
static void iovec_calls(void)
{
	char a[4], b[4], c[8], big[MANY_VECTORS];
	struct darwin_iovec iov[MANY_VECTORS];
	int fds[2] = { -1, -1 };

	// writev and readv on a pipe, with vectors of different lengths
	CHECK(__pipe(fds) == 0 && fds[0] >= 0 && fds[1] >= 0);
	iov[0] = (struct darwin_iovec) { "ab", 2 };
	iov[1] = (struct darwin_iovec) { "cde", 3 };
	iov[2] = (struct darwin_iovec) { "f", 1 };
	CHECK(sys_writev_nocancel(fds[1], iov, 3) == 6);
	memset(a, 0, sizeof(a));
	memset(b, 0, sizeof(b));
	iov[0] = (struct darwin_iovec) { a, 4 };
	iov[1] = (struct darwin_iovec) { b, 2 };
	CHECK(sys_readv_nocancel(fds[0], iov, 2) == 6);
	CHECK(memcmp(a, "abcd", 4) == 0 && memcmp(b, "ef", 2) == 0);

	// more vectors, one byte each
	for (int i = 0; i < MANY_VECTORS; i++)
	{
		big[i] = 'A' + i;
		iov[i] = (struct darwin_iovec) { &big[i], 1 };
	}
	CHECK(sys_writev_nocancel(fds[1], iov, MANY_VECTORS) == MANY_VECTORS);
	char back[MANY_VECTORS];
	memset(back, 0, sizeof(back));
	for (int i = 0; i < MANY_VECTORS; i++)
		iov[i] = (struct darwin_iovec) { &back[MANY_VECTORS - 1 - i], 1 };
	CHECK(sys_readv_nocancel(fds[0], iov, MANY_VECTORS) == MANY_VECTORS);
	CHECK(back[MANY_VECTORS - 1] == 'A' && back[0] == 'A' + MANY_VECTORS - 1);

	// no vectors, and more than IOV_MAX (1024)
	CHECK(sys_writev_nocancel(fds[1], iov, 0) == 0);
	CHECK(sys_writev_nocancel(fds[1], iov, 1025) == -DARWIN_EINVAL);
	CHECK(sys_readv_nocancel(fds[0], iov, 1025) == -DARWIN_EINVAL);
	sys_close_nocancel(fds[0]);
	sys_close_nocancel(fds[1]);

	// pwritev and preadv on a file, at an offset
	static const char path[] = "/tmp/ppc-kernel-iovec";
	long f = sys_open_nocancel(path, DARWIN_O_RDWR | DARWIN_O_CREAT | DARWIN_O_TRUNC, 0600);
	CHECK(f >= 0);
	iov[0] = (struct darwin_iovec) { "mn", 2 };
	iov[1] = (struct darwin_iovec) { "op", 2 };
	CHECK(sys_pwritev_nocancel(f, iov, 2, 4) == 4);
	memset(c, 'x', sizeof(c));
	iov[0] = (struct darwin_iovec) { c, 5 };
	iov[1] = (struct darwin_iovec) { b, 3 };
	CHECK(sys_preadv_nocancel(f, iov, 2, 0) == 8);
	CHECK(c[0] == 0 && c[3] == 0 && c[4] == 'm' && memcmp(b, "nop", 3) == 0);
	sys_close_nocancel(f);
	sys_unlink(path);

	// sendmsg and recvmsg on a datagram socket pair: the vectors of the message
	int sv[2] = { -1, -1 };
	CHECK(sys_socketpair(1 /* AF_UNIX */, 2 /* SOCK_DGRAM */, 0, sv) == 0);
	struct darwin_msghdr msg;
	memset(&msg, 0, sizeof(msg));
	iov[0] = (struct darwin_iovec) { "qr", 2 };
	iov[1] = (struct darwin_iovec) { "stu", 3 };
	msg.msg_iov = iov;
	msg.msg_iovlen = 2;
	CHECK(sys_sendmsg_nocancel(sv[1], &msg, 0) == 5);
	memset(a, 0, sizeof(a));
	memset(b, 0, sizeof(b));
	memset(&msg, 0xff, sizeof(msg));
	msg.msg_name = 0;
	msg.msg_control = 0;
	iov[0] = (struct darwin_iovec) { a, 1 };
	iov[1] = (struct darwin_iovec) { b, 4 };
	msg.msg_iov = iov;
	msg.msg_iovlen = 2;
	CHECK(sys_recvmsg_nocancel(sv[0], &msg, 0) == 5);
	CHECK(a[0] == 'q' && memcmp(b, "rstu", 4) == 0 && msg.msg_flags == 0);

	// a message with more vectors
	for (int i = 0; i < MANY_VECTORS; i++)
		iov[i] = (struct darwin_iovec) { &big[i], 1 };
	memset(&msg, 0, sizeof(msg));
	msg.msg_iov = iov;
	msg.msg_iovlen = MANY_VECTORS;
	CHECK(sys_sendmsg_nocancel(sv[1], &msg, 0) == MANY_VECTORS);
	memset(back, 0, sizeof(back));
	for (int i = 0; i < MANY_VECTORS; i++)
		iov[i] = (struct darwin_iovec) { &back[i], 1 };
	CHECK(sys_recvmsg_nocancel(sv[0], &msg, 0) == MANY_VECTORS);
	CHECK(memcmp(back, big, MANY_VECTORS) == 0);
	sys_close_nocancel(sv[0]);
	sys_close_nocancel(sv[1]);
}

// poll() with an array of struct pollfd and the ioctls whose argument is an int: the kernel reads the descriptors and
// events and writes the returned events and the count, and each has to read back as it does on Darwin
static void poll_and_ioctl(void)
{
	int fds[2];
	CHECK(__pipe(fds) == 0);
	CHECK(ppc_kernel_bsd(4, fds[1], (long) "xyz", 3) == 3);

	struct darwin_pollfd p[3] = {
		{ fds[0], DARWIN_POLLIN, 0x5555 },
		{ fds[1], DARWIN_POLLOUT, 0x5555 },
		{ 4000, DARWIN_POLLIN, 0x5555 }, // not open
	};
	CHECK(sys_poll(p, 3, 1000) == 3);
	CHECK(p[0].fd == fds[0] && p[0].events == DARWIN_POLLIN && p[0].revents == DARWIN_POLLIN);
	CHECK(p[1].fd == fds[1] && p[1].events == DARWIN_POLLOUT && p[1].revents == DARWIN_POLLOUT);
	CHECK(p[2].fd == 4000 && p[2].revents == DARWIN_POLLNVAL);
	// nothing to read on the write end: a timeout, with no events
	struct darwin_pollfd w = { fds[1], DARWIN_POLLIN, 0x5555 };
	CHECK(sys_poll(&w, 1, 10) == 0 && w.fd == fds[1] && w.events == DARWIN_POLLIN && w.revents == 0);

	int count = -1;
	CHECK(sys_ioctl(fds[0], DARWIN_FIONREAD, &count) == 0 && count == 3);
	// non-blocking reads: an empty pipe fails with EAGAIN instead of blocking
	int on = 1;
	char buf[4];
	CHECK(sys_ioctl(fds[0], DARWIN_FIONBIO, &on) == 0 && on == 1);
	CHECK(sys_read(fds[0], buf, 4) == 3);
	CHECK(sys_read(fds[0], buf, 4) == -35 /* EAGAIN */);
}

// select() and pselect() with fd_set words, a timeval and a timespec, and a signal mask: the kernel reads the sets and
// writes the ready descriptors back, each word of which has to read as it does on Darwin (a descriptor of the second
// and third word among them)
static void select_calls(void)
{
	int fds[2];
	CHECK(__pipe(fds) == 0);
	CHECK(ppc_kernel_bsd(4, fds[1], (long) "xyz", 3) == 3);
	int high = (int) ppc_kernel_bsd(90 /* SYS_dup2 */, fds[0], 70, 0);
	CHECK(high == 70);

	struct darwin_fdset r = { { 0 } }, w = { { 0 } };
	struct { int32_t tv_sec; int32_t tv_usec; } tv = { 1, 0 };
	FD_SET_BIT(r, fds[0]);
	FD_SET_BIT(r, high);
	FD_SET_BIT(w, fds[1]);
	CHECK(sys_select(high + 1, &r, &w, NULL, &tv) == 3);
	CHECK(FD_TEST_BIT(r, fds[0]) && FD_TEST_BIT(r, high) && FD_TEST_BIT(w, fds[1]));
	CHECK(r.bits[0] == (1u << fds[0]) && r.bits[2] == (1u << (high - 64)) && r.bits[1] == 0);

	// nothing to read on the write end: a timeout that clears the set
	memset(&r, 0, sizeof(r));
	FD_SET_BIT(r, fds[1]);
	tv.tv_sec = 0;
	tv.tv_usec = 10000;
	CHECK(sys_select(fds[1] + 1, &r, NULL, NULL, &tv) == 0);
	CHECK(!FD_TEST_BIT(r, fds[1]));

	// a descriptor that is not open: EBADF
	memset(&r, 0, sizeof(r));
	FD_SET_BIT(r, 500);
	tv.tv_usec = 0;
	CHECK(sys_select(501, &r, NULL, NULL, &tv) == -9 /* EBADF */);

	// pselect with a timespec and an empty signal mask
	struct { int32_t tv_sec; int32_t tv_nsec; } ts = { 0, 10000000 };
	uint32_t mask = 0;
	memset(&r, 0, sizeof(r));
	memset(&w, 0, sizeof(w));
	FD_SET_BIT(r, fds[0]);
	FD_SET_BIT(r, high);
	FD_SET_BIT(w, fds[1]);
	CHECK(sys_pselect(high + 1, &r, &w, NULL, &ts, &mask) == 3);
	CHECK(r.bits[0] == (1u << fds[0]) && r.bits[2] == (1u << (high - 64)) && FD_TEST_BIT(w, fds[1]));
	memset(&r, 0, sizeof(r));
	FD_SET_BIT(r, fds[1]);
	CHECK(sys_pselect(fds[1] + 1, &r, NULL, NULL, &ts, NULL) == 0 && !FD_TEST_BIT(r, fds[1]));

	sys_close_nocancel(high);
	sys_close_nocancel(fds[0]);
	sys_close_nocancel(fds[1]);
}

// ppc_kernel_count (start.s): a loop of n times eight additions, in this program's read-only text, and between
// ppc_kernel_count_begin and ppc_kernel_count_end
extern long ppc_kernel_count(long n);
extern char ppc_kernel_count_begin[], ppc_kernel_count_end[];

static long long count_time_ns(long (*loop)(long), long n)
{
	struct { long s, ns; } t0, t1;
	long long best = -1;
	for (int run = 0; run < 3; run++) {
		clock_gettime(1, &t0);
		CHECK(loop(n) == n * 8);
		clock_gettime(1, &t1);
		long long ns = (t1.s - t0.s) * 1000000000LL + (t1.ns - t0.ns);
		if (best < 0 || ns < best)
			best = ns;
	}
	return best;
}

// The core that runs the program skips the check that a block of code did not change for the code of pages it is told
// are read-only: the text of this program (its protection comes from the loader) and a page the program maps and then
// makes read-only. The same loop in a page that stays writable is checked each time it runs, which takes it about twice
// as long or more on the JIT core, so it must not run as fast as the loop in the text. The other cores do not check
// anything, and the loops take the same time.
static void jit_protection(const char** envp)
{
	int jit = 0;
	for (int i = 0; envp[i]; i++)
		if (strcmp(envp[i], "DARLING_PPC_CORE=jit") == 0)
			jit = 1;

	const unsigned long size = ppc_kernel_count_end - ppc_kernel_count_begin;
	// PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON
	char* page = sys_mmap(NULL, 4096, 7, 0x1002, -1, 0);
	if ((unsigned long) page > (unsigned long) -4096)
		__simple_printf("ppc-kernel: mmap failed with %d\n", (int) (long) page);
	CHECK((unsigned long) page < (unsigned long) -4096 && size <= 4096);
	if ((unsigned long) page >= (unsigned long) -4096)
		return;
	memcpy(page, ppc_kernel_count_begin, size);
	// the instruction cache of the program's own writes: dcbst, sync, icbi, isync for each cache line
	for (unsigned long off = 0; off < size; off += 32) {
		__asm__ volatile ("dcbst 0, %0; sync; icbi 0, %0; sync; isync" : : "r" (page + off) : "memory");
	}
	const long n = 3000000;
	long (*writable)(long) = (long (*)(long)) page;
	CHECK(writable(4) == 32);
	long long in_text = count_time_ns(ppc_kernel_count, n);
	long long in_writable = count_time_ns(writable, n);
	// the same page made read-only is as fast as the text
	CHECK(sys_mprotect(page, 4096, 5) == 0);
	long long in_read_only = count_time_ns(writable, n);
	__simple_printf("ppc-kernel: loop in text %d us, in a writable page %d us, in a read-only page %d us\n",
		(int) (in_text / 1000), (int) (in_writable / 1000), (int) (in_read_only / 1000));
	if (jit) {
		CHECK(in_writable * 2 > in_text * 3);
		CHECK(in_read_only * 3 < in_writable * 2);
	}
	sys_munmap(page, 4096);
}
