// CFLAGS: -Wall -Wextra -Werror
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	static const char *const names[] = {
		"$s11NotesSiriUI0aB14SingleNoteViewV10identifierACSS_tcfC",
		"$s11NotesSiriUI0aB14SingleNoteViewVMa",
		"$s11NotesSiriUI0aB14SingleNoteViewVMn",
		"$s11NotesSiriUI0aB8ListViewV14noteIdentifier10headerTextACSgSS_SSSgtcfC",
		"$s11NotesSiriUI0aB8ListViewVMn",
	};
	void *lib = dlopen("/System/Library/PrivateFrameworks/NotesSiriUI.framework/NotesSiriUI", RTLD_NOW);
	if (!lib) {
		fprintf(stderr, "FAIL: %s\n", dlerror());
		return 1;
	}
	int failures = 0;
	for (unsigned i = 0; i < sizeof names / sizeof *names; ++i) {
		if (!dlsym(lib, names[i])) {
			fprintf(stderr, "FAIL: %s is not exported\n", names[i]);
			++failures;
		}
	}
	return failures != 0;
}
