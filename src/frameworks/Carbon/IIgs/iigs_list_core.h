// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#ifndef IIGS_LIST_CORE_H
#define IIGS_LIST_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { IIGS_LIST_MEMBER_MIN = 5, IIGS_LIST_MAX = 32767 };
enum { IIGS_LIST_INACTIVE = 0x20, IIGS_LIST_DISABLED = 0x40, IIGS_LIST_SELECTED = 0x80 };
enum { IIGS_LIST_C_STRING = 1, IIGS_LIST_SINGLE = 2, IIGS_LIST_INSIDE = 4 };
enum iigs_list_mode { IIGS_LIST_REPLACE, IIGS_LIST_ADD, IIGS_LIST_RANGE };

struct iigs_list_view {
	uint8_t *members;
	unsigned count, stride, visible, first;
	bool single, respect_inactive;
};

/* Member numbers are one-based. Zero means no member. */
bool iigs_list_span(struct iigs_list_view *list, uint8_t *bytes, size_t size, unsigned count, unsigned stride);
unsigned iigs_list_row(const struct iigs_list_view *list, unsigned row);
unsigned iigs_list_next(const struct iigs_list_view *list, unsigned after);
unsigned iigs_list_reset(struct iigs_list_view *list);
unsigned iigs_list_set_first(struct iigs_list_view *list, unsigned first);
unsigned iigs_list_scroll(struct iigs_list_view *list, int first);
void iigs_list_reveal(struct iigs_list_view *list, unsigned member);
enum iigs_list_mode iigs_list_mode(const struct iigs_list_view *list, bool shift, bool command);
bool iigs_list_choose(struct iigs_list_view *list, unsigned member, enum iigs_list_mode mode);
bool iigs_list_arrow(struct iigs_list_view *list, int direction, enum iigs_list_mode mode);
uint8_t *iigs_list_member(const struct iigs_list_view *list, unsigned member);
typedef bool (*iigs_list_compare)(void *context, unsigned a, unsigned b, int *order);
typedef bool (*iigs_list_current)(void *context);
/* Comparisons see the original member order. A failure leaves it intact. */
bool iigs_list_sort(struct iigs_list_view *list, iigs_list_compare compare, iigs_list_current current, void *context);

#endif
