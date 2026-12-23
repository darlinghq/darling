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
 osascript: runs a script given with -e or in a file (source text or a compiled script), or read from standard input, and prints its
 result. Options as in the osascript(1) manual page:

   osascript [-l language] [-s flags] [-e statement | programfile] [argument ...]

 -s takes h (the result in human-readable form, the default) or s (as source text), and e (errors to standard error, the default) or
 o (errors to standard output). Arguments after the program are given to the script's run handler as a list of strings.
*/

#include "osatool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char* tool = "osascript";

static void usage(void)
{
	fprintf(stderr, "usage: osascript [-l language] [-e script] [-s {ehso}] [programfile] [argument ...]\n");
	exit(1);
}

// The run event, which gives the script its arguments: the direct parameter is the list of the argument strings, empty when there
// are none
static OSAError run_with_arguments(ComponentInstance ci, OSAID script, int argc, char** argv, OSAID* result)
{
	AEAddressDesc target;
	AppleEvent event;
	AEDescList list;
	AEInitializeDesc(&target);
	AEInitializeDesc(&event);
	AEInitializeDesc(&list);

	pid_t self = getpid();
	OSAError err = AECreateDesc(typeKernelProcessID, &self, sizeof(self), &target);
	if (err == noErr)
		err = AECreateAppleEvent(kCoreEventClass, kAEOpenApplication, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	if (err == noErr)
		err = AECreateList(NULL, 0, false, &list);
	for (int i = 0; err == noErr && i < argc; i++)
		err = AEPutPtr(&list, 0, typeUTF8Text, argv[i], strlen(argv[i]));
	if (err == noErr)
		err = AEPutParamDesc(&event, keyDirectObject, &list);
	if (err == noErr)
		err = OSAExecuteEvent(ci, &event, script, kOSAModeNull, result);

	AEDisposeDesc(&list);
	AEDisposeDesc(&event);
	AEDisposeDesc(&target);
	return err;
}

int main(int argc, char** argv)
{
	const char* language = NULL;
	char* source = NULL;
	size_t sourceLength = 0;
	bool haveStatements = false;
	bool sourceForm = false, errorsToStdout = false;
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
			// the statements of several -e options are lines of one script
			size_t n = strlen(argv[i]);
			char* longer = realloc(source, sourceLength + n + 2);
			if (longer == NULL)
				return 1;
			source = longer;
			if (haveStatements)
				source[sourceLength++] = '\n';
			memcpy(source + sourceLength, argv[i], n);
			sourceLength += n;
			source[sourceLength] = '\0';
			haveStatements = true;
		} else if (strcmp(a, "-l") == 0) {
			if (++i >= argc)
				usage();
			language = argv[i];
		} else if (strncmp(a, "-s", 2) == 0) {
			const char* flags = a[2] ? a + 2 : (++i < argc ? argv[i] : NULL);
			if (flags == NULL)
				usage();
			for (const char* f = flags; *f; f++) {
				switch (*f) {
				case 'h': sourceForm = false; break;
				case 's': sourceForm = true; break;
				case 'e': errorsToStdout = false; break;
				case 'o': errorsToStdout = true; break;
				default:
					fprintf(stderr, "%s: unknown output style flag '%c'\n", tool, *f);
					usage();
				}
			}
		} else {
			usage();
		}
	}

	const char* label = NULL;
	if (!haveStatements) {
		const char* path = i < argc ? argv[i++] : NULL;
		source = osatool_read_file(tool, path, &sourceLength);
		if (source == NULL)
			return 1;
		if (path != NULL && strcmp(path, "-") != 0)
			label = path;
	}
	int scriptArgc = argc - i;
	char** scriptArgv = argv + i;

	ComponentInstance ci = osatool_open_component(tool, language);
	if (ci == NULL)
		return 1;

	// compiled script data is loaded, anything else is compiled as source text
	AEDesc data;
	AEInitializeDesc(&data);
	OSAID script = kOSANullScript;
	OSAError err = AECreateDesc(typeOSAGenericStorage, source, sourceLength, &data);
	DescType storage;
	bool compiled = err == noErr && OSAGetStorageType(data.dataHandle, &storage) == noErr;
	if (compiled) {
		err = OSALoad(ci, &data, kOSAModeNull, &script);
	} else {
		AEDisposeDesc(&data);
		err = AECreateDesc(typeUTF8Text, source, sourceLength, &data);
		if (err == noErr)
			err = OSACompile(ci, &data, kOSAModeCompileIntoContext, &script);
	}
	AEDisposeDesc(&data);
	free(source);

	FILE* errors = errorsToStdout ? stdout : stderr;
	if (err == errOSAScriptError) {
		osatool_report_error(ci, errors, label, "script");
		CloseComponent(ci);
		return 1;
	}
	if (err != noErr) {
		fprintf(errors, "%s: %s: the script could not be %s (%d).\n", tool, label ? label : "-", compiled ? "loaded" : "compiled", (int) err);
		CloseComponent(ci);
		return 1;
	}

	OSAID result = kOSANullScript;
	// The script is a context, and the run event gives its run handler the arguments
	err = run_with_arguments(ci, script, scriptArgc, scriptArgv, &result);
	if (err == errOSAScriptError) {
		osatool_report_error(ci, errors, label, "execution");
		CloseComponent(ci);
		return 1;
	}
	if (err != noErr) {
		fprintf(errors, "%s: the script could not be run (%d).\n", tool, (int) err);
		CloseComponent(ci);
		return 1;
	}

	if (result != kOSANullScript) {
		AEDesc text;
		AEInitializeDesc(&text);
		err = OSADisplay(ci, result, typeUTF8Text, sourceForm ? kOSAModeNull : kOSAModeDisplayForHumans, &text);
		char* s = err == noErr ? osatool_text(&text) : NULL;
		AEDisposeDesc(&text);
		if (s != NULL) {
			// return characters in the result are written as line feeds
			for (char* p = s; *p; p++) {
				if (*p == '\r')
					*p = '\n';
			}
			fputs(s, stdout);
			fputc('\n', stdout);
			free(s);
		}
		OSADispose(ci, result);
	}
	OSADispose(ci, script);
	CloseComponent(ci);
	return 0;
}
