/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

/*
 osacompile: compiles the script given with -e, in files (their texts are joined), or on standard input, and writes the compiled
 script's data to a file. Options as in the osacompile(1) manual page, for script files:

   osacompile [-l language] [-e command] [-o name] [-x] [file ...]

 -o names the output file (a.scpt by default), -x saves the script as run-only (without its source). Applications and script
 bundles (-o name.app or name.scptd, -s, -u) are not made.
*/

#include "osatool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char* tool = "osacompile";

static void usage(void)
{
	fprintf(stderr, "usage: osacompile [-l language] [-e command] [-o name] [-x] [file ...]\n");
	exit(1);
}

static bool append(char** text, size_t* length, const char* more, size_t n, bool newline)
{
	char* longer = realloc(*text, *length + n + 2);
	if (longer == NULL)
		return false;
	*text = longer;
	if (newline)
		longer[(*length)++] = '\n';
	memcpy(longer + *length, more, n);
	*length += n;
	longer[*length] = '\0';
	return true;
}

static bool has_suffix(const char* s, const char* suffix)
{
	size_t n = strlen(s), m = strlen(suffix);
	return n >= m && strcmp(s + n - m, suffix) == 0;
}

int main(int argc, char** argv)
{
	const char* language = NULL;
	const char* output = "a.scpt";
	char* source = NULL;
	size_t sourceLength = 0;
	bool haveSource = false, runOnly = false;
	int i;

	for (i = 1; i < argc; i++) {
		const char* a = argv[i];
		if (a[0] != '-' || strcmp(a, "-") == 0)
			break;
		if (strcmp(a, "--") == 0) {
			i++;
			break;
		}
		if (strcmp(a, "-e") == 0) {
			if (++i >= argc)
				usage();
			if (!append(&source, &sourceLength, argv[i], strlen(argv[i]), haveSource))
				return 1;
			haveSource = true;
		} else if (strcmp(a, "-l") == 0) {
			if (++i >= argc)
				usage();
			language = argv[i];
		} else if (strcmp(a, "-o") == 0) {
			if (++i >= argc)
				usage();
			output = argv[i];
		} else if (strcmp(a, "-x") == 0) {
			runOnly = true;
		} else {
			usage();
		}
	}

	if (has_suffix(output, ".app") || has_suffix(output, ".scptd")) {
		fprintf(stderr, "%s: %s: applications and script bundles cannot be made.\n", tool, output);
		return 1;
	}

	// the texts of the files, or standard input when there is no -e and no file
	if (!haveSource || i < argc) {
		do {
			const char* path = i < argc ? argv[i] : NULL;
			size_t n;
			char* text = osatool_read_file(tool, path, &n);
			if (text == NULL)
				return 1;
			bool ok = append(&source, &sourceLength, text, n, haveSource);
			free(text);
			if (!ok)
				return 1;
			haveSource = true;
		} while (++i < argc);
	}

	ComponentInstance ci = osatool_open_component(tool, language);
	if (ci == NULL)
		return 1;

	AEDesc text, data;
	AEInitializeDesc(&text);
	AEInitializeDesc(&data);
	OSAID script = kOSANullScript;
	OSAError err = AECreateDesc(typeUTF8Text, source, sourceLength, &text);
	free(source);
	if (err == noErr)
		// a script file holds a script context, which OSAExecuteEvent can send events to
		err = OSACompile(ci, &text, kOSAModeCompileIntoContext | (runOnly ? kOSAModePreventGetSource : kOSAModeNull), &script);
	AEDisposeDesc(&text);
	if (err == errOSAScriptError) {
		osatool_report_error(ci, stderr, NULL, "script");
		CloseComponent(ci);
		return 1;
	}
	if (err == noErr)
		err = OSAStore(ci, script, typeOSAGenericStorage, kOSAModeNull, &data);
	OSADispose(ci, script);
	CloseComponent(ci);
	if (err != noErr) {
		fprintf(stderr, "%s: the script could not be compiled (%d).\n", tool, (int) err);
		return 1;
	}

	Size size = AEGetDescDataSize(&data);
	void* bytes = malloc(size > 0 ? size : 1);
	if (bytes == NULL || AEGetDescData(&data, bytes, size) != noErr) {
		fprintf(stderr, "%s: out of memory\n", tool);
		return 1;
	}
	AEDisposeDesc(&data);

	FILE* f = fopen(output, "wb");
	if (f == NULL || fwrite(bytes, 1, size, f) != (size_t) size || fclose(f) != 0) {
		fprintf(stderr, "%s: %s: the file could not be written.\n", tool, output);
		free(bytes);
		return 1;
	}
	free(bytes);
	return 0;
}
