// Copyright (C) 2026 Darling Developers
//
// Guest test: /usr/lib/liboah.dylib and its entry points,
// oah_is_current_process_translated() and oah_is_translation_available().
//
// Darling executes binaries of the host architecture directly without OAH
// translation, so both entry points must report false and remain dynamically
// exported under RTLD_DEFAULT.
#include <dlfcn.h>
#include <stdbool.h>
#include <stdio.h>

bool oah_is_current_process_translated(void);
bool oah_is_translation_available(void);

int main(void)
{
	int failures = 0;
	bool translated = oah_is_current_process_translated();
	bool available = oah_is_translation_available();
	void *sym_translated = dlsym(RTLD_DEFAULT, "oah_is_current_process_translated");
	void *sym_available = dlsym(RTLD_DEFAULT, "oah_is_translation_available");

	if (translated) {
		printf("FAIL oah_is_current_process_translated expected false, got true\n");
		failures++;
	} else {
		printf("PASS oah_is_current_process_translated reports no translation\n");
	}

	if (available) {
		printf("FAIL oah_is_translation_available expected false, got true\n");
		failures++;
	} else {
		printf("PASS oah_is_translation_available reports false\n");
	}

	if (!sym_translated || !sym_available) {
		printf("FAIL dlsym missing symbol(s) (%p, %p)\n", sym_translated, sym_available);
		failures++;
	} else {
		printf("PASS dlsym resolved both symbols\n");
	}

	printf("%d failure(s)\n", failures);
	return failures == 0 ? 0 : 1;
}
