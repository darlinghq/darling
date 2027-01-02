// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#ifndef IIGS_ICON_DATA_H
#define IIGS_ICON_DATA_H

#include "iigs_guest.h"

/* Toolbox Reference 2, chapter 17, and Toolbox Reference 3, appendix E. */
static inline bool iigs_icon_layout(const uint8_t *bytes, uint32_t size, unsigned *width, unsigned *height)
{
	if (size < 8)
		return false;
	unsigned plane = iigs_read(bytes + 2, 2);
	*height = iigs_read(bytes + 4, 2);
	*width = iigs_read(bytes + 6, 2);
	return *width && *height && *width <= 16383 && (*width + 1) / 2 <= plane / *height && 8 + 2 * plane <= size;
}

#endif
