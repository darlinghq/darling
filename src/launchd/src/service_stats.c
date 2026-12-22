/* Copyright (C) 2026 Lubos Dolezel */

#include "service_stats.h"

#include <bsm/libbsm.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/codesign.h>
#include <sys/queue.h>
#include <sys/reason.h>
#include <sys/wait.h>

struct service_exit {
	char *label;
	pid_t pid;
	int status;
	uint64_t spawn_ms;
	uint64_t exit_ms;
	uint32_t last_ttr;
};

struct service_monitor {
	LIST_ENTRY(service_monitor) entry;
	char *name;
	uid_t owner;
	uint32_t capacity;
	uint32_t first;
	uint32_t count;
	uint32_t dropped;
	struct service_exit events[];
};

static LIST_HEAD(, service_monitor) monitors = LIST_HEAD_INITIALIZER(monitors);

/* launchd dispatches and sends one reply at a time on its IPC thread. */
static struct {
	xpc_object_t reply;
	struct service_monitor *monitor;
	uint32_t count;
} pending_copy;

static bool
has_service_stats_entitlement(const audit_token_t *audit)
{
	audit_token_t token = *audit;
	pid_t pid = audit_token_to_pid(token);
	unsigned char before[CS_CDHASH_LEN];
	unsigned char after[CS_CDHASH_LEN];
	uint32_t flags = 0;
	if (csops_audittoken(pid, CS_OPS_CDHASH, before, sizeof(before), &token) ||
	    csops_audittoken(pid, CS_OPS_STATUS, &flags, sizeof(flags), &token) ||
	    (flags & (CS_VALID | CS_PLATFORM_BINARY)) != (CS_VALID | CS_PLATFORM_BINARY)) {
		return false;
	}
	xpc_object_t value = xpc_copy_entitlement_for_token(XPC_LAUNCH_SERVICE_STATS_ENTITLEMENT, &token);
	bool authorized = value && xpc_get_type(value) == XPC_TYPE_BOOL && xpc_bool_get_value(value);
	if (value) {
		xpc_release(value);
	}
	return authorized && !csops_audittoken(pid, CS_OPS_CDHASH, after, sizeof(after), &token) &&
	    memcmp(before, after, sizeof(before)) == 0;
}

static uint32_t
monitor_offset(const struct service_monitor *monitor, uint32_t offset)
{
	return ((uint64_t)monitor->first + offset) % monitor->capacity;
}

static void
monitor_pop(struct service_monitor *monitor)
{
	free(monitor->events[monitor->first].label);
	monitor->first = monitor_offset(monitor, 1);
	monitor->count--;
}

static void
monitor_drop(struct service_monitor *monitor)
{
	if (monitor->dropped != UINT32_MAX) {
		monitor->dropped++;
	}
}

void
launch_service_stats_record_exit(const char *label, pid_t pid, int status,
		uint64_t spawn_ms, uint64_t exit_ms, uint32_t last_ttr)
{
	struct service_monitor *monitor;
	LIST_FOREACH(monitor, &monitors, entry) {
		char *label_copy = strdup(label);
		if (!label_copy) {
			monitor_drop(monitor);
			continue;
		}
		if (monitor->count == monitor->capacity) {
			monitor_pop(monitor);
			monitor_drop(monitor);
		}
		uint32_t next = monitor_offset(monitor, monitor->count++);
		monitor->events[next] = (struct service_exit){
			.label = label_copy,
			.pid = pid,
			.status = status,
			.spawn_ms = spawn_ms,
			.exit_ms = exit_ms,
			.last_ttr = last_ttr,
		};
	}
}

static int
enable_monitor(const char *name, uid_t owner, uint32_t capacity)
{
	size_t bytes;
	if (__builtin_mul_overflow(capacity, sizeof(struct service_exit), &bytes) ||
	    __builtin_add_overflow(bytes, sizeof(struct service_monitor), &bytes)) {
		return EOVERFLOW;
	}
	struct service_monitor *monitor = calloc(1, bytes);
	if (!monitor) {
		return ENOMEM;
	}
	monitor->name = strdup(name);
	if (!monitor->name) {
		free(monitor);
		return ENOMEM;
	}
	monitor->owner = owner;
	monitor->capacity = capacity;
	LIST_INSERT_HEAD(&monitors, monitor, entry);
	return 0;
}

static void
disable_monitor(struct service_monitor *monitor)
{
	LIST_REMOVE(monitor, entry);
	while (monitor->count) {
		monitor_pop(monitor);
	}
	free(monitor->name);
	free(monitor);
}

static int
encode_snapshot(struct service_monitor *monitor, uint32_t capacity, xpc_object_t reply)
{
	xpc_object_t labels = xpc_array_create(NULL, 0);
	xpc_object_t records = xpc_array_create(NULL, 0);
	xpc_object_t label_lookup = xpc_dictionary_create(NULL, NULL, 0);
	int error = ENOMEM;
	if (!labels || !records || !label_lookup) {
		goto end;
	}
	uint32_t count = monitor->count < capacity ? monitor->count : capacity;
	for (uint32_t index = 0; index < count; ++index) {
		const struct service_exit *event = &monitor->events[monitor_offset(monitor, index)];
		xpc_object_t record = xpc_dictionary_create(NULL, NULL, 0);
		if (!record) {
			goto end;
		}
		xpc_object_t known_label = xpc_dictionary_get_value(label_lookup, event->label);
		size_t label_index;
		if (known_label) {
			label_index = xpc_uint64_get_value(known_label);
		} else {
			label_index = xpc_array_get_count(labels);
			xpc_array_set_string(labels, XPC_ARRAY_APPEND, event->label);
			xpc_dictionary_set_uint64(label_lookup, event->label, label_index);
		}
		xpc_dictionary_set_uint64(record, XPC_LAUNCH_SERVICE_STATS_LABEL_INDEX, label_index);
		xpc_dictionary_set_uint64(record, XPC_PROCESS_ROUTINE_KEY_PID, event->pid);
		xpc_dictionary_set_uint64(record, XPC_LAUNCH_SERVICE_STATS_SPAWN_TIME, event->spawn_ms);
		xpc_dictionary_set_uint64(record, XPC_LAUNCH_SERVICE_STATS_EXIT_TIME, event->exit_ms);
		xpc_dictionary_set_uint64(record, XPC_LAUNCH_SERVICE_STATS_TIME_TO_RELAUNCH, event->last_ttr);
		if (WIFSIGNALED(event->status)) {
			xpc_dictionary_set_uint64(record, XPC_LAUNCH_SERVICE_STATS_EXIT_NAMESPACE, OS_REASON_SIGNAL);
			xpc_dictionary_set_uint64(record, XPC_LAUNCH_SERVICE_STATS_EXIT_CODE, WTERMSIG(event->status));
		}
		xpc_array_append_value(records, record);
		xpc_release(record);
	}
	xpc_dictionary_set_value(reply, XPC_LAUNCH_SERVICE_STATS_LABELS, labels);
	xpc_dictionary_set_value(reply, XPC_LAUNCH_SERVICE_STATS_RECORDS, records);
	xpc_dictionary_set_uint64(reply, XPC_LAUNCH_SERVICE_STATS_DROPPED, monitor->dropped);
	pending_copy.reply = reply;
	pending_copy.monitor = monitor;
	pending_copy.count = count;
	error = 0;
end:
	if (labels) xpc_release(labels);
	if (records) xpc_release(records);
	if (label_lookup) xpc_release(label_lookup);
	return error;
}

void
launch_service_stats_finish_reply(xpc_object_t reply, bool delivered)
{
	if (!reply || pending_copy.reply != reply) {
		return;
	}
	if (delivered) {
		for (uint32_t index = 0; index < pending_copy.count; ++index) {
			monitor_pop(pending_copy.monitor);
		}
		pending_copy.monitor->dropped = 0;
	}
	pending_copy.reply = NULL;
	pending_copy.monitor = NULL;
	pending_copy.count = 0;
}

int
launch_service_stats_demux(uint64_t op, const audit_token_t *audit, xpc_object_t request, xpc_object_t *reply)
{
	if (!has_service_stats_entitlement(audit)) {
		return XPC_LAUNCH_SERVICE_STATS_DENIED;
	}
	const char *name = xpc_dictionary_get_string(request, XPC_LAUNCH_SERVICE_STATS_MONITOR);
	uint64_t capacity = xpc_dictionary_get_uint64(request, XPC_LAUNCH_SERVICE_STATS_CAPACITY);
	if (!name || !*name || (op != XPC_LAUNCH_SERVICE_STATS_DISABLE && (!capacity || capacity > UINT32_MAX))) {
		return EINVAL;
	}
	uid_t owner = audit_token_to_euid(*audit);
	struct service_monitor *monitor;
	LIST_FOREACH(monitor, &monitors, entry) {
		if (monitor->owner == owner && strcmp(monitor->name, name) == 0) {
			break;
		}
	}
	xpc_object_t response = xpc_dictionary_create_reply(request);
	if (!response) {
		return ENOMEM;
	}
	int error = 0;
	switch (op) {
	case XPC_LAUNCH_SERVICE_STATS_ENABLE:
		error = monitor ? EALREADY : enable_monitor(name, owner, (uint32_t)capacity);
		break;
	case XPC_LAUNCH_SERVICE_STATS_DISABLE:
		if (monitor) {
			disable_monitor(monitor);
		} else {
			error = ENOENT;
		}
		break;
	case XPC_LAUNCH_SERVICE_STATS_COPY:
		if (!monitor) {
			error = ENOENT;
		} else if (xpc_dictionary_get_uint64(request, XPC_LAUNCH_SERVICE_STATS_VERSION) != 6) {
			error = ENOTSUP;
		} else {
			error = encode_snapshot(monitor, (uint32_t)capacity, response);
		}
		break;
	default:
		error = EINVAL;
		break;
	}
	xpc_dictionary_set_uint64(response, XPC_PROCESS_ROUTINE_KEY_ERROR, error);
	*reply = response;
	return 0;
}
