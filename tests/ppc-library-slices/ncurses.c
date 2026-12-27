// Copyright (C) 2026 Lubos Dolezel

#include <form.h>
#include <menu.h>
#include <ncurses.h>
#include <panel.h>
#include <stdio.h>

// The ncurses 6.0 entry point switches the calling thread's ABI version for the length of the call.
extern int addstr60(const char*) __asm("_addstr$NCURSES60");

int main(void)
{
	FILE* input = fopen("/dev/null", "r");
	FILE* output = fopen("/dev/null", "w");
	if (!input || !output)
		return 1;

	SCREEN* screen = newterm("vt100", output, input);
	if (!screen)
		return 1;
	set_term(screen);

	WINDOW* window = newwin(2, 20, 0, 0);
	ITEM* item = new_item("entry", "description");
	ITEM* items[] = { item, NULL };
	MENU* menu = item ? new_menu(items) : NULL;
	PANEL* panel = window ? new_panel(window) : NULL;
	FIELD* field = new_field(1, 10, 0, 0, 0, 0);
	FIELD* fields[] = { field, NULL };
	FORM* form = field ? new_form(fields) : NULL;
	if (!window || !item || !menu || !panel || !field || !form)
		return 1;

	if (addstr60("x") != OK || (mvinch(0, 0) & A_CHARTEXT) != 'x')
		return 1;

	free_form(form);
	free_field(field);
	del_panel(panel);
	free_menu(menu);
	free_item(item);
	delwin(window);
	endwin();
	delscreen(screen);
	fclose(output);
	fclose(input);
	puts("PASS");
	return 0;
}
