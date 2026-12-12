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


#ifndef _vmutils_H_
#define _vmutils_H_

#import <Foundation/Foundation.h>

#import <vmutils/LibrarySource.h>
#import <vmutils/SafeNSProcInfoProtocol.h>
#import <vmutils/StabsSource.h>
#import <vmutils/SymbolSource.h>
#import <vmutils/MemoryCache.h>
#import <vmutils/TaskMemoryCache.h>
#import <vmutils/MappedMemoryCache.h>
#import <vmutils/RangeArray.h>
#import <vmutils/NonOverlappingRangeArray.h>
#import <vmutils/NSNonOverlappingRangeValueTable.h>
#import <vmutils/NSMachOImage.h>
#import <vmutils/NSMachOTaskImage.h>
#import <vmutils/NSMachOFileImage.h>
#import <vmutils/_NSSourceInfo.h>
#import <vmutils/_NSDWARFAttribute.h>
#import <vmutils/_NSDWARFAbbrevDecl.h>
#import <vmutils/PrivateRangeValueContainer.h>
#import <vmutils/NSMachOSymbolTable.h>
#import <vmutils/NSBinaryHeader.h>
#import <vmutils/NSMachOHeader.h>
#import <vmutils/NSMachODyldSecrets.h>
#import <vmutils/ImageSymbols.h>
#import <vmutils/NSProcInfo.h>
#import <vmutils/NSFunctionNameDemangler.h>
#import <vmutils/NSStackBacktrace.h>
#import <vmutils/NSProcList.h>
#import <vmutils/NSSampler.h>
#import <vmutils/CallNode.h>
#import <vmutils/NSArchiveParser.h>

void* SampleAllThreads(void);
void* StackSymbols(void);
void* StashAwayStack(void);
void* StashedAwayStackSymbols(void);
void* allPids(void);
void* baseRegionForAddress(void);
void* demangleSymbolCFString(void);
void* demangleSymbolCString(void);
void* fillBacktraceMagicNumbers(void);
void* memoryExists(void);
void* nameWithoutLeadingDash(void);
void* pidFromHint(void);
void* prepare_to_read_stacks(void);
void* printerr(void);
void* psName(void);
void* startAddressOfHeader(void);
void* task_find_all_regions(void);
void* task_find_leaks(void);
void* task_find_stack_ptrs(void);
void* task_get_malloc_ptrs(void);
void* task_get_malloc_ptrs_by_zone(void);
void* task_get_malloc_ranges_by_zone(void);
void* task_get_malloc_size(void);
void* task_malloc_get_all_zones(void);
void* task_peek(void);
void* task_peek_string(void);
void* task_poke(void);
void* task_read_ptr_at(void);
void* task_read_unsigned_at(void);
void* task_start_peeking(void);
void* task_stop_peeking(void);
void* task_try_peek(void);
void* thread_get_pc_sp_and_fp(void);
void* thread_read_stack(void);

#endif
