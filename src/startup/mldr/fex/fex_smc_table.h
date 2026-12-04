#ifndef _MLDR_FEX_SMC_TABLE_H_
#define _MLDR_FEX_SMC_TABLE_H_

// Fixed-capacity open-addressing table of guest pages currently write-protected for self-modifying-code
// detection (MTrack). Allocation-free so the SIGSEGV handler can query and erase without touching malloc.
// Uses backward-shift deletion (no tombstones) so repeated insert/erase cycles never degrade capacity.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FEX_SMC_TABLE_CAP      16384u
#define FEX_SMC_TABLE_MASK     (FEX_SMC_TABLE_CAP - 1u)
#define FEX_SMC_TABLE_MAX_LOAD ((FEX_SMC_TABLE_CAP * 3u) / 4u)

struct fex_smc_slot {
	uint64_t page; // 0 means empty
	int orig_prot;
};

struct fex_smc_table {
	size_t count;
	struct fex_smc_slot slots[FEX_SMC_TABLE_CAP];
};

static inline uint32_t fex_smc_hash(uint64_t page)
{
	return (uint32_t)(((page >> 12) * 0x9e3779b97f4a7c15ULL) >> 50) & FEX_SMC_TABLE_MASK;
}

static inline bool fex_smc_table_lookup(const struct fex_smc_table* t, uint64_t page, int* orig_prot)
{
	if (!page || t->count == 0)
		return false;
	uint32_t i = fex_smc_hash(page);
	while (t->slots[i].page != 0) {
		if (t->slots[i].page == page) {
			if (orig_prot)
				*orig_prot = t->slots[i].orig_prot;
			return true;
		}
		i = (i + 1u) & FEX_SMC_TABLE_MASK;
	}
	return false;
}

static inline bool fex_smc_table_insert(struct fex_smc_table* t, uint64_t page, int orig_prot)
{
	if (!page)
		return false;
	uint32_t i = fex_smc_hash(page);
	while (t->slots[i].page != 0) {
		if (t->slots[i].page == page) {
			t->slots[i].orig_prot = orig_prot;
			return true;
		}
		i = (i + 1u) & FEX_SMC_TABLE_MASK;
	}
	if (t->count >= FEX_SMC_TABLE_MAX_LOAD)
		return false;
	t->slots[i].page = page;
	t->slots[i].orig_prot = orig_prot;
	t->count++;
	return true;
}

static inline void fex_smc_table_erase_at(struct fex_smc_table* t, uint32_t hole)
{
	uint32_t cur = (hole + 1u) & FEX_SMC_TABLE_MASK;
	while (t->slots[cur].page != 0) {
		uint32_t home = fex_smc_hash(t->slots[cur].page);
		if (((hole - home) & FEX_SMC_TABLE_MASK) < ((cur - home) & FEX_SMC_TABLE_MASK)) {
			t->slots[hole] = t->slots[cur];
			hole = cur;
		}
		cur = (cur + 1u) & FEX_SMC_TABLE_MASK;
	}
	t->slots[hole].page = 0;
	t->slots[hole].orig_prot = 0;
	t->count--;
}

static inline bool fex_smc_table_erase(struct fex_smc_table* t, uint64_t page, int* orig_prot)
{
	if (!page || t->count == 0)
		return false;
	uint32_t i = fex_smc_hash(page);
	while (t->slots[i].page != 0) {
		if (t->slots[i].page == page) {
			if (orig_prot)
				*orig_prot = t->slots[i].orig_prot;
			fex_smc_table_erase_at(t, i);
			return true;
		}
		i = (i + 1u) & FEX_SMC_TABLE_MASK;
	}
	return false;
}

static inline void fex_smc_table_erase_range_cb(struct fex_smc_table* t, uint64_t start, uint64_t end,
	uint64_t page_size, void (*on_erase)(uint64_t page, int orig_prot, void* ctx), void* ctx)
{
	if (t->count == 0 || end <= start || page_size == 0)
		return;
	if ((end - start) / page_size <= FEX_SMC_TABLE_CAP / 4u) {
		for (uint64_t p = start; p < end; p += page_size) {
			int prot = 0;
			if (fex_smc_table_erase(t, p, &prot) && on_erase)
				on_erase(p, prot, ctx);
			if (p > UINT64_MAX - page_size)
				break;
		}
		return;
	}
	for (uint32_t i = 0; i < FEX_SMC_TABLE_CAP;) {
		uint64_t p = t->slots[i].page;
		if (p != 0 && p >= start && p < end) {
			int prot = t->slots[i].orig_prot;
			fex_smc_table_erase_at(t, i);
			if (on_erase)
				on_erase(p, prot, ctx);
		} else {
			i++;
		}
	}
}

static inline void fex_smc_table_erase_range(struct fex_smc_table* t, uint64_t start, uint64_t end, uint64_t page_size)
{
	fex_smc_table_erase_range_cb(t, start, end, page_size, NULL, NULL);
}

#ifdef __cplusplus
}
#endif

#endif // _MLDR_FEX_SMC_TABLE_H_
