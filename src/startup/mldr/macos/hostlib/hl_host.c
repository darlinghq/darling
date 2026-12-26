/* SPDX-License-Identifier: GPL-3.0-only */
/* See hl_host.h. */
#include "hl_host.h"
#include <stdatomic.h>
#include <string.h>

static struct hl_win g_win;
static atomic_int g_win_set, g_sealed;
static _Atomic(const struct hl_engine_ops *) g_eng[EMU_HL_ABI_COUNT];

int hl_win_set(const struct hl_win *w)
{
	int zero = 0;
	if (atomic_load_explicit(&g_sealed, memory_order_acquire)) return -1;
	if (!atomic_compare_exchange_strong(&g_win_set, &zero, 1)) return -1;
	g_win = *w;
	return 0;
}

void hl_host_seal(void) { atomic_store_explicit(&g_sealed, 1, memory_order_release); }

/* The acquire load pairs with hl_host_seal's release: a thread that sees the seal sees the window. Fail closed: until
 * the seal the window is empty, so a host that forgets it gets faults (HL_E_FAULT), not a half-set window. */
static const struct hl_win *win(void)
{
	static const struct hl_win none;
	return atomic_load_explicit(&g_sealed, memory_order_acquire) ? &g_win : &none;
}

uint8_t *hl_win_base(void) { return win()->base; }
uint64_t hl_win_size(void) { return win()->size; }

void *hl_g2h(uint64_t g, uint64_t len, int acc)
{
	const struct hl_win *w = win();
	uint64_t end = g + len;
	if (end < g) return NULL;
	if (end > w->size) return NULL;
	void *h = w->base + g;
	if (w->check && !w->check(h, len, acc)) return NULL;
	return h;
}

int hl_register_engine(int guest_arch, const struct hl_engine_ops *ops)
{
	const struct hl_engine_ops *none = NULL;
	if (guest_arch < 0 || guest_arch >= EMU_HL_ABI_COUNT) return -1;
	if (!ops || !ops->read_arg32 || !ops->read_arg_ptr || !ops->set_result) return -1;
	if (atomic_load_explicit(&g_sealed, memory_order_acquire)) return -1;
	return atomic_compare_exchange_strong_explicit(&g_eng[guest_arch], &none, ops, memory_order_acq_rel,
		memory_order_acquire) ? 0 : -1;
}

const struct hl_engine_ops *hl_engine(int guest_arch)
{
	return guest_arch >= 0 && guest_arch < EMU_HL_ABI_COUNT
		? atomic_load_explicit(&g_eng[guest_arch], memory_order_acquire) : NULL;
}

#ifdef HL_TEST
void hl_win_reset(void)
{
	memset(&g_win, 0, sizeof g_win);
	atomic_store(&g_win_set, 0);
	atomic_store(&g_sealed, 0);
}

void hl_engines_reset(void)
{
	for (int i = 0; i < EMU_HL_ABI_COUNT; i++) atomic_store(&g_eng[i], NULL);
	atomic_store(&g_sealed, 0);
}
#endif
