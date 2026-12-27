/* SPDX-License-Identifier: GPL-3.0-only */
/* For a test build of gmem.c, which gmem_run.sh makes with this included after sys_host.h: host mprotect and mmap calls
 * whose bit is set in gmem_inject_fail fail with EINVAL, the number gmem itself uses for a refusal. */
unsigned gmem_inject_fail, gmem_inject_calls; /* bit k: the k-th call from now; calls made */

static long gmem_injected(void)
{
	unsigned k = gmem_inject_calls++;
	return k < 32 && (gmem_inject_fail >> k & 1) ? -22 : 0;
}

static long gmem_inject_mprotect(void *addr, long len, long prot)
{
	long e = gmem_injected();
	return e ? e : sys_mprotect(addr, len, prot);
}

static long gmem_inject_mmap(void *addr, long len, long prot, long flags, long fd, long off)
{
	long e = gmem_injected();
	return e ? e : sys_mmap(addr, len, prot, flags, fd, off);
}

#define sys_mprotect gmem_inject_mprotect
#define sys_mmap gmem_inject_mmap
