/* SPDX-License-Identifier: GPL-3.0-only */
/* Which runtime an application is for, from its 'cfrg' 0 resource: Mac OS Runtime Architectures, chapter 1,
   "The Code Fragment Resource" (Listings 1-2 and 1-3). See also the Carbon Code Fragment Manager Reference, pp. 12-13 and 18. */
#include <string.h>

#include "classic_be.h"
#include "classic_internal.h"

#define CFRG_HEADER 0x20u         /* Listing 1-2: version at 0x0A, memberCount at 0x1E */
#define CFRG_RT_SIZE 42u         /* memberSize in Mac OS Runtime Architectures, Listing 1-3 */
#define CFRG_CARBON_SIZE 40u     /* memberSize in the Carbon reference: uWhere2 is a UInt16 */
#define CFRG_ARCH_PPC CLASSIC_FOURCC('p', 'w', 'p', 'c')
#define CFRG_ARCH_M68K CLASSIC_FOURCC('m', '6', '8', 'k')

/* Select one layout for the entire resource before calling a visitor. The Carbon
   size occupies the older layout's extensionCount, and a visitor may stop at
   the first application. Return UINT32_MAX for an exact fit, n for trailing
   bytes or the index of the first invalid member. */
static uint32_t bad_member(const uint8_t *d, uint32_t len, uint32_t n, uint32_t size_at)
{
	uint32_t at = CFRG_HEADER, fixed = size_at + 2;

	for (uint32_t i = 0; i < n; i++) {
		uint32_t size, pos, extensions;

		if (len - at < fixed)
			return i;
		size = classic_get16(d + at + size_at);
		if (size < fixed || size > len - at)
			return i;
		extensions = classic_get16(d + at + size_at - 2);
		/* The 68k tools also produce bare fixed-size records. For named
		   records skip the Pascal string, then walk the aligned extension
		   headers (RT, pp. 1-29 to 1-30). Payloads are opaque. */
		pos = fixed;
		if (size > fixed) {
			pos += 1u + d[at + fixed];
			if (pos > size)
				return i;
		} else if (size_at == CFRG_CARBON_SIZE)
			return i;
		if (extensions) {
			pos = (pos + 3u) & ~3u;
			for (uint32_t j = 0; j < extensions; j++) {
				uint32_t bytes;

				if (pos + 4 > size)
					return i;
				bytes = classic_get16(d + at + pos + 2);
				if (bytes < 4 || (bytes & 3u) || bytes > size - pos)
					return i;
				pos += bytes;
			}
			if (pos != size)
				return i;
		}
		at += size;
	}
	return at == len ? UINT32_MAX : n;
}

enum classic_status classic_cfrg_walk(const struct classic_res *res, classic_cfrg_visit visit, void *ctx, int *present,
	struct classic_error *err)
{
	const uint8_t *d;
	uint32_t len, at, n, i, size_at, rt;

	if (!(*present = res->get(res->ctx, CLASSIC_RES_CFRG, 0, &d, &len)))
		return CLASSIC_OK;
	if (len < CFRG_HEADER || classic_get16(d + 0x0A) != 1)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "cfrg 0 is %u bytes with version %u; a version 1 header is %u bytes",
			len, len >= CFRG_HEADER ? classic_get16(d + 0x0A) : 0, CFRG_HEADER);
	n = classic_get16(d + 0x1E);
	size_at = CFRG_RT_SIZE;
	rt = bad_member(d, len, n, size_at);
	if (rt != UINT32_MAX) {
		size_at = CFRG_CARBON_SIZE;
		uint32_t carbon = bad_member(d, len, n, size_at);
		if (carbon != UINT32_MAX) {
			uint32_t bad = rt > carbon ? rt : carbon;

			if (bad == n)
				return classic_fail(err, CLASSIC_ERR_RESOURCE, "cfrg 0 has trailing data after %u members", n);
			return classic_fail(err, CLASSIC_ERR_RESOURCE, "cfrg 0 member %u does not fit the %u-byte resource", bad, len);
		}
	}
	for (i = 0, at = CFRG_HEADER; i < n; i++) {
		struct classic_cfrg_member m;
		uint32_t size = classic_get16(d + at + size_at);

		m.arch = classic_get32(d + at);
		m.update = d[at + 7];
		m.usage = d[at + 22];
		m.where = d[at + 23];
		m.type = classic_get32(d + at + 24);
		m.id = classic_get32(d + at + 28);
		m.current_version = classic_get32(d + at + 8);
		m.old_def_version = classic_get32(d + at + 12);
		m.app_subdir = (int16_t)classic_get16(d + at + 20);
		m.name = d + at + size_at + 2;
		if (visit(ctx, &m))
			break;
		at += size;
	}
	return CLASSIC_OK;
}

struct kind_seen {
	int ppc, m68k;
};

static int note_arch(void *ctx, const struct classic_cfrg_member *m)
{
	struct kind_seen *k = ctx;

	k->ppc |= m->arch == CFRG_ARCH_PPC;
	k->m68k |= m->arch == CFRG_ARCH_M68K;
	return 0;
}

enum classic_status classic_kind(const struct classic_res *res, enum classic_kind *kind, struct classic_error *err)
{
	struct kind_seen k = { 0, 0 };
	int present;
	enum classic_status st = classic_cfrg_walk(res, note_arch, &k, &present, err);

	if (st != CLASSIC_OK)
		return st;
	*kind = k.ppc ? CLASSIC_KIND_PPC : k.m68k ? CLASSIC_KIND_CFM68K : CLASSIC_KIND_CODE;
	return CLASSIC_OK;
}
