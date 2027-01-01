// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Modal dialogs of the Dialog Manager ($15) for the alert windows of the Window Manager
#ifndef IIGS_DIALOGS_H
#define IIGS_DIALOGS_H

#include "iigs_controls.h"

enum { IIGS_ITEM_BUTTON = 10, IIGS_ITEM_CHECK_BOX, IIGS_ITEM_RADIO, IIGS_ITEM_BAR, IIGS_ITEM_CONTROL, IIGS_ITEM_TEXT, IIGS_ITEM_LONG_TEXT,
	IIGS_ITEM_LINE, IIGS_ITEM_ICON, IIGS_ITEM_PICTURE, IIGS_ITEM_USER, IIGS_ITEM_CONTROL2, IIGS_ITEM_LONG_TEXT2, IIGS_ITEM_DISABLED = 0x8000 };

struct iigs_dialog {
	struct iigs_dialog *next;
	uint32_t window;
	bool modal;
	uint16_t default_id, line; /* the button, and the line that gets the keys, or 0 */
	short icon;                /* of an alert, or -1 */
	struct iigs_loc picture;   /* in its place, if image is not 0 */
	struct item *items;        /* in the order in which they were made */
};

/* What GetNewDItem has in a template and NewDItem as parameters */
struct iigs_item_template {
	uint16_t id, type, value, flag;
	uint32_t description, color;
	Rect rect;
};

/* A routine of the program can close the dialog, so that it is looked for again after each. */
struct iigs_dialog *iigs_dialog_at(struct iigs_managers *managers, uint32_t window);
uint16_t iigs_dialog_new(struct iigs_invocation *call, struct iigs_managers *managers, const Rect *rect, bool visible, uint32_t refcon,
	uint32_t *window);
uint16_t iigs_dialog_add(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, const struct iigs_item_template *from);
/* ModalDialog2 with the dialog in front */
uint16_t iigs_dialog_ask(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t filter, uint16_t *hit, uint16_t *part);
uint16_t iigs_dialog_close(struct iigs_invocation *call, uint32_t window);

#endif
