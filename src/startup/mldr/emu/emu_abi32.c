#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_abi32.h"
#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

void emu_stat_host_to_i386(const struct emu_host_kernel_stat* host, struct i386_stat64* guest)
{
	memset(guest, 0, sizeof(*guest));
	guest->st_dev = host->st_dev;
	guest->st_ino32 = (uint32_t)host->st_ino;
	guest->st_ino = host->st_ino;
	guest->st_mode = host->st_mode;
	guest->st_nlink = host->st_nlink;
	guest->st_uid = host->st_uid;
	guest->st_gid = host->st_gid;
	guest->st_rdev = host->st_rdev;
	guest->st_size = host->st_size;
	guest->st_blksize = (uint32_t)host->st_blksize;
	guest->st_blocks = (uint64_t)host->st_blocks;
	guest->st_atime_sec = (uint32_t)host->st_atime_sec;
	guest->st_atime_nsec = (uint32_t)host->st_atime_nsec;
	guest->st_mtime_sec = (uint32_t)host->st_mtime_sec;
	guest->st_mtime_nsec = (uint32_t)host->st_mtime_nsec;
	guest->st_ctime_sec = (uint32_t)host->st_ctime_sec;
	guest->st_ctime_nsec = (uint32_t)host->st_ctime_nsec;
}

void emu_rusage_host_to_i386(const struct rusage* host, struct i386_rusage* guest)
{
	memset(guest, 0, sizeof(*guest));
	guest->ru_utime.tv_sec = (int32_t)host->ru_utime.tv_sec;
	guest->ru_utime.tv_usec = (int32_t)host->ru_utime.tv_usec;
	guest->ru_stime.tv_sec = (int32_t)host->ru_stime.tv_sec;
	guest->ru_stime.tv_usec = (int32_t)host->ru_stime.tv_usec;
	guest->ru_maxrss = (int32_t)host->ru_maxrss;
	guest->ru_ixrss = (int32_t)host->ru_ixrss;
	guest->ru_idrss = (int32_t)host->ru_idrss;
	guest->ru_isrss = (int32_t)host->ru_isrss;
	guest->ru_minflt = (int32_t)host->ru_minflt;
	guest->ru_majflt = (int32_t)host->ru_majflt;
	guest->ru_nswap = (int32_t)host->ru_nswap;
	guest->ru_inblock = (int32_t)host->ru_inblock;
	guest->ru_oublock = (int32_t)host->ru_oublock;
	guest->ru_msgsnd = (int32_t)host->ru_msgsnd;
	guest->ru_msgrcv = (int32_t)host->ru_msgrcv;
	guest->ru_nsignals = (int32_t)host->ru_nsignals;
	guest->ru_nvcsw = (int32_t)host->ru_nvcsw;
	guest->ru_nivcsw = (int32_t)host->ru_nivcsw;
}

void emu_epoll_event_i386_to_host(const struct i386_epoll_event* guest, struct epoll_event* host)
{
	memset(host, 0, sizeof(*host));
	host->events = guest->events;
	host->data.u64 = guest->data;
}

void emu_epoll_event_host_to_i386(const struct epoll_event* host, struct i386_epoll_event* guest)
{
	guest->events = host->events;
	guest->data = host->data.u64;
}

static int fits_i32(int64_t v)
{
	return v >= INT32_MIN && v <= INT32_MAX;
}

void emu_flock_i386_to_host(const struct i386_flock* guest, struct flock* host)
{
	*host = (struct flock){ .l_type = guest->l_type, .l_whence = guest->l_whence,
		.l_start = guest->l_start, .l_len = guest->l_len, .l_pid = guest->l_pid };
}

int emu_flock_host_to_i386(const struct flock* host, struct i386_flock* guest)
{
	if (!fits_i32(host->l_start) || !fits_i32(host->l_len))
		return -EOVERFLOW;
	*guest = (struct i386_flock){ .l_type = host->l_type, .l_whence = host->l_whence,
		.l_start = (int32_t)host->l_start, .l_len = (int32_t)host->l_len, .l_pid = (int32_t)host->l_pid };
	return 0;
}

void emu_flock64_i386_to_host(const struct i386_flock64* guest, struct flock* host)
{
	*host = (struct flock){ .l_type = guest->l_type, .l_whence = guest->l_whence,
		.l_start = guest->l_start, .l_len = guest->l_len, .l_pid = guest->l_pid };
}

void emu_flock64_host_to_i386(const struct flock* host, struct i386_flock64* guest)
{
	*guest = (struct i386_flock64){ .l_type = host->l_type, .l_whence = host->l_whence,
		.l_start = host->l_start, .l_len = host->l_len, .l_pid = (int32_t)host->l_pid };
}

void emu_rlimit_i386_to_host(const struct i386_rlimit* guest, struct rlimit* host)
{
	host->rlim_cur = guest->rlim_cur == UINT32_MAX ? RLIM_INFINITY : guest->rlim_cur;
	host->rlim_max = guest->rlim_max == UINT32_MAX ? RLIM_INFINITY : guest->rlim_max;
}

void emu_rlimit_host_to_i386(const struct rlimit* host, struct i386_rlimit* guest)
{
	guest->rlim_cur = host->rlim_cur >= UINT32_MAX ? UINT32_MAX : (uint32_t)host->rlim_cur;
	guest->rlim_max = host->rlim_max >= UINT32_MAX ? UINT32_MAX : (uint32_t)host->rlim_max;
}

void emu_statfs_host_to_i386(const struct statfs* host, struct i386_statfs64* guest)
{
	*guest = (struct i386_statfs64){ .f_type = (uint32_t)host->f_type, .f_bsize = (uint32_t)host->f_bsize,
		.f_blocks = host->f_blocks, .f_bfree = host->f_bfree, .f_bavail = host->f_bavail,
		.f_files = host->f_files, .f_ffree = host->f_ffree, .f_namelen = (uint32_t)host->f_namelen,
		.f_frsize = (uint32_t)host->f_frsize, .f_flags = (uint32_t)host->f_flags };
	memcpy(guest->f_fsid, &host->f_fsid, sizeof(guest->f_fsid));
}

void emu_sysinfo_host_to_i386(const struct sysinfo* host, struct i386_sysinfo* guest)
{
	memset(guest, 0, sizeof(*guest));
	guest->uptime = host->uptime > INT32_MAX ? INT32_MAX : (int32_t)host->uptime;
	for (int i = 0; i < 3; i++)
		guest->loads[i] = host->loads[i] > UINT32_MAX ? UINT32_MAX : (uint32_t)host->loads[i];
	guest->procs = host->procs;
	const unsigned long mem_bits = host->totalram | host->freeram | host->sharedram | host->bufferram |
		host->totalswap | host->freeswap | host->totalhigh | host->freehigh;
	uint32_t unit = host->mem_unit ? host->mem_unit : 1u, shift = 0;
	while ((mem_bits >> shift) > UINT32_MAX && (unit << 1) != 0) {
		unit <<= 1;
		shift++;
	}
	guest->totalram = (uint32_t)(host->totalram >> shift);
	guest->freeram = (uint32_t)(host->freeram >> shift);
	guest->sharedram = (uint32_t)(host->sharedram >> shift);
	guest->bufferram = (uint32_t)(host->bufferram >> shift);
	guest->totalswap = (uint32_t)(host->totalswap >> shift);
	guest->freeswap = (uint32_t)(host->freeswap >> shift);
	guest->totalhigh = (uint32_t)(host->totalhigh >> shift);
	guest->freehigh = (uint32_t)(host->freehigh >> shift);
	guest->mem_unit = unit;
}

void emu_siginfo_host_to_i386(const siginfo_t* host, struct i386_siginfo* guest)
{
	memset(guest, 0, sizeof(*guest));
	const int sig = host->si_signo;
	if (sig <= 0)
		return;
	guest->si_signo = sig;
	guest->si_errno = host->si_errno;
	guest->si_code = host->si_code;
	int32_t* f = guest->sifields;
	if (host->si_code > SI_USER && host->si_code < SI_KERNEL) {
		if (sig == SIGCHLD) {
			f[0] = host->si_pid;
			f[1] = (int32_t)host->si_uid;
			f[2] = host->si_status;
			f[3] = (int32_t)host->si_utime;
			f[4] = (int32_t)host->si_stime;
		} else if (sig == SIGSEGV || sig == SIGBUS || sig == SIGTRAP || sig == SIGILL || sig == SIGFPE) {
			f[0] = (int32_t)(uint32_t)(uintptr_t)host->si_addr;
		} else if (sig == SIGPOLL) {
			f[0] = (int32_t)host->si_band;
			f[1] = host->si_fd;
		} else if (sig == SIGSYS) {
			f[0] = (int32_t)(uint32_t)(uintptr_t)host->si_call_addr;
			f[1] = host->si_syscall;
			f[2] = (int32_t)(0x40000000u | 3u);
		} else {
			f[0] = host->si_pid;
			f[1] = (int32_t)host->si_uid;
		}
	} else if (host->si_code == SI_TIMER) {
		f[0] = host->si_timerid;
		f[1] = host->si_overrun;
		f[2] = host->si_int;
	} else if (host->si_code == SI_SIGIO) {
		f[0] = (int32_t)host->si_band;
		f[1] = host->si_fd;
	} else if (host->si_code < 0) {
		f[0] = host->si_pid;
		f[1] = (int32_t)host->si_uid;
		f[2] = host->si_int;
	} else {
		f[0] = host->si_pid;
		f[1] = (int32_t)host->si_uid;
	}
}

void emu_timespec_i386_to_host(const struct i386_timespec* guest, struct timespec* host)
{
	host->tv_sec = guest->tv_sec;
	host->tv_nsec = guest->tv_nsec;
}

int emu_timespec_host_to_i386(const struct timespec* host, struct i386_timespec* guest)
{
	if (!fits_i32(host->tv_sec))
		return -EOVERFLOW;
	guest->tv_sec = (int32_t)host->tv_sec;
	guest->tv_nsec = (int32_t)host->tv_nsec;
	return 0;
}

void emu_itimerspec_i386_to_host(const struct i386_itimerspec* guest, struct itimerspec* host)
{
	emu_timespec_i386_to_host(&guest->it_interval, &host->it_interval);
	emu_timespec_i386_to_host(&guest->it_value, &host->it_value);
}

int emu_itimerspec_host_to_i386(const struct itimerspec* host, struct i386_itimerspec* guest)
{
	int rc = emu_timespec_host_to_i386(&host->it_interval, &guest->it_interval);
	return rc != 0 ? rc : emu_timespec_host_to_i386(&host->it_value, &guest->it_value);
}

void emu_timeval_i386_to_host(const struct i386_timeval* guest, struct timeval* host)
{
	host->tv_sec = guest->tv_sec;
	host->tv_usec = guest->tv_usec;
}

int emu_timeval_host_to_i386(const struct timeval* host, struct i386_timeval* guest)
{
	if (!fits_i32(host->tv_sec))
		return -EOVERFLOW;
	guest->tv_sec = (int32_t)host->tv_sec;
	guest->tv_usec = (int32_t)host->tv_usec;
	return 0;
}

void emu_itimerval_i386_to_host(const struct i386_itimerval* guest, struct itimerval* host)
{
	emu_timeval_i386_to_host(&guest->it_interval, &host->it_interval);
	emu_timeval_i386_to_host(&guest->it_value, &host->it_value);
}

int emu_itimerval_host_to_i386(const struct itimerval* host, struct i386_itimerval* guest)
{
	int rc = emu_timeval_host_to_i386(&host->it_interval, &guest->it_interval);
	return rc != 0 ? rc : emu_timeval_host_to_i386(&host->it_value, &guest->it_value);
}

int emu_iovec_i386_to_host(const struct i386_iovec* guest, struct iovec* host, size_t count)
{
	if (count > EMU_I386_IOV_MAX)
		return -EINVAL;
	for (size_t i = 0; i < count; i++) {
		if ((uint64_t)guest[i].iov_base + guest[i].iov_len > (1ULL << 32))
			return -EFAULT;
		host[i].iov_base = (void*)(uintptr_t)guest[i].iov_base;
		host[i].iov_len = guest[i].iov_len;
	}
	return 0;
}

#define GUEST_ALIGN(n) (((n) + 3) & ~(size_t)3)
#define HOST_ALIGN(n)  (((n) + 7) & ~(size_t)7)
#define HOST_CMSG_HDR  sizeof(struct cmsghdr)

// SO_TIMESTAMP_OLD, SO_TIMESTAMPNS_OLD and SO_TIMESTAMPING_OLD of asm-generic/socket.h: their data has a 32-bit
// time_t on the guest. The *_NEW ones carry 64-bit times on both ABIs and pass as they are.
static int cmsg_is_timestamp(int level, int type)
{
	return level == SOL_SOCKET && (type == 29 || type == 35 || type == 37);
}

long emu_cmsg_i386_to_host(const void* guest, size_t guest_len, void* host, size_t host_cap)
{
	const uint8_t* in = guest;
	uint8_t* out = host;
	size_t rd = 0, wr = 0;
	while (guest_len - rd >= sizeof(struct i386_cmsghdr)) {
		struct i386_cmsghdr g;
		memcpy(&g, in + rd, sizeof(g));
		if (g.cmsg_len < sizeof(g) || g.cmsg_len > guest_len - rd)
			return -EINVAL;
		if (cmsg_is_timestamp(g.cmsg_level, g.cmsg_type))
			return -EOPNOTSUPP;
		const size_t data = g.cmsg_len - sizeof(g);
		if (HOST_ALIGN(HOST_CMSG_HDR + data) > host_cap - wr)
			return -ENOMEM;
		struct cmsghdr h = { .cmsg_len = HOST_CMSG_HDR + data, .cmsg_level = g.cmsg_level, .cmsg_type = g.cmsg_type };
		memset(out + wr, 0, HOST_ALIGN(HOST_CMSG_HDR + data));
		memcpy(out + wr, &h, sizeof(h));
		memcpy(out + wr + HOST_CMSG_HDR, in + rd + sizeof(g), data);
		wr += HOST_ALIGN(HOST_CMSG_HDR + data);
		rd += GUEST_ALIGN(g.cmsg_len) < guest_len - rd ? GUEST_ALIGN(g.cmsg_len) : guest_len - rd;
	}
	return (long)wr;
}

long emu_cmsg_host_to_i386(const void* host, size_t host_len, void* guest, size_t guest_cap, int* truncated)
{
	const uint8_t* in = host;
	uint8_t* out = guest;
	size_t rd = 0, wr = 0;
	*truncated = 0;
	while (host_len - rd >= HOST_CMSG_HDR) {
		struct cmsghdr h;
		memcpy(&h, in + rd, sizeof(h));
		if (h.cmsg_len < HOST_CMSG_HDR || h.cmsg_len > host_len - rd)
			return -EINVAL;
		if (cmsg_is_timestamp(h.cmsg_level, h.cmsg_type))
			return -EOPNOTSUPP;
		const size_t data = h.cmsg_len - HOST_CMSG_HDR;
		const int rights = h.cmsg_level == SOL_SOCKET && h.cmsg_type == SCM_RIGHTS;
		const size_t room = guest_cap - wr;
		// How much of the data the guest gets: all of it, or (as the kernel does for descriptors) as many whole
		// ones as fit, or nothing when it is not that kind of message or the first one that did not fit came before.
		size_t take = data;
		if (*truncated || GUEST_ALIGN(sizeof(struct i386_cmsghdr) + data) > room) {
			take = !*truncated && rights && room >= sizeof(struct i386_cmsghdr) + sizeof(int) ?
				(room - sizeof(struct i386_cmsghdr)) & ~(sizeof(int) - 1) : 0;
			*truncated = 1;
		}
		if (take) {
			struct i386_cmsghdr g = { .cmsg_len = (uint32_t)(sizeof(struct i386_cmsghdr) + take), .cmsg_level = h.cmsg_level, .cmsg_type = h.cmsg_type };
			memset(out + wr, 0, GUEST_ALIGN(sizeof(g) + take));
			memcpy(out + wr, &g, sizeof(g));
			memcpy(out + wr + sizeof(g), in + rd + HOST_CMSG_HDR, take);
			wr += GUEST_ALIGN(sizeof(g) + take);
		}
		// The descriptors that are not delivered would leak: close them.
		for (size_t i = take; rights && i + sizeof(int) <= data; i += sizeof(int)) {
			int fd;
			memcpy(&fd, in + rd + HOST_CMSG_HDR + i, sizeof(fd));
			close(fd);
		}
		rd += HOST_ALIGN(h.cmsg_len) < host_len - rd ? HOST_ALIGN(h.cmsg_len) : host_len - rd;
	}
	return (long)wr;
}

void emu_semid64_i386_to_host(const struct i386_semid64_ds* guest, struct semid64_ds* host)
{
	memset(host, 0, sizeof(*host));
	host->sem_perm.key = guest->sem_perm.key;
	host->sem_perm.uid = guest->sem_perm.uid;
	host->sem_perm.gid = guest->sem_perm.gid;
	host->sem_perm.cuid = guest->sem_perm.cuid;
	host->sem_perm.cgid = guest->sem_perm.cgid;
	host->sem_perm.mode = guest->sem_perm.mode;
	host->sem_perm.seq = guest->sem_perm.seq;
	host->sem_otime = (long)(((uint64_t)guest->sem_otime_high << 32) | guest->sem_otime);
	host->sem_ctime = (long)(((uint64_t)guest->sem_ctime_high << 32) | guest->sem_ctime);
	host->sem_nsems = guest->sem_nsems;
}

void emu_semid64_host_to_i386(const struct semid64_ds* host, struct i386_semid64_ds* guest)
{
	const uint64_t otime = (uint64_t)host->sem_otime;
	const uint64_t ctime = (uint64_t)host->sem_ctime;
	memset(guest, 0, sizeof(*guest));
	guest->sem_perm.key = host->sem_perm.key;
	guest->sem_perm.uid = host->sem_perm.uid;
	guest->sem_perm.gid = host->sem_perm.gid;
	guest->sem_perm.cuid = host->sem_perm.cuid;
	guest->sem_perm.cgid = host->sem_perm.cgid;
	guest->sem_perm.mode = (uint16_t)host->sem_perm.mode;
	guest->sem_perm.seq = host->sem_perm.seq;
	guest->sem_otime = (uint32_t)otime;
	guest->sem_otime_high = (uint32_t)(otime >> 32);
	guest->sem_ctime = (uint32_t)ctime;
	guest->sem_ctime_high = (uint32_t)(ctime >> 32);
	guest->sem_nsems = (uint32_t)host->sem_nsems;
}

void emu_shmid64_i386_to_host(const struct i386_shmid64_ds* guest, struct shmid64_ds* host)
{
	memset(host, 0, sizeof(*host));
	host->shm_perm.uid = guest->shm_perm.uid;
	host->shm_perm.gid = guest->shm_perm.gid;
	host->shm_perm.mode = guest->shm_perm.mode;
}

void emu_shmid64_host_to_i386(const struct shmid64_ds* host, struct i386_shmid64_ds* guest)
{
	const uint64_t atime = (uint64_t)host->shm_atime;
	const uint64_t dtime = (uint64_t)host->shm_dtime;
	const uint64_t ctime = (uint64_t)host->shm_ctime;
	memset(guest, 0, sizeof(*guest));
	guest->shm_perm.key = host->shm_perm.key;
	guest->shm_perm.uid = host->shm_perm.uid;
	guest->shm_perm.gid = host->shm_perm.gid;
	guest->shm_perm.cuid = host->shm_perm.cuid;
	guest->shm_perm.cgid = host->shm_perm.cgid;
	guest->shm_perm.mode = (uint16_t)host->shm_perm.mode;
	guest->shm_perm.seq = host->shm_perm.seq;
	guest->shm_segsz = (uint32_t)host->shm_segsz;
	guest->shm_atime = (uint32_t)atime;
	guest->shm_atime_high = (uint32_t)(atime >> 32);
	guest->shm_dtime = (uint32_t)dtime;
	guest->shm_dtime_high = (uint32_t)(dtime >> 32);
	guest->shm_ctime = (uint32_t)ctime;
	guest->shm_ctime_high = (uint32_t)(ctime >> 32);
	guest->shm_cpid = host->shm_cpid;
	guest->shm_lpid = host->shm_lpid;
	guest->shm_nattch = (uint32_t)host->shm_nattch;
}
