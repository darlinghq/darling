// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#ifndef IIGS_LISTS_H
#define IIGS_LISTS_H

#include "iigs_controls.h"
#include "iigs_list_core.h"

#include "iigs_control_data.h"

enum { LIST_DRAW = 0x28, LIST_HEIGHT = 0x2c, LIST_STRIDE = 0x2e, LIST_REF = 0x30, LIST_BAR = 0x34 };
enum { ICON_REF = 0x40, ICON_MODE = 0x44, ICON_RECORD_SIZE = 0x46 };
enum { RESOURCE_LIST = 0x801c, RESOURCE_ICON = 0x8001, RESOURCE_PSTRING = 0x8006, RESOURCE_CTL_COLOR = 0x800d };
enum { LIST_INACTIVE_FLAG = 0x40 };
/* GUESS: the manuals describe TaskMaster's part result but do not assign a member area part number. */
enum { PART_LIST = 13 };

struct iigs_list_control {
	struct iigs_list_binding members;
	uint32_t bar;
	uint64_t bar_generation;
	uint16_t type, first;
	bool drawing, sorting;
};

struct iigs_list_spec {
	uint32_t reference, draw, bar_color;
	uint16_t count, visible, stride, height, first, type;
};

uint16_t iigs_list_make(struct iigs_invocation *, struct iigs_managers *, struct iigs_control *, const struct iigs_list_spec *);
uint16_t iigs_list_template(struct iigs_invocation *, struct iigs_managers *, struct iigs_control_spec *, const uint8_t *, uint32_t, uint32_t *);
uint16_t iigs_list_draw(struct iigs_invocation *, struct iigs_managers *, struct iigs_control *, unsigned member, bool in_window);
void iigs_list_resize(struct iigs_managers *, struct iigs_control *);
bool iigs_list_hit(struct iigs_managers *, struct iigs_control *, Point);
bool iigs_list_click(struct iigs_invocation *, struct iigs_managers *, struct iigs_control *, Point, enum iigs_list_mode, bool, unsigned *);
enum iigs_list_mode iigs_list_click_mode(const struct iigs_control *, uint16_t);
bool iigs_list_key(struct iigs_invocation *, struct iigs_managers *, struct iigs_control *, const struct iigs_event *);
bool iigs_list_bar_action(struct iigs_invocation *, struct iigs_managers *, struct iigs_control *, uint16_t, uint16_t);
void iigs_list_draw_bar(struct iigs_managers *, const struct iigs_control *);
struct iigs_control *iigs_list_bar(struct iigs_managers *, const struct iigs_control *);
void iigs_lists_close(struct iigs_managers *);
uint32_t iigs_list_definition(struct iigs_managers *);
uint16_t iigs_icon_template(struct iigs_invocation *, struct iigs_managers *, struct iigs_control_spec *, const uint8_t *, uint32_t, uint32_t *);
bool iigs_icon_draw(struct iigs_invocation *, struct iigs_managers *, struct iigs_control *);

#endif
