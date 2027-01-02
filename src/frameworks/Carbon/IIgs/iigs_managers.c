// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#include "iigs_edit.h"
#include "iigs_lists.h"

void iigs_managers_create(struct iigs_managers *managers, struct iigs_qd *qd)
{
	*managers = (struct iigs_managers){.qd = qd, .memory = qd->memory, .mm = qd->mm, .fonts.folder = -1};
}

void iigs_managers_destroy(struct iigs_managers *managers)
{
	managers->dispatch = NULL; /* No call is active any more. */
	iigs_menus_close(managers);
	iigs_controls_close(managers);
	iigs_lists_close(managers);
	iigs_lines_close(managers);
	iigs_edits_close(managers);
	iigs_windows_close(managers);
	iigs_events_close(managers);
	iigs_fonts_close(managers);
	iigs_scrap_close(managers);
}

bool iigs_managers_register(struct iigs_managers *managers, struct iigs_dispatch *dispatch)
{
	if (!dispatch->tools)
		return false;
	managers->dispatch = dispatch;
	/* The versions of Technical Note 100 */
	const struct {
		uint8_t number;
		uint16_t version;
		const struct iigs_handler_table *handlers;
	} sets[] = {
		{0x06, 0x0300, &iigs_event_handlers}, {0x0e, 0x0302, &iigs_window_handlers}, {0x0f, 0x0302, &iigs_menu_handlers},
		{0x10, 0x0302, &iigs_control_handlers}, {0x12, 0x0303, &iigs_auxiliary_handlers}, {0x14, 0x0302, &iigs_line_handlers},
		{0x13, 0x0300, &iigs_print_handlers}, {0x15, 0x0303, &iigs_dialog_handlers}, {0x16, 0x0300, &iigs_scrap_handlers},
		{0x17, 0x0302, &iigs_standard_file_handlers}, {0x1b, 0x0302, &iigs_font_handlers}, {0x1c, 0x0302, &iigs_list_handlers},
		{0x22, 0x0102, &iigs_edit_handlers},
	};
	for (size_t i = 0; i < sizeof(sets) / sizeof(*sets); ++i)
		if (!iigs_dispatch_register(dispatch, sets[i].number,
			(struct iigs_toolset){.version = sets[i].version, .handlers = sets[i].handlers, .context = managers}))
			return false;
	return true;
}

/* The classic screen of HIToolbox, which this code is built for only where there is one */
extern void _HIClassicScreenAcceptBlock(void);

struct iigs_managers *iigs_managers_enter(struct iigs_invocation *call)
{
	/* The managers of Darling write with the system font of the Font Manager, which has to be that of the IIGS: programs lay out their
	   controls and windows for a font of 8 lines. */
	static bool font_installed;
	if (!font_installed)
		font_installed = iigs_system_font_install();
	_HIClassicScreenAcceptBlock();
	iigs_windows_background(call->context);
	return call->context;
}
