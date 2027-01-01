// SPDX-License-Identifier: GPL-3.0-only

#import <sysmon/sysmon.h>
#include <os/object_private.h>

void _sysmon_request_dispose(OS_sysmon_request *request);
void _sysmon_row_dispose(OS_sysmon_row *row);
void _sysmon_table_dispose(OS_sysmon_table *table);
