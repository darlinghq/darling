#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "fex_dlsym32.h"
#include "fex_guest_alloc32.h"
#include <dlfcn.h>
#include <elf.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define DLSYM32_STUB_SIZE 8U

struct dlsym32_slot {
	void* target;
	char* name;
};

static pthread_mutex_t g_dlsym32_mutex = PTHREAD_MUTEX_INITIALIZER;
static uint8_t* g_dlsym32_stubs;
static struct dlsym32_slot g_dlsym32_slots[DARLING_FEX_DLSYM_MAX_SLOTS];
static uint32_t g_dlsym32_count;

void fex_dlsym32_fork_lock(void)
{
	pthread_mutex_lock(&g_dlsym32_mutex);
}

void fex_dlsym32_fork_reset(void)
{
	pthread_mutex_init(&g_dlsym32_mutex, NULL);
}

void fex_dlsym32_fork_unlock(bool is_child)
{
	if (is_child)
		fex_dlsym32_fork_reset();
	else
		pthread_mutex_unlock(&g_dlsym32_mutex);
}

static void write_i386_stub(uint8_t* dst, uint32_t nr)
{
	dst[0] = 0xb8;
	memcpy(&dst[1], &nr, sizeof(nr));
	dst[5] = 0xcd;
	dst[6] = 0x80;
	dst[7] = 0xc3;
}

static bool ensure_stub_pool_locked(void)
{
	if (g_dlsym32_stubs)
		return true;
	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	const size_t needed = (size_t)DARLING_FEX_DLSYM_MAX_SLOTS * DLSYM32_STUB_SIZE;
	const size_t area_sz = (needed + page - 1u) & ~(page - 1u);
	uint8_t* base = fex_guest32_host_mmap(NULL, area_sz, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (base == MAP_FAILED)
		return false;
	for (uint32_t i = 0; i < DARLING_FEX_DLSYM_MAX_SLOTS; i++)
		write_i386_stub(base + (size_t)i * DLSYM32_STUB_SIZE, DARLING_FEX_DLSYM_SYSCALL_BASE + i);
	if (mprotect(base, area_sz, PROT_READ | PROT_EXEC) != 0) {
		(void)fex_guest32_host_munmap(base, area_sz);
		return false;
	}
	__builtin___clear_cache((char*)base, (char*)base + area_sz);
	g_dlsym32_stubs = base;
	return true;
}

uint32_t fex_dlsym32_wrap(void* sym_addr, const char* sym_name, char* err_out, size_t err_cap)
{
	if (err_out && err_cap)
		err_out[0] = '\0';
	if (!sym_addr)
		return 0;

	Dl_info info;
	const Elf64_Sym* elf_sym = NULL;
	if (dladdr1(sym_addr, &info, (void**)&elf_sym, RTLD_DL_SYMENT) != 0 && elf_sym != NULL) {
		const unsigned char st_type = ELF64_ST_TYPE(elf_sym->st_info);
		if (st_type == STT_OBJECT || st_type == STT_COMMON || st_type == STT_TLS) {
			if ((uintptr_t)sym_addr < FEX_GUEST32_TOP)
				return (uint32_t)(uintptr_t)sym_addr;
			const char* label = sym_name ? sym_name : "(unnamed)";
			dprintf(2, "[mldr/fex32] i386 dlsym data symbol %s at %p is >= 4 GiB: refusing\n", label, sym_addr);
			if (err_out && err_cap)
				snprintf(err_out, err_cap, "host data symbol %s is above 4 GiB", label);
			return 0;
		}
	}

	const char* label = sym_name ? sym_name : "";
	pthread_mutex_lock(&g_dlsym32_mutex);
	if (!ensure_stub_pool_locked()) {
		pthread_mutex_unlock(&g_dlsym32_mutex);
		if (err_out && err_cap)
			snprintf(err_out, err_cap, "cannot allocate <4 GiB dlsym stub pool");
		return 0;
	}
	for (uint32_t i = 0; i < g_dlsym32_count; i++) {
		if (g_dlsym32_slots[i].target == sym_addr && strcmp(g_dlsym32_slots[i].name, label) == 0) {
			const uint32_t stub = (uint32_t)((uintptr_t)g_dlsym32_stubs + (size_t)i * DLSYM32_STUB_SIZE);
			pthread_mutex_unlock(&g_dlsym32_mutex);
			return stub;
		}
	}
	if (g_dlsym32_count >= DARLING_FEX_DLSYM_MAX_SLOTS) {
		pthread_mutex_unlock(&g_dlsym32_mutex);
		dprintf(2, "[mldr/fex32] i386 dlsym stub pool exhausted (%u slots)\n", DARLING_FEX_DLSYM_MAX_SLOTS);
		if (err_out && err_cap)
			snprintf(err_out, err_cap, "i386 dlsym stub pool exhausted");
		return 0;
	}
	char* dup = strdup(label);
	if (!dup) {
		pthread_mutex_unlock(&g_dlsym32_mutex);
		if (err_out && err_cap)
			snprintf(err_out, err_cap, "out of memory recording symbol %s", label);
		return 0;
	}
	const uint32_t slot = g_dlsym32_count++;
	g_dlsym32_slots[slot].target = sym_addr;
	g_dlsym32_slots[slot].name = dup;
	const uint32_t stub = (uint32_t)((uintptr_t)g_dlsym32_stubs + (size_t)slot * DLSYM32_STUB_SIZE);
	pthread_mutex_unlock(&g_dlsym32_mutex);
	return stub;
}

long fex_dlsym32_dispatch(uint32_t slot, struct fex_i386_state* state)
{
	if (!state)
		return -EINVAL;
	pthread_mutex_lock(&g_dlsym32_mutex);
	const char* name = slot < g_dlsym32_count ? g_dlsym32_slots[slot].name : NULL;
	pthread_mutex_unlock(&g_dlsym32_mutex);
	dprintf(2, "[mldr/fex32] i386 dlsym dispatch for %s (slot %u) is not wired yet\n",
		name ? name : "unallocated slot", slot);
	state->eax = (uint32_t)-ENOSYS;
	return -ENOSYS;
}
