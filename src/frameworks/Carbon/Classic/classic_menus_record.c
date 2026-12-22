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

bool classic_menus_trap(uint16_t trap_word)
{
	unsigned n = trap_word & 0x3FFu;

	if (!(trap_word & 0x0800u))  /* an OS trap */
		return false;
	return (n >= 0x130 && n <= 0x15F) || (n >= 0x260 && n <= 0x266) || n == 0x060 || n == 0x170 || n == 0x171;
}
