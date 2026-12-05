#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_hostobj32.h"
#include "emu_guest_alloc32.h"
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define ARENA_ALIGN      16u
#define ARENA_CHUNK_MIN  65536u
#define ARENA_MAX_BLOCK  (1u << 30)

// Block headers live here, not in guest memory, so a guest that overruns or forges one cannot make free accept it.
// kind, host and link are set only on a shadow of a host object (emu_arena32_alloc_shadow), under the arena lock like the rest.
struct arena_block { uint32_t addr, cap, flags; bool live; enum emu_shadow_kind kind; void* host; uint32_t link; };

static pthread_mutex_t g_arena_lock = PTHREAD_MUTEX_INITIALIZER;
static struct arena_block* g_blocks; // sorted by addr
static size_t g_block_count, g_block_cap;
static uint32_t g_bump_cur, g_bump_rem;

static size_t block_lower_bound(uint32_t addr)
{
	size_t lo = 0, hi = g_block_count;
	while (lo < hi) {
		const size_t mid = lo + (hi - lo) / 2u;
		if (g_blocks[mid].addr < addr)
			lo = mid + 1u;
		else
			hi = mid;
	}
	return lo;
}

static uint32_t arena_alloc(size_t size, unsigned flags, enum emu_shadow_kind kind, void* host, uint32_t link)
{
	if (size == 0 || flags & ~EMU_ARENA32_SHADOW) {
		errno = EINVAL;
		return 0;
	}
	if (size > ARENA_MAX_BLOCK) {
		errno = ENOMEM;
		return 0;
	}
	const uint32_t cap = ((uint32_t)size + ARENA_ALIGN - 1u) & ~(ARENA_ALIGN - 1u);
	uint32_t addr = 0;

	pthread_mutex_lock(&g_arena_lock);
	for (size_t i = 0; i < g_block_count && !addr; i++) {
		if (!g_blocks[i].live && g_blocks[i].cap == cap) {
			g_blocks[i].live = true;
			g_blocks[i].flags = flags;
			g_blocks[i].kind = kind;
			g_blocks[i].host = host;
			g_blocks[i].link = link;
			addr = g_blocks[i].addr;
			memset((void*)(uintptr_t)addr, 0, cap);
		}
	}
	if (!addr) {
		if (g_block_count == g_block_cap) {
			const size_t ncap = g_block_cap ? g_block_cap * 2u : 64u;
			struct arena_block* nb = realloc(g_blocks, ncap * sizeof(*nb));
			if (!nb) {
				pthread_mutex_unlock(&g_arena_lock);
				errno = ENOMEM;
				return 0;
			}
			g_blocks = nb;
			g_block_cap = ncap;
		}
		if (g_bump_rem < cap) {
			const size_t page = (size_t)sysconf(_SC_PAGESIZE);
			const size_t want = cap > ARENA_CHUNK_MIN ? cap : ARENA_CHUNK_MIN;
			const size_t map_sz = (want + page - 1u) & ~(page - 1u);
			void* mapped = emu_guest32_host_mmap(NULL, map_sz, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
			if (mapped == MAP_FAILED) {
				const int err = errno;
				pthread_mutex_unlock(&g_arena_lock);
				errno = err;
				return 0;
			}
			g_bump_cur = (uint32_t)(uintptr_t)mapped;
			g_bump_rem = (uint32_t)map_sz;
		}
		addr = g_bump_cur;
		g_bump_cur += cap;
		g_bump_rem -= cap;
		const size_t at = block_lower_bound(addr);
		memmove(&g_blocks[at + 1u], &g_blocks[at], (g_block_count - at) * sizeof(*g_blocks));
		g_blocks[at] = (struct arena_block){ .addr = addr, .cap = cap, .flags = flags, .live = true, .kind = kind, .host = host, .link = link };
		g_block_count++;
	}
	pthread_mutex_unlock(&g_arena_lock);
	return addr;
}

uint32_t emu_arena32_alloc(size_t size, unsigned flags)
{
	return arena_alloc(size, flags, 0, NULL, 0);
}

uint32_t emu_arena32_alloc_shadow(size_t size, enum emu_shadow_kind kind, void* host, uint32_t link)
{
	if (!kind || !host) {
		errno = EINVAL;
		return 0;
	}
	return arena_alloc(size, EMU_ARENA32_SHADOW, kind, host, link);
}

bool emu_arena32_shadow_get(uint32_t addr, enum emu_shadow_kind kind, void** host, uint32_t* link)
{
	pthread_mutex_lock(&g_arena_lock);
	const size_t at = block_lower_bound(addr);
	const struct arena_block* b = at < g_block_count && g_blocks[at].addr == addr ? &g_blocks[at] : NULL;
	const bool ok = kind && b && b->live && b->kind == kind;
	if (ok) {
		*host = b->host;
		if (link)
			*link = b->link;
	}
	pthread_mutex_unlock(&g_arena_lock);
	return ok;
}

enum emu_arena32_free_result emu_arena32_free(uint32_t addr, bool as_host_owner)
{
	enum emu_arena32_free_result res = EMU_ARENA32_NOT_ARENA;
	pthread_mutex_lock(&g_arena_lock);
	const size_t at = block_lower_bound(addr);
	struct arena_block* b = at < g_block_count && g_blocks[at].addr == addr ? &g_blocks[at] : NULL;
	if (!b) {
		res = EMU_ARENA32_NOT_ARENA;
	} else if (!b->live) {
		res = EMU_ARENA32_DOUBLE_FREE;
	} else if ((b->flags & EMU_ARENA32_SHADOW) && !as_host_owner) {
		res = EMU_ARENA32_SHADOW_REFUSED;
	} else {
		b->live = false;
		res = EMU_ARENA32_FREED;
	}
	pthread_mutex_unlock(&g_arena_lock);
	return res;
}

// Token = generation (15 bits, 1..0x7fff) << 13 | slot + 1, always below EMU_GUEST32_WINDOW_LO; arena blocks lie at or
// above it (find_gap floor, emu_guest_alloc32.c:224), so a token is never an arena address.
#define HANDLE_SLOT_BITS 13u
#define HANDLE_MAX_SLOTS 4096u
#define HANDLE_MAX_GEN   0x7fffu
_Static_assert(((uint64_t)HANDLE_MAX_GEN << HANDLE_SLOT_BITS | HANDLE_MAX_SLOTS) < EMU_GUEST32_WINDOW_LO,
	"handle tokens must stay below the guest allocator's window");

struct handle_slot { const void* host; uint32_t gen; };
static struct handle_slot g_handles[HANDLE_MAX_SLOTS]; // host == NULL: free; gen is that of the last use
static uint32_t g_handle_next; // free slots are taken round-robin, so one slot's generation advances slowly
static pthread_mutex_t g_handle_lock = PTHREAD_MUTEX_INITIALIZER;

static uint32_t handle_encode(uint32_t idx, uint32_t gen)
{
	return gen << HANDLE_SLOT_BITS | (idx + 1u);
}

uint32_t emu_handle32_get(const void* host)
{
	if (!host) {
		errno = EINVAL;
		return 0;
	}
	uint32_t token = 0;
	pthread_mutex_lock(&g_handle_lock);
	for (uint32_t i = 0; i < HANDLE_MAX_SLOTS && !token; i++)
		if (g_handles[i].host == host)
			token = handle_encode(i, g_handles[i].gen);
	for (uint32_t k = 0; k < HANDLE_MAX_SLOTS && !token; k++) {
		const uint32_t i = (g_handle_next + k) % HANDLE_MAX_SLOTS;
		struct handle_slot* s = &g_handles[i];
		if (!s->host) {
			s->host = host;
			s->gen = s->gen % HANDLE_MAX_GEN + 1u;
			token = handle_encode(i, s->gen);
			g_handle_next = (i + 1u) % HANDLE_MAX_SLOTS;
		}
	}
	pthread_mutex_unlock(&g_handle_lock);
	if (!token) {
		dprintf(2, "[mldr/emu32] i386 host handle table exhausted (%u slots)\n", HANDLE_MAX_SLOTS);
		errno = ENOMEM;
	}
	return token;
}

static struct handle_slot* handle_slot_of(uint32_t token)
{
	const uint32_t idx1 = token & ((1u << HANDLE_SLOT_BITS) - 1u);
	if (idx1 == 0 || idx1 > HANDLE_MAX_SLOTS)
		return NULL;
	struct handle_slot* s = &g_handles[idx1 - 1u];
	return s->host && handle_encode(idx1 - 1u, s->gen) == token ? s : NULL;
}

void* emu_handle32_lookup(uint32_t token)
{
	pthread_mutex_lock(&g_handle_lock);
	struct handle_slot* s = handle_slot_of(token);
	void* host = s ? (void*)s->host : NULL;
	pthread_mutex_unlock(&g_handle_lock);
	return host;
}

bool emu_handle32_release(uint32_t token)
{
	pthread_mutex_lock(&g_handle_lock);
	struct handle_slot* s = handle_slot_of(token);
	if (s)
		s->host = NULL;
	pthread_mutex_unlock(&g_handle_lock);
	return s != NULL;
}

void emu_hostobj32_fork_lock(void)
{
	pthread_mutex_lock(&g_arena_lock);
	pthread_mutex_lock(&g_handle_lock);
}

void emu_hostobj32_fork_reset(void)
{
	g_handle_lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
	g_arena_lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
}

void emu_hostobj32_fork_unlock(bool is_child)
{
	if (is_child) {
		emu_hostobj32_fork_reset();
	} else {
		pthread_mutex_unlock(&g_handle_lock);
		pthread_mutex_unlock(&g_arena_lock);
	}
}
