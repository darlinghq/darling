#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_syscall32.h"
#include "emu_abi32.h"
#include "emu_dlsym32.h"
#include "emu_elfcalls32.h"
#include "emu_guest_alloc32.h"
#include "emu_lowheap32.h"
#include "emu_syscall_shared.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/capability.h>
#include <linux/futex.h>
#include <linux/sem.h>
#include <linux/shm.h>
#include <net/if.h>
#include <pthread.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

// Guest addresses are host addresses zero-extended: the guest's memory lies below 4 GiB of this process
// (emu_guest_alloc32.c), so a guest pointer is passed to the host kernel as it is.
#define GPTR(a) ((void*)(uintptr_t)(a))
#define HPTR(p) ((long)(uintptr_t)(p))

typedef long (*sys32_fn)(struct emu_i386_state* state, const uint32_t a[6]);

struct sys32_entry {
	const char* name;
	sys32_fn fn;      // a call that converts structures or needs more than one host call
	int16_t host_nr;  // else the host syscall that takes the same arguments (-1: none; 0 is read on x86_64 hosts)
	int8_t buf, len;  // arguments (0 to 5) that give a buffer's address and length, which must lie below 4 GiB; -1: none
};

// A guest buffer must end at or below 4 GiB: a real i386 kernel stops there with EFAULT, while here the range goes
// on into the host's own memory, which the kernel would then read or write for the guest.
static int guest_range_ok(uint32_t addr, uint32_t len)
{
	return (uint64_t)addr + len <= EMU_GUEST32_TOP;
}

// One stderr line per distinct (kind, key) the guest triggers, so that a loop of failing calls cannot flood it: the first
// DIAG_SLOTS distinct ones are kept, then one notice and silence. kind: 0 syscall, 1 ioctl, 2 fcntl, 3 sigaction,
// 4 socketcall, 5 socket option, 6 ipc.
#define DIAG_SLOTS 256
static int diag_first(uint32_t kind, uint32_t key)
{
	static uint64_t seen[DIAG_SLOTS];
	static unsigned count;
	static int noticed;
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	const uint64_t id = ((uint64_t)kind << 32) | key;
	int first = 0;
	pthread_mutex_lock(&lock);
	unsigned i = 0;
	while (i < count && seen[i] != id)
		i++;
	if (i == count && count < DIAG_SLOTS) {
		seen[count++] = id;
		first = 1;
	} else if (i == count && !noticed) {
		noticed = 1; // the table is full: the notice goes out once
		dprintf(2, "[mldr/emu32] further untranslated calls are not reported\n");
	}
	pthread_mutex_unlock(&lock);
	return first;
}

static long copy_in(void* dst, uint32_t guest, size_t len)
{
	return guest_range_ok(guest, (uint32_t)len) ? emu_copy_from_guest(dst, GPTR(guest), len) : -EFAULT;
}

static long copy_out(uint32_t guest, const void* src, size_t len)
{
	return guest_range_ok(guest, (uint32_t)len) ? emu_copy_to_guest(GPTR(guest), src, len) : -EFAULT;
}

#ifndef FUTEX_LOCK_PI2
#define FUTEX_LOCK_PI2 13
#endif

#define EMU_EXECVE_MAX_ARGS   4096u
#define EMU_EXECVE_MAX_STRLEN (128u * 1024u)

// Verifies a guest C string is readable and NUL-terminated below 4 GiB so the kernel cannot read into host memory.
static long check_guest_str(uint32_t addr)
{
	if (!addr)
		return -EFAULT;
	uint64_t pos = addr;
	uint64_t limit = pos + EMU_EXECVE_MAX_STRLEN;
	if (limit > EMU_GUEST32_TOP)
		limit = EMU_GUEST32_TOP;
	char buf[256];
	while (pos < limit) {
		size_t chunk = (size_t)(limit - pos < sizeof(buf) ? limit - pos : sizeof(buf));
		size_t to_page = 4096u - (size_t)(pos & 4095u);
		if (chunk > to_page)
			chunk = to_page;
		if (emu_copy_from_guest(buf, (const void*)(uintptr_t)pos, chunk) != 0)
			return -EFAULT;
		if (memchr(buf, '\0', chunk) != NULL)
			return 0;
		pos += chunk;
	}
	return limit == EMU_GUEST32_TOP ? -EFAULT : -E2BIG;
}

static long sys_open(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_guest_host_syscall(SYS_openat, AT_FDCWD, a[0], emu_open_flags_x86_to_host(a[1]), a[2], 0, 0);
}

static long sys_openat(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_guest_host_syscall(SYS_openat, (int32_t)a[0], a[1], emu_open_flags_x86_to_host(a[2]), a[3], 0, 0);
}

#ifndef SYS_openat2
#define SYS_openat2 437
#endif

// struct open_how has the same layout on every ABI. Its open flags are the guest's; a larger structure than this one
// is taken when the fields it adds are 0, as the kernel does.
static long sys_openat2(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct {
		uint64_t flags;
		uint64_t mode;
		uint64_t resolve;
	} how;
	const uint32_t size = a[3];
	if (size < sizeof(how))
		return -EINVAL;
	if (size > 4096)
		return -E2BIG;
	long rc = copy_in(&how, a[2], sizeof(how));
	if (rc != 0)
		return rc;
	for (uint32_t off = sizeof(how); off < size; off++) {
		uint8_t byte;
		if ((rc = copy_in(&byte, a[2] + off, 1)) != 0)
			return rc;
		if (byte != 0)
			return -E2BIG;
	}
	how.flags = (uint64_t)emu_open_flags_x86_to_host((long)how.flags);
	return emu_guest_host_syscall(SYS_openat2, (int32_t)a[0], a[1], (long)(uintptr_t)&how, sizeof(how), 0, 0);
}

// Memory comes from the guest allocator, which keeps every address below 4 GiB.
static long sys_mmap2(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	// The offset is in 4 KiB pages, so that a 32-bit register reaches 16 TiB of file.
	long r = emu_guest32_mmap(emu_guest32_default(), a[0], a[1], (int32_t)a[2], (int32_t)a[3], (int32_t)a[4], (uint64_t)a[5] * 4096);
	if (r >= 0)
		emu_protect_code_range((uint64_t)r, a[1], (int32_t)a[2]);
	if (r >= 0 && ((a[3] & MAP_FIXED) || (a[2] & PROT_EXEC)))
		emu_invalidate_code_range((uint64_t)r, a[1]);
	return r;
}

static long sys_munmap(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	// Before the call, as in sys_mremap: a host page larger than the guest's may stay mapped for its other pieces. Give
	// it back the write access that the backend took away to watch its code.
	if (guest_range_ok(a[0], a[1]))
		emu_prepare_mremap_code_range(a[0], a[1]);
	long r = emu_guest32_munmap(emu_guest32_default(), a[0], a[1]);
	if (r == 0) {
		emu_protect_code_range(a[0], a[1], PROT_NONE);
		emu_invalidate_code_range(a[0], a[1]);
	}
	return r;
}

static long sys_mprotect(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = emu_guest32_check_range(emu_guest32_default(), a[0], a[1]);
	if (rc != 0)
		return rc;
	long r = emu_host_syscall(SYS_mprotect, a[0], a[1], (int32_t)a[2], 0, 0, 0);
	if (r == 0) {
		emu_protect_code_range(a[0], a[1], (int32_t)a[2]);
		emu_invalidate_code_range(a[0], a[1]);
	}
	return r;
}

static long sys_mremap(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (guest_range_ok(a[0], a[1]))
		emu_prepare_mremap_code_range(a[0], a[1]);
	long r = emu_guest32_mremap(emu_guest32_default(), a[0], a[1], a[2], (int32_t)a[3], a[4]);
	if (r >= 0) {
		// the old range is gone (or moved), and the protection of the new one is not known: take it as writable
		emu_protect_code_range(a[0], a[1], PROT_NONE);
		emu_protect_code_range((uint64_t)r, a[2], PROT_READ | PROT_WRITE);
		emu_invalidate_code_range((uint64_t)r, a[2]);
	}
	return r;
}

static long sys_brk(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long old_brk = a[0] ? emu_guest32_brk(emu_guest32_default(), 0) : 0;
	long r = emu_guest32_brk(emu_guest32_default(), a[0]);
	if (a[0] && r >= 0 && old_brk > r) {
		const uint64_t page = (uint64_t)sysconf(_SC_PAGESIZE);
		const uint64_t new_end = ((uint64_t)r + page - 1) & ~(page - 1);
		const uint64_t old_end = ((uint64_t)old_brk + page - 1) & ~(page - 1);
		if (old_end > new_end) {
			// pages given up here may have been reported read-only, and come back as fresh writable ones
			emu_protect_code_range(new_end, old_end - new_end, PROT_NONE);
			emu_invalidate_code_range(new_end, old_end - new_end);
		}
	}
	return r;
}

// Reads count 32-bit iovecs at guest address addr and widens them into host.
static long iov_in(uint32_t addr, uint32_t count, struct iovec host[EMU_I386_IOV_MAX])
{
	struct i386_iovec guest[EMU_I386_IOV_MAX];
	if (count > EMU_I386_IOV_MAX)
		return -EINVAL;
	long rc = copy_in(guest, addr, count * sizeof(guest[0]));
	if (rc != 0)
		return rc;
	return emu_iovec_i386_to_host(guest, host, count);
}

static long iov_call(long host_nr, const uint32_t a[6], uint64_t pos)
{
	struct iovec host[EMU_I386_IOV_MAX];
	long rc = iov_in(a[1], a[2], host);
	if (rc != 0)
		return rc;
	return emu_guest_host_syscall(host_nr, (int32_t)a[0], HPTR(host), a[2], (int64_t)pos, 0, 0);
}

// process_vm_readv/writev: the kernel decides which pids may be reached (ptrace access), as on a Linux i386 host.
static long process_vm_call(long host_nr, const uint32_t a[6])
{
	struct iovec local[EMU_I386_IOV_MAX];
	struct iovec remote[EMU_I386_IOV_MAX];
	if (a[5] != 0)
		return -EINVAL;
	long rc = iov_in(a[1], a[2], local);
	if (rc != 0)
		return rc;
	size_t total = 0;
	for (uint32_t i = 0; i < a[2]; i++)
		total += local[i].iov_len;
	if (total == 0)
		return 0;
	rc = iov_in(a[3], a[4], remote);
	if (rc != 0)
		return rc;
	return emu_guest_host_syscall(host_nr, (int32_t)a[0], HPTR(local), a[2], HPTR(remote), a[4], a[5]);
}

static long sys_process_vm_readv(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return process_vm_call(SYS_process_vm_readv, a);
}

static long sys_process_vm_writev(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return process_vm_call(SYS_process_vm_writev, a);
}

static long sys_readv(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return iov_call(SYS_readv, a, 0);
}

static long sys_writev(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return iov_call(SYS_writev, a, 0);
}

static long sys_preadv(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return iov_call(SYS_preadv, a, ((uint64_t)a[4] << 32) | a[3]);
}

static long sys_pwritev(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return iov_call(SYS_pwritev, a, ((uint64_t)a[4] << 32) | a[3]);
}

static long preadwrite64_call(long host_nr, const uint32_t a[6])
{
	if (!guest_range_ok(a[1], a[2]))
		return -EFAULT;
	int64_t pos = (int64_t)(((uint64_t)a[4] << 32) | a[3]);
	return emu_guest_host_syscall(host_nr, (int32_t)a[0], a[1], a[2], pos, 0, 0);
}

static long sys_pread64(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return preadwrite64_call(SYS_pread64, a);
}

static long sys_pwrite64(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return preadwrite64_call(SYS_pwrite64, a);
}

// statx: struct statx has the same layout on every ABI (fixed-size members, 256 bytes), so the kernel writes it
// into guest memory as it is
static long sys_statx(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[1]);
	if (rc != 0)
		return rc;
	if (!guest_range_ok(a[4], 256))
		return -EFAULT;
	return emu_host_syscall(SYS_statx, (int32_t)a[0], a[1], (int32_t)a[2], a[3], a[4], 0);
}

// sendfile (a 32-bit file offset) and sendfile64 (a 64-bit one): the offset is read from guest memory, advanced by the
// kernel, and stored back
static long sendfile_call(const uint32_t a[6], int is64)
{
	const size_t size = is64 ? sizeof(int64_t) : sizeof(int32_t);
	int64_t offset = 0;
	if (a[2]) {
		uint8_t raw[8] = { 0 };
		long rc = copy_in(raw, a[2], size);
		if (rc != 0)
			return rc;
		if (is64) {
			__builtin_memcpy(&offset, raw, 8);
		} else {
			int32_t o32;
			__builtin_memcpy(&o32, raw, 4);
			offset = o32;
		}
	}
	long r = emu_guest_host_syscall(SYS_sendfile, (int32_t)a[0], (int32_t)a[1], a[2] ? HPTR(&offset) : 0, a[3], 0, 0);
	if (r >= 0 && a[2]) {
		uint8_t raw[8];
		int32_t o32 = (int32_t)offset;
		__builtin_memcpy(raw, is64 ? (const void*)&offset : (const void*)&o32, size);
		long rc = copy_out(a[2], raw, size);
		if (rc != 0)
			return rc;
	}
	return r;
}

static long sys_sendfile(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return sendfile_call(a, 0);
}

static long sys_sendfile64(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return sendfile_call(a, 1);
}

static long sys_truncate64(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[0]);
	if (rc != 0)
		return rc;
	int64_t len = (int64_t)(((uint64_t)a[2] << 32) | a[1]);
	return emu_host_syscall(SYS_truncate, a[0], len, 0, 0, 0, 0);
}

static long sys_ftruncate64(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	int64_t len = (int64_t)(((uint64_t)a[2] << 32) | a[1]);
	return emu_host_syscall(SYS_ftruncate, (int32_t)a[0], len, 0, 0, 0, 0);
}

static long sys_fallocate(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	int64_t offset = (int64_t)(((uint64_t)a[3] << 32) | a[2]);
	int64_t len = (int64_t)(((uint64_t)a[5] << 32) | a[4]);
	return emu_host_syscall(SYS_fallocate, (int32_t)a[0], (int32_t)a[1], offset, len, 0, 0);
}

static long sys_getdents64(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (!guest_range_ok(a[1], a[2]))
		return -EFAULT;
	return emu_guest_host_syscall(SYS_getdents64, (int32_t)a[0], a[1], a[2], 0, 0, 0);
}

static long sys_getcpu(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if ((a[0] && !guest_range_ok(a[0], sizeof(uint32_t))) ||
	    (a[1] && !guest_range_ok(a[1], sizeof(uint32_t))))
		return -EFAULT;
	return emu_host_syscall(SYS_getcpu, a[0], a[1], 0, 0, 0, 0);
}

static long sys_futex(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (!guest_range_ok(a[0], sizeof(uint32_t)))
		return -EFAULT;
	if (a[1] & ~(uint32_t)(0x7fu | FUTEX_PRIVATE_FLAG | FUTEX_CLOCK_REALTIME))
		return -ENOSYS;
	const uint32_t cmd = a[1] & 0x7fu;
	if (cmd > FUTEX_LOCK_PI2)
		return -ENOSYS;
	if ((cmd == FUTEX_REQUEUE || cmd == FUTEX_CMP_REQUEUE || cmd == FUTEX_WAKE_OP ||
	     cmd == FUTEX_WAIT_REQUEUE_PI || cmd == FUTEX_CMP_REQUEUE_PI) &&
	    !guest_range_ok(a[4], sizeof(uint32_t)))
		return -EFAULT;
	const int is_wait = cmd == FUTEX_WAIT || cmd == FUTEX_LOCK_PI || cmd == FUTEX_WAIT_BITSET ||
		cmd == FUTEX_WAIT_REQUEUE_PI || cmd == FUTEX_LOCK_PI2;
	struct timespec hts;
	long a3 = a[3];
	if (is_wait && a[3]) {
		struct i386_timespec gts;
		long rc = copy_in(&gts, a[3], sizeof(gts));
		if (rc != 0)
			return rc;
		emu_timespec_i386_to_host(&gts, &hts);
		a3 = HPTR(&hts);
	}
	return is_wait
		? emu_guest_host_syscall(SYS_futex, a[0], a[1], a[2], a3, a[4], a[5])
		: emu_host_syscall(SYS_futex, a[0], a[1], a[2], a3, a[4], a[5]);
}

static long sys_epoll_create(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return (int32_t)a[0] <= 0 ? -EINVAL : emu_host_syscall(SYS_epoll_create1, 0, 0, 0, 0, 0, 0);
}

static long sys_epoll_create1(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_epoll_create1, (int32_t)a[0], 0, 0, 0, 0, 0);
}

static long sys_epoll_ctl(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct epoll_event hev;
	const int has_ev = (int32_t)a[1] != EPOLL_CTL_DEL;
	if (has_ev) {
		struct i386_epoll_event gev;
		long rc = copy_in(&gev, a[3], sizeof(gev));
		if (rc != 0)
			return rc;
		emu_epoll_event_i386_to_host(&gev, &hev);
	}
	return emu_host_syscall(SYS_epoll_ctl, (int32_t)a[0], (int32_t)a[1], (int32_t)a[2], has_ev ? HPTR(&hev) : 0, 0, 0);
}

static long sys_epoll_wait(struct emu_i386_state* st, const uint32_t a[6])
{
	const int masked = st->eax == 319;
	const int32_t maxevents = (int32_t)a[2];
	if (maxevents <= 0 || (uint64_t)(uint32_t)maxevents > INT32_MAX / sizeof(struct epoll_event))
		return -EINVAL;
	const uint64_t out_bytes = (uint64_t)(uint32_t)maxevents * sizeof(struct i386_epoll_event);
	if (out_bytes > EMU_GUEST32_TOP || (uint64_t)a[1] + out_bytes > EMU_GUEST32_TOP)
		return -EFAULT;
	uint64_t wait = 0, host_mask = 0;
	if (masked && a[4]) {
		if ((int32_t)a[5] != (int32_t)sizeof(uint64_t))
			return -EINVAL;
		long rc = copy_in(&wait, a[4], sizeof(wait));
		if (rc != 0)
			return rc;
	}
	struct epoll_event stack_hev[64];
	struct epoll_event* hev = maxevents <= 64 ? stack_hev : malloc((size_t)maxevents * sizeof(*hev));
	if (!hev)
		return -ENOMEM;
	long r;
	if (masked && a[4]) {
		struct timespec start, end;
		clock_gettime(CLOCK_MONOTONIC, &start);
		r = emu_guest_masked_wait(SYS_epoll_pwait,
			(long[6]){ (int32_t)a[0], HPTR(hev), maxevents, (int32_t)a[3], HPTR(&host_mask), 8 }, wait, &host_mask);
		clock_gettime(CLOCK_MONOTONIC, &end);
		if (r == -EINTR && (int32_t)a[3] >= 0) {
			long long elapsed_ns = (end.tv_sec - start.tv_sec) * 1000000000LL + (end.tv_nsec - start.tv_nsec);
			long long left_ns = (long long)(int32_t)a[3] * 1000000LL - elapsed_ns;
			emu_guest_set_wait_timeout_left(left_ns > 0 ? (long)(left_ns / 1000000LL) : 0);
		}
	} else {
		r = emu_guest_host_syscall(SYS_epoll_pwait, (int32_t)a[0], HPTR(hev), maxevents, (int32_t)a[3], 0, 8);
	}
	if (r > 0) {
		struct i386_epoll_event stack_gev[64];
		struct i386_epoll_event* gev = r <= 64 ? stack_gev : malloc((size_t)r * sizeof(*gev));
		if (!gev) {
			r = -ENOMEM;
		} else {
			for (long i = 0; i < r; i++)
				emu_epoll_event_host_to_i386(&hev[i], &gev[i]);
			long rc = copy_out(a[1], gev, (size_t)r * sizeof(*gev));
			if (gev != stack_gev)
				free(gev);
			if (rc != 0)
				r = rc;
		}
	}
	if (hev != stack_hev)
		free(hev);
	return r;
}

static long sys_poll(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (a[1] > (1U << 20))
		return -EINVAL;
	if (a[1] && !guest_range_ok(a[0], a[1] * 8u))
		return -EFAULT;
	struct timespec hts;
	const int32_t ms = (int32_t)a[2];
	if (ms >= 0) {
		hts.tv_sec = ms / 1000;
		hts.tv_nsec = (long)(ms % 1000) * 1000000L;
	}
	return emu_guest_host_syscall(SYS_ppoll, a[0], a[1], ms >= 0 ? HPTR(&hts) : 0, 0, 0, 0);
}

// ppoll() and pselect6() leave the time that is left in their timeout
static void timespec_left_out(uint32_t guest, const struct timespec* left)
{
	struct i386_timespec gts;
	if (guest && emu_timespec_host_to_i386(left, &gts) == 0)
		(void)copy_out(guest, &gts, sizeof(gts));
}

static long sys_ppoll(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (a[1] > (1U << 20))
		return -EINVAL;
	if (a[1] && !guest_range_ok(a[0], a[1] * 8u))
		return -EFAULT;
	struct i386_timespec gts;
	struct timespec hts;
	if (a[2]) {
		long rc = copy_in(&gts, a[2], sizeof(gts));
		if (rc != 0)
			return rc;
		emu_timespec_i386_to_host(&gts, &hts);
	}
	if (a[3]) {
		if ((int32_t)a[4] != (int32_t)sizeof(uint64_t))
			return -EINVAL;
		uint64_t wait, host_mask;
		long rc = copy_in(&wait, a[3], sizeof(wait));
		if (rc != 0)
			return rc;
		rc = emu_guest_masked_wait(SYS_ppoll, (long[6]){ a[0], a[1], a[2] ? HPTR(&hts) : 0, HPTR(&host_mask), 8, 0 },
			wait, &host_mask);
		timespec_left_out(a[2], &hts);
		return rc;
	}
	long r = emu_guest_host_syscall(SYS_ppoll, a[0], a[1], a[2] ? HPTR(&hts) : 0, 0, 0, 0);
	timespec_left_out(a[2], &hts);
	return r;
}

static long sys_select(struct emu_i386_state* st, const uint32_t a[6])
{
	const int is_pselect = st->eax == 308;
	const int32_t nfds = (int32_t)a[0];
	if (nfds < 0 || nfds > (1 << 20))
		return -EINVAL;
	const size_t guest_bytes = ((size_t)nfds + 31u) / 32u * sizeof(uint32_t);
	const size_t host_ulongs = ((size_t)nfds + 63u) / 64u;
	unsigned long stack_sets[3 * 16];
	unsigned long* sets = host_ulongs <= 16 ? stack_sets : calloc(3 * host_ulongs, sizeof(unsigned long));
	if (!sets)
		return -ENOMEM;
	if (host_ulongs <= 16)
		memset(sets, 0, 3 * host_ulongs * sizeof(unsigned long));
	long r = 0, hptr[3] = { 0, 0, 0 };
	for (int i = 0; i < 3; i++) {
		if (!a[1 + i] || !guest_bytes)
			continue;
		if ((r = copy_in(sets + (size_t)i * host_ulongs, a[1 + i], guest_bytes)) != 0)
			goto out;
		hptr[i] = HPTR(sets + (size_t)i * host_ulongs);
	}
	struct timespec hts;
	if (a[4]) {
		if (!is_pselect) {
			struct i386_timeval gtv;
			if ((r = copy_in(&gtv, a[4], sizeof(gtv))) != 0)
				goto out;
			if (gtv.tv_sec < 0 || gtv.tv_usec < 0) {
				r = -EINVAL;
				goto out;
			}
			hts.tv_sec = (time_t)gtv.tv_sec + gtv.tv_usec / 1000000;
			hts.tv_nsec = (long)(gtv.tv_usec % 1000000) * 1000L;
		} else {
			struct i386_timespec gts;
			if ((r = copy_in(&gts, a[4], sizeof(gts))) != 0)
				goto out;
			emu_timespec_i386_to_host(&gts, &hts);
		}
	}
	uint64_t wait = 0, host_mask = 0;
	int masked = 0;
	if (is_pselect && a[5]) {
		uint32_t pack[2];
		if ((r = copy_in(pack, a[5], sizeof(pack))) != 0)
			goto out;
		if (pack[0]) {
			if (pack[1] != sizeof(uint64_t)) {
				r = -EINVAL;
				goto out;
			}
			if ((r = copy_in(&wait, pack[0], sizeof(wait))) != 0)
				goto out;
			masked = 1;
		}
	}
	if (masked) {
		uint64_t host_data[2] = { (uint64_t)(uintptr_t)&host_mask, 8 };
		r = emu_guest_masked_wait(SYS_pselect6,
			(long[6]){ nfds, hptr[0], hptr[1], hptr[2], a[4] ? HPTR(&hts) : 0, HPTR(host_data) }, wait, &host_mask);
	} else {
		r = emu_guest_host_syscall(SYS_pselect6, nfds, hptr[0], hptr[1], hptr[2], a[4] ? HPTR(&hts) : 0, 0);
	}
	if (r >= 0 && guest_bytes) {
		for (int i = 0; i < 3; i++) {
			long rc = a[1 + i] ? copy_out(a[1 + i], sets + (size_t)i * host_ulongs, guest_bytes) : 0;
			if (rc != 0) {
				r = rc;
				goto out;
			}
		}
	}
	if (!is_pselect && a[4] && (r >= 0 || r == -EINTR)) {
		struct timeval htv = { .tv_sec = hts.tv_sec, .tv_usec = (hts.tv_nsec + 999) / 1000 };
		if (htv.tv_usec >= 1000000) {
			htv.tv_sec++;
			htv.tv_usec -= 1000000;
		}
		struct i386_timeval gtv;
		if (emu_timeval_host_to_i386(&htv, &gtv) == 0)
			(void)copy_out(a[4], &gtv, sizeof(gtv));
	}
	if (is_pselect && (r >= 0 || r == -EINTR))
		timespec_left_out(a[4], &hts);
out:
	if (sets != stack_sets)
		free(sets);
	return r;
}

static long sys_eventfd(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_eventfd2, a[0], 0, 0, 0, 0, 0);
}

static long sys_eventfd2(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_eventfd2, a[0], (int32_t)a[1], 0, 0, 0, 0);
}

static long sys_timerfd_create(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_timerfd_create, (int32_t)a[0], (int32_t)a[1], 0, 0, 0, 0);
}

static long sys_timerfd_settime(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (a[3] && !guest_range_ok(a[3], sizeof(struct i386_itimerspec)))
		return -EFAULT;
	struct i386_itimerspec gnew, gold;
	long rc = copy_in(&gnew, a[2], sizeof(gnew));
	if (rc != 0)
		return rc;
	struct itimerspec hnew, hold;
	emu_itimerspec_i386_to_host(&gnew, &hnew);
	long r = emu_host_syscall(SYS_timerfd_settime, (int32_t)a[0], (int32_t)a[1], HPTR(&hnew),
		a[3] ? HPTR(&hold) : 0, 0, 0);
	if (r == 0 && a[3]) {
		r = emu_itimerspec_host_to_i386(&hold, &gold);
		if (r == 0)
			r = copy_out(a[3], &gold, sizeof(gold));
	}
	return r;
}

static long sys_timerfd_gettime(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (!a[1] || !guest_range_ok(a[1], sizeof(struct i386_itimerspec)))
		return -EFAULT;
	struct itimerspec hcur;
	long r = emu_host_syscall(SYS_timerfd_gettime, (int32_t)a[0], HPTR(&hcur), 0, 0, 0, 0);
	if (r != 0)
		return r;
	struct i386_itimerspec gcur;
	r = emu_itimerspec_host_to_i386(&hcur, &gcur);
	return r != 0 ? r : copy_out(a[1], &gcur, sizeof(gcur));
}

static long sys_inotify_init(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)a;
	(void)st;
	return emu_host_syscall(SYS_inotify_init1, 0, 0, 0, 0, 0, 0);
}

static long sys_inotify_init1(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_inotify_init1, (int32_t)a[0], 0, 0, 0, 0, 0);
}

static long sys_inotify_add_watch(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[1]);
	if (rc != 0)
		return rc;
	return emu_host_syscall(SYS_inotify_add_watch, (int32_t)a[0], a[1], a[2], 0, 0, 0);
}

static long sys_inotify_rm_watch(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_inotify_rm_watch, (int32_t)a[0], (int32_t)a[1], 0, 0, 0, 0);
}

static long sys_signalfd4(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if ((int32_t)a[2] != (int32_t)sizeof(uint64_t))
		return -EINVAL;
	uint64_t mask;
	long rc = copy_in(&mask, a[1], sizeof(mask));
	if (rc != 0)
		return rc;
	mask &= ~EMU_BACKEND_SIGNALS;
	return emu_host_syscall(SYS_signalfd4, (int32_t)a[0], HPTR(&mask), sizeof(mask), (int32_t)a[3], 0, 0);
}

static long sys_dup2(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (a[0] != a[1])
		return emu_host_syscall(SYS_dup3, (int32_t)a[0], (int32_t)a[1], 0, 0, 0, 0);
	// dup3 refuses equal descriptors; dup2 only checks that the descriptor is open.
	return emu_host_syscall(SYS_fcntl, (int32_t)a[0], F_GETFD, 0, 0, 0, 0) < 0 ? -EBADF : (int32_t)a[0];
}

static long make_pipe(uint32_t fds, long flags)
{
	if (!guest_range_ok(fds, 2 * sizeof(int32_t)))
		return -EFAULT;
	return emu_host_syscall(SYS_pipe2, fds, emu_open_flags_x86_to_host(flags), 0, 0, 0, 0);
}

static long sys_pipe(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return make_pipe(a[0], 0);
}

static long sys_pipe2(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return make_pipe(a[0], (int32_t)a[1]); // O_DIRECT (packet mode) has another value on the host
}

// lseek returns an off_t, a 32-bit long here: a position beyond 2 GiB is EOVERFLOW (_llseek is the call for those).
static long sys_lseek(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long r = emu_host_syscall(SYS_lseek, (int32_t)a[0], (int32_t)a[1], (int32_t)a[2], 0, 0, 0);
	return r > INT32_MAX ? -EOVERFLOW : r;
}

static long sys_llseek(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	int64_t offset = (int64_t)(((uint64_t)a[1] << 32) | a[2]);
	long r = emu_host_syscall(SYS_lseek, (int32_t)a[0], offset, (int32_t)a[4], 0, 0, 0);
	if (r < 0)
		return r;
	int64_t position = r;
	return copy_out(a[3], &position, sizeof(position));
}

static long stat_to_guest(long rc, const struct emu_host_kernel_stat* host, uint32_t buf)
{
	if (rc != 0)
		return rc;
	struct i386_stat64 guest;
	emu_stat_host_to_i386(host, &guest);
	return copy_out(buf, &guest, sizeof(guest));
}

static long sys_stat64(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct emu_host_kernel_stat host;
	return stat_to_guest(emu_host_syscall(SYS_newfstatat, AT_FDCWD, a[0], HPTR(&host), 0, 0, 0), &host, a[1]);
}

static long sys_lstat64(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct emu_host_kernel_stat host;
	return stat_to_guest(emu_host_syscall(SYS_newfstatat, AT_FDCWD, a[0], HPTR(&host), AT_SYMLINK_NOFOLLOW, 0, 0),
		&host, a[1]);
}

static long sys_fstat64(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct emu_host_kernel_stat host;
	return stat_to_guest(emu_host_syscall(SYS_fstat, (int32_t)a[0], HPTR(&host), 0, 0, 0, 0), &host, a[1]);
}

static long sys_fstatat64(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct emu_host_kernel_stat host;
	return stat_to_guest(emu_host_syscall(SYS_newfstatat, (int32_t)a[0], a[1], HPTR(&host), (int32_t)a[3], 0, 0),
		&host, a[2]);
}

// The i386 calls that name a path relative to the working directory are the *at calls of the host.
static long sys_readlink(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (!guest_range_ok(a[1], a[2]))
		return -EFAULT;
	return emu_host_syscall(SYS_readlinkat, AT_FDCWD, a[0], a[1], a[2], 0, 0);
}

static long sys_access(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_faccessat, AT_FDCWD, a[0], (int32_t)a[1], 0, 0, 0);
}

static long sys_unlink(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_unlinkat, AT_FDCWD, a[0], 0, 0, 0, 0);
}

static long sys_rmdir(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_unlinkat, AT_FDCWD, a[0], AT_REMOVEDIR, 0, 0, 0);
}

static long sys_mkdir(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_mkdirat, AT_FDCWD, a[0], a[1], 0, 0, 0);
}

static long sys_rename(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_renameat2, AT_FDCWD, a[0], AT_FDCWD, a[1], 0, 0);
}

static long sys_faccessat(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[1]);
	return rc != 0 ? rc : emu_host_syscall(SYS_faccessat, (int32_t)a[0], a[1], (int32_t)a[2], 0, 0, 0);
}

#ifndef SYS_faccessat2
#define SYS_faccessat2 439
#endif

// The AT_* flag values are the same on i386 and the host.
static long sys_faccessat2(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[1]);
	return rc != 0 ? rc : emu_host_syscall(SYS_faccessat2, (int32_t)a[0], a[1], (int32_t)a[2], (int32_t)a[3], 0, 0);
}

static long sys_readlinkat(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[1]);
	if (rc != 0)
		return rc;
	if ((int32_t)a[3] <= 0)
		return -EINVAL;
	if (!a[2] || !guest_range_ok(a[2], a[3]))
		return -EFAULT;
	return emu_host_syscall(SYS_readlinkat, (int32_t)a[0], a[1], a[2], (int32_t)a[3], 0, 0);
}

static long sys_unlinkat(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[1]);
	return rc != 0 ? rc : emu_host_syscall(SYS_unlinkat, (int32_t)a[0], a[1], (int32_t)a[2], 0, 0, 0);
}

static long sys_mkdirat(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[1]);
	return rc != 0 ? rc : emu_host_syscall(SYS_mkdirat, (int32_t)a[0], a[1], a[2], 0, 0, 0);
}

static long sys_mknodat(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[1]);
	return rc != 0 ? rc : emu_host_syscall(SYS_mknodat, (int32_t)a[0], a[1], a[2], a[3], 0, 0);
}

static long sys_link(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[0]);
	if (rc == 0)
		rc = check_guest_str(a[1]);
	return rc != 0 ? rc : emu_host_syscall(SYS_linkat, AT_FDCWD, a[0], AT_FDCWD, a[1], 0, 0);
}

static long sys_linkat(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[1]);
	if (rc == 0)
		rc = check_guest_str(a[3]);
	return rc != 0 ? rc : emu_host_syscall(SYS_linkat, (int32_t)a[0], a[1], (int32_t)a[2], a[3], (int32_t)a[4], 0);
}

static long sys_symlink(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[0]);
	if (rc == 0)
		rc = check_guest_str(a[1]);
	return rc != 0 ? rc : emu_host_syscall(SYS_symlinkat, a[0], AT_FDCWD, a[1], 0, 0, 0);
}

static long sys_symlinkat(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[0]);
	if (rc == 0)
		rc = check_guest_str(a[2]);
	return rc != 0 ? rc : emu_host_syscall(SYS_symlinkat, a[0], (int32_t)a[1], a[2], 0, 0, 0);
}

static long sys_renameat(struct emu_i386_state* st, const uint32_t a[6])
{
	const uint32_t flags = st->eax == 353 ? a[4] : 0;
	long rc = check_guest_str(a[1]);
	if (rc == 0)
		rc = check_guest_str(a[3]);
	return rc != 0 ? rc : emu_host_syscall(SYS_renameat2, (int32_t)a[0], a[1], (int32_t)a[2], a[3], flags, 0);
}

static long sys_chmod(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[0]);
	return rc != 0 ? rc : emu_host_syscall(SYS_fchmodat, AT_FDCWD, a[0], a[1], 0, 0, 0);
}

static long sys_fchmodat(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[1]);
	return rc != 0 ? rc : emu_host_syscall(SYS_fchmodat, (int32_t)a[0], a[1], a[2], 0, 0, 0);
}

static long sys_chown32(struct emu_i386_state* st, const uint32_t a[6])
{
	const int flags = st->eax == 198 ? AT_SYMLINK_NOFOLLOW : 0;
	long rc = check_guest_str(a[0]);
	return rc != 0 ? rc : emu_host_syscall(SYS_fchownat, AT_FDCWD, a[0], a[1], a[2], flags, 0);
}

static long sys_fchownat(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[1]);
	return rc != 0 ? rc : emu_host_syscall(SYS_fchownat, (int32_t)a[0], a[1], a[2], a[3], (int32_t)a[4], 0);
}

static long sys_utimensat(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (a[1]) {
		long rc = check_guest_str(a[1]);
		if (rc != 0)
			return rc;
	}
	struct timespec hts[2];
	if (a[2]) {
		struct i386_timespec gts[2];
		long rc = copy_in(gts, a[2], sizeof(gts));
		if (rc != 0)
			return rc;
		for (int i = 0; i < 2; i++) {
			const int special = gts[i].tv_nsec == UTIME_NOW || gts[i].tv_nsec == UTIME_OMIT;
			hts[i].tv_sec = special ? 0 : gts[i].tv_sec;
			hts[i].tv_nsec = gts[i].tv_nsec;
		}
	}
	return emu_host_syscall(SYS_utimensat, (int32_t)a[0], a[1], a[2] ? HPTR(hts) : 0, (int32_t)a[3], 0, 0);
}

static long sys_utimes(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[0]);
	if (rc != 0)
		return rc;
	struct timespec hts[2];
	if (a[1]) {
		struct i386_timeval gtv[2];
		rc = copy_in(gtv, a[1], sizeof(gtv));
		if (rc != 0)
			return rc;
		for (int i = 0; i < 2; i++) {
			if (gtv[i].tv_usec < 0 || gtv[i].tv_usec >= 1000000)
				return -EINVAL;
			hts[i].tv_sec = gtv[i].tv_sec;
			hts[i].tv_nsec = (long)gtv[i].tv_usec * 1000L;
		}
	}
	return emu_host_syscall(SYS_utimensat, AT_FDCWD, a[0], a[1] ? HPTR(hts) : 0, 0, 0, 0);
}

// the twelve xattr calls are numbered in the same order as the i386 ones, on aarch64 and x86_64 hosts
_Static_assert(SYS_fremovexattr - SYS_setxattr == 11 && SYS_fgetxattr - SYS_setxattr == 5, "host xattr syscall numbering");

static long sys_xattr(struct emu_i386_state* st, const uint32_t a[6])
{
	const uint32_t idx = st->eax - 226u;
	const uint32_t group = idx / 3u;
	const int is_fd = (idx % 3u) == 2u;
	long rc = is_fd ? 0 : check_guest_str(a[0]);
	if (rc == 0 && group != 2u)
		rc = check_guest_str(a[1]);
	if (rc != 0)
		return rc;
	if ((group <= 1u && a[3] && (!a[2] || !guest_range_ok(a[2], a[3]))) ||
	    (group == 2u && a[2] && (!a[1] || !guest_range_ok(a[1], a[2]))))
		return -EFAULT;
	return emu_host_syscall(SYS_setxattr + (long)idx, is_fd ? (long)(int32_t)a[0] : (long)a[0],
		a[1], a[2], a[3], (int32_t)a[4], 0);
}

// The clocks go through the C library, which reads them in the vDSO without entering the kernel (and makes the
// system call for a clock the vDSO does not have)
static long host_clock_gettime(int32_t clock, struct timespec* ts)
{
	return clock_gettime((clockid_t)clock, ts) == 0 ? 0 : -errno;
}

static long sys_gettimeofday(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct timespec now;
	long r = host_clock_gettime(CLOCK_REALTIME, &now);
	if (r != 0)
		return r;
	// what the kernel's gettimeofday returns: CLOCK_REALTIME in whole microseconds
	const struct timeval host = { .tv_sec = now.tv_sec, .tv_usec = now.tv_nsec / 1000 };
	if (a[0]) {
		struct i386_timeval guest;
		r = emu_timeval_host_to_i386(&host, &guest);
		if (r == 0)
			r = copy_out(a[0], &guest, sizeof(guest));
	}
	// The kernel's timezone is zero: the structure is two ints.
	if (r == 0 && a[1]) {
		static const uint32_t zone[2];
		r = copy_out(a[1], zone, sizeof(zone));
	}
	return r;
}

static long sys_time(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct timespec host;
	long r = host_clock_gettime(CLOCK_REALTIME, &host);
	if (r != 0)
		return r;
	if (host.tv_sec > INT32_MAX)
		return -EOVERFLOW;
	int32_t seconds = (int32_t)host.tv_sec;
	return a[0] && copy_out(a[0], &seconds, sizeof(seconds)) != 0 ? -EFAULT : seconds;
}

static long clock_call(long host_nr, const uint32_t a[6])
{
	struct timespec host;
	long r = host_nr == SYS_clock_gettime ? host_clock_gettime((int32_t)a[0], &host)
		: emu_host_syscall(host_nr, (int32_t)a[0], HPTR(&host), 0, 0, 0, 0);
	if (r != 0 || !a[1])
		return r;
	struct i386_timespec guest;
	r = emu_timespec_host_to_i386(&host, &guest);
	return r != 0 ? r : copy_out(a[1], &guest, sizeof(guest));
}

static long sys_clock_gettime(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return clock_call(SYS_clock_gettime, a);
}

static long sys_clock_getres(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return clock_call(SYS_clock_getres, a);
}

// The guest's request is a 32-bit timespec; what is left of it after an interruption goes back the same way.
static long sleep_call(long host_nr, uint32_t clock, uint32_t flags, uint32_t req, uint32_t rem)
{
	struct i386_timespec guest;
	struct timespec request, left;
	long r = copy_in(&guest, req, sizeof(guest));
	if (r != 0)
		return r;
	emu_timespec_i386_to_host(&guest, &request);
	r = host_nr == SYS_nanosleep
		? emu_guest_host_syscall(SYS_nanosleep, HPTR(&request), rem ? HPTR(&left) : 0, 0, 0, 0, 0)
		: emu_guest_host_syscall(host_nr, (int32_t)clock, (int32_t)flags, HPTR(&request), rem ? HPTR(&left) : 0, 0, 0);
	if (r == -EINTR && rem && emu_timespec_host_to_i386(&left, &guest) == 0)
		copy_out(rem, &guest, sizeof(guest));
	return r;
}

static long sys_nanosleep(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return sleep_call(SYS_nanosleep, 0, 0, a[0], a[1]);
}

static long sys_clock_nanosleep(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return sleep_call(SYS_clock_nanosleep, a[0], a[1], a[2], a[3]);
}

static long sys_uname(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (!guest_range_ok(a[0], 6 * 65))
		return -EFAULT;
	long r = emu_host_syscall(SYS_uname, a[0], 0, 0, 0, 0, 0);
	if (r != 0)
		return r;
	// struct new_utsname is six 65-byte fields on both ABIs; the guest is an i386 program, so it is told so.
	return copy_out(a[0] + 4 * 65, "i686", 5);
}

#define EMU_I386_IFREQ_SIZE 32u

struct i386_ifconf {
	int32_t len;
	uint32_t buf;
};

static long sys_ioctl_ifreq(int fd, uint32_t req, uint32_t guest_addr)
{
	_Static_assert(sizeof(struct ifreq) >= EMU_I386_IFREQ_SIZE && offsetof(struct ifreq, ifr_ifru) == 16,
		"struct ifreq layout");
	struct ifreq host_ifr;
	memset(&host_ifr, 0, sizeof(host_ifr));
	long rc = copy_in(&host_ifr, guest_addr, EMU_I386_IFREQ_SIZE);
	if (rc != 0)
		return rc;
	long r = emu_guest_host_syscall(SYS_ioctl, fd, req, HPTR(&host_ifr), 0, 0, 0);
	if (r != 0)
		return r;
	return copy_out(guest_addr, &host_ifr, EMU_I386_IFREQ_SIZE);
}

static long sys_ioctl_ifconf(int fd, uint32_t guest_addr)
{
	_Static_assert(sizeof(struct i386_ifconf) == 8, "i386 struct ifconf size");
	struct i386_ifconf g_ifc;
	long rc = copy_in(&g_ifc, guest_addr, sizeof(g_ifc));
	if (rc != 0)
		return rc;

	if (g_ifc.buf == 0) {
		struct ifconf h_ifc = { .ifc_len = 0, .ifc_buf = NULL };
		long r = emu_guest_host_syscall(SYS_ioctl, fd, SIOCGIFCONF, HPTR(&h_ifc), 0, 0, 0);
		if (r != 0)
			return r;
		if (h_ifc.ifc_len < 0)
			return -EIO;
		size_t count = (size_t)h_ifc.ifc_len / sizeof(struct ifreq);
		if (count > (size_t)INT32_MAX / EMU_I386_IFREQ_SIZE)
			return -EOVERFLOW;
		g_ifc.len = (int32_t)(count * EMU_I386_IFREQ_SIZE);
		return copy_out(guest_addr, &g_ifc, sizeof(g_ifc));
	}

	if (g_ifc.len > 0 && !guest_range_ok(g_ifc.buf, (uint32_t)g_ifc.len))
		return -EFAULT;
	size_t max_entries = g_ifc.len > 0 ? (size_t)g_ifc.len / EMU_I386_IFREQ_SIZE : 0;
	if (max_entries == 0) {
		struct ifreq dummy;
		memset(&dummy, 0, sizeof(dummy));
		struct ifconf h_ifc = { .ifc_len = 0, .ifc_buf = (char*)&dummy };
		long r = emu_guest_host_syscall(SYS_ioctl, fd, SIOCGIFCONF, HPTR(&h_ifc), 0, 0, 0);
		if (r != 0)
			return r;
		g_ifc.len = 0;
		return copy_out(guest_addr, &g_ifc, sizeof(g_ifc));
	}

	const size_t entry_cap = 32768u;
	size_t alloc_entries = max_entries;
	if (alloc_entries > 256u) {
		struct ifconf probe = { .ifc_len = 0, .ifc_buf = NULL };
		long pr = emu_guest_host_syscall(SYS_ioctl, fd, SIOCGIFCONF, HPTR(&probe), 0, 0, 0);
		if (pr != 0)
			return pr;
		if (probe.ifc_len < 0)
			return -EIO;
		size_t actual = (size_t)probe.ifc_len / sizeof(struct ifreq);
		alloc_entries = actual + 16u;
		if (alloc_entries > max_entries)
			alloc_entries = max_entries;
		if (alloc_entries > entry_cap)
			alloc_entries = entry_cap;
	}

	for (;;) {
		struct ifreq* host_buf = calloc(alloc_entries, sizeof(struct ifreq));
		if (!host_buf)
			return -ENOMEM;
		struct ifconf h_ifc = {
			.ifc_len = (int)(alloc_entries * sizeof(struct ifreq)),
			.ifc_buf = (char*)host_buf,
		};
		long r = emu_guest_host_syscall(SYS_ioctl, fd, SIOCGIFCONF, HPTR(&h_ifc), 0, 0, 0);
		if (r != 0) {
			free(host_buf);
			return r;
		}
		if (h_ifc.ifc_len < 0) {
			free(host_buf);
			return -EIO;
		}
		size_t got = (size_t)h_ifc.ifc_len / sizeof(struct ifreq);
		if (got == alloc_entries && alloc_entries < max_entries && alloc_entries < entry_cap) {
			free(host_buf);
			size_t next = alloc_entries > entry_cap / 2u ? entry_cap : alloc_entries * 2u;
			if (next > max_entries)
				next = max_entries;
			alloc_entries = next;
			continue;
		}
		if (got > alloc_entries)
			got = alloc_entries;
		if (got > max_entries)
			got = max_entries;
		if (got > 0) {
			uint8_t* packed = (uint8_t*)host_buf;
			for (size_t i = 1; i < got; i++)
				memmove(packed + i * EMU_I386_IFREQ_SIZE, &host_buf[i], EMU_I386_IFREQ_SIZE);
			rc = copy_out(g_ifc.buf, packed, got * EMU_I386_IFREQ_SIZE);
			if (rc != 0) {
				free(host_buf);
				return rc;
			}
		}
		free(host_buf);
		g_ifc.len = (int32_t)(got * EMU_I386_IFREQ_SIZE);
		return copy_out(guest_addr, &g_ifc, sizeof(g_ifc));
	}
}

// PAGEMAP_SCAN (Linux 6.7), which libsystem_kernel's madvise() uses to find the pages that are not huge. Its argument
// is the same for every program: 12 64-bit words, three of them addresses (the range to scan and the array of
// regions, 24 bytes each), which have to lie below 4 GiB. A PowerPC program stores them little-endian already.
#define EMU_PAGEMAP_SCAN 0xc0606610u // _IOWR('f', 16, struct pm_scan_arg)

static long sys_ioctl_pagemap_scan(int32_t fd, uint32_t guest)
{
	uint64_t arg[12];
	long rc = copy_in(arg, guest, sizeof(arg));
	if (rc != 0)
		return rc;
	const uint64_t start = arg[2], end = arg[3], vec = arg[5], vec_len = arg[6];
	if (start > EMU_GUEST32_TOP || end > EMU_GUEST32_TOP ||
		(vec != 0 && (vec > EMU_GUEST32_TOP || vec_len > (EMU_GUEST32_TOP - vec) / 24u)))
		return -EFAULT;
	return emu_guest_host_syscall(SYS_ioctl, fd, EMU_PAGEMAP_SCAN, guest, 0, 0, 0);
}

// The terminal, descriptor and network ioctls. Fixed-size ones whose bytes match on both ABIs are checked
// to lie below 4 GiB and passed through; ifreq/ifconf convert between 32-byte i386 and 40-byte host struct ifreq.
static long sys_ioctl(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	uint32_t size;
	switch (a[1]) {
	case 0x5401: // TCGETS
	case 0x5402: // TCSETS
	case 0x5403: // TCSETSW
	case 0x5404: // TCSETSF
		size = 36; // struct termios
		break;
	case 0x540f: // TIOCGPGRP
	case 0x5410: // TIOCSPGRP
	case 0x541b: // FIONREAD
	case 0x5421: // FIONBIO
		size = 4;
		break;
	case 0x5413: // TIOCGWINSZ
	case 0x5414: // TIOCSWINSZ
		size = 8; // struct winsize
		break;
	case 0x5411: // TIOCOUTQ
	case 0x5415: // TIOCMGET
	case 0x5416: // TIOCMBIS
	case 0x5417: // TIOCMBIC
	case 0x5418: // TIOCMSET
	case 0x5420: // TIOCPKT
	case 0x5423: // TIOCSETD
	case 0x5424: // TIOCGETD
	case 0x5452: // FIOASYNC
	case 0x80045430: // TIOCGPTN
	case 0x40045431: // TIOCSPTLCK
	case 0x8901: // FIOSETOWN
	case 0x8903: // FIOGETOWN
		size = 4; // an int
		break;
	case EMU_PAGEMAP_SCAN:
		return sys_ioctl_pagemap_scan((int32_t)a[0], a[2]);
	case 0x8912: // SIOCGIFCONF
		return sys_ioctl_ifconf((int32_t)a[0], a[2]);
	case 0x8913: // SIOCGIFFLAGS
	case 0x8915: // SIOCGIFADDR
	case 0x8917: // SIOCGIFDSTADDR
	case 0x8919: // SIOCGIFBRDADDR
	case 0x891b: // SIOCGIFNETMASK
	case 0x8921: // SIOCGIFMTU
	case 0x8927: // SIOCGIFHWADDR
	case 0x8933: // SIOCGIFINDEX
		return sys_ioctl_ifreq((int32_t)a[0], a[1], a[2]);
	case 0x540c: // TIOCEXCL
	case 0x540d: // TIOCNXCL
	case 0x540e: // TIOCSCTTY (the argument is a value)
	case 0x5422: // TIOCNOTTY
	case 0x5409: // TCSBRK (a value)
	case 0x540b: // TCFLSH (a value)
	case 0x5425: // TIOCSBRK
	case 0x5426: // TIOCCBRK
	case 0x5450: // FIONCLEX
	case 0x5451: // FIOCLEX
		size = 0;
		break;
	case 0x5412: // TIOCSTI
		size = 1; // a char
		break;
	default:
		if (diag_first(1, a[1]))
			dprintf(2, "[mldr/emu32] i386 ioctl 0x%x on fd %d is not translated: returning ENOSYS\n", a[1], (int32_t)a[0]);
		return -ENOSYS;
	}
	if (!guest_range_ok(a[2], size))
		return -EFAULT;
	return emu_guest_host_syscall(SYS_ioctl, (int32_t)a[0], a[1], a[2], 0, 0, 0);
}

// fcntl and fcntl64: descriptor flags, status flags (converted between x86 and arm64 O_* numbering), and record
// locks (5/6/7 use 16-byte i386_flock; 12/13/14 and the OFD commands 36/37/38 use 24-byte packed i386_flock64).
static long sys_fcntl(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	const int32_t cmd = (int32_t)a[1];
	switch (cmd) {
	case F_DUPFD:
	case F_GETFD:
	case F_SETFD:
	case F_DUPFD_CLOEXEC:
		return emu_host_syscall(SYS_fcntl, (int32_t)a[0], cmd, a[2], 0, 0, 0);
	case F_GETFL: {
		long r = emu_host_syscall(SYS_fcntl, (int32_t)a[0], F_GETFL, 0, 0, 0, 0);
		return r < 0 ? r : emu_open_flags_host_to_x86(r);
	}
	case F_SETFL:
		return emu_host_syscall(SYS_fcntl, (int32_t)a[0], F_SETFL, emu_open_flags_x86_to_host(a[2]), 0, 0, 0);
	case 5: case 6: case 7:
	case 12: case 13: case 14:
	case 36: case 37: case 38: {
		const int is64 = cmd >= 12;
		const int host_cmd = cmd >= 36 ? (cmd - 36 + F_OFD_GETLK) : (cmd - (is64 ? 12 : 5) + F_GETLK);
		struct flock hfl;
		struct i386_flock gfl;
		struct i386_flock64 gfl64;
		long rc = is64 ? copy_in(&gfl64, a[2], sizeof(gfl64)) : copy_in(&gfl, a[2], sizeof(gfl));
		if (rc != 0)
			return rc;
		if (is64)
			emu_flock64_i386_to_host(&gfl64, &hfl);
		else
			emu_flock_i386_to_host(&gfl, &hfl);
		long r = (host_cmd == F_SETLKW || host_cmd == F_OFD_SETLKW)
			? emu_guest_host_syscall(SYS_fcntl, (int32_t)a[0], host_cmd, HPTR(&hfl), 0, 0, 0)
			: emu_host_syscall(SYS_fcntl, (int32_t)a[0], host_cmd, HPTR(&hfl), 0, 0, 0);
		if (r == 0 && (host_cmd == F_GETLK || host_cmd == F_OFD_GETLK)) {
			if (is64) {
				emu_flock64_host_to_i386(&hfl, &gfl64);
				r = copy_out(a[2], &gfl64, sizeof(gfl64));
			} else {
				r = emu_flock_host_to_i386(&hfl, &gfl);
				if (r == 0)
					r = copy_out(a[2], &gfl, sizeof(gfl));
			}
		}
		return r;
	}
	}
	if (diag_first(2, a[1]))
		dprintf(2, "[mldr/emu32] i386 fcntl command %d is not translated: returning ENOSYS\n", cmd);
	return -ENOSYS;
}

static long sys_flock(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_guest_host_syscall(SYS_flock, (int32_t)a[0], (int32_t)a[1], 0, 0, 0, 0);
}

static long sys_vm_range(struct emu_i386_state* st, const uint32_t a[6])
{
	long rc = emu_guest32_check_range(emu_guest32_default(), a[0], a[1]);
	if (rc != 0)
		return rc;
	const int madv_zap = st->eax == 219 && (a[2] == 4 || a[2] == 8 || a[2] == 9);
	if (madv_zap)
		emu_prepare_mremap_code_range(a[0], a[1]);
	const long host_nr = st->eax == 144 ? SYS_msync : st->eax == 150 ? SYS_mlock :
		st->eax == 151 ? SYS_munlock : SYS_madvise;
	long r = host_nr == SYS_msync
		? emu_guest_host_syscall(host_nr, a[0], a[1], (int32_t)a[2], 0, 0, 0)
		: emu_host_syscall(host_nr, a[0], a[1], (int32_t)a[2], 0, 0, 0);
	if (r == 0 && madv_zap)
		emu_prepare_mremap_code_range(a[0], a[1]);
	return r;
}

static long sys_mincore(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = emu_guest32_check_range(emu_guest32_default(), a[0], a[1]);
	if (rc != 0)
		return rc;
	const uint64_t page = (uint64_t)sysconf(_SC_PAGESIZE);
	if (a[0] & (page - 1u))
		return -EINVAL;
	if (a[1] == 0)
		return 0;
	const uint64_t pages = ((uint64_t)a[1] + page - 1u) / page;
	if (!a[2] || pages > EMU_GUEST32_TOP || (uint64_t)a[2] + pages > EMU_GUEST32_TOP)
		return -EFAULT;
	return emu_host_syscall(SYS_mincore, a[0], a[1], a[2], 0, 0, 0);
}

static long sys_ugetrlimit(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (!a[1] || !guest_range_ok(a[1], sizeof(struct i386_rlimit)))
		return -EFAULT;
	struct rlimit hrl;
	long r = emu_host_syscall(SYS_prlimit64, 0, a[0], 0, HPTR(&hrl), 0, 0);
	if (r != 0)
		return r;
	struct i386_rlimit grl;
	emu_rlimit_host_to_i386(&hrl, &grl);
	return copy_out(a[1], &grl, sizeof(grl));
}

static long sys_setrlimit(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct i386_rlimit grl;
	long rc = copy_in(&grl, a[1], sizeof(grl));
	if (rc != 0)
		return rc;
	struct rlimit hrl;
	emu_rlimit_i386_to_host(&grl, &hrl);
	return emu_host_syscall(SYS_prlimit64, 0, a[0], HPTR(&hrl), 0, 0, 0);
}

static long sys_prlimit64(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if ((a[2] && !guest_range_ok(a[2], 16)) || (a[3] && !guest_range_ok(a[3], 16)))
		return -EFAULT;
	return emu_host_syscall(SYS_prlimit64, (int32_t)a[0], a[1], a[2], a[3], 0, 0);
}

static long sys_getrusage(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (!a[1] || !guest_range_ok(a[1], sizeof(struct i386_rusage)))
		return -EFAULT;
	struct rusage hru;
	long r = emu_host_syscall(SYS_getrusage, (int32_t)a[0], HPTR(&hru), 0, 0, 0, 0);
	if (r != 0)
		return r;
	struct i386_rusage gru;
	emu_rusage_host_to_i386(&hru, &gru);
	return copy_out(a[1], &gru, sizeof(gru));
}

static long sys_statfs64(struct emu_i386_state* st, const uint32_t a[6])
{
	if (a[1] != sizeof(struct i386_statfs64))
		return -EINVAL;
	if (!a[2] || !guest_range_ok(a[2], sizeof(struct i386_statfs64)))
		return -EFAULT;
	if (st->eax == 268) {
		long rc = check_guest_str(a[0]);
		if (rc != 0)
			return rc;
	}
	struct statfs hsf;
	long r = st->eax == 268
		? emu_host_syscall(SYS_statfs, a[0], HPTR(&hsf), 0, 0, 0, 0)
		: emu_host_syscall(SYS_fstatfs, (int32_t)a[0], HPTR(&hsf), 0, 0, 0, 0);
	if (r != 0)
		return r;
	struct i386_statfs64 gsf;
	emu_statfs_host_to_i386(&hsf, &gsf);
	return copy_out(a[2], &gsf, sizeof(gsf));
}

static long sys_sysinfo(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (!a[0] || !guest_range_ok(a[0], sizeof(struct i386_sysinfo)))
		return -EFAULT;
	struct sysinfo hsi;
	long r = emu_host_syscall(SYS_sysinfo, HPTR(&hsi), 0, 0, 0, 0, 0);
	if (r != 0)
		return r;
	struct i386_sysinfo gsi;
	emu_sysinfo_host_to_i386(&hsi, &gsi);
	return copy_out(a[0], &gsi, sizeof(gsi));
}

// capget and capset: the kernel takes one data element for version 1 of the header, two for versions 2 and 3, and
// none for a version it refuses, which it replaces in the header with its own.
static size_t cap_data_size(uint32_t version)
{
	if (version == _LINUX_CAPABILITY_VERSION_1)
		return sizeof(struct __user_cap_data_struct);
	if (version == _LINUX_CAPABILITY_VERSION_2 || version == _LINUX_CAPABILITY_VERSION_3)
		return 2 * sizeof(struct __user_cap_data_struct);
	return 0;
}

static long sys_capget(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct __user_cap_header_struct header;
	struct __user_cap_data_struct data[2];
	long rc = copy_in(&header, a[0], sizeof(header));
	if (rc != 0)
		return rc;
	const uint32_t version = header.version;
	long r = emu_host_syscall(SYS_capget, HPTR(&header), a[1] ? HPTR(data) : 0, 0, 0, 0, 0);
	if (header.version != version && (rc = copy_out(a[0], &header, sizeof(header))) != 0)
		return rc;
	return r == 0 && a[1] ? copy_out(a[1], data, cap_data_size(version)) : r;
}

static long sys_capset(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct __user_cap_header_struct header;
	struct __user_cap_data_struct data[2] = { 0 };
	long rc = copy_in(&header, a[0], sizeof(header));
	if (rc != 0)
		return rc;
	const uint32_t version = header.version;
	const size_t len = cap_data_size(version);
	if (len && (rc = copy_in(data, a[1], len)) != 0)
		return rc;
	long r = emu_host_syscall(SYS_capset, HPTR(&header), HPTR(data), 0, 0, 0, 0);
	if (header.version != version && (rc = copy_out(a[0], &header, sizeof(header))) != 0)
		return rc;
	return r;
}

// The guest's TLS descriptor, which set_thread_area fills in (struct user_desc).
struct i386_user_desc {
	uint32_t entry_number;
	uint32_t base_addr;
	uint32_t limit;
	uint32_t flags;
};

// The backend keeps the thread's TLS descriptors in GDT entries 12 to 14 (emu_bridge.h): the entry the guest asks
// for, or a free one when it passes -1, becomes the base of a segment the guest loads with the entry's selector.
// An entry cannot be freed again (the kernel's base 0 with seg_not_present is not handled): it only gets another base.
static long sys_set_thread_area(struct emu_i386_state* st, const uint32_t a[6])
{
	struct i386_user_desc desc;
	long rc = copy_in(&desc, a[0], sizeof(desc));
	if (rc != 0)
		return rc;
	uint32_t entry = desc.entry_number;
	if (entry == (uint32_t)-1) {
		for (uint32_t i = 0; i < 3 && entry == (uint32_t)-1; i++) {
			if (!(st->tls_present & (1u << i)))
				entry = 12 + i;
		}
		if (entry == (uint32_t)-1)
			return -ESRCH;
	} else if (entry < 12 || entry > 14) {
		return -EINVAL;
	}
	rc = copy_out(a[0], &entry, sizeof(entry)); // the kernel reports the entry it chose
	if (rc != 0)
		return rc;
	st->tls_update |= 1u << (entry - 12);
	st->tls_base[entry - 12] = desc.base_addr;
	return 0;
}

// What the backend keeps of a TLS descriptor is its base: every one is a flat 4 GiB data segment (limit 0xfffff in pages,
// 32-bit, writable, usable), whatever limit the guest asked for. get_thread_area reports that, and the kernel's
// all-zero descriptor (not present, read only) for an entry that was never set.
#define I386_TLS_FLAGS_FLAT    0x51u // seg_32bit | limit_in_pages | useable
#define I386_TLS_FLAGS_EMPTY   0x28u // read_exec_only | seg_not_present

static long sys_get_thread_area(struct emu_i386_state* st, const uint32_t a[6])
{
	struct i386_user_desc desc;
	long rc = copy_in(&desc, a[0], sizeof(desc));
	if (rc != 0)
		return rc;
	if (desc.entry_number < 12 || desc.entry_number > 14)
		return -EINVAL;
	const uint32_t i = desc.entry_number - 12;
	if (st->tls_present & (1u << i)) {
		desc.base_addr = st->tls_base[i];
		desc.limit = 0xfffff;
		desc.flags = I386_TLS_FLAGS_FLAT;
	} else {
		desc.base_addr = 0;
		desc.limit = 0;
		desc.flags = I386_TLS_FLAGS_EMPTY;
	}
	return copy_out(a[0], &desc, sizeof(desc));
}

// Default i386 rt_sigreturn trampoline below 4 GiB (`mov $173, %eax; int $0x80`), used at delivery time when
// the guest installs a signal handler without SA_RESTORER so rt_sigaction(oldact) keeps the guest's exact flags.
static uint32_t ensure_default_restorer32(void)
{
	// a guest that is not i386 (PowerPC) has its own, set when it started
	const uint32_t other = emu_guest_default_restorer32();
	if (other)
		return other;
	static uint32_t stub;
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	uint32_t addr = __atomic_load_n(&stub, __ATOMIC_ACQUIRE);
	if (addr)
		return addr;
	pthread_mutex_lock(&lock);
	if (!stub) {
		const size_t page = (size_t)sysconf(_SC_PAGESIZE);
		void* base = emu_guest32_host_mmap(NULL, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (base != MAP_FAILED) {
			static const uint8_t code[8] = { 0xb8, 0xad, 0x00, 0x00, 0x00, 0xcd, 0x80, 0x90 };
			memcpy(base, code, sizeof(code));
			if (mprotect(base, page, PROT_READ | PROT_EXEC) == 0) {
				addr = (uint32_t)(uintptr_t)base;
				emu_guest_set_default_restorer32(addr);
				__atomic_store_n(&stub, addr, __ATOMIC_RELEASE);
			} else {
				emu_guest32_host_munmap(base, page);
			}
		}
	} else {
		addr = stub;
	}
	pthread_mutex_unlock(&lock);
	return addr;
}

static long sys_rt_sigaction(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	const int sig = (int32_t)a[0];
	if (a[3] != sizeof(uint64_t) || sig < 1 || sig > 64)
		return -EINVAL;
	struct emu_guest_sigaction req = { 0 }, prev = { 0 };
	if (a[1]) {
		struct i386_sigaction act;
		long rc = copy_in(&act, a[1], sizeof(act));
		if (rc != 0)
			return rc;
		if (sig == SIGKILL || sig == SIGSTOP)
			return -EINVAL;
		req.handler = act.handler;
		req.flags = act.flags;
		req.restorer = act.restorer;
		req.mask = act.mask;
		if (req.handler > 1 && !(req.flags & EMU_GUEST_SA_RESTORER)) {
			if (!emu_guest_signals_has_hooks())
				return -ENOSYS;
			if (!ensure_default_restorer32())
				return -ENOMEM;
		}
	}
	long rc = emu_guest_rt_sigaction_struct(sig, a[1] ? &req : NULL, a[2] ? &prev : NULL);
	if (rc == 0 && a[2]) {
		struct i386_sigaction old = {
			.handler = (uint32_t)prev.handler,
			.flags = (uint32_t)prev.flags,
			.restorer = (uint32_t)prev.restorer,
			.mask = prev.mask,
		};
		rc = copy_out(a[2], &old, sizeof(old));
	}
	return rc;
}

static long sys_rt_sigprocmask(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (!guest_range_ok(a[1], sizeof(uint64_t)) || !guest_range_ok(a[2], sizeof(uint64_t)))
		return -EFAULT;
	return emu_guest_rt_sigprocmask((int32_t)a[0], a[1], a[2], (int32_t)a[3]);
}

static long sys_rt_sigreturn(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)a;
	return emu_guest_rt_sigreturn(&st->frame_restored);
}

static long sys_rt_sigpending(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if (!guest_range_ok(a[0], sizeof(uint64_t)))
		return -EFAULT;
	return emu_guest_rt_sigpending(a[0], (int32_t)a[1]);
}

static long sys_rt_sigsuspend(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if ((int32_t)a[1] != (int32_t)sizeof(uint64_t))
		return -EINVAL;
	uint64_t wait;
	long rc = copy_in(&wait, a[0], sizeof(wait));
	return rc != 0 ? rc : emu_guest_rt_sigsuspend(wait);
}

static long sys_sigaltstack(struct emu_i386_state* st, const uint32_t a[6])
{
	struct emu_guest_stack req = { 0 }, prev = { 0 };
	if (a[0]) {
		struct i386_stack_t ss;
		long rc = copy_in(&ss, a[0], sizeof(ss));
		if (rc != 0)
			return rc;
		if (ss.ss_flags != EMU_GUEST_SS_DISABLE && !guest_range_ok(ss.ss_sp, ss.ss_size))
			return -EFAULT;
		req.sp = ss.ss_sp;
		req.flags = ss.ss_flags;
		req.size = ss.ss_size;
	}
	long rc = emu_guest_sigaltstack_struct(a[0] ? &req : NULL, a[1] ? &prev : NULL, st->esp);
	if (rc == 0 && a[1]) {
		struct i386_stack_t old = {
			.ss_sp = (uint32_t)prev.sp,
			.ss_flags = prev.flags,
			.ss_size = (uint32_t)prev.size,
		};
		rc = copy_out(a[1], &old, sizeof(old));
	}
	return rc;
}

static long sys_kill(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_kill, (int32_t)a[0], (int32_t)a[1], 0, 0, 0, 0);
}

static long sys_tgkill(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_tgkill, (int32_t)a[0], (int32_t)a[1], (int32_t)a[2], 0, 0, 0);
}

// The guest's siginfo_t holds 32-bit fields. A process may only queue one with a negative si_code for another process, or
// any for itself: the fields are those of kill() and sigqueue(), or of a child's status.
static long sys_rt_sigqueueinfo(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct i386_siginfo ginfo;
	long rc = copy_in(&ginfo, a[2], sizeof(ginfo));
	if (rc != 0)
		return rc;
	siginfo_t hinfo;
	memset(&hinfo, 0, sizeof(hinfo));
	hinfo.si_signo = (int32_t)a[1];
	hinfo.si_errno = ginfo.si_errno;
	hinfo.si_code = ginfo.si_code;
	const int32_t* f = ginfo.sifields;
	hinfo.si_pid = f[0];
	hinfo.si_uid = (uint32_t)f[1];
	if (ginfo.si_code < 0)
		hinfo.si_value.sival_ptr = (void*)(uintptr_t)(uint32_t)f[2];
	else if ((int32_t)a[1] == SIGCHLD) {
		hinfo.si_status = f[2];
		hinfo.si_utime = f[3];
		hinfo.si_stime = f[4];
	}
	return emu_host_syscall(SYS_rt_sigqueueinfo, (int32_t)a[0], (int32_t)a[1], HPTR(&hinfo), 0, 0, 0);
}

static long sys_rt_sigtimedwait(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if ((int32_t)a[3] != (int32_t)sizeof(uint64_t))
		return -EINVAL;
	if (a[1] && !guest_range_ok(a[1], sizeof(struct i386_siginfo)))
		return -EFAULT;
	uint64_t set;
	long rc = copy_in(&set, a[0], sizeof(set));
	if (rc != 0)
		return rc;
	struct timespec hts;
	if (a[2]) {
		struct i386_timespec gts;
		rc = copy_in(&gts, a[2], sizeof(gts));
		if (rc != 0)
			return rc;
		emu_timespec_i386_to_host(&gts, &hts);
		if (hts.tv_sec < 0 || hts.tv_nsec < 0 || hts.tv_nsec >= 1000000000L)
			return -EINVAL;
	}
	siginfo_t hinfo;
	memset(&hinfo, 0, sizeof(hinfo));
	int sig = emu_guest_take_kept_signal(set, &hinfo);
	if (!sig) {
		uint64_t host_set = set & ~EMU_BACKEND_SIGNALS;
		long r = emu_guest_host_syscall(SYS_rt_sigtimedwait, HPTR(&host_set), HPTR(&hinfo),
			a[2] ? HPTR(&hts) : 0, sizeof(host_set), 0, 0);
		if (r < 0)
			return r;
		sig = (int)r;
	}
	if (a[1]) {
		struct i386_siginfo ginfo;
		emu_siginfo_host_to_i386(&hinfo, &ginfo);
		rc = copy_out(a[1], &ginfo, sizeof(ginfo));
		if (rc != 0)
			return rc;
	}
	return sig;
}

static long sys_itimer(struct emu_i386_state* st, const uint32_t a[6])
{
	if (st->eax == 105) {
		if (!a[1] || !guest_range_ok(a[1], sizeof(struct i386_itimerval)))
			return -EFAULT;
		struct itimerval hit;
		long r = emu_host_syscall(SYS_getitimer, (int32_t)a[0], HPTR(&hit), 0, 0, 0, 0);
		if (r != 0)
			return r;
		struct i386_itimerval git;
		r = emu_itimerval_host_to_i386(&hit, &git);
		return r != 0 ? r : copy_out(a[1], &git, sizeof(git));
	}
	if (a[2] && !guest_range_ok(a[2], sizeof(struct i386_itimerval)))
		return -EFAULT;
	struct i386_itimerval gnew, gold;
	long rc = copy_in(&gnew, a[1], sizeof(gnew));
	if (rc != 0)
		return rc;
	struct itimerval hnew, hold;
	emu_itimerval_i386_to_host(&gnew, &hnew);
	long r = emu_host_syscall(SYS_setitimer, (int32_t)a[0], HPTR(&hnew), a[2] ? HPTR(&hold) : 0, 0, 0, 0);
	if (r == 0 && a[2]) {
		r = emu_itimerval_host_to_i386(&hold, &gold);
		if (r == 0)
			r = copy_out(a[2], &gold, sizeof(gold));
	}
	return r;
}

static long sys_pgrp_prio(struct emu_i386_state* st, const uint32_t a[6])
{
	switch (st->eax) {
	case 57:  return emu_host_syscall(SYS_setpgid, (int32_t)a[0], (int32_t)a[1], 0, 0, 0, 0);
	case 65:  return emu_host_syscall(SYS_getpgid, 0, 0, 0, 0, 0, 0);
	case 96:  return emu_host_syscall(SYS_getpriority, (int32_t)a[0], (int32_t)a[1], 0, 0, 0, 0);
	case 97:  return emu_host_syscall(SYS_setpriority, (int32_t)a[0], (int32_t)a[1], (int32_t)a[2], 0, 0, 0);
	case 132: return emu_host_syscall(SYS_getpgid, (int32_t)a[0], 0, 0, 0, 0, 0);
	default:  return emu_host_syscall(SYS_getsid, (int32_t)a[0], 0, 0, 0, 0, 0);
	}
}

static long sys_personality(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return a[0] == 0xffffffffu ? emu_host_syscall(SYS_personality, 0xffffffffUL, 0, 0, 0, 0, 0) : -EINVAL;
}

#ifndef PR_SET_PTRACER
#define PR_SET_PTRACER 0x59616d61
#endif

static long sys_prctl(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	switch (a[0]) {
	case PR_GET_DUMPABLE:
	case PR_SET_DUMPABLE:
		return emu_host_syscall(SYS_prctl, (int32_t)a[0], a[1], 0, 0, 0, 0);
	case PR_SET_PTRACER:
		return emu_host_syscall(SYS_prctl, PR_SET_PTRACER, (long)(int32_t)a[1], 0, 0, 0, 0);
	case PR_SET_NAME: {
		if (!a[1])
			return -EFAULT;
		char name[16] = { 0 };
		for (uint32_t i = 0; i < 15; i++) {
			if ((uint64_t)a[1] + i >= EMU_GUEST32_TOP || copy_in(&name[i], a[1] + i, 1) != 0)
				return -EFAULT;
			if (name[i] == '\0')
				break;
		}
		return emu_host_syscall(SYS_prctl, PR_SET_NAME, HPTR(name), 0, 0, 0, 0);
	}
	case PR_GET_NAME: {
		char name[16] = { 0 };
		if (!a[1] || !guest_range_ok(a[1], sizeof(name)))
			return -EFAULT;
		long r = emu_host_syscall(SYS_prctl, PR_GET_NAME, HPTR(name), 0, 0, 0, 0);
		return r != 0 ? r : copy_out(a[1], name, sizeof(name));
	}
	default:
		return -EINVAL;
	}
}

static long sys_fork(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	(void)a;
	emu_elfcalls32_fork_lock();
	emu_lowheap32_fork_lock();
	emu_elfcalls_fork_lock();
	pid_t pid = fork();
	int saved = errno;
	bool is_child = (pid == 0);
	if (is_child)
		emu_signals_after_fork_child();
	emu_elfcalls_fork_unlock(is_child);
	emu_lowheap32_fork_unlock(is_child);
	if (is_child)
		emu_elfcalls32_fork_reset_child();
	else
		emu_elfcalls32_fork_unlock_parent();
	return pid < 0 ? -saved : pid;
}

static long wait_call(int32_t pid, uint32_t status_ptr, int32_t options, uint32_t rusage_ptr)
{
	if ((status_ptr && !guest_range_ok(status_ptr, sizeof(int32_t))) ||
	    (rusage_ptr && !guest_range_ok(rusage_ptr, sizeof(struct i386_rusage))))
		return -EFAULT;
	int wstatus = 0;
	struct rusage hru;
	memset(&hru, 0, sizeof(hru));
	long r = emu_guest_host_syscall(SYS_wait4, pid, status_ptr ? HPTR(&wstatus) : 0, options,
		rusage_ptr ? HPTR(&hru) : 0, 0, 0);
	if (r <= 0)
		return r;
	if (status_ptr) {
		int32_t gstatus = wstatus;
		long rc = copy_out(status_ptr, &gstatus, sizeof(gstatus));
		if (rc != 0)
			return rc;
	}
	if (rusage_ptr) {
		struct i386_rusage gru;
		emu_rusage_host_to_i386(&hru, &gru);
		long rc = copy_out(rusage_ptr, &gru, sizeof(gru));
		if (rc != 0)
			return rc;
	}
	return r;
}

static long sys_waitpid(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return wait_call((int32_t)a[0], a[1], (int32_t)a[2], 0);
}

static long sys_wait4(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return wait_call((int32_t)a[0], a[1], (int32_t)a[2], a[3]);
}

static long sys_waitid(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	if ((a[2] && !guest_range_ok(a[2], sizeof(struct i386_siginfo))) ||
	    (a[4] && !guest_range_ok(a[4], sizeof(struct i386_rusage))))
		return -EFAULT;
	siginfo_t hinfo;
	struct rusage hru;
	memset(&hinfo, 0, sizeof(hinfo));
	memset(&hru, 0, sizeof(hru));
	long r = emu_guest_host_syscall(SYS_waitid, (int32_t)a[0], (int32_t)a[1],
		a[2] ? HPTR(&hinfo) : 0, (int32_t)a[3], a[4] ? HPTR(&hru) : 0, 0);
	if (r < 0)
		return r;
	if (a[2]) {
		struct i386_siginfo ginfo;
		emu_siginfo_host_to_i386(&hinfo, &ginfo);
		long rc = copy_out(a[2], &ginfo, sizeof(ginfo));
		if (rc != 0)
			return rc;
	}
	if (a[4]) {
		struct i386_rusage gru;
		emu_rusage_host_to_i386(&hru, &gru);
		long rc = copy_out(a[4], &gru, sizeof(gru));
		if (rc != 0)
			return rc;
	}
	return r;
}

// Converts a NULL-terminated array of 32-bit guest string pointers into a host const char*[] array.
static long copy_guest_strv(uint32_t arr, const char*** out)
{
	*out = NULL;
	if (!arr)
		return 0;
	size_t cap = 16, n = 0;
	const char** vec = malloc(cap * sizeof(*vec));
	if (!vec)
		return -ENOMEM;
	uint64_t pos = arr;
	for (;;) {
		if (pos + sizeof(uint32_t) > EMU_GUEST32_TOP) {
			free(vec);
			return -EFAULT;
		}
		uint32_t p = 0;
		if (emu_copy_from_guest(&p, (const void*)(uintptr_t)pos, sizeof(p)) != 0) {
			free(vec);
			return -EFAULT;
		}
		if (n + 1 >= cap) {
			cap *= 2;
			const char** grown = realloc(vec, cap * sizeof(*vec));
			if (!grown) {
				free(vec);
				return -ENOMEM;
			}
			vec = grown;
		}
		if (p == 0) {
			vec[n] = NULL;
			*out = vec;
			return 0;
		}
		if (n >= EMU_EXECVE_MAX_ARGS) {
			free(vec);
			return -E2BIG;
		}
		long rc = check_guest_str(p);
		if (rc != 0) {
			free(vec);
			return rc;
		}
		vec[n++] = (const char*)(uintptr_t)p;
		pos += sizeof(uint32_t);
	}
}

static long sys_execve(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long rc = check_guest_str(a[0]);
	if (rc != 0)
		return rc;
	const char** argv = NULL;
	const char** envp = NULL;
	rc = copy_guest_strv(a[1], &argv);
	if (rc != 0)
		return rc;
	rc = copy_guest_strv(a[2], &envp);
	if (rc != 0) {
		free(argv);
		return rc;
	}
	long r = emu_guest_execve((long)(uintptr_t)GPTR(a[0]), HPTR(argv), HPTR(envp));
	free(argv);
	free(envp);
	return r;
}

// sendmsg and recvmsg: the msghdr, the iovec array and the control messages are converted to the host's layouts.
// The guest's control data is limited to 4 KiB (the kernel's optmem_max is 20 KiB).
#define SOCKET_CONTROL_MAX 4096

static long socket_msg(int receive, const uint32_t a[3])
{
	struct i386_msghdr guest;
	struct i386_iovec giov[EMU_I386_IOV_MAX];
	struct iovec hiov[EMU_I386_IOV_MAX];
	uint8_t gctl[SOCKET_CONTROL_MAX], hctl[2 * SOCKET_CONTROL_MAX];
	long rc = copy_in(&guest, a[1], sizeof(guest));
	if (rc != 0)
		return rc;
	if (guest.msg_iovlen > EMU_I386_IOV_MAX)
		return -EMSGSIZE;
	if (guest.msg_name && !guest_range_ok(guest.msg_name, guest.msg_namelen))
		return -EFAULT;
	if (!receive && guest.msg_controllen > SOCKET_CONTROL_MAX)
		return -ENOBUFS;
	// A buffer for more control data than that is used up to 4 KiB: what does not fit is reported as truncated.
	const uint32_t control_cap = guest.msg_controllen < SOCKET_CONTROL_MAX ? guest.msg_controllen : SOCKET_CONTROL_MAX;
	rc = copy_in(giov, guest.msg_iov, guest.msg_iovlen * sizeof(giov[0]));
	if (rc != 0)
		return rc;
	rc = emu_iovec_i386_to_host(giov, hiov, guest.msg_iovlen);
	if (rc != 0)
		return rc;
	struct msghdr host = { .msg_name = GPTR(guest.msg_name), .msg_namelen = guest.msg_namelen, .msg_iov = hiov,
		.msg_iovlen = guest.msg_iovlen, .msg_flags = (int)guest.msg_flags };

	if (!receive) {
		if (guest.msg_controllen) {
			rc = copy_in(gctl, guest.msg_control, guest.msg_controllen);
			if (rc == 0)
				rc = emu_cmsg_i386_to_host(gctl, guest.msg_controllen, hctl, sizeof(hctl));
			if (rc < 0)
				return rc;
			host.msg_control = hctl;
			host.msg_controllen = (size_t)rc;
		}
		return emu_guest_host_syscall(SYS_sendmsg, (int32_t)a[0], HPTR(&host), (int32_t)a[2], 0, 0, 0);
	}

	if (control_cap) {
		host.msg_control = hctl;
		host.msg_controllen = 2 * (size_t)control_cap; // the host's layout is larger
	}
	long r = emu_guest_host_syscall(SYS_recvmsg, (int32_t)a[0], HPTR(&host), (int32_t)a[2], 0, 0, 0);
	if (r < 0)
		return r;
	int truncated = 0;
	long control = 0;
	if (host.msg_controllen) {
		control = emu_cmsg_host_to_i386(hctl, host.msg_controllen, gctl, control_cap, &truncated);
		if (control < 0)
			return control;
		rc = copy_out(guest.msg_control, gctl, (size_t)control);
		if (rc != 0)
			return rc;
	}
	guest.msg_namelen = host.msg_namelen;
	guest.msg_controllen = (uint32_t)control;
	guest.msg_flags = (uint32_t)host.msg_flags | (truncated ? MSG_CTRUNC : 0);
	rc = copy_out(a[1], &guest, sizeof(guest));
	return rc != 0 ? rc : r;
}

// The socket options whose argument has the same layout on both ABIs (an int, a linger, a ucred, a name): the
// ones a guest uses are passed on. Any other option (SO_ATTACH_FILTER holds a pointer, MCAST_JOIN_GROUP has padding,
// SO_RCVTIMEO and SO_SNDTIMEO a timeval) would reach the kernel in the wrong layout, so it is -ENOSYS with a message.
// TCP_INFO (11) is on the TCP list: struct tcp_info is made of fixed-width fields, the kernel writes it the same way
// for a 32-bit and a 64-bit caller (every 64-bit member lies at an offset that is a multiple of 8, so the i386
// layout has no padding either), and the structure stays in the little-endian order the guest's libsystem_kernel
// expects of every structure (PowerPC guests included). Only getsockopt applies; the kernel refuses a setsockopt.
static int sockopt_translated(int32_t level, uint32_t name)
{
	static const uint8_t sol_socket[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 16, 17, 18, 19, 25, 29, 30, 32, 33, 34, 36, 38, 39 };
	static const uint8_t tcp[] = { 1, 2, 3, 4, 5, 6, 11, 12, 18 };
	static const uint8_t ip[] = { 1, 2, 33, 34 };
	static const uint8_t ipv6[] = { 16, 18, 19, 26 };
	const uint8_t* list = level == SOL_SOCKET ? sol_socket : level == IPPROTO_TCP ? tcp : level == IPPROTO_IP ? ip :
		level == IPPROTO_IPV6 ? ipv6 : NULL;
	const size_t n = level == SOL_SOCKET ? sizeof(sol_socket) : level == IPPROTO_TCP ? sizeof(tcp) :
		level == IPPROTO_IP ? sizeof(ip) : level == IPPROTO_IPV6 ? sizeof(ipv6) : 0;
	for (size_t i = 0; i < n; i++) {
		if (list[i] == name)
			return 1;
	}
	return 0;
}

// An address buffer and the length it is announced with (accept, getsockname, recvfrom, ...): both below 4 GiB.
static long sockaddr_ok(uint32_t addr, uint32_t lenp)
{
	uint32_t len = 0;
	if (!addr)
		return 0;
	return copy_in(&len, lenp, sizeof(len)) != 0 || !guest_range_ok(addr, len) ? -EFAULT : 0;
}

// socketcall: the i386 kernel's single socket entry. The first argument picks the call, the second points to the
// guest's array of its 32-bit arguments, which has as many entries as the call has arguments.
static long sys_socketcall(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	static const uint8_t nargs[21] = { 0, 3, 3, 3, 2, 3, 3, 3, 4, 4, 4, 6, 6, 2, 5, 5, 3, 3, 4, 5, 4 };
	const uint32_t call = a[0];
	if (call < 1 || call > 20)
		return -EINVAL;
	uint32_t s[6] = { 0 };
	long rc = copy_in(s, a[1], nargs[call] * sizeof(uint32_t));
	if (rc != 0)
		return rc;
	switch (call) {
	case 1: return emu_host_syscall(SYS_socket, (int32_t)s[0], (int32_t)s[1], (int32_t)s[2], 0, 0, 0);
	case 2:
	case 3:
		if (!guest_range_ok(s[1], s[2]))
			return -EFAULT;
		return emu_guest_host_syscall(call == 2 ? SYS_bind : SYS_connect, (int32_t)s[0], s[1], s[2], 0, 0, 0);
	case 4: return emu_host_syscall(SYS_listen, (int32_t)s[0], (int32_t)s[1], 0, 0, 0, 0);
	case 5:
	case 6:
	case 7:
		if ((rc = sockaddr_ok(s[1], s[2])) != 0)
			return rc;
		return emu_guest_host_syscall(call == 5 ? SYS_accept : call == 6 ? SYS_getsockname : SYS_getpeername,
			(int32_t)s[0], s[1], s[2], 0, 0, 0);
	case 8:
		if (!guest_range_ok(s[3], 2 * sizeof(int32_t)))
			return -EFAULT;
		return emu_host_syscall(SYS_socketpair, (int32_t)s[0], (int32_t)s[1], (int32_t)s[2], s[3], 0, 0);
	case 9:
	case 10:
		if (!guest_range_ok(s[1], s[2]))
			return -EFAULT;
		return emu_guest_host_syscall(call == 9 ? SYS_sendto : SYS_recvfrom, (int32_t)s[0], s[1], s[2], (int32_t)s[3], 0, 0);
	case 11:
		if (!guest_range_ok(s[1], s[2]) || !guest_range_ok(s[4], s[5]))
			return -EFAULT;
		return emu_guest_host_syscall(SYS_sendto, (int32_t)s[0], s[1], s[2], (int32_t)s[3], s[4], s[5]);
	case 12:
		if (!guest_range_ok(s[1], s[2]) || (rc = sockaddr_ok(s[4], s[5])) != 0)
			return rc ? rc : -EFAULT;
		return emu_guest_host_syscall(SYS_recvfrom, (int32_t)s[0], s[1], s[2], (int32_t)s[3], s[4], s[5]);
	case 13: return emu_host_syscall(SYS_shutdown, (int32_t)s[0], (int32_t)s[1], 0, 0, 0, 0);
	case 14:
	case 15: {
		if (!sockopt_translated((int32_t)s[1], s[2])) {
			if (diag_first(5, (s[1] << 16) ^ s[2]))
				dprintf(2, "[mldr/emu32] i386 socket option %d/%u is not translated: returning ENOSYS\n", (int32_t)s[1], s[2]);
			return -ENOSYS;
		}
		uint32_t len = s[4];
		if (call == 15 && copy_in(&len, s[4], sizeof(len)) != 0)
			return -EFAULT;
		if (!guest_range_ok(s[3], len))
			return -EFAULT;
		return emu_host_syscall(call == 14 ? SYS_setsockopt : SYS_getsockopt, (int32_t)s[0], (int32_t)s[1],
			(int32_t)s[2], s[3], s[4], 0);
	}
	case 16: return socket_msg(0, s);
	case 17: return socket_msg(1, s);
	case 18:
		if ((rc = sockaddr_ok(s[1], s[2])) != 0)
			return rc;
		return emu_guest_host_syscall(SYS_accept4, (int32_t)s[0], s[1], s[2], (int32_t)s[3], 0, 0);
	}
	if (diag_first(4, call))
		dprintf(2, "[mldr/emu32] i386 socketcall %u (%s) is not translated: returning ENOSYS\n", call,
			call == 19 ? "recvmmsg" : "sendmmsg");
	return -ENOSYS;
}

_Static_assert(sizeof(struct sembuf) == 6, "struct sembuf is 6 bytes on both ABIs");
_Static_assert(sizeof(struct seminfo) == 40, "struct seminfo is 40 bytes on both ABIs");
_Static_assert(sizeof(struct timespec) == 16 && offsetof(struct timespec, tv_nsec) == 8,
	"struct timespec is 16 bytes with tv_nsec at offset 8");

static long sys_semget(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return emu_host_syscall(SYS_semget, (int32_t)a[0], (int32_t)a[1], (int32_t)a[2], 0, 0, 0);
}

static long semop_common(int32_t semid, uint32_t sops_addr, uint32_t nsops, uint32_t ts_addr, int time64)
{
	if (nsops == 0 || semid < 0)
		return -EINVAL;
	const uint64_t bytes = (uint64_t)nsops * sizeof(struct sembuf);
	if (bytes > EMU_GUEST32_TOP || (uint64_t)sops_addr + bytes > EMU_GUEST32_TOP) {
		struct seminfo hinfo;
		memset(&hinfo, 0, sizeof(hinfo));
		long info_rc = emu_host_syscall(SYS_semctl, 0, 0, IPC_INFO, HPTR(&hinfo), 0, 0);
		if (info_rc >= 0 && hinfo.semopm > 0 && nsops > (uint32_t)hinfo.semopm)
			return -E2BIG;
		return -EFAULT;
	}
	struct timespec hts;
	if (ts_addr != 0) {
		if (time64) {
			if (copy_in(&hts, ts_addr, sizeof(hts)) != 0)
				return -EFAULT;
		} else {
			struct i386_timespec gts;
			if (copy_in(&gts, ts_addr, sizeof(gts)) != 0)
				return -EFAULT;
			emu_timespec_i386_to_host(&gts, &hts);
		}
	}
	return emu_guest_host_syscall(SYS_semtimedop, semid, sops_addr, nsops, ts_addr ? HPTR(&hts) : 0, 0, 0);
}

static long sys_semtimedop_time64(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return semop_common((int32_t)a[0], a[1], a[2], a[3], 1);
}

static long semctl_common(int32_t semid, int32_t semnum, int32_t cmd, uint32_t arg_u32, int from_ipc)
{
	const int has_ipc64 = (cmd & IPC_64) != 0;
	const int32_t base_cmd = cmd & ~IPC_64;

	switch (base_cmd) {
	case IPC_RMID:
	case GETPID:
	case GETVAL:
	case GETNCNT:
	case GETZCNT:
		return emu_host_syscall(SYS_semctl, semid, semnum, base_cmd, 0, 0, 0);
	case SETVAL:
		return emu_host_syscall(SYS_semctl, semid, semnum, SETVAL, (long)(int32_t)arg_u32, 0, 0);
	case IPC_SET: {
		if (from_ipc && !has_ipc64) {
			if (diag_first(6, 0x10000u | (uint32_t)base_cmd))
				dprintf(2, "[mldr/emu32] i386 legacy ipc semctl cmd %d without IPC_64 is not translated: returning ENOSYS\n", base_cmd);
			return -ENOSYS;
		}
		struct i386_semid64_ds gds;
		if (copy_in(&gds, arg_u32, sizeof(gds)) != 0)
			return -EFAULT;
		struct semid64_ds hds;
		emu_semid64_i386_to_host(&gds, &hds);
		return emu_host_syscall(SYS_semctl, semid, semnum, IPC_SET, HPTR(&hds), 0, 0);
	}
	case IPC_STAT:
	case SEM_STAT:
	case SEM_STAT_ANY: {
		if (from_ipc && !has_ipc64) {
			if (diag_first(6, 0x10000u | (uint32_t)base_cmd))
				dprintf(2, "[mldr/emu32] i386 legacy ipc semctl cmd %d without IPC_64 is not translated: returning ENOSYS\n", base_cmd);
			return -ENOSYS;
		}
		struct semid64_ds hds;
		memset(&hds, 0, sizeof(hds));
		long rc = emu_host_syscall(SYS_semctl, semid, semnum, base_cmd, HPTR(&hds), 0, 0);
		if (rc < 0)
			return rc;
		struct i386_semid64_ds gds;
		emu_semid64_host_to_i386(&hds, &gds);
		return copy_out(arg_u32, &gds, sizeof(gds)) != 0 ? -EFAULT : rc;
	}
	case IPC_INFO:
	case SEM_INFO: {
		struct seminfo hinfo;
		memset(&hinfo, 0, sizeof(hinfo));
		long rc = emu_host_syscall(SYS_semctl, semid, semnum, base_cmd, HPTR(&hinfo), 0, 0);
		if (rc < 0)
			return rc;
		return copy_out(arg_u32, &hinfo, sizeof(hinfo)) != 0 ? -EFAULT : rc;
	}
	case GETALL:
	case SETALL: {
		struct semid64_ds hds;
		memset(&hds, 0, sizeof(hds));
		long stat_rc = emu_host_syscall(SYS_semctl, semid, 0, IPC_STAT, HPTR(&hds), 0, 0);
		uint64_t nsems = hds.sem_nsems;
		if (stat_rc < 0) {
			if (stat_rc != -EACCES || base_cmd != SETALL)
				return stat_rc;
			// Write-only set: sem_nsems is unreadable, so fail closed against the live semmsl ceiling.
			struct seminfo hinfo;
			memset(&hinfo, 0, sizeof(hinfo));
			long info_rc = emu_host_syscall(SYS_semctl, 0, 0, IPC_INFO, HPTR(&hinfo), 0, 0);
			if (info_rc < 0 || hinfo.semmsl <= 0)
				return -EFAULT;
			nsems = (uint64_t)hinfo.semmsl;
		}
		if (arg_u32 == 0 || nsems > EMU_GUEST32_TOP / sizeof(uint16_t))
			return -EFAULT;
		const uint64_t bytes = nsems * sizeof(uint16_t);
		if ((uint64_t)arg_u32 + bytes > EMU_GUEST32_TOP)
			return -EFAULT;
		return emu_host_syscall(SYS_semctl, semid, semnum, base_cmd, arg_u32, 0, 0);
	}
	default:
		return -EINVAL;
	}
}

static long sys_semctl(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return semctl_common((int32_t)a[0], (int32_t)a[1], (int32_t)a[2], a[3], 0);
}

static long sys_shmat(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	uint32_t size = 0;
	long r = emu_guest32_shmat(emu_guest32_default(), (int32_t)a[0], a[1], (int32_t)a[2], &size);
	if (r >= 0) {
		emu_protect_code_range((uint64_t)r, size, (a[2] & SHM_RDONLY) ? PROT_READ : PROT_READ | PROT_WRITE);
		emu_invalidate_code_range((uint64_t)r, size);
	}
	return r;
}

static long sys_shmdt(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	uint32_t size = 0;
	long r = emu_guest32_shmdt(emu_guest32_default(), a[0], &size);
	if (r == 0) {
		emu_protect_code_range(a[0], size, PROT_NONE);
		emu_invalidate_code_range(a[0], size);
	}
	return r;
}

// The separate call takes the 64-bit form of the structure, with or without IPC_64.
static long sys_shmctl(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	const int32_t shmid = (int32_t)a[0];
	const int32_t cmd = (int32_t)a[1] & ~IPC_64;
	struct i386_shmid64_ds gds;
	struct shmid64_ds hds;

	switch (cmd) {
	case IPC_RMID:
		return emu_host_syscall(SYS_shmctl, shmid, cmd, 0, 0, 0, 0);
	case IPC_SET:
		if (copy_in(&gds, a[2], sizeof(gds)) != 0)
			return -EFAULT;
		emu_shmid64_i386_to_host(&gds, &hds);
		return emu_host_syscall(SYS_shmctl, shmid, cmd, HPTR(&hds), 0, 0, 0);
	case IPC_STAT: {
		memset(&hds, 0, sizeof(hds));
		long rc = emu_host_syscall(SYS_shmctl, shmid, cmd, HPTR(&hds), 0, 0, 0);
		if (rc < 0)
			return rc;
		emu_shmid64_host_to_i386(&hds, &gds);
		return copy_out(a[2], &gds, sizeof(gds)) != 0 ? -EFAULT : rc;
	}
	default:
		if (diag_first(6, 0x20000u | (uint32_t)cmd))
			dprintf(2, "[mldr/emu32] i386 shmctl cmd %d is not translated: returning ENOSYS\n", cmd);
		return -ENOSYS;
	}
}

static long sys_ipc(struct emu_i386_state* st, const uint32_t a[6])
{
	(void)st;
	const uint32_t op = a[0] & 0xffffu;
	switch (op) {
	case SEMOP:
		return semop_common((int32_t)a[1], a[4], a[2], 0, 0);
	case SEMGET:
		return emu_host_syscall(SYS_semget, (int32_t)a[1], (int32_t)a[2], (int32_t)a[3], 0, 0, 0);
	case SEMCTL: {
		if (a[4] == 0)
			return -EINVAL;
		uint32_t arg_u32 = 0;
		if (copy_in(&arg_u32, a[4], sizeof(arg_u32)) != 0)
			return -EFAULT;
		return semctl_common((int32_t)a[1], (int32_t)a[2], (int32_t)a[3], arg_u32, 1);
	}
	case SEMTIMEDOP:
		return semop_common((int32_t)a[1], a[4], a[2], a[5], 0);
	default:
		if (diag_first(6, op))
			dprintf(2, "[mldr/emu32] i386 ipc op %u is not translated: returning ENOSYS\n", op);
		return -ENOSYS;
	}
}

#define CUSTOM(nr, name, fn) [nr] = { name, fn, -1, -1, -1 }
#define DIRECT(nr, name, host) [nr] = { name, NULL, host, -1, -1 }
// A direct call that reads or writes a buffer: its address and length arguments.
#define DIRECT_BUF(nr, name, host, buf, len) [nr] = { name, NULL, host, buf, len }
// Known to the table so that the diagnostic can name it, not translated yet.
#define UNSUPPORTED(nr, name) [nr] = { name, NULL, -1, -1, -1 }

// Indexed by the Linux i386 syscall number (asm/unistd_32.h).
static const struct sys32_entry g_table[EMU_SYSCALL32_MAX] = {
	DIRECT(1, "exit", SYS_exit),
	DIRECT_BUF(3, "read", SYS_read, 1, 2),
	DIRECT_BUF(4, "write", SYS_write, 1, 2),
	CUSTOM(5, "open", sys_open),
	DIRECT(6, "close", SYS_close),
	CUSTOM(9, "link", sys_link),
	CUSTOM(10, "unlink", sys_unlink),
	DIRECT(12, "chdir", SYS_chdir),
	CUSTOM(13, "time", sys_time),
	CUSTOM(15, "chmod", sys_chmod),
	CUSTOM(19, "lseek", sys_lseek),
	DIRECT(20, "getpid", SYS_getpid),
	CUSTOM(33, "access", sys_access),
	DIRECT(36, "sync", SYS_sync),
	CUSTOM(38, "rename", sys_rename),
	CUSTOM(39, "mkdir", sys_mkdir),
	CUSTOM(40, "rmdir", sys_rmdir),
	DIRECT(41, "dup", SYS_dup),
	CUSTOM(42, "pipe", sys_pipe),
	DIRECT(60, "umask", SYS_umask),
	CUSTOM(63, "dup2", sys_dup2),
	DIRECT(61, "chroot", SYS_chroot),
	DIRECT(64, "getppid", SYS_getppid),
	CUSTOM(65, "getpgrp", sys_pgrp_prio),
	DIRECT(66, "setsid", SYS_setsid),
	CUSTOM(75, "setrlimit", sys_setrlimit),
	CUSTOM(77, "getrusage", sys_getrusage),
	CUSTOM(78, "gettimeofday", sys_gettimeofday),
	CUSTOM(83, "symlink", sys_symlink),
	CUSTOM(85, "readlink", sys_readlink),
	DIRECT(74, "sethostname", SYS_sethostname),
	DIRECT(94, "fchmod", SYS_fchmod),
	CUSTOM(96, "getpriority", sys_pgrp_prio),
	CUSTOM(97, "setpriority", sys_pgrp_prio),
	CUSTOM(104, "setitimer", sys_itimer),
	CUSTOM(105, "getitimer", sys_itimer),
	CUSTOM(116, "sysinfo", sys_sysinfo),
	DIRECT(118, "fsync", SYS_fsync),
	CUSTOM(132, "getpgid", sys_pgrp_prio),
	DIRECT(121, "setdomainname", SYS_setdomainname),
	DIRECT(133, "fchdir", SYS_fchdir),
	CUSTOM(136, "personality", sys_personality),
	CUSTOM(140, "_llseek", sys_llseek),
	CUSTOM(142, "_newselect", sys_select),
	CUSTOM(143, "flock", sys_flock),
	CUSTOM(144, "msync", sys_vm_range),
	CUSTOM(145, "readv", sys_readv),
	CUSTOM(146, "writev", sys_writev),
	CUSTOM(147, "getsid", sys_pgrp_prio),
	DIRECT(148, "fdatasync", SYS_fdatasync),
	CUSTOM(150, "mlock", sys_vm_range),
	CUSTOM(151, "munlock", sys_vm_range),
	DIRECT(158, "sched_yield", SYS_sched_yield),
	CUSTOM(162, "nanosleep", sys_nanosleep),
	CUSTOM(168, "poll", sys_poll),
	CUSTOM(180, "pread64", sys_pread64),
	CUSTOM(181, "pwrite64", sys_pwrite64),
	DIRECT_BUF(183, "getcwd", SYS_getcwd, 0, 1),
	CUSTOM(184, "capget", sys_capget),
	CUSTOM(185, "capset", sys_capset),
	CUSTOM(191, "ugetrlimit", sys_ugetrlimit),
	CUSTOM(187, "sendfile", sys_sendfile),
	CUSTOM(239, "sendfile64", sys_sendfile64),
	CUSTOM(324, "fallocate", sys_fallocate),
	CUSTOM(383, "statx", sys_statx),
	CUSTOM(193, "truncate64", sys_truncate64),
	CUSTOM(194, "ftruncate64", sys_ftruncate64),
	CUSTOM(195, "stat64", sys_stat64),
	CUSTOM(196, "lstat64", sys_lstat64),
	CUSTOM(197, "fstat64", sys_fstat64),
	CUSTOM(198, "lchown32", sys_chown32),
	DIRECT(199, "getuid32", SYS_getuid),
	DIRECT(200, "getgid32", SYS_getgid),
	DIRECT(201, "geteuid32", SYS_geteuid),
	DIRECT(202, "getegid32", SYS_getegid),
	DIRECT(207, "fchown32", SYS_fchown),
	CUSTOM(212, "chown32", sys_chown32),
	CUSTOM(218, "mincore", sys_mincore),
	CUSTOM(219, "madvise", sys_vm_range),
	CUSTOM(220, "getdents64", sys_getdents64),
	DIRECT(224, "gettid", SYS_gettid),
	CUSTOM(226, "setxattr", sys_xattr),
	CUSTOM(227, "lsetxattr", sys_xattr),
	CUSTOM(228, "fsetxattr", sys_xattr),
	CUSTOM(229, "getxattr", sys_xattr),
	CUSTOM(230, "lgetxattr", sys_xattr),
	CUSTOM(231, "fgetxattr", sys_xattr),
	CUSTOM(232, "listxattr", sys_xattr),
	CUSTOM(233, "llistxattr", sys_xattr),
	CUSTOM(234, "flistxattr", sys_xattr),
	CUSTOM(235, "removexattr", sys_xattr),
	CUSTOM(236, "lremovexattr", sys_xattr),
	CUSTOM(237, "fremovexattr", sys_xattr),
	CUSTOM(240, "futex", sys_futex),
	DIRECT(252, "exit_group", SYS_exit_group),
	CUSTOM(254, "epoll_create", sys_epoll_create),
	CUSTOM(255, "epoll_ctl", sys_epoll_ctl),
	CUSTOM(256, "epoll_wait", sys_epoll_wait),
	CUSTOM(265, "clock_gettime", sys_clock_gettime),
	CUSTOM(266, "clock_getres", sys_clock_getres),
	CUSTOM(267, "clock_nanosleep", sys_clock_nanosleep),
	CUSTOM(268, "statfs64", sys_statfs64),
	CUSTOM(269, "fstatfs64", sys_statfs64),
	CUSTOM(271, "utimes", sys_utimes),
	CUSTOM(291, "inotify_init", sys_inotify_init),
	CUSTOM(292, "inotify_add_watch", sys_inotify_add_watch),
	CUSTOM(293, "inotify_rm_watch", sys_inotify_rm_watch),
	CUSTOM(295, "openat", sys_openat),
	CUSTOM(296, "mkdirat", sys_mkdirat),
	CUSTOM(297, "mknodat", sys_mknodat),
	CUSTOM(298, "fchownat", sys_fchownat),
	CUSTOM(300, "fstatat64", sys_fstatat64),
	CUSTOM(301, "unlinkat", sys_unlinkat),
	CUSTOM(302, "renameat", sys_renameat),
	CUSTOM(303, "linkat", sys_linkat),
	CUSTOM(304, "symlinkat", sys_symlinkat),
	CUSTOM(305, "readlinkat", sys_readlinkat),
	CUSTOM(306, "fchmodat", sys_fchmodat),
	CUSTOM(307, "faccessat", sys_faccessat),
	CUSTOM(308, "pselect6", sys_select),
	CUSTOM(309, "ppoll", sys_ppoll),
	CUSTOM(318, "getcpu", sys_getcpu),
	CUSTOM(319, "epoll_pwait", sys_epoll_wait),
	CUSTOM(320, "utimensat", sys_utimensat),
	CUSTOM(322, "timerfd_create", sys_timerfd_create),
	CUSTOM(323, "eventfd", sys_eventfd),
	CUSTOM(325, "timerfd_settime", sys_timerfd_settime),
	CUSTOM(326, "timerfd_gettime", sys_timerfd_gettime),
	CUSTOM(327, "signalfd4", sys_signalfd4),
	CUSTOM(328, "eventfd2", sys_eventfd2),
	CUSTOM(329, "epoll_create1", sys_epoll_create1),
	DIRECT(330, "dup3", SYS_dup3),
	CUSTOM(331, "pipe2", sys_pipe2),
	CUSTOM(332, "inotify_init1", sys_inotify_init1),
	CUSTOM(333, "preadv", sys_preadv),
	CUSTOM(334, "pwritev", sys_pwritev),
	CUSTOM(340, "prlimit64", sys_prlimit64),
	CUSTOM(347, "process_vm_readv", sys_process_vm_readv),
	CUSTOM(348, "process_vm_writev", sys_process_vm_writev),
	DIRECT(344, "syncfs", SYS_syncfs),
	CUSTOM(353, "renameat2", sys_renameat),
	CUSTOM(437, "openat2", sys_openat2),
	CUSTOM(439, "faccessat2", sys_faccessat2),
	DIRECT_BUF(355, "getrandom", SYS_getrandom, 0, 1),
	// backs anonymous shared memory (MAP_SHARED | MAP_ANON); the name is a string, the flags are the same
	DIRECT(356, "memfd_create", SYS_memfd_create),
	// ptrace() waits for a tracee that is not its child on the pidfd
	DIRECT(434, "pidfd_open", SYS_pidfd_open),

	CUSTOM(45, "brk", sys_brk),
	CUSTOM(91, "munmap", sys_munmap),
	CUSTOM(125, "mprotect", sys_mprotect),
	CUSTOM(163, "mremap", sys_mremap),
	CUSTOM(192, "mmap2", sys_mmap2),

	CUSTOM(54, "ioctl", sys_ioctl),
	CUSTOM(57, "setpgid", sys_pgrp_prio),
	CUSTOM(102, "socketcall", sys_socketcall),
	CUSTOM(117, "ipc", sys_ipc),
	CUSTOM(122, "uname", sys_uname),
	CUSTOM(393, "semget", sys_semget),
	CUSTOM(394, "semctl", sys_semctl),
	DIRECT(395, "shmget", SYS_shmget),
	CUSTOM(396, "shmctl", sys_shmctl),
	CUSTOM(397, "shmat", sys_shmat),
	CUSTOM(398, "shmdt", sys_shmdt),
	CUSTOM(420, "semtimedop_time64", sys_semtimedop_time64),
	CUSTOM(55, "fcntl", sys_fcntl),
	CUSTOM(221, "fcntl64", sys_fcntl),
	CUSTOM(243, "set_thread_area", sys_set_thread_area),
	CUSTOM(244, "get_thread_area", sys_get_thread_area),
	CUSTOM(2, "fork", sys_fork),
	CUSTOM(7, "waitpid", sys_waitpid),
	CUSTOM(11, "execve", sys_execve),
	CUSTOM(37, "kill", sys_kill),
	CUSTOM(114, "wait4", sys_wait4),
	CUSTOM(172, "prctl", sys_prctl),
	CUSTOM(173, "rt_sigreturn", sys_rt_sigreturn),
	CUSTOM(174, "rt_sigaction", sys_rt_sigaction),
	CUSTOM(175, "rt_sigprocmask", sys_rt_sigprocmask),
	CUSTOM(176, "rt_sigpending", sys_rt_sigpending),
	CUSTOM(177, "rt_sigtimedwait", sys_rt_sigtimedwait),
	CUSTOM(178, "rt_sigqueueinfo", sys_rt_sigqueueinfo),
	CUSTOM(179, "rt_sigsuspend", sys_rt_sigsuspend),
	CUSTOM(186, "sigaltstack", sys_sigaltstack),
	CUSTOM(270, "tgkill", sys_tgkill),
	CUSTOM(284, "waitid", sys_waitid),

	UNSUPPORTED(21, "mount"),
	UNSUPPORTED(26, "ptrace"),
	UNSUPPORTED(51, "acct"),
	UNSUPPORTED(52, "umount2"),
	UNSUPPORTED(82, "select"),
	UNSUPPORTED(87, "swapon"),
	UNSUPPORTED(88, "reboot"),
	UNSUPPORTED(90, "mmap"),
	UNSUPPORTED(101, "ioperm"),
	UNSUPPORTED(110, "iopl"),
	UNSUPPORTED(115, "swapoff"),
	UNSUPPORTED(119, "sigreturn"),
	UNSUPPORTED(120, "clone"),
	UNSUPPORTED(123, "modify_ldt"),
	UNSUPPORTED(131, "quotactl"),
	UNSUPPORTED(141, "getdents"),
	UNSUPPORTED(190, "vfork"),
};

// An entry made with DIRECT or DIRECT_BUF (an unset one has no name)
static int has_host_call(const struct sys32_entry* entry)
{
	return entry->name != NULL && entry->fn == NULL && entry->host_nr >= 0;
}

const char* emu_syscall32_name(uint32_t nr)
{
	return nr < EMU_SYSCALL32_MAX ? g_table[nr].name : NULL;
}

int emu_syscall32_is_translated(uint32_t nr)
{
	return nr < EMU_SYSCALL32_MAX && (g_table[nr].fn || has_host_call(&g_table[nr]));
}

static void report_unsupported(uint32_t nr)
{
	if (!diag_first(0, nr))
		return;
	const char* name = emu_syscall32_name(nr);
	dprintf(2, "[mldr/emu32] i386 syscall %u (%s) is not translated: returning ENOSYS\n", nr,
		name ? name : "not in the table");
}

static long dispatch_syscall32(struct emu_i386_state* state)
{
	const uint32_t nr = state->eax;
	// the stubs of the guest's elf_calls table and dlsym'd functions (emu_stub32.h) enter here with a number no kernel has
	long stub_ret;
	if (emu_stub32_dispatch(state, &stub_ret))
		return stub_ret;
	const uint32_t a[6] = { state->ebx, state->ecx, state->edx, state->esi, state->edi, state->ebp };
	const struct sys32_entry* entry = nr < EMU_SYSCALL32_MAX ? &g_table[nr] : NULL;
	long ret;

	if (entry && entry->fn) {
		ret = entry->fn(state, a);
	} else if (entry && has_host_call(entry) && entry->buf >= 0 && !guest_range_ok(a[entry->buf], a[entry->len])) {
		ret = -EFAULT;
	} else if (entry && has_host_call(entry)) {
		ret = emu_guest_host_syscall(entry->host_nr, a[0], a[1], a[2], a[3], a[4], a[5]);
	} else {
		report_unsupported(nr);
		ret = -ENOSYS;
	}
	if (!state->frame_restored)
		state->eax = (uint32_t)ret;
	state->unwind_thread = emu_elfcalls_has_pending_terminate() ? 1 : 0;
	return ret;
}

long emu_linux_syscall32_dispatch(struct emu_i386_state* state)
{
	if (!state)
		return -EINVAL;
	emu_guest_syscall_release_held();
	struct emu_i386_state entry = *state;
	for (;;) {
		emu_guest_syscall_reset();
		long ret = dispatch_syscall32(state);
		if (emu_guest_syscall_finish(ret, state->unwind_thread, state->frame_restored, &state->signal_request))
			return ret;
		long timeout_left = emu_guest_take_wait_timeout_left();
		if (timeout_left >= 0)
			entry.esi = (uint32_t)timeout_left;
		*state = entry;
	}
}
