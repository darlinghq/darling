/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_resolve.h"

#include <string.h>

static const struct { const char *name; const char *path; } libraries[] = {
	{ "StdCLib", "/usr/lib/libSystem.B.dylib" },  /* the C library of MPW and CodeWarrior */
	{ "MathLib", "/usr/lib/libSystem.B.dylib" },  /* libm is part of libSystem */
};

const char *cfm_library_path(const char *name)
{
	size_t i;

	for (i = 0; i < sizeof libraries / sizeof libraries[0]; i++)
		if (strcmp(name, libraries[i].name) == 0)
			return libraries[i].path;
	return NULL;
}
