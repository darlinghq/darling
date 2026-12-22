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

// What osascript and osacompile share: choosing a scripting component, reading script text, and reporting script errors.

#ifndef OSATOOL_H
#define OSATOOL_H

#include <CoreServices/CoreServices.h>
#include <OpenScripting/OpenScripting.h>
#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>

// Opens the scripting component whose name (OSAScriptingComponentName) is language, ignoring case; AppleScript when language is NULL.
// Prints a message and returns NULL when there is none.
ComponentInstance osatool_open_component(const char* tool, const char* language);

// The bytes of a file, or of standard input for NULL or "-"; NULL (with a message) when it cannot be read
char* osatool_read_file(const char* tool, const char* path, size_t* length);

// The UTF-8 text of a descriptor, malloc'ed; NULL when it is not text
char* osatool_text(const AEDesc* desc);

// Prints the error of the last script compiled or run as "[label:]start:end: kind error: message (number)", the form osascript uses,
// to the given stream; the range is left out when the component gives none, or 0 to 0
void osatool_report_error(ComponentInstance component, FILE* out, const char* label, const char* kind);

#endif
