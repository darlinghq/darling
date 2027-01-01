// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// List selection and member records, Toolbox Reference 1 chapter 11 and 3 chapter 35.
#include "iigs_list_core.h"

#include <stdlib.h>
#include <string.h>

bool iigs_list_span(struct iigs_list_view *list, uint8_t *bytes, size_t size, unsigned count, unsigned stride)
{
	if (stride < IIGS_LIST_MEMBER_MIN || count > IIGS_LIST_MAX || count > size / stride || (count && !bytes))
		return false;
	list->members = bytes;
	list->count = count;
	list->stride = stride;
	return true;
}

uint8_t *iigs_list_member(const struct iigs_list_view *list, unsigned member)
{
	return member && member <= list->count ? list->members + (size_t)(member - 1) * list->stride : NULL;
}

unsigned iigs_list_row(const struct iigs_list_view *list, unsigned row)
{
	if (!list->first || list->first > list->count || row >= list->visible || row > list->count - list->first)
		return 0;
	return list->first + row;
}

unsigned iigs_list_next(const struct iigs_list_view *list, unsigned after)
{
	for (unsigned i = after; i < list->count; ++i)
		if (iigs_list_member(list, i + 1)[4] & IIGS_LIST_SELECTED)
			return i + 1;
	return 0;
}

unsigned iigs_list_reset(struct iigs_list_view *list)
{
	unsigned member = iigs_list_next(list, 0);
	if (member)
		iigs_list_member(list, member)[4] &= (uint8_t)~IIGS_LIST_SELECTED;
	return member;
}

unsigned iigs_list_set_first(struct iigs_list_view *list, unsigned first)
{
	/* A program can request a particular top item even if the last page is only partly filled. */
	list->first = !list->count ? 0 : !first ? 1 : first > list->count ? list->count : first;
	return list->first;
}

unsigned iigs_list_scroll(struct iigs_list_view *list, int first)
{
	unsigned last = list->count > list->visible ? list->count - list->visible + (list->visible != 0) : 1;
	list->first = !list->count ? 0 : first <= 1 ? 1 : (unsigned)first > last ? last : (unsigned)first;
	return list->first;
}

void iigs_list_reveal(struct iigs_list_view *list, unsigned member)
{
	if (!list->visible || !iigs_list_member(list, member))
		return;
	if (member < list->first)
		iigs_list_scroll(list, (int)member);
	else if (!list->first || member - list->first >= list->visible)
		iigs_list_scroll(list, (int)member - (int)list->visible + 1);
}

enum iigs_list_mode iigs_list_mode(const struct iigs_list_view *list, bool shift, bool command)
{
	return list->single ? IIGS_LIST_REPLACE : command ? IIGS_LIST_ADD : shift ? IIGS_LIST_RANGE : IIGS_LIST_REPLACE;
}

static bool selectable(const struct iigs_list_view *list, const uint8_t *member)
{
	/* Technical Note 24 makes the inactive bit conditional. Disabled members can still be selected. */
	return member && !(list->respect_inactive && member[4] & IIGS_LIST_INACTIVE);
}

bool iigs_list_choose(struct iigs_list_view *list, unsigned member, enum iigs_list_mode mode)
{
	uint8_t *record = iigs_list_member(list, member);
	if (!selectable(list, record))
		return false;
	if (mode == IIGS_LIST_ADD) {
		record[4] |= IIGS_LIST_SELECTED;
		return true;
	}
	unsigned first = member, last = member;
	if (mode == IIGS_LIST_RANGE) {
		unsigned selected = iigs_list_next(list, 0);
		if (selected && selected < member)
			first = selected;
		else if (selected) {
			last = list->count;
			while (last > member && !(iigs_list_member(list, last)[4] & IIGS_LIST_SELECTED))
				--last;
		}
	}
	for (unsigned i = 1; i <= list->count; ++i) {
		uint8_t *entry = iigs_list_member(list, i);
		entry[4] &= (uint8_t)~IIGS_LIST_SELECTED;
		if (i >= first && i <= last && selectable(list, entry))
			entry[4] |= IIGS_LIST_SELECTED;
	}
	return true;
}

bool iigs_list_arrow(struct iigs_list_view *list, int direction, enum iigs_list_mode mode)
{
	/* GUESS: start at the corresponding end of the selection and stop at the edge. System 6.0.1 describes the right arrow. */
	unsigned first = iigs_list_next(list, 0), last = first;
	if (direction > 0) {
		for (unsigned next = first; next; next = iigs_list_next(list, next))
			last = next;
	}
	int member = direction > 0 ? (int)last + 1 : first ? (int)first - 1 : (int)list->count;
	while (member > 0 && (unsigned)member <= list->count) {
		if (iigs_list_choose(list, (unsigned)member, mode)) {
			iigs_list_reveal(list, (unsigned)member);
			return true;
		}
		member += direction > 0 ? 1 : -1;
	}
	return false;
}

bool iigs_list_sort(struct iigs_list_view *list, iigs_list_compare compare, iigs_list_current current, void *context)
{
	unsigned count = list->count;
	if (count < 2)
		return true;
	size_t size = (size_t)count * list->stride;
	uint16_t *indices = malloc(2 * count * sizeof(*indices));
	uint8_t *sorted = malloc(size);
	bool ok = indices && sorted;
	if (ok) {
		uint16_t *from = indices, *to = indices + count;
		for (unsigned i = 0; i < count; ++i)
			from[i] = (uint16_t)(i + 1);
		/* Each comparison consumes one item, even if the comparison disagrees with a previous answer. */
		for (unsigned width = 1; ok && width < count; width *= 2) {
			for (unsigned start = 0; ok && start < count; start += 2 * width) {
				unsigned middle = start + width, end = middle + width;
				middle = middle < count ? middle : count;
				end = end < count ? end : count;
				unsigned left = start, right = middle;
				for (unsigned out = start; out < end; ++out) {
					int order = 0;
					if (left < middle && right < end && !compare(context, from[left], from[right], &order)) {
						ok = false;
						break;
					}
					to[out] = right == end || (left < middle && order <= 0) ? from[left++] : from[right++];
				}
			}
			uint16_t *swap = from;
			from = to;
			to = swap;
		}
		if (ok && (!current || current(context))) {
			for (unsigned i = 0; i < count; ++i)
				memcpy(sorted + (size_t)i * list->stride, iigs_list_member(list, from[i]), list->stride);
			memcpy(list->members, sorted, size);
		} else {
			ok = false;
		}
	}
	free(sorted);
	free(indices);
	return ok;
}
