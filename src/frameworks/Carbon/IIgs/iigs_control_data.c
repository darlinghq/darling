// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Toolbox Reference 3, chapter 28 and appendix E, and Toolbox Reference 2, chapter 17.
#include "iigs_control_data.h"

unsigned iigs_list_template_size(const uint8_t *bytes, uint32_t size)
{
	if (size < 0x2e || iigs_read(bytes + 0x0e, 4) != LIST_CONTROL)
		return 0;
	unsigned count = iigs_read(bytes, 2), more = iigs_read(bytes + 0x14, 2);
	unsigned need = count == 14 ? 0x2e : count == 15 ? 0x32 : 0;
	return need && size >= need && (more & 0x1400) == 0x1400 && (more & 3) != 3 && (more & 12) != 12 ? need : 0;
}

unsigned iigs_icon_template_size(const uint8_t *bytes, uint32_t size)
{
	static const unsigned lengths[] = {0x1e, 0x22, 0x26, 0x28, 0x2e};
	if (size < 0x1e || iigs_read(bytes + 0x0e, 4) != ICON_CONTROL)
		return 0;
	unsigned count = iigs_read(bytes, 2), more = iigs_read(bytes + 0x14, 2);
	if (count < 7 || count > 11 || !(more & 0x1000) || (more & 48) == 48 || (more & 12) == 12 || (more & 3) == 3)
		return 0;
	unsigned need = lengths[count - 7];
	return size >= need ? need : 0;
}

bool iigs_list_bind(struct iigs_mm *mm, struct iigs_list_binding *binding, unsigned kind, uint32_t reference, uint32_t resource_handle)
{
	struct iigs_mm_block block;
	*binding = (struct iigs_list_binding){.reference = reference, .kind = kind};
	if (kind == LIST_FROM_POINTER)
		binding->handle = iigs_mm_find_handle(mm, reference);
	else if (kind == LIST_FROM_HANDLE)
		binding->handle = reference;
	else if (kind == LIST_FROM_RESOURCE)
		binding->handle = resource_handle;
	else
		return false;
	if (binding->handle && iigs_mm_info(mm, binding->handle, &block)) {
		binding->generation = block.generation;
		return true;
	}
	return kind == LIST_FROM_POINTER || (!reference && kind == LIST_FROM_HANDLE);
}

bool iigs_list_bound(const struct iigs_memory *memory, struct iigs_mm *mm, const struct iigs_list_binding *binding, uint32_t bytes,
	bool write, uint32_t *address)
{
	struct iigs_mm_block block;
	*address = binding->reference;
	if (binding->handle) {
		if (!iigs_mm_info(mm, binding->handle, &block) || block.generation != binding->generation || !block.address)
			return false;
		if (binding->kind != LIST_FROM_POINTER)
			*address = block.address;
		if (*address < block.address || *address - block.address > block.size || bytes > block.size - (*address - block.address))
			return false;
	}
	return !bytes || (*address && iigs_guest_range(memory, *address, bytes, write));
}
