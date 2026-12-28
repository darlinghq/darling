/* SPDX-License-Identifier: GPL-3.0-only */
/* The pin record both emulator hosts share: the check hook of their guest window (hl_win.check) is hl_pin_check, and
 * hl_pin_release runs when the bridge call returns. It states the contract of core's gmem_pin(addr, len, access) and
 * gmem_unpin(addr, len): EFAULT (here: 0) if the guest may not access the range, and a pin that fails part way lowers
 * that same range at once. Until those exist it wraps gmem_check and gmem_host_sync(.., 1); only these bodies change
 * then. A range is recorded only after the raise succeeded, and only recorded ranges are lowered: an unmatched lower
 * would drop another thread's raise. A caller must not read a failed raise as proof that nothing changed (a late host
 * error looks the same), which is why the failed range is lowered here. */
#ifndef HL_PIN_H
#define HL_PIN_H
#include "../gmem.h"

#define HL_PIN_MAX 32

struct hl_pin {
	uint64_t addr[HL_PIN_MAX], len[HL_PIN_MAX];
	unsigned n;
};

/* The hl_win.check contract: 1 if the guest may access the host range [host, host + len) with acc (HL_ACC_*) and
 * the pages are raised for the host, else 0. A 33rd range is a failed check. */
static inline int hl_pin_check(struct hl_pin *p, const void *host, uint64_t len, int acc)
{
	const uint64_t a = (uint64_t)(uintptr_t)host;
	if (gmem_check(a, len, (unsigned)acc) != 0) return 0;
	if (!len) return 1;
	if (p->n == HL_PIN_MAX) return 0;
	if (gmem_host_sync(a, len, 1) != 0) {
		(void)gmem_host_sync(a, len, 0);
		return 0;
	}
	p->addr[p->n] = a;
	p->len[p->n++] = len;
	return 1;
}

/* Lowers every recorded range, last first. */
static inline void hl_pin_release(struct hl_pin *p)
{
	while (p->n) {
		p->n--;
		(void)gmem_host_sync(p->addr[p->n], p->len[p->n], 0);
	}
}
#endif
