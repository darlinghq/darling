/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char** argv)
{
	static const char* const frameworkPaths[] = {
		"/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices",
		"/System/Library/Frameworks/Carbon.framework/Carbon"
	};
	if (argc != 2) {
		fprintf(stderr, "usage: %s manifest\n", argv[0]);
		return 2;
	}
	FILE* manifest = fopen(argv[1], "r");
	if (!manifest) {
		perror(argv[1]);
		return 2;
	}
	void* frameworks[2];
	for (unsigned i = 0; i < 2; i++) {
		frameworks[i] = dlopen(frameworkPaths[i], RTLD_LAZY | RTLD_LOCAL);
		if (!frameworks[i]) {
			fprintf(stderr, "%s\n", dlerror());
			fclose(manifest);
			return 2;
		}
	}
	char line[256];
	unsigned total = 0, missing = 0;
	while (fgets(line, sizeof(line), manifest)) {
		char framework, name[224], spare;
		if (sscanf(line, " %c %223s %c", &framework, name, &spare) != 2 || (framework != 'A' && framework != 'C')) {
			fprintf(stderr, "invalid manifest line: %s", line);
			fclose(manifest);
			return 2;
		}
		total++;
		if (!dlsym(frameworks[framework == 'C'], name)) {
			fprintf(stderr, "%c %s\n", framework, name);
			missing++;
		}
	}
	int failed = ferror(manifest);
	fclose(manifest);
	dlclose(frameworks[1]);
	dlclose(frameworks[0]);
	if (failed || !total)
		return 2;
	printf("%u names checked, %u missing\n", total, missing);
	return missing != 0;
}
