/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 6 (Window, Dialog, Control, Menu, Event and Desk Managers, Component, Translation and Help Managers, QuickDraw, fonts, printing, cursors, Sound Manager and input, Apple events) through the bridge table. */
#include "cfm_pkg6.h"
#include "cfm_test.h"

/* the package's rows, and an empty one that ends them */
static const struct cfm_bridge_routine rows[] = {
#include "cfm_pkg6_rows.inc"
	{ NULL, NULL, NULL },
};

int main(void)
{
	unsigned i;

	/* every row is what its import resolves to: no earlier row of the table has the same library and name */
	for (i = 0; rows[i].name != NULL; i++) {
		const struct cfm_bridge_routine *r = cfm_bridge_find(rows[i].library, rows[i].name);

		CHECK(rows[i].name, r != NULL && r->fn == rows[i].fn);
	}
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
