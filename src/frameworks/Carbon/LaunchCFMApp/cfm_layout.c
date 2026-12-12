/* SPDX-License-Identifier: GPL-3.0-only */
/* Section layout of a PEF fragment (Mac OS Runtime Architectures, ch. 8, Tables 8-1 and "Section
   Alignment"): GUESS L7 for the alignment, GUESS L10 for the protections. */
#include <stdio.h>

#include "cfm_layout.h"

enum cfm_status cfm_region_length(const struct pef_section *s, uint32_t *length, uint64_t *detail)
{
	uint64_t pages;

	*length = 0;
	if (s->total_size == 0)
		return CFM_OK;
	if (s->alignment > CFM_PAGE_SHIFT) {
		*detail = s->alignment;
		return CFM_ERR_ALIGNMENT;
	}
	pages = ((uint64_t)s->total_size + CFM_PAGE_SIZE - 1) & ~(uint64_t)(CFM_PAGE_SIZE - 1);
	if (pages > UINT32_MAX) {
		*detail = pages;
		return CFM_ERR_TOO_BIG;
	}
	*length = (uint32_t)pages;
	return CFM_OK;
}

unsigned cfm_section_prot(uint8_t kind)
{
	switch (kind) {
	case PEF_SECTION_CODE: return CFM_PROT_READ | CFM_PROT_EXEC;
	case PEF_SECTION_CONSTANT: return CFM_PROT_READ;
	case PEF_SECTION_EXECUTABLE_DATA: return CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC;
	default: return 0;
	}
}

static enum cfm_status fail(struct cfm_error *err, enum cfm_status status, uint32_t section, uint64_t value)
{
	err->status = status;
	err->section = section;
	err->value = value;
	return status;
}

static enum cfm_status fail_placement(struct cfm_error *err, enum cfm_placement_why why, uint32_t section, uint64_t value)
{
	fail(err, CFM_ERR_PLACEMENT, section, value);
	err->placement_why = why;
	return CFM_ERR_PLACEMENT;
}

static int is_placeable(const struct pef_section *s)
{
	return s->kind == PEF_SECTION_UNPACKED_DATA || s->kind == PEF_SECTION_PATTERN_DATA;
}

enum cfm_status cfm_map_sections(const struct pef_container *c, const struct cfm_host *host, const struct cfm_placement *placement,
	uint8_t **hosts, struct pef_reloc_section *sections, struct cfm_error *err)
{
	uint32_t i, placeable = 0;

	for (i = 0; i < c->section_count; i++) {
		struct pef_section s;
		uint32_t length;
		uint64_t detail = 0;
		enum cfm_status st;

		pef_section(c, i, &s);  /* i is below section_count, which pef_open checked */
		hosts[i] = NULL;
		sections[i].address = 0;
		if (!pef_section_is_instantiated(&s))
			continue;
		st = cfm_region_length(&s, &length, &detail);
		if (st != CFM_OK)
			return fail(err, st, i, detail);
		if (placement && is_placeable(&s)) {
			if (++placeable > 1)
				return fail_placement(err, CFM_PLACE_SECOND, i, s.total_size);
			if (placement->host == NULL)
				return fail_placement(err, CFM_PLACE_NO_HOST, i, s.total_size);
			if (s.total_size > placement->length)
				return fail_placement(err, CFM_PLACE_TOO_BIG, i, s.total_size);
		}
	}
	if (placement && placeable == 0)
		return fail_placement(err, CFM_PLACE_NO_DATA, c->section_count, 0);
	for (i = 0; i < c->section_count; i++) {
		struct pef_section s;
		uint32_t length, address;
		uint64_t detail;

		pef_section(c, i, &s);
		if (!pef_section_is_instantiated(&s))
			continue;
		if (placement && is_placeable(&s)) {
			hosts[i] = placement->host;
			sections[i].address = placement->address;
			continue;
		}
		cfm_region_length(&s, &length, &detail);
		if (length == 0)
			continue;
		if (!host->map(host->ctx, length, &hosts[i], &address) || hosts[i] == NULL) {
			const char *why = host->map_failure ? host->map_failure(host->ctx) : NULL;

			fail(err, CFM_ERR_MAP, i, length);
			snprintf(err->detail, sizeof err->detail, "%s", why ? why : "");
			return CFM_ERR_MAP;
		}
		if (address % CFM_PAGE_SIZE != 0 || (uint64_t)address + length > (uint64_t)UINT32_MAX + 1)
			return fail(err, CFM_ERR_ADDRESS, i, address);
		sections[i].address = address;
	}
	return CFM_OK;
}

enum cfm_status cfm_protect_sections(const struct pef_container *c, const struct cfm_host *host,
	uint8_t *const *hosts, const struct pef_reloc_section *sections, struct cfm_error *err)
{
	uint32_t i;

	for (i = 0; i < c->section_count; i++) {
		struct pef_section s;
		uint32_t length;
		uint64_t detail;
		unsigned prot;

		pef_section(c, i, &s);
		prot = cfm_section_prot(s.kind);
		if (prot == 0 || hosts[i] == NULL)
			continue;
		cfm_region_length(&s, &length, &detail);
		if (prot & CFM_PROT_EXEC) {  /* the stores of loading and relocation must reach the guest's fetches first */
			if (host->flush == NULL)
				return fail(err, CFM_ERR_PROTECT, i, 0);
			host->flush(host->ctx, sections[i].address, length);
		}
		if (!host->protect(host->ctx, hosts[i], length, prot))
			return fail(err, CFM_ERR_PROTECT, i, 0);
	}
	return CFM_OK;
}
