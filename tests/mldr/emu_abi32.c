#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "emu/emu_abi32.h"

static int failures = 0;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

// A field of the i386 stat64 read at its byte offset from the public layout, independent of the struct.
static uint64_t at(const struct i386_stat64* st, size_t offset, size_t size)
{
	uint64_t v = 0;
	memcpy(&v, (const uint8_t*)st + offset, size);
	return v;
}

static void test_stat(void)
{
	struct emu_host_kernel_stat host;
	memset(&host, 0xaa, sizeof(host));
	host.st_dev = 0x0000000100000802ULL;
	host.st_ino = 0x123456789abcULL;
	host.st_mode = 0100644;
	host.st_nlink = 3;
	host.st_uid = 1000;
	host.st_gid = 1001;
	host.st_rdev = 0x501;
	host.st_size = 0x100000005LL;
	host.st_blksize = 4096;
	host.st_blocks = 0x200000001LL;
	host.st_atime_sec = 0x100000001LL;
	host.st_atime_nsec = 11;
	host.st_mtime_sec = 1700000000;
	host.st_mtime_nsec = 22;
	host.st_ctime_sec = 1700000001;
	host.st_ctime_nsec = 33;

	struct i386_stat64 guest;
	memset(&guest, 0x55, sizeof(guest));
	emu_stat_host_to_i386(&host, &guest);
	check(at(&guest, 0, 8) == 0x0000000100000802ULL, "st_dev at offset 0");
	check(at(&guest, 8, 4) == 0, "the pad after st_dev is zero");
	check(at(&guest, 12, 4) == 0x56789abcULL, "the 32-bit inode at offset 12 is the truncated one");
	check(at(&guest, 88, 8) == 0x123456789abcULL, "the full inode is last, at offset 88");
	check(at(&guest, 16, 4) == 0100644 && at(&guest, 20, 4) == 3, "mode and nlink at 16 and 20");
	check(at(&guest, 24, 4) == 1000 && at(&guest, 28, 4) == 1001, "uid and gid at 24 and 28");
	check(at(&guest, 32, 8) == 0x501 && at(&guest, 40, 4) == 0, "st_rdev at 32 with its pad");
	check(at(&guest, 44, 8) == 0x100000005ULL, "a size over 4 GiB is kept at offset 44");
	check(at(&guest, 52, 4) == 4096, "st_blksize at 52");
	check(at(&guest, 56, 8) == 0x200000001ULL, "st_blocks at 56");
	check(at(&guest, 64, 4) == 1 && at(&guest, 68, 4) == 11, "atime is truncated to 32 bits, with its nanoseconds");
	check(at(&guest, 72, 4) == 1700000000 && at(&guest, 76, 4) == 22, "mtime at 72");
	check(at(&guest, 80, 4) == 1700000001 && at(&guest, 84, 4) == 33, "ctime at 80");
}

static void test_time(void)
{
	struct i386_timespec ts = { -5, -1 };
	struct timespec host;
	emu_timespec_i386_to_host(&ts, &host);
	check(host.tv_sec == -5 && host.tv_nsec == -1, "guest timespec fields are sign-extended");
	struct i386_timeval tv = { 7, 999999 };
	struct timeval htv;
	emu_timeval_i386_to_host(&tv, &htv);
	check(htv.tv_sec == 7 && htv.tv_usec == 999999, "guest timeval is widened");

	host.tv_sec = 2147483647;
	host.tv_nsec = 5;
	check(emu_timespec_host_to_i386(&host, &ts) == 0 && ts.tv_sec == 2147483647 && ts.tv_nsec == 5, "the last 32-bit second converts");
	host.tv_sec = 2147483648LL;
	check(emu_timespec_host_to_i386(&host, &ts) == -EOVERFLOW, "the next second is EOVERFLOW for a timespec");
	host.tv_sec = -2147483648LL;
	check(emu_timespec_host_to_i386(&host, &ts) == 0 && ts.tv_sec == INT32_MIN, "the first negative 32-bit second converts");
	host.tv_sec = -2147483649LL;
	check(emu_timespec_host_to_i386(&host, &ts) == -EOVERFLOW, "one before it is EOVERFLOW");
	htv.tv_sec = 4000000000LL;
	check(emu_timeval_host_to_i386(&htv, &tv) == -EOVERFLOW, "a timeval beyond 2038 is EOVERFLOW");
	htv.tv_sec = 100;
	htv.tv_usec = 250000;
	check(emu_timeval_host_to_i386(&htv, &tv) == 0 && tv.tv_sec == 100 && tv.tv_usec == 250000, "a timeval converts");
}

static void test_iovec(void)
{
	static char a[8], b[8];
	struct i386_iovec guest[2] = { { (uint32_t)(uintptr_t)a, 8 }, { (uint32_t)(uintptr_t)b, 3 } };
	struct iovec host[2];
	check(emu_iovec_i386_to_host(guest, host, 2) == 0 && host[0].iov_len == 8 && host[1].iov_len == 3, "iovec lengths are widened");
	check((uint32_t)(uintptr_t)host[1].iov_base == guest[1].iov_base, "iovec bases are the guest addresses zero-extended");
	struct i386_iovec high = { 0x80000000u, 0x80000000u };
	check(emu_iovec_i386_to_host(&high, host, 1) == 0 && (uintptr_t)host[0].iov_base == 0x80000000UL && host[0].iov_len == 0x80000000UL,
		"an address and length with the top bit set stay unsigned, up to the end of the 32-bit space");
	struct i386_iovec crossing = { 0xfffff000u, 0x2000 };
	check(emu_iovec_i386_to_host(&crossing, host, 1) == -EFAULT, "a buffer that crosses 4 GiB is EFAULT");
	check(emu_iovec_i386_to_host(guest, host, EMU_I386_IOV_MAX + 1) == -EINVAL, "more than 1024 iovecs is EINVAL");
}

// The 32-bit layout of one message: 12 bytes of header, the data, padding to a multiple of 4.
static size_t put_guest_cmsg(uint8_t* buf, int level, int type, const void* data, size_t len)
{
	uint32_t header[3] = { (uint32_t)(12 + len), (uint32_t)level, (uint32_t)type };
	memcpy(buf, header, 12);
	memcpy(buf + 12, data, len);
	return (12 + len + 3) & ~(size_t)3;
}

static void test_cmsg(void)
{
	uint8_t guest[128] = { 0 }, host[256], back[128];
	int fds[2] = { 0x01020304, 0x05060708 };
	size_t n = put_guest_cmsg(guest, SOL_SOCKET, SCM_RIGHTS, fds, sizeof(fds)); // 20 bytes
	struct ucred cred = { 100, 200, 300 };
	n += put_guest_cmsg(guest + n, SOL_SOCKET, SCM_CREDENTIALS, &cred, sizeof(cred)); // 24 more
	n += put_guest_cmsg(guest + n, 0, 8, "abcde", 5); // 17 bytes, padded to 20
	n += put_guest_cmsg(guest + n, 0, 9, "wxyz", 4); // 16
	long hl = emu_cmsg_i386_to_host(guest, n, host, sizeof(host));
	struct cmsghdr first, second, third;
	memcpy(&first, host, sizeof(first));
	check(hl == 24 + 32 + 24 + 24 && first.cmsg_len == 16 + 8 && first.cmsg_level == SOL_SOCKET && first.cmsg_type == SCM_RIGHTS,
		"guest control data becomes host control data: 16-byte headers, 8-byte alignment");
	memcpy(&second, host + 24, sizeof(second));
	memcpy(&third, host + 56, sizeof(third));
	check(!memcmp(host + 16, fds, 8) && second.cmsg_len == 16 + 12 && !memcmp(host + 24 + 16, &cred, 12) && third.cmsg_len == 16 + 5 &&
		!memcmp(host + 56 + 16, "abcde", 5) && !memcmp(host + 80 + 16, "wxyz", 4), "the data is copied, whatever its alignment");

	int truncated = 1;
	long gl = emu_cmsg_host_to_i386(host, (size_t)hl, back, sizeof(back), &truncated);
	check(gl == (long)n && !truncated && !memcmp(back, guest, n), "the way back gives the guest's layout again, byte for byte");

	check(emu_cmsg_i386_to_host(guest, 8, host, sizeof(host)) == 0, "less than a header of data is no message");
	struct cmsghdr tiny = { .cmsg_len = 8, .cmsg_level = SOL_SOCKET, .cmsg_type = SCM_RIGHTS };
	check(emu_cmsg_host_to_i386(&tiny, sizeof(tiny), back, sizeof(back), &truncated) == -EINVAL, "a host message shorter than its header is EINVAL");
	uint32_t bad[3] = { 40, SOL_SOCKET, SCM_RIGHTS }; // longer than the buffer
	check(emu_cmsg_i386_to_host(bad, sizeof(bad), host, sizeof(host)) == -EINVAL, "a message longer than the buffer is EINVAL");
	bad[0] = 8; // shorter than its own header
	check(emu_cmsg_i386_to_host(bad, sizeof(bad), host, sizeof(host)) == -EINVAL, "a message shorter than its header is EINVAL");
	check(emu_cmsg_i386_to_host(guest, n, host, 30) == -ENOMEM, "a host buffer that is too small is ENOMEM");
	uint32_t stamp[5] = { 20, SOL_SOCKET, 29 /* SCM_TIMESTAMP */, 1, 2 };
	check(emu_cmsg_i386_to_host(stamp, sizeof(stamp), host, sizeof(host)) == -EOPNOTSUPP, "a timestamp message (32-bit time_t) is EOPNOTSUPP");
	uint32_t stamp64[5] = { 20, SOL_SOCKET, 63 /* SO_TIMESTAMP_NEW */, 1, 2 };
	check(emu_cmsg_i386_to_host(stamp64, sizeof(stamp64), host, sizeof(host)) == 24, "the 64-bit timestamp type (same layout on both ABIs) is not refused");

	// Receiving: the second message does not fit, so it and the descriptors in it are dropped.
	int pipefd[2], pipefd2[2];
	pipe(pipefd);
	pipe(pipefd2);
	uint8_t hostbuf[64] = { 0 };
	struct cmsghdr h1 = { .cmsg_len = 16 + 4, .cmsg_level = SOL_SOCKET, .cmsg_type = SCM_RIGHTS };
	memcpy(hostbuf, &h1, sizeof(h1));
	memcpy(hostbuf + 16, &pipefd[0], 4);
	struct cmsghdr h2 = { .cmsg_len = 16 + 4, .cmsg_level = SOL_SOCKET, .cmsg_type = SCM_RIGHTS };
	memcpy(hostbuf + 24, &h2, sizeof(h2));
	memcpy(hostbuf + 24 + 16, &pipefd2[0], 4);
	gl = emu_cmsg_host_to_i386(hostbuf, 24 + 20, back, 16, &truncated);
	check(gl == 16 && truncated, "a message that does not fit is dropped and reported as truncated");
	check(fcntl(pipefd[0], F_GETFD) >= 0 && fcntl(pipefd2[0], F_GETFD) == -1 && errno == EBADF, "the descriptor of the dropped message is closed, the delivered one is not");
	// The first message does not fit in 12 bytes; the second (no data: exactly 12 bytes) would, but is not delivered.
	struct cmsghdr big = { .cmsg_len = 16 + 8, .cmsg_level = 0, .cmsg_type = 1 }, empty = { .cmsg_len = 16, .cmsg_level = 0, .cmsg_type = 2 };
	uint8_t two[40] = { 0 }, one[12] = { 0 };
	memcpy(two, &big, sizeof(big));
	memcpy(two + 24, &empty, sizeof(empty));
	gl = emu_cmsg_host_to_i386(two, 40, one, 12, &truncated);
	check(gl == 0 && truncated, "nothing is delivered after the first message that does not fit");
	close(pipefd[1]);
	close(pipefd2[1]);

	// Three descriptors and room for one: the first is delivered, the others are closed.
	int three[3];
	pipe(pipefd);
	pipe(pipefd2);
	three[0] = pipefd[0];
	three[1] = pipefd2[0];
	three[2] = dup(pipefd2[1]);
	struct cmsghdr h3 = { .cmsg_len = 16 + 12, .cmsg_level = SOL_SOCKET, .cmsg_type = SCM_RIGHTS };
	uint8_t hb[32] = { 0 }, g16[16] = { 0 };
	memcpy(hb, &h3, sizeof(h3));
	memcpy(hb + 16, three, 12);
	gl = emu_cmsg_host_to_i386(hb, 28, g16, 16, &truncated);
	struct i386_cmsghdr gh;
	memcpy(&gh, g16, sizeof(gh));
	check(gl == 16 && truncated && gh.cmsg_len == 16 && !memcmp(g16 + 12, &three[0], 4), "a partly fitting SCM_RIGHTS delivers the descriptors that fit");
	check(fcntl(three[0], F_GETFD) >= 0 && fcntl(three[1], F_GETFD) == -1 && fcntl(three[2], F_GETFD) == -1, "and closes the others");
	close(pipefd[0]);
	close(pipefd[1]);
	close(pipefd2[1]);
}

static void test_rusage(void)
{
	struct rusage host;
	memset(&host, 0, sizeof(host));
	host.ru_utime.tv_sec = 12;
	host.ru_utime.tv_usec = 345;
	host.ru_stime.tv_sec = 67;
	host.ru_stime.tv_usec = 890;
	host.ru_maxrss = 4096;
	host.ru_minflt = 111;
	host.ru_majflt = 2;
	host.ru_nvcsw = 33;
	host.ru_nivcsw = 44;
	struct i386_rusage guest;
	memset(&guest, 0x55, sizeof(guest));
	emu_rusage_host_to_i386(&host, &guest);
	check(guest.ru_utime.tv_sec == 12 && guest.ru_utime.tv_usec == 345 &&
		guest.ru_stime.tv_sec == 67 && guest.ru_stime.tv_usec == 890, "i386 rusage user/sys timevals");
	check(guest.ru_maxrss == 4096 && guest.ru_minflt == 111 && guest.ru_majflt == 2 &&
		guest.ru_nvcsw == 33 && guest.ru_nivcsw == 44 && guest.ru_ixrss == 0, "i386 rusage counters");
}

static void test_epoll(void)
{
	struct i386_epoll_event gev = { .events = EPOLLIN | EPOLLET, .data = 0x1122334455667788ULL };
	struct epoll_event hev;
	emu_epoll_event_i386_to_host(&gev, &hev);
	check(hev.events == (EPOLLIN | EPOLLET) && hev.data.u64 == 0x1122334455667788ULL,
		"packed 12-byte i386 epoll_event widens to host epoll_event");
	struct i386_epoll_event back = { 0 };
	emu_epoll_event_host_to_i386(&hev, &back);
	check(back.events == gev.events && back.data == gev.data, "host epoll_event packs back to 12-byte i386 layout");

	struct rlimit hrl = { .rlim_cur = 1024, .rlim_max = RLIM_INFINITY };
	struct i386_rlimit grl;
	emu_rlimit_host_to_i386(&hrl, &grl);
	check(grl.rlim_cur == 1024 && grl.rlim_max == UINT32_MAX, "host RLIM_INFINITY maps to 0xffffffff in i386_rlimit");
	emu_rlimit_i386_to_host(&grl, &hrl);
	check(hrl.rlim_cur == 1024 && hrl.rlim_max == RLIM_INFINITY, "i386 0xffffffff maps back to host RLIM_INFINITY");

	struct flock hfl = { .l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = 1LL << 40, .l_len = 64, .l_pid = 77 };
	struct i386_flock gfl;
	struct i386_flock64 gfl64;
	check(emu_flock_host_to_i386(&hfl, &gfl) == -EOVERFLOW, "32-bit i386_flock rejects 64-bit offset with EOVERFLOW");
	emu_flock64_host_to_i386(&hfl, &gfl64);
	check(gfl64.l_start == (1LL << 40) && gfl64.l_len == 64 && gfl64.l_pid == 77, "packed 24-byte i386_flock64 keeps 64-bit offset");

	struct sysinfo hsi = { .uptime = 99, .totalram = 8ULL << 30, .freeram = 2ULL << 30, .procs = 12, .mem_unit = 1 };
	struct i386_sysinfo gsi;
	emu_sysinfo_host_to_i386(&hsi, &gsi);
	check((uint64_t)gsi.totalram * gsi.mem_unit == (8ULL << 30) && gsi.procs == 12, "i386_sysinfo scales mem_unit above 4 GiB");

	struct sysinfo hsi_buf = { .totalram = 1ULL << 30, .bufferram = 6ULL << 30, .mem_unit = 1 };
	emu_sysinfo_host_to_i386(&hsi_buf, &gsi);
	check((uint64_t)gsi.bufferram * gsi.mem_unit == (6ULL << 30) && (uint64_t)gsi.totalram * gsi.mem_unit == (1ULL << 30),
		"i386_sysinfo scales mem_unit when secondary bufferram exceeds 4 GiB");
}

static void test_statfs_and_siginfo(void)
{
	struct statfs hsf;
	memset(&hsf, 0, sizeof(hsf));
	hsf.f_type = 0xef53;
	hsf.f_bsize = 4096;
	hsf.f_blocks = 0x123456789abcULL;
	hsf.f_bfree = 0x111122223333ULL;
	hsf.f_bavail = 0x444455556666ULL;
	hsf.f_files = 0x777788889999ULL;
	hsf.f_ffree = 0xaaaabbbbccccULL;
	int32_t fsid[2] = { 0x13572468, -42 };
	memcpy(&hsf.f_fsid, fsid, sizeof(fsid));
	hsf.f_namelen = 255;
	hsf.f_frsize = 4096;
	hsf.f_flags = 0x1021;

	struct i386_statfs64 gsf;
	memset(&gsf, 0xaa, sizeof(gsf));
	emu_statfs_host_to_i386(&hsf, &gsf);
	check(gsf.f_type == 0xef53u && gsf.f_bsize == 4096u && gsf.f_blocks == 0x123456789abcULL &&
		gsf.f_bfree == 0x111122223333ULL && gsf.f_bavail == 0x444455556666ULL &&
		gsf.f_files == 0x777788889999ULL && gsf.f_ffree == 0xaaaabbbbccccULL &&
		gsf.f_fsid[0] == 0x13572468 && gsf.f_fsid[1] == -42 &&
		gsf.f_namelen == 255u && gsf.f_frsize == 4096u && gsf.f_flags == 0x1021u &&
		gsf.f_spare[0] == 0 && gsf.f_spare[3] == 0,
		"emu_statfs_host_to_i386 packs all 84-byte statfs64 fields and zeroes spare words");

	siginfo_t hi;
	struct i386_siginfo gi;
	memset(&hi, 0, sizeof(hi));
	hi.si_signo = 0;
	hi.si_pid = 999;
	memset(&gi, 0xaa, sizeof(gi));
	emu_siginfo_host_to_i386(&hi, &gi);
	int all_zero = gi.si_signo == 0 && gi.si_errno == 0 && gi.si_code == 0;
	for (int i = 0; i < 29; i++)
		all_zero &= gi.sifields[i] == 0;
	check(all_zero, "emu_siginfo_host_to_i386 zero-fills 128 bytes when si_signo <= 0 (waitid WNOHANG)");

	memset(&hi, 0, sizeof(hi));
	hi.si_signo = SIGALRM;
	hi.si_errno = 3;
	hi.si_code = SI_TIMER;
	hi.si_timerid = 17;
	hi.si_overrun = 4;
	hi.si_int = 0x12345678;
	emu_siginfo_host_to_i386(&hi, &gi);
	check(gi.si_signo == SIGALRM && gi.si_errno == 3 && gi.si_code == SI_TIMER &&
		gi.sifields[0] == 17 && gi.sifields[1] == 4 && gi.sifields[2] == 0x12345678,
		"emu_siginfo_host_to_i386 converts SI_TIMER (tid, overrun, sigval)");

	memset(&hi, 0, sizeof(hi));
	hi.si_signo = SIGUSR1;
	hi.si_code = SI_QUEUE;
	hi.si_pid = 4321;
	hi.si_uid = 1001;
	hi.si_int = -77;
	emu_siginfo_host_to_i386(&hi, &gi);
	check(gi.si_signo == SIGUSR1 && gi.si_code == SI_QUEUE &&
		gi.sifields[0] == 4321 && gi.sifields[1] == 1001 && gi.sifields[2] == -77,
		"emu_siginfo_host_to_i386 converts SI_QUEUE (pid, uid, sigval)");

	memset(&hi, 0, sizeof(hi));
	hi.si_signo = SIGPOLL;
	hi.si_code = POLL_IN;
	hi.si_band = 0x41;
	hi.si_fd = 9;
	emu_siginfo_host_to_i386(&hi, &gi);
	check(gi.si_signo == SIGPOLL && gi.si_code == POLL_IN && gi.sifields[0] == 0x41 && gi.sifields[1] == 9,
		"emu_siginfo_host_to_i386 converts SIGPOLL (band, fd)");

	memset(&hi, 0, sizeof(hi));
	hi.si_signo = SIGSYS;
	hi.si_code = 1; // SYS_SECCOMP
	hi.si_call_addr = (void*)(uintptr_t)0x08049000u;
	hi.si_syscall = 240;
	emu_siginfo_host_to_i386(&hi, &gi);
	check(gi.si_signo == SIGSYS && (uint32_t)gi.sifields[0] == 0x08049000u &&
		gi.sifields[1] == 240 && (uint32_t)gi.sifields[2] == (0x40000000u | 3u),
		"emu_siginfo_host_to_i386 converts SIGSYS (call_addr, syscall, AUDIT_ARCH_I386)");

	memset(&hi, 0, sizeof(hi));
	hi.si_signo = SIGCHLD;
	hi.si_code = CLD_EXITED;
	hi.si_pid = 555;
	hi.si_uid = 502;
	hi.si_status = 7;
	hi.si_utime = 13;
	hi.si_stime = 29;
	emu_siginfo_host_to_i386(&hi, &gi);
	int32_t chld_fields[5];
	memcpy(chld_fields, (const uint8_t*)&gi + 12, sizeof(chld_fields));
	check(gi.si_signo == SIGCHLD && gi.si_code == CLD_EXITED &&
		chld_fields[0] == 555 && chld_fields[1] == 502 && chld_fields[2] == 7 &&
		chld_fields[3] == 13 && chld_fields[4] == 29,
		"emu_siginfo_host_to_i386 places SIGCHLD pid, uid, status, utime and stime at offsets 12..28");
}

static void test_semid64(void)
{
	struct i386_semid64_ds gds = {
		.sem_perm = {
			.key = 0x12345678,
			.uid = 1001,
			.gid = 1002,
			.cuid = 1003,
			.cgid = 1004,
			.mode = 0640,
			.seq = 7,
		},
		.sem_otime = 0x89abcdefu,
		.sem_otime_high = 0x00000002u,
		.sem_ctime = 0x11223344u,
		.sem_ctime_high = 0x00000003u,
		.sem_nsems = 12,
	};
	struct semid64_ds hds;
	emu_semid64_i386_to_host(&gds, &hds);
	check(hds.sem_perm.key == 0x12345678 && hds.sem_perm.uid == 1001 && hds.sem_perm.gid == 1002 &&
		hds.sem_perm.cuid == 1003 && hds.sem_perm.cgid == 1004 && hds.sem_perm.mode == 0640 &&
		hds.sem_perm.seq == 7 && hds.sem_otime == (long)0x0000000289abcdefULL &&
		hds.sem_ctime == (long)0x0000000311223344ULL && hds.sem_nsems == 12,
		"emu_semid64_i386_to_host widens ipc64_perm and 64-bit timestamps (> 2038)");

	struct i386_semid64_ds back;
	memset(&back, 0xaa, sizeof(back));
	emu_semid64_host_to_i386(&hds, &back);
	check(back.sem_perm.key == gds.sem_perm.key && back.sem_perm.uid == gds.sem_perm.uid &&
		back.sem_perm.gid == gds.sem_perm.gid && back.sem_perm.cuid == gds.sem_perm.cuid &&
		back.sem_perm.cgid == gds.sem_perm.cgid && back.sem_perm.mode == gds.sem_perm.mode &&
		back.sem_perm.seq == gds.sem_perm.seq && back.sem_perm.pad1 == 0 && back.sem_perm.pad2 == 0 &&
		back.sem_otime == gds.sem_otime && back.sem_otime_high == gds.sem_otime_high &&
		back.sem_ctime == gds.sem_ctime && back.sem_ctime_high == gds.sem_ctime_high &&
		back.sem_nsems == gds.sem_nsems && back.unused3 == 0 && back.unused4 == 0,
		"emu_semid64_host_to_i386 packs fields back and zeroes padding");

	gds.sem_otime = 0xffffffffu;
	gds.sem_otime_high = 0xffffffffu;
	gds.sem_ctime = 0x00000000u;
	gds.sem_ctime_high = 0x80000000u;
	gds.sem_nsems = 0x90000001u;
	emu_semid64_i386_to_host(&gds, &hds);
	check(hds.sem_otime == -1L && hds.sem_ctime == INT64_MIN &&
		hds.sem_nsems == 0x90000001UL,
		"emu_semid64_i386_to_host preserves negative 64-bit timestamps and >INT32_MAX nsems");
	emu_semid64_host_to_i386(&hds, &back);
	check(back.sem_otime == 0xffffffffu && back.sem_otime_high == 0xffffffffu &&
		back.sem_ctime == 0u && back.sem_ctime_high == 0x80000000u &&
		back.sem_nsems == 0x90000001u,
		"emu_semid64_host_to_i386 round-trips negative 64-bit timestamps and >INT32_MAX nsems");
}

int main(void)
{
	test_stat();
	test_time();
	test_iovec();
	test_cmsg();
	test_rusage();
	test_epoll();
	test_statfs_and_siginfo();
	test_semid64();
	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
