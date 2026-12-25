/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_menus_record.h"

#include <string.h>

#include "classic_be.h"

uint32_t classic_menu_flags(bool menu_enabled, const bool *item_enabled, unsigned count)
{
	uint32_t flags = menu_enabled ? CLASSIC_MENU_FLAG(0) : 0;
	unsigned i;

	for (i = 1; i <= 31; i++)
		if (i > count || item_enabled[i])
			flags |= CLASSIC_MENU_FLAG(i);
	return flags;
}

size_t classic_menu_item_write(uint8_t *at, const uint8_t *text, uint8_t icon, uint8_t cmd, uint8_t mark, uint8_t style)
{
	size_t n = (size_t)text[0] + 1u;

	memcpy(at, text, n);
	at[n] = icon;
	at[n + 1] = cmd;
	at[n + 2] = mark;
	at[n + 3] = style;
	return n + 4u;
}

void classic_menu_record_write(uint8_t *record, const struct classic_menu_state *s)
{
	classic_put16(record + CLASSIC_MENUINFO_ID, (uint16_t)s->id);
	classic_put16(record + CLASSIC_MENUINFO_WIDTH, (uint16_t)s->width);
	classic_put16(record + CLASSIC_MENUINFO_HEIGHT, (uint16_t)s->height);
	classic_put32(record + CLASSIC_MENUINFO_FLAGS, s->enable_flags);
	memcpy(record + CLASSIC_MENUINFO_DATA, s->title, (size_t)s->title[0] + 1u);
}

void classic_menu_record_read(const uint8_t *record, struct classic_menu_state *s)
{
	size_t n = record[CLASSIC_MENUINFO_DATA];

	s->id = (int16_t)classic_get16(record + CLASSIC_MENUINFO_ID);
	s->width = (int16_t)classic_get16(record + CLASSIC_MENUINFO_WIDTH);
	s->height = (int16_t)classic_get16(record + CLASSIC_MENUINFO_HEIGHT);
	s->enable_flags = classic_get32(record + CLASSIC_MENUINFO_FLAGS);
	memcpy(s->title, record + CLASSIC_MENUINFO_DATA, n + 1u);
}

void classic_menu_list_write(uint8_t *list, const uint32_t *bar, const uint8_t *titles, unsigned nbar, const uint32_t *hier, unsigned nhier)
{
	unsigned i, left = 10;
	uint8_t *p = list + CLASSIC_MENULIST_HEADER;

	memset(list, 0, CLASSIC_MENULIST_SIZE(nbar, nhier));
	classic_put16(list, (uint16_t)(CLASSIC_MENULIST_RECORD * nbar));
	for (i = 0; i < nbar; i++, p += CLASSIC_MENULIST_RECORD) {
		classic_put32(p, bar[i]);
		classic_put16(p + 4, (uint16_t)left);
		left += 13u + 7u * titles[i];
	}
	classic_put16(list + 2, (uint16_t)(nbar ? left : 0));
	classic_put16(p, (uint16_t)(CLASSIC_MENULIST_RECORD * nhier));
	for (i = 0, p += 6; i < nhier; i++, p += CLASSIC_MENULIST_RECORD)
		classic_put32(p, hier[i]);
}

bool classic_menus_trap(uint16_t trap_word)
{
	unsigned n = trap_word & 0x3FFu;

	if (!(trap_word & 0x0800u))  /* an OS trap */
		return false;
	return (n >= 0x130 && n <= 0x15F) || (n >= 0x260 && n <= 0x266) || n == 0x060 || n == 0x170 || n == 0x171;
}
