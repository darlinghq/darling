/* SPDX-License-Identifier: GPL-3.0-only */
/* The PowerPC guest: main of the proof, with the host of a process that has no Toolbox, no dlopen and no sysconf: guest memory from
   mmap without an address (a guest address is the pointer), mprotect and munmap, and write for the lines. Built with the toolchain
   of tests/mldr/macos/ppcguest and linked with cfm_m68k.c, cfm_m68k_stub.c and crt.o; it needs the bridge (m68k_bridge.hostlib) to run. */
#include "proof.h"

extern void *mmap(void *addr, unsigned long length, int prot, int flags, int fd, long long offset);
extern int munmap(void *addr, unsigned long length);
extern int mprotect(void *addr, unsigned long length, int prot);
extern long write(int fd, const void *buffer, unsigned long length);

#define PROT_NONE_ 0
#define PROT_READ_ 1
#define PROT_WRITE_ 2
#define MAP_PRIVATE_ 2
#define MAP_ANON_ 0x1000
#define MAP_FAILED_ ((void *)-1)

void proof_say(const char *text)
{
	unsigned long n = 0;

	while (text[n] != 0)
		n++;
	(void)write(1, text, n);
}

static int host_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	void *p = mmap(0, length, PROT_READ_ | PROT_WRITE_, MAP_PRIVATE_ | MAP_ANON_, -1, 0);

	(void)ctx;
	if (p == MAP_FAILED_ || (uint64_t)(uintptr_t)p + length > 0xFFFFFFFFu)
		return 0;
	*host = (uint8_t *)p;
	*address = (uint32_t)(uintptr_t)p;
	return 1;
}

static int host_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	(void)ctx;
	return mprotect(host, length, (int)((prot & CFM_PROT_READ ? PROT_READ_ : PROT_NONE_) | (prot & CFM_PROT_WRITE ? PROT_WRITE_ : PROT_NONE_))) == 0;
}

static void host_unmap(void *ctx, uint8_t *host, uint32_t length)
{
	(void)ctx;
	(void)munmap(host, length);
}

int main(void)
{
	struct cfm_host host;
	unsigned long i;
	char *p = (char *)&host;

	for (i = 0; i < sizeof host; i++)
		p[i] = 0;
	host.map = host_map;
	host.protect = host_protect;
	host.unmap = host_unmap;
	return proof_run(&host, 0, 0) == 0 ? 0 : 1;
}
