/*
This file is part of Darling.

Copyright (C) 2017 Lubos Dolezel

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

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>

void* sysmon_copy_process_info(void);
void* sysmon_request_alloc(void);
void* sysmon_request_set_flags(void);
void* sysmon_row_alloc(void);
void* sysmon_table_alloc(void);
void* sysmon_table_copy_row(void);
void* sysmon_table_get_row(void);
void* sysmon_table_get_timestamp(void);

#import <sysmon/OS_sysmon_object.h>
#import <sysmon/OS_sysmon_request.h>
#import <sysmon/OS_sysmon_table.h>
#import <sysmon/OS_sysmon_row.h>

// The names of these are ours. The numbers were found with Activity Monitor, see PROVENANCE.md.
enum {
	SYSMON_REQUEST_PROCESSES = 1,
	SYSMON_REQUEST_SYSTEM = 2,

	SYSMON_PROCESS_PID = 4,
	SYSMON_PROCESS_PARENT = 5,
	SYSMON_PROCESS_UID = 6,
	SYSMON_PROCESS_NAME = 12,
	SYSMON_PROCESS_GROUP = 15,
	SYSMON_PROCESS_VIRTUAL_MEMORY = 21,
	SYSMON_PROCESS_REAL_MEMORY = 22,
	SYSMON_PROCESS_USER_TIME = 23,
	SYSMON_PROCESS_SYSTEM_TIME = 24,
	SYSMON_PROCESS_THREADS = 36,
	SYSMON_PROCESS_CPU_PERCENT = 51, // a floating-point number
	SYSMON_PROCESS_MEMORY = 66,

	// Memory is in pages.
	SYSMON_SYSTEM_WIRED = 4,
	SYSMON_SYSTEM_PURGEABLE = 14,
	SYSMON_SYSTEM_COMPRESSED = 20,
	SYSMON_SYSTEM_THREADS = 24,
	SYSMON_SYSTEM_PACKETS_IN = 29,
	SYSMON_SYSTEM_BYTES_IN = 30,
	SYSMON_SYSTEM_PACKETS_OUT = 31,
	SYSMON_SYSTEM_BYTES_OUT = 32,
	SYSMON_SYSTEM_EXTERNAL = 33,
	SYSMON_SYSTEM_INTERNAL = 34,
	SYSMON_SYSTEM_PHYSICAL = 36,
	SYSMON_SYSTEM_USED = 38, // with the external pages
};

OS_sysmon_request *sysmon_request_create(uint32_t type, void (^handler)(OS_sysmon_table *table));
void sysmon_request_add_attribute(OS_sysmon_request *request, uint32_t attribute);
// The list ends with 0.
void sysmon_request_add_attributes(OS_sysmon_request *request, ...);
// GUESS: milliseconds. Without an interval there is only one answer.
void sysmon_request_set_interval(OS_sysmon_request *request, uint64_t interval);
void sysmon_request_execute(OS_sysmon_request *request);
void sysmon_request_cancel(OS_sysmon_request *request);

size_t sysmon_table_get_count(OS_sysmon_table *table);
void sysmon_table_apply(OS_sysmon_table *table, bool (^block)(OS_sysmon_row *row));
xpc_object_t sysmon_row_get_value(OS_sysmon_row *row, uint32_t attribute);
void sysmon_row_apply(OS_sysmon_row *row, bool (^block)(uint32_t attribute, xpc_object_t value));

id sysmon_retain(id object);
void sysmon_release(id object);
