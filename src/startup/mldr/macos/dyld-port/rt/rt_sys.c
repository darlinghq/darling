/* SPDX-License-Identifier: APSL-2.0 */
/* BSD syscalls dyld calls, and the Darling hooks it expects, as raw system calls on macOS. Numbers are the public SYS_* values. */
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/ioccom.h>
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include "rt.h"

int rt_errno;
int *__error(void) { return &rt_errno; }

#define R(n, ...) rt_ret(sys_call6(n, __VA_ARGS__))
#define A0 0, 0, 0, 0, 0
long rt_call(long n, long a, long b, long c, long d, long e, long f) { return R(n, a, b, c, d, e, f); }

/* the return address of main for a program with no libSystem: main returns its status here */
void rt_start_glue_exit(int status);
void _exit(int code) { sys_call6(SYS_exit, code, 0, 0, 0, 0, 0); for (;;) {} }
void rt_start_glue_exit(int status) { _exit(status); }
int close(int fd) { return (int)R(SYS_close, fd, 0, 0, 0, 0, 0); }
ssize_t write(int fd, const void *p, size_t n) { return R(SYS_write, fd, (long)p, (long)n, 0, 0, 0); }
ssize_t pread(int fd, void *p, size_t n, off_t off) { return R(SYS_pread, fd, (long)p, (long)n, off, 0, 0); }
int open(const char *path, int flags, ...)
{
	va_list ap;
	va_start(ap, flags);
	int mode = (flags & O_CREAT) ? va_arg(ap, int) : 0;
	va_end(ap);
	return (int)R(SYS_open, (long)path, flags, mode, 0, 0, 0);
}
int fcntl(int fd, int cmd, ...)
{
	va_list ap;
	va_start(ap, cmd);
	long arg = 0;
	if (cmd != F_GETFD && cmd != F_GETFL && cmd != F_GETOWN && cmd != F_FULLFSYNC) arg = va_arg(ap, long);
	va_end(ap);
	return (int)R(SYS_fcntl, fd, cmd, arg, 0, 0, 0);
}
int ioctl(int fd, unsigned long req, ...)
{
	va_list ap;
	va_start(ap, req);
	long arg = 0;
	if (!(req & IOC_VOID)) arg = va_arg(ap, long);
	va_end(ap);
	return (int)R(SYS_ioctl, fd, (long)req, arg, 0, 0, 0);
}
void *mmap(void *a, size_t n, int prot, int flags, int fd, off_t off)
{
	long r = sys_call6(SYS_mmap, (long)a, (long)n, prot, flags, fd, off);
	return rt_ret(r) == -1 ? (void *)-1 : (void *)r;
}
int munmap(void *a, size_t n) { return (int)R(SYS_munmap, (long)a, (long)n, 0, 0, 0, 0); }
int mprotect(void *a, size_t n, int prot) { return (int)R(SYS_mprotect, (long)a, (long)n, prot, 0, 0, 0); }
int madvise(void *a, size_t n, int adv) { return (int)R(SYS_madvise, (long)a, (long)n, adv, 0, 0, 0); }
int stat(const char *p, struct stat *s) { return (int)R(SYS_stat64, (long)p, (long)s, 0, 0, 0, 0); }
int fstat(int fd, struct stat *s) { return (int)R(SYS_fstat64, fd, (long)s, 0, 0, 0, 0); }
int ftruncate(int fd, off_t n) { return (int)R(SYS_ftruncate, fd, n, 0, 0, 0, 0); }
int chmod(const char *p, mode_t m) { return (int)R(SYS_chmod, (long)p, m, 0, 0, 0, 0); }
int fchmod(int fd, mode_t m) { return (int)R(SYS_fchmod, fd, m, 0, 0, 0, 0); }
int rename(const char *a, const char *b) { return (int)R(SYS_rename, (long)a, (long)b, 0, 0, 0, 0); }
int mkdir(const char *p, mode_t m) { return (int)R(SYS_mkdir, (long)p, m, 0, 0, 0, 0); }
pid_t getpid(void) { return (pid_t)sys_call6(SYS_getpid, 0, 0, 0, 0, 0, 0); }
int issetugid(void) { return (int)sys_call6(SYS_issetugid, 0, 0, 0, 0, 0, 0); }
int csops(pid_t pid, unsigned int op, void *p, size_t n) { return (int)R(SYS_csops, pid, op, (long)p, (long)n, 0, 0); }
int socket(int d, int t, int p) { return (int)R(SYS_socket, d, t, p, 0, 0, 0); }
int connect(int s, const void *a, unsigned len) { return (int)R(SYS_connect, s, (long)a, len, 0, 0, 0); }
ssize_t __sendto(int s, const void *b, size_t n, int fl, const void *to, unsigned tl)
{
	return R(SYS_sendto, s, (long)b, (long)n, fl, (long)to, tl);
}
ssize_t getxattr(const char *p, const char *name, void *v, size_t n, uint32_t pos, int opt)
{
	return R(SYS_getxattr, (long)p, (long)name, (long)v, (long)n, pos, opt);
}
int setxattr(const char *p, const char *name, const void *v, size_t n, uint32_t pos, int opt)
{
	return (int)R(SYS_setxattr, (long)p, (long)name, (long)v, (long)n, pos, opt);
}
int fsetxattr(int fd, const char *name, const void *v, size_t n, uint32_t pos, int opt)
{
	return (int)R(SYS_fsetxattr, fd, (long)name, (long)v, (long)n, pos, opt);
}
ssize_t fsgetpath(char *buf, size_t n, void *fsid, uint64_t objid) { return R(SYS_fsgetpath, (long)buf, (long)n, (long)fsid, (long)objid, 0, 0); }
int abort_with_payload(uint32_t ns, uint64_t code, void *payload, uint32_t plen, const char *msg, uint64_t flags)
{
	return (int)sys_call6(SYS_abort_with_payload, ns, (long)code, (long)payload, plen, (long)msg, (long)flags);
}
void os_fault_with_payload(uint32_t ns, uint64_t code, void *payload, uint32_t plen, const char *msg, uint64_t flags)
{
	(void)ns; (void)code; (void)payload; (void)plen; (void)msg; (void)flags;
}

/* The host keeps its own shared region: dyld never maps a cache here, so these fail like a missing cache. */
int __shared_region_check_np(uint64_t *a) { (void)a; rt_errno = ENOSYS; return -1; }
int __shared_region_map_and_slide_np(int fd, uint32_t n, const void *m, uint32_t sl, void *s, uint32_t sz)
{
	(void)fd; (void)n; (void)m; (void)sl; (void)s; (void)sz;
	rt_errno = ENOSYS;
	return -1;
}
int __shared_region_map_and_slide_2_np(uint32_t nf, const void *f, uint32_t nm, const void *m)
{
	(void)nf; (void)f; (void)nm; (void)m;
	rt_errno = ENOSYS;
	return -1;
}
int proc_regionfilename(int pid, uint64_t addr, void *buf, uint32_t n) { (void)pid; (void)addr; (void)buf; (void)n; return 0; }
int csr_check(uint32_t mask) { (void)mask; return -1; }
/* Darling's sandbox.h declares this as a variable; the Xcode SDK shim makes it a macro, so the symbol stays unused there */
const int SANDBOX_CHECK_NO_REPORT = 0;
int sandbox_check(int pid, const char *op, int t, ...) { (void)pid; (void)op; (void)t; return 0; }
int mremap_encrypted(void *a, size_t n, uint32_t id, uint32_t cpu, uint32_t sub) { (void)a; (void)n; (void)id; (void)cpu; (void)sub; rt_errno = ENOSYS; return -1; }
/* directory walks only serve closure and cache building, which are off */
void *opendir(const char *p) { (void)p; rt_errno = ENOSYS; return 0; }
int readdir_r(void *d, void *e, void **r) { (void)d; (void)e; *r = 0; return ENOSYS; }
int closedir(void *d) { (void)d; return 0; }
#if defined(__x86_64__) /* the names that the headers give these two there */
void *opendir64(const char *p) __asm__("_opendir$INODE64");
void *opendir64(const char *p) { return opendir(p); }
int readdir_r64(void *d, void *e, void **r) __asm__("_readdir_r$INODE64");
int readdir_r64(void *d, void *e, void **r) { return readdir_r(d, e, r); }
/* dyld calls syscall only for the three calls of Rosetta (0x7000001 to 4), which no emulator of ours has */
int syscall(int n, ...) { (void)n; rt_errno = ENOSYS; return -1; }
#endif

/* Darling libsystem_kernel hooks: macOS enforces maxprot itself, has no mseal and no Darling server. */
void __darling_maxprot_init(int on) { (void)on; }
void __darling_maxprot_record(unsigned long a, unsigned long n, int max) { (void)a; (void)n; (void)max; }
void *__darling_maxprot_table_pointer(void) { return 0; }
int __darling_mseal_range(void *a, size_t n, int prot) { (void)a; (void)n; (void)prot; return -ENOSYS; }
void *elfcalls_get_pointer(void) { return 0; }
size_t elfcalls_get_size(void) { return 0; }
#if defined(__arm64__)
void *sys_thread_get_tsd_base(void) { void *p; __asm__("mrs %0, tpidrro_el0" : "=r"(p)); return (void *)((uintptr_t)p & ~7ul); }
#else /* the gs base cannot be read before libpthread set it: the number of the thread, only ever compared */
void *sys_thread_get_tsd_base(void) { return (void *)sys_call6(SYS_thread_selfid, 0, 0, 0, 0, 0, 0); }
#endif
int sys_thread_get_native_tsd_slot_offset(void) { return 0; }
void sigexc_setup(void) {}
void _subsystem_init(const char **apple) { (void)apple; }
int open_with_subsystem(const char *p, int flags) { return open(p, flags); }
int stat_with_subsystem(const char *p, struct stat *s) { return stat(p, s); }
