/* SPDX-License-Identifier: GPL-3.0-only */
/* Which 'rseg' resources hold a CFM-68K application: see classic_cfm68k.h for the sources. */
#include "classic_be.h"
#include "classic_cfm68k.h"

#define MEMBER_ARCH_M68K CLASSIC_FOURCC('m', '6', '8', 'k')
/* The values are the ones of src/external/multiversal/custom/Multiverse.r:46-48 (Listing 1-3 gives the field layout only) */
#define USAGE_APPLICATION 1u        /* kApplicationCFrag */
#define LOCATOR_RESOURCE 2u         /* kOnDiskSegmented: the code is in resources */

#define RSEG0_LENGTH 0x38u          /* Figure 9-5 */
#define RSEG0_TAG2 0x04             /* 'rseg' where a PEF header has 'peff' (CG7, CG8) */
#define RSEG0_ARCH 0x08
#define RSEG0_VERSION 0x0C
#define RSEG0_SECONDARY_ID 0x30
#define RSEG0_LAST_CODE 0x32
#define RSEG0_BELOW_A5 0x34

struct find_state {
	int found;
	struct classic_cfrg_member m;
};

static int pick_member(void *ctx, const struct classic_cfrg_member *m)
{
	struct find_state *s = ctx;

	if (m->arch != MEMBER_ARCH_M68K || m->usage != USAGE_APPLICATION)
		return 0;
	s->found = 1;
	s->m = *m;
	return 1;
}

enum classic_status classic_cfm68k_find(const struct classic_res *res, struct classic_cfm68k_rseg *out, struct classic_error *err)
{
	struct find_state s = { 0, { 0, 0, 0, 0, 0 } };
	const uint8_t *d;
	uint32_t len;
	int present;
	int16_t id, secondary;
	enum classic_status st = classic_cfrg_walk(res, pick_member, &s, &present, err);

	if (st != CLASSIC_OK)
		return st;
	if (!present)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "the application has no cfrg 0");
	if (!s.found)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "cfrg 0 has no m68k application member");
	if (s.m.where != LOCATOR_RESOURCE || s.m.type != CLASSIC_RES_RSEG || s.m.id != (uint32_t)(int32_t)(int16_t)s.m.id)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "the m68k application member of cfrg 0 is not in an 'rseg' resource "
			"(locator kind %u, type 0x%08X, ID 0x%08X)", s.m.where, s.m.type, s.m.id);
	id = (int16_t)s.m.id;
	if (!res->get(res->ctx, CLASSIC_RES_RSEG, id, &d, &len))
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "rseg %d, named by cfrg 0, is missing", id);
	if (len < RSEG0_LENGTH)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "rseg %d is %u bytes; its descriptor is %u bytes", id, len, RSEG0_LENGTH);
	if (classic_get32(d + RSEG0_TAG2) != CLASSIC_RES_RSEG || classic_get32(d + RSEG0_ARCH) != MEMBER_ARCH_M68K ||
		classic_get32(d + RSEG0_VERSION) != 1)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "rseg %d is not an m68k version 1 descriptor (container ID 0x%08X, "
			"architecture 0x%08X, version %u)", id, classic_get32(d + RSEG0_TAG2), classic_get32(d + RSEG0_ARCH),
			classic_get32(d + RSEG0_VERSION));
	secondary = (int16_t)classic_get16(d + RSEG0_SECONDARY_ID);
	if (secondary == 0)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "rseg %d names no secondary resource (ID 0)", id);
	out->last_code = classic_get16(d + RSEG0_LAST_CODE);
	out->below_a5 = classic_get32(d + RSEG0_BELOW_A5);
	if (out->below_a5 == 0)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "rseg %d gives a below-A5 size of 0", id);
	if (!res->get(res->ctx, CLASSIC_RES_RSEG, secondary, &out->container, &out->length))
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "rseg %d, the container named by rseg %d, is missing", secondary, id);
	return CLASSIC_OK;
}
