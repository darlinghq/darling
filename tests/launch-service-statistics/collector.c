/* Copyright (C) 2026 Lubos Dolezel */

#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

/* Test the collector with local data while leaving launchd authorization intact. */
#include "../../src/launchd/src/service_stats.c"

int main(void)
{
	assert(enable_monitor("org.darling.stats.fixture", getuid(), 2) == 0);
	struct service_monitor *monitor = LIST_FIRST(&monitors);
	assert(monitor);
	launch_service_stats_record_exit("fixture.discarded", 100, 0, 1000, 1100, UINT32_MAX);
	launch_service_stats_record_exit("fixture.kept", 101, SIGTERM, 2000, 2100, 15);
	launch_service_stats_record_exit("fixture.kept", 102, 0, 2200, 2300, 100);

	xpc_object_t first = xpc_dictionary_create(NULL, NULL, 0);
	assert(first && encode_snapshot(monitor, 2, first) == 0);
	xpc_object_t labels = xpc_dictionary_get_value(first, XPC_LAUNCH_SERVICE_STATS_LABELS);
	xpc_object_t records = xpc_dictionary_get_value(first, XPC_LAUNCH_SERVICE_STATS_RECORDS);
	assert(xpc_array_get_count(labels) == 1 && xpc_array_get_count(records) == 2);
	assert(strcmp(xpc_array_get_string(labels, 0), "fixture.kept") == 0);
	xpc_object_t exited = xpc_array_get_value(records, 0);
	assert(xpc_dictionary_get_uint64(exited, XPC_PROCESS_ROUTINE_KEY_PID) == 101);
	assert(xpc_dictionary_get_uint64(exited, XPC_LAUNCH_SERVICE_STATS_EXIT_TIME) == 2100);
	assert(xpc_dictionary_get_uint64(exited, XPC_LAUNCH_SERVICE_STATS_EXIT_NAMESPACE) == OS_REASON_SIGNAL);
	assert(xpc_dictionary_get_uint64(exited, XPC_LAUNCH_SERVICE_STATS_EXIT_CODE) == SIGTERM);
	assert(xpc_dictionary_get_uint64(first, XPC_LAUNCH_SERVICE_STATS_DROPPED) == 1);
	launch_service_stats_finish_reply(first, false);
	xpc_release(first);
	assert(monitor->count == 2 && monitor->dropped == 1);

	xpc_object_t retry = xpc_dictionary_create(NULL, NULL, 0);
	assert(retry && encode_snapshot(monitor, 1, retry) == 0);
	assert(xpc_array_get_count(xpc_dictionary_get_value(retry, XPC_LAUNCH_SERVICE_STATS_RECORDS)) == 1);
	launch_service_stats_finish_reply(retry, true);
	xpc_release(retry);
	assert(monitor->count == 1 && monitor->dropped == 0);
	assert(monitor->events[monitor->first].pid == 102);
	disable_monitor(monitor);
	assert(LIST_EMPTY(&monitors));
	puts("PASS: launch service statistics collector retains records across a failed reply");
	return 0;
}
