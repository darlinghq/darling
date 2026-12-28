/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The VAR results of the Menu Manager's traps in the program's memory. A Pascal CHAR or Style variable is a word with the value in its
   low byte, so all of it is written; classic_menus.c here runs on a mock of Darling's Menu Manager. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "classic_glue.h"

void *classic_menu_NewMenu(int16_t id, const uint8_t *title);
void classic_menu_GetItemCmd(void *h, int16_t item, void *cmd);
void classic_menu_GetItemMark(void *h, int16_t item, void *mark);
void classic_menu_GetItemStyle(void *h, int16_t item, void *style);

static int menu_object;

static void *mock_new_menu(int16_t id, const uint8_t *title) { (void)id; (void)title; return &menu_object; }
static void mock_get_cmd(void *m, uint16_t item, int16_t *out) { (void)m; (void)item; *out = 'Q'; }
static void mock_get_mark(void *m, uint16_t item, int16_t *out) { (void)m; (void)item; *out = 0x12; }
static void mock_get_style(void *m, uint16_t item, uint8_t *out) { (void)m; (void)item; *out = 0x41; }
static intptr_t mock_nothing(void) { return 0; }

void (*classic_glue_import(const char *name))(void)
{
	if (strcmp(name, "NewMenu") == 0)
		return (void (*)(void))mock_new_menu;
	if (strcmp(name, "GetItemCmd") == 0)
		return (void (*)(void))mock_get_cmd;
	if (strcmp(name, "GetItemMark") == 0)
		return (void (*)(void))mock_get_mark;
	if (strcmp(name, "GetItemStyle") == 0)
		return (void (*)(void))mock_get_style;
	return (void (*)(void))mock_nothing;
}

void *classic_glue_import_data(const char *name) { (void)name; return NULL; }

int main(void)
{
	static const struct {
		const char *trap;
		void (*call)(void *, int16_t, void *);
		uint8_t value;
	} table[] = {
		{ "GetItemCmd", classic_menu_GetItemCmd, 'Q' },
		{ "GetItemMark", classic_menu_GetItemMark, 0x12 },
		{ "GetItemStyle", classic_menu_GetItemStyle, 0x41 },
	};
	void *menu = classic_menu_NewMenu(128, (const uint8_t *)"\001M");
	unsigned i;
	int failures = 0;

	if (menu == NULL) {
		printf("FAIL: no menu\n");
		return 1;
	}
	for (i = 0; i < sizeof table / sizeof table[0]; i++) {
		uint8_t var[3] = { 0x55, 0x55, 0x55 };

		table[i].call(menu, 1, var);
		if (var[0] != 0 || var[1] != table[i].value || var[2] != 0x55) {
			printf("FAIL: %s wrote %02x %02x %02x\n", table[i].trap, var[0], var[1], var[2]);
			failures++;
		}
	}
	printf("%u checks, %d failures\n", i, failures);
	return failures != 0;
}
