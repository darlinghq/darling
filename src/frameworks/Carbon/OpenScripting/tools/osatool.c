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

#include "osatool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

char* osatool_text(const AEDesc* desc)
{
	AEDesc utf8;
	AEInitializeDesc(&utf8);
	if (AECoerceDesc(desc, typeUTF8Text, &utf8) != noErr)
		return NULL;
	Size size = AEGetDescDataSize(&utf8);
	char* text = malloc(size + 1);
	if (text != NULL) {
		if (AEGetDescData(&utf8, text, size) == noErr)
			text[size] = '\0';
		else {
			free(text);
			text = NULL;
		}
	}
	AEDisposeDesc(&utf8);
	return text;
}

static bool component_has_name(ComponentInstance ci, const char* language)
{
	AEDesc name;
	AEInitializeDesc(&name);
	if (OSAScriptingComponentName(ci, &name) != noErr)
		return false;
	char* text = osatool_text(&name);
	AEDisposeDesc(&name);
	bool same = text != NULL && strcasecmp(text, language) == 0;
	free(text);
	return same;
}

ComponentInstance osatool_open_component(const char* tool, const char* language)
{
	if (language == NULL) {
		ComponentInstance ci = OpenDefaultComponent(kOSAComponentType, kAppleScriptSubtype);
		if (ci == NULL)
			fprintf(stderr, "%s: the AppleScript scripting component is not installed.\n", tool);
		return ci;
	}

	// every scripting component but the generic one, which stands for the others
	ComponentDescription wanted = { kOSAComponentType, 0, 0, 0, 0 };
	for (Component c = FindNextComponent(NULL, &wanted); c != NULL; c = FindNextComponent(c, &wanted)) {
		ComponentDescription found;
		if (GetComponentInfo(c, &found, NULL, NULL, NULL) != noErr || found.componentSubType == kOSAGenericScriptingComponentSubtype)
			continue;
		ComponentInstance ci = OpenComponent(c);
		if (ci == NULL)
			continue;
		if (component_has_name(ci, language))
			return ci;
		CloseComponent(ci);
	}
	fprintf(stderr, "%s: no such component \"%s\".\n", tool, language);
	return NULL;
}

char* osatool_read_file(const char* tool, const char* path, size_t* length)
{
	bool stdinput = path == NULL || strcmp(path, "-") == 0;
	FILE* f = stdinput ? stdin : fopen(path, "rb");
	if (f == NULL) {
		fprintf(stderr, "%s: %s: No such file or directory\n", tool, path);
		return NULL;
	}
	size_t capacity = 4096, used = 0;
	char* bytes = malloc(capacity + 1);
	while (bytes != NULL) {
		size_t n = fread(bytes + used, 1, capacity - used, f);
		used += n;
		if (n == 0)
			break;
		if (used == capacity) {
			capacity *= 2;
			char* bigger = realloc(bytes, capacity + 1);
			if (bigger == NULL) {
				free(bytes);
				bytes = NULL;
			} else {
				bytes = bigger;
			}
		}
	}
	if (!stdinput)
		fclose(f);
	if (bytes == NULL) {
		fprintf(stderr, "%s: out of memory\n", tool);
		return NULL;
	}
	bytes[used] = '\0';
	*length = used;
	return bytes;
}

static bool error_range(ComponentInstance ci, long* start, long* end)
{
	AEDesc range, record;
	AEInitializeDesc(&range);
	AEInitializeDesc(&record);
	if (OSAScriptError(ci, kOSAErrorRange, typeOSAErrorRange, &range) != noErr)
		return false;
	bool ok = AECoerceDesc(&range, typeAERecord, &record) == noErr;
	if (ok) {
		SInt32 s = 0, e = 0;
		DescType type;
		Size size;
		ok = AEGetParamPtr(&record, keyOSASourceStart, typeSInt32, &type, &s, sizeof(s), &size) == noErr
			&& AEGetParamPtr(&record, keyOSASourceEnd, typeSInt32, &type, &e, sizeof(e), &size) == noErr;
		*start = s;
		*end = e;
	}
	AEDisposeDesc(&record);
	AEDisposeDesc(&range);
	// A component gives the range 0 to 0 for an error that has no place in the source (an "exit" outside a loop); osascript then
	// prints no range (black-box observation of osascript and OSAScriptError on macOS 26.7.3)
	return ok && !(*start == 0 && *end == 0);
}

void osatool_report_error(ComponentInstance ci, FILE* out, const char* label, const char* kind)
{
	SInt32 number = 0;
	AEDesc desc;
	AEInitializeDesc(&desc);
	if (OSAScriptError(ci, kOSAErrorNumber, typeSInt32, &desc) == noErr)
		AEGetDescData(&desc, &number, sizeof(number));
	AEDisposeDesc(&desc);

	char* message = NULL;
	if (OSAScriptError(ci, kOSAErrorMessage, typeUTF8Text, &desc) == noErr)
		message = osatool_text(&desc);
	AEDisposeDesc(&desc);

	if (label != NULL)
		fprintf(out, "%s:", label);
	long start, end;
	if (error_range(ci, &start, &end))
		fprintf(out, "%ld:%ld:", start, end);
	fprintf(out, " %s error: %s (%d)\n", kind, message ? message : "", (int) number);
	free(message);
}
