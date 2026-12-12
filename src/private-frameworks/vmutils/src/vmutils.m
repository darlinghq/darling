/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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


#include <vmutils/vmutils.h>
#include <stdlib.h>
#include <stdio.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

void* SampleAllThreads(void)
{
    if (verbose) puts("STUB: SampleAllThreads called");
    return NULL;
}

void* StackSymbols(void)
{
    if (verbose) puts("STUB: StackSymbols called");
    return NULL;
}

void* StashAwayStack(void)
{
    if (verbose) puts("STUB: StashAwayStack called");
    return NULL;
}

void* StashedAwayStackSymbols(void)
{
    if (verbose) puts("STUB: StashedAwayStackSymbols called");
    return NULL;
}

void* allPids(void)
{
    if (verbose) puts("STUB: allPids called");
    return NULL;
}

void* baseRegionForAddress(void)
{
    if (verbose) puts("STUB: baseRegionForAddress called");
    return NULL;
}

void* demangleSymbolCFString(void)
{
    if (verbose) puts("STUB: demangleSymbolCFString called");
    return NULL;
}

void* demangleSymbolCString(void)
{
    if (verbose) puts("STUB: demangleSymbolCString called");
    return NULL;
}

void* fillBacktraceMagicNumbers(void)
{
    if (verbose) puts("STUB: fillBacktraceMagicNumbers called");
    return NULL;
}

void* memoryExists(void)
{
    if (verbose) puts("STUB: memoryExists called");
    return NULL;
}

void* nameWithoutLeadingDash(void)
{
    if (verbose) puts("STUB: nameWithoutLeadingDash called");
    return NULL;
}

void* pidFromHint(void)
{
    if (verbose) puts("STUB: pidFromHint called");
    return NULL;
}

void* prepare_to_read_stacks(void)
{
    if (verbose) puts("STUB: prepare_to_read_stacks called");
    return NULL;
}

void* printerr(void)
{
    if (verbose) puts("STUB: printerr called");
    return NULL;
}

void* psName(void)
{
    if (verbose) puts("STUB: psName called");
    return NULL;
}

void* startAddressOfHeader(void)
{
    if (verbose) puts("STUB: startAddressOfHeader called");
    return NULL;
}

void* task_find_all_regions(void)
{
    if (verbose) puts("STUB: task_find_all_regions called");
    return NULL;
}

void* task_find_leaks(void)
{
    if (verbose) puts("STUB: task_find_leaks called");
    return NULL;
}

void* task_find_stack_ptrs(void)
{
    if (verbose) puts("STUB: task_find_stack_ptrs called");
    return NULL;
}

void* task_get_malloc_ptrs(void)
{
    if (verbose) puts("STUB: task_get_malloc_ptrs called");
    return NULL;
}

void* task_get_malloc_ptrs_by_zone(void)
{
    if (verbose) puts("STUB: task_get_malloc_ptrs_by_zone called");
    return NULL;
}

void* task_get_malloc_ranges_by_zone(void)
{
    if (verbose) puts("STUB: task_get_malloc_ranges_by_zone called");
    return NULL;
}

void* task_get_malloc_size(void)
{
    if (verbose) puts("STUB: task_get_malloc_size called");
    return NULL;
}

void* task_malloc_get_all_zones(void)
{
    if (verbose) puts("STUB: task_malloc_get_all_zones called");
    return NULL;
}

void* task_peek(void)
{
    if (verbose) puts("STUB: task_peek called");
    return NULL;
}

void* task_peek_string(void)
{
    if (verbose) puts("STUB: task_peek_string called");
    return NULL;
}

void* task_poke(void)
{
    if (verbose) puts("STUB: task_poke called");
    return NULL;
}

void* task_read_ptr_at(void)
{
    if (verbose) puts("STUB: task_read_ptr_at called");
    return NULL;
}

void* task_read_unsigned_at(void)
{
    if (verbose) puts("STUB: task_read_unsigned_at called");
    return NULL;
}

void* task_start_peeking(void)
{
    if (verbose) puts("STUB: task_start_peeking called");
    return NULL;
}

void* task_stop_peeking(void)
{
    if (verbose) puts("STUB: task_stop_peeking called");
    return NULL;
}

void* task_try_peek(void)
{
    if (verbose) puts("STUB: task_try_peek called");
    return NULL;
}

void* thread_get_pc_sp_and_fp(void)
{
    if (verbose) puts("STUB: thread_get_pc_sp_and_fp called");
    return NULL;
}

void* thread_read_stack(void)
{
    if (verbose) puts("STUB: thread_read_stack called");
    return NULL;
}
