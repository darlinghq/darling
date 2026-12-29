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

// String building shared by the MSL generators (MPSGraphMSL*.c).

#ifndef MPSGraphMSLInternal_h
#define MPSGraphMSLInternal_h

#include <stddef.h>
#include <stdint.h>

typedef struct MPSGraphMSLText {
    char *text;
    size_t length;
    size_t capacity;
    int failed;
} MPSGraphMSLText;

__attribute__((visibility("hidden"))) void MPSGraphMSLInit(MPSGraphMSLText *t);
__attribute__((visibility("hidden"), format(printf, 2, 3))) void MPSGraphMSLAppend(MPSGraphMSLText *t, const char *format, ...);
// Hands over the text (free() it), or NULL when building it failed.
__attribute__((visibility("hidden"))) char *MPSGraphMSLFinish(MPSGraphMSLText *t);
// The include and namespace every source starts with.
__attribute__((visibility("hidden"))) void MPSGraphMSLPrologue(MPSGraphMSLText *t);
// Appends value converted to the storage type of dstType.
__attribute__((visibility("hidden"))) void MPSGraphMSLAppendStore(MPSGraphMSLText *t, uint32_t dstType, const char *value);

#endif /* MPSGraphMSLInternal_h */
