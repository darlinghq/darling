// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#ifndef IIGS_EDIT_H
#define IIGS_EDIT_H

#include "iigs_managers.h"

enum { IIGS_EDIT_RECORD_SIZE = 0x106 };
uint16_t iigs_edit_new(struct iigs_invocation *, struct iigs_managers *, uint32_t port, uint32_t address, uint32_t size,
	uint32_t *handle);
void iigs_edit_dispose(struct iigs_managers *, uint32_t handle);
void iigs_edits_close(struct iigs_managers *);
bool iigs_edit_record_live(struct iigs_managers *, uint32_t handle);
bool iigs_edit_tab_switch(struct iigs_managers *, uint32_t handle);
uint16_t iigs_edit_control_do(struct iigs_invocation *, struct iigs_managers *, uint32_t handle, enum iigs_line_action,
	const struct iigs_event *);
uint16_t iigs_edit_control_undo(struct iigs_invocation *, struct iigs_managers *, uint32_t handle);
void iigs_edit_set_parts(struct iigs_managers *, uint32_t handle, uint32_t bar, uint32_t grow);
bool iigs_edit_bar_action(struct iigs_invocation *, struct iigs_managers *, uint32_t handle, uint16_t part, uint16_t value);
bool iigs_edit_control_bounds(struct iigs_invocation *, struct iigs_managers *, uint32_t handle, const Rect *);
#endif
