/* SPDX-License-Identifier: GPL-3.0-only */
/* The host adapter of classic_cfm68k_load.h. */
#include <string.h>

#include "classic_cfm68k_load.h"
#include "classic_internal.h"

static int adapter_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct classic_cfm68k_adapter *a = ctx;
	struct classic_region r;

	if (classic_map(a->ch, a->img->address_limit, length, &r, &a->map_err) != CLASSIC_OK)
		return 0;
	*host = r.host;
	*address = r.address;
	return 1;
}

static const char *adapter_map_failure(void *ctx)
{
	struct classic_cfm68k_adapter *a = ctx;

	return a->map_err.message;
}

static int adapter_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	(void)ctx; (void)host; (void)length; (void)prot;
	return 1;
}

static void adapter_flush(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx; (void)address; (void)length;
}

void classic_cfm68k_host_init(struct classic_cfm68k_adapter *a, const struct classic_image *img, const struct classic_host *ch)
{
	memset(a, 0, sizeof *a);
	a->img = img;
	a->ch = ch;
	a->host.ctx = a;
	a->host.runs_m68k = 1;
	a->host.map = adapter_map;
	a->host.protect = adapter_protect;
	a->host.flush = adapter_flush;
	a->host.map_failure = adapter_map_failure;
}
