// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#ifndef IIGS_CONTROL_DATA_H
#define IIGS_CONTROL_DATA_H

#include "iigs_memory_manager.h"

struct iigs_list_binding {
	uint32_t reference, handle;
	uint64_t generation;
	unsigned kind;
};

enum { LIST_CONTROL = 0x89000000u, ICON_CONTROL = 0x07ff0001u };
enum { LIST_FROM_POINTER, LIST_FROM_HANDLE, LIST_FROM_RESOURCE };

unsigned iigs_list_template_size(const uint8_t *bytes, uint32_t size);
unsigned iigs_icon_template_size(const uint8_t *bytes, uint32_t size);
bool iigs_list_bind(struct iigs_mm *mm, struct iigs_list_binding *binding, unsigned kind, uint32_t reference, uint32_t resource_handle);
bool iigs_list_bound(const struct iigs_memory *memory, struct iigs_mm *mm, const struct iigs_list_binding *binding, uint32_t bytes,
	bool write, uint32_t *address);

#endif
