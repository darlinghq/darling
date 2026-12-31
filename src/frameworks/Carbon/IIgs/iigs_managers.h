// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// What the tool sets of the user interface share. They are on top of QuickDraw II.
#ifndef IIGS_MANAGERS_H
#define IIGS_MANAGERS_H

#include "iigs_grafport.h"

struct iigs_managers {
	struct iigs_qd *qd;
	struct iigs_memory *memory;
	struct iigs_mm *mm;

	struct {
		bool started;
		uint16_t owner;
		uint32_t system; /* the font ID */
		int folder;      /* of the font files, or -1 */
		struct iigs_font *list;
		struct iigs_font_family *families;
	} fonts;

	bool auxiliary; /* QuickDraw II Auxiliary is started. */
};

void iigs_managers_create(struct iigs_managers *managers, struct iigs_qd *qd);
void iigs_managers_destroy(struct iigs_managers *managers);
/* Adds the tool sets; they get the managers as their context. */
bool iigs_managers_register(struct iigs_managers *managers, struct iigs_dispatch *dispatch);

extern const struct iigs_handler_table iigs_auxiliary_handlers, iigs_font_handlers;

void iigs_fonts_close(struct iigs_managers *managers);

#endif
