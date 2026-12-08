/* SPDX-License-Identifier: GPL-3.0-only */
/* Which runtime an application is for, from its 'cfrg' 0 resource: Mac OS Runtime Architectures, chapter 1,
   "The Code Fragment Resource" (Listings 1-2 and 1-3). Only the fixed-format container words are read. */
#include <string.h>

#include "classic_be.h"
#include "classic_internal.h"

#define CFRG_HEADER 0x20u         /* Listing 1-2: version at 0x0A, memberCount at 0x1E */
#define CFRG_MEMBER_FIXED 44u     /* Listing 1-3: architecture at 0, memberSize at 42, the name follows */
#define CFRG_ARCH_PPC CLASSIC_FOURCC('p', 'w', 'p', 'c')
#define CFRG_ARCH_M68K CLASSIC_FOURCC('m', '6', '8', 'k')

enum classic_status classic_kind(const struct classic_res *res, enum classic_kind *kind, struct classic_error *err)
{
	const uint8_t *d;
	uint32_t len, at, n, i;
	int ppc = 0, m68k = 0;

	if (!res->get(res->ctx, CLASSIC_RES_CFRG, 0, &d, &len)) {
		*kind = CLASSIC_KIND_CODE;
		return CLASSIC_OK;
	}
	if (len < CFRG_HEADER || classic_get16(d + 0x0A) != 1)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "cfrg 0 is %u bytes with version %u; a version 1 header is %u bytes",
			len, len >= CFRG_HEADER ? classic_get16(d + 0x0A) : 0, CFRG_HEADER);
	n = classic_get16(d + 0x1E);
	for (i = 0, at = CFRG_HEADER; i < n; i++) {
		uint32_t arch, size;

		if (len - at < CFRG_MEMBER_FIXED || (size = classic_get16(d + at + 42)) < CFRG_MEMBER_FIXED || size > len - at)
			return classic_fail(err, CLASSIC_ERR_RESOURCE, "cfrg 0 member %u at offset %u does not fit the %u-byte resource", i, at, len);
		arch = classic_get32(d + at);
		ppc |= arch == CFRG_ARCH_PPC;
		m68k |= arch == CFRG_ARCH_M68K;
		at += size;
	}
	*kind = ppc ? CLASSIC_KIND_PPC : m68k ? CLASSIC_KIND_CFM68K : CLASSIC_KIND_CODE;
	return CLASSIC_OK;
}

/* The CFM-68K path of the plan (task C3) is not built yet: a CFM-68K application that reaches it stops here. */
enum classic_status classic_cfm68k_build(struct classic_image *img, const struct classic_options *opt, struct classic_error *err)
{
	(void)img;
	if (opt->model < CLASSIC_MODEL_68020)
		return classic_fail(err, CLASSIC_ERR_MODEL, "%s is a CFM-68K application, which needs a 68020 or later (Mac OS Runtime "
			"Architectures, p. 3-10); the model is %d", opt->app_name, (int)opt->model);
	return classic_fail(err, CLASSIC_ERR_UNSUPPORTED, "%s is a CFM-68K application; CFM-68K is not yet supported", opt->app_name);
}
