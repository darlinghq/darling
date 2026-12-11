// Copyright (C) 2026 Darling Developers
//
// Guest test: /usr/lib/libRosetta.dylib and its entry point,
// rosetta_is_current_process_translated(), which an x86_64 process translated
// on Apple Silicon uses to ask whether it is being translated.
//
// Darling never translates: it executes a binary of the host's architecture
// directly, and the sysctl the implementation reads reports no translation, so
// the answer has to be false. A caller uses that result to pick between the
// native and the translated code path.
#include <stdio.h>

int rosetta_is_current_process_translated(void);

int main(void)
{
	int translated = rosetta_is_current_process_translated();

	printf("%s rosetta_is_current_process_translated reports no translation\n",
		translated == 0 ? "PASS" : "FAIL");
	printf("%d failure(s)\n", translated == 0 ? 0 : 1);
	return translated == 0 ? 0 : 1;
}
