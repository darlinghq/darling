/* Copyright (C) 2026 Lubos Dolezel */
/* The library of tests/ppc-load/prebound.c: one call through a lazy pointer (atoi of libSystem) */
#include <stdlib.h>

int pb_value(const char *s)
{
	return atoi(s) + 1;
}
