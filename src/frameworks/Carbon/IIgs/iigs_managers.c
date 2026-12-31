// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#include "iigs_managers.h"

void iigs_managers_create(struct iigs_managers *managers, struct iigs_qd *qd)
{
	*managers = (struct iigs_managers){.qd = qd, .memory = qd->memory, .mm = qd->mm, .fonts.folder = -1};
}

void iigs_managers_destroy(struct iigs_managers *managers)
{
	iigs_fonts_close(managers);
}

bool iigs_managers_register(struct iigs_managers *managers, struct iigs_dispatch *dispatch)
{
	/* The versions of Technical Note 100 */
	const struct {
		uint8_t number;
		uint16_t version;
		const struct iigs_handler_table *handlers;
	} sets[] = {
		{0x12, 0x0303, &iigs_auxiliary_handlers}, {0x1b, 0x0302, &iigs_font_handlers},
	};
	for (size_t i = 0; i < sizeof(sets) / sizeof(*sets); ++i)
		if (!iigs_dispatch_register(dispatch, sets[i].number,
			(struct iigs_toolset){.version = sets[i].version, .handlers = sets[i].handlers, .context = managers}))
			return false;
	return true;
}
