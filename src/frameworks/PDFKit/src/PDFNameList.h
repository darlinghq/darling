// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// The named destinations of a document: collected, sorted once and searched, so that malformed input is
// bounded. The bytes of a name are not copied: the document outlives the list. Plain C.
// Test: tests/src/pdfkit_outline.m

#include <stdlib.h>
#include <string.h>

// GUESS: far longer than a name in a real file.
#define DARLING_PDF_MAXIMUM_NAME_LENGTH 1024

// Whether a name of the file may be looked up; malformed input is bounded.
static inline int DarlingPDFIsShortName(const char *name)
{
    return strnlen(name, DARLING_PDF_MAXIMUM_NAME_LENGTH + 1) <= DARLING_PDF_MAXIMUM_NAME_LENGTH;
}

typedef struct {
    const unsigned char *bytes;
    size_t length;
    const void *value;
} DarlingPDFName;

// Empty when zeroed.
typedef struct {
    DarlingPDFName *names;
    size_t count, capacity;
} DarlingPDFNameList;

static inline int DarlingPDFCompareNames(const void *a, const void *b)
{
    const DarlingPDFName *x = a, *y = b;
    int order = memcmp(x->bytes, y->bytes, x->length < y->length ? x->length : y->length);
    return order ? order : (x->length > y->length) - (x->length < y->length);
}

// A name longer than the limit is left out.
static inline void DarlingPDFAddName(DarlingPDFNameList *list, const void *bytes, size_t length, const void *value)
{
    if (length > DARLING_PDF_MAXIMUM_NAME_LENGTH)
        return;
    if (list->count == list->capacity) {
        size_t capacity = list->capacity ? 2 * list->capacity : 16;
        DarlingPDFName *names = realloc(list->names, capacity * sizeof *names);
        if (!names)
            return;
        list->names = names;
        list->capacity = capacity;
    }
    list->names[list->count++] = (DarlingPDFName){bytes, length, value};
}

// To be called once, after the last name was added. Of a repeated name the first one is kept: the sort is
// stable.
static inline void DarlingPDFSortNames(DarlingPDFNameList *list)
{
    if (!list->count)
        return;
    if (mergesort(list->names, list->count, sizeof *list->names, DarlingPDFCompareNames) != 0) {
        list->count = 0;
        return;
    }
    size_t kept = 1;
    for (size_t i = 1; i < list->count; i++) {
        if (DarlingPDFCompareNames(&list->names[kept - 1], &list->names[i]) != 0)
            list->names[kept++] = list->names[i];
    }
    list->count = kept;
}

// The value of a name, NULL without.
static inline const void *DarlingPDFFindName(const DarlingPDFNameList *list, const void *bytes, size_t length)
{
    if (length > DARLING_PDF_MAXIMUM_NAME_LENGTH || !list->count)
        return NULL;
    DarlingPDFName key = {bytes, length, NULL};
    const DarlingPDFName *found = bsearch(&key, list->names, list->count, sizeof key, DarlingPDFCompareNames);
    return found ? found->value : NULL;
}
