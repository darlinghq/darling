// SPDX-License-Identifier: GPL-3.0-only

#include "private.h"
#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <net/if.h>
#include <net/route.h>
#include <stdarg.h>
#include <sys/socket.h>
#include <sys/sysctl.h>

// The runtime does not know that OS_object keeps its reference counts behind the isa, so these are not instance
// variables: they would overlap the counts.
#define HEADER _OS_OBJECT_HEADER(void *isa, referenceCount, externalReferenceCount)

typedef struct {
	HEADER;
	uint32_t type;
	void (^handler)(OS_sysmon_table *);
	NSMutableIndexSet *attributes;
	uint64_t interval;
	NSDictionary *samples; // of the previous answer: process ID to NSData with a Sample
	BOOL executed, cancelled;
	dispatch_queue_t queue;
	dispatch_source_t timer;
} Request;

typedef struct {
	HEADER;
	NSArray *rows;
} Table;

typedef struct {
	HEADER;
	NSDictionary *values;
} Row;

static Request *contents(OS_sysmon_request *request)
{
	return (Request *)request;
}

static NSArray **rowsOf(OS_sysmon_table *table)
{
	return &((Table *)table)->rows;
}

static NSDictionary **valuesOf(OS_sysmon_row *row)
{
	return &((Row *)row)->values;
}

// MARK: Rows and tables

static uint64_t nanoseconds(uint64_t time)
{
	static mach_timebase_info_data_t base;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ mach_timebase_info(&base); });
	return time / base.denom * base.numer + time % base.denom * base.numer / base.denom;
}

// NULL if the meaning of the attribute is not known.
static xpc_object_t createValue(const struct proc_taskallinfo *info, const struct rusage_info_v2 *usage, NSUInteger attribute)
{
	switch (attribute) {
		case SYSMON_PROCESS_PID: return xpc_uint64_create(info->pbsd.pbi_pid);
		case SYSMON_PROCESS_PARENT: return xpc_uint64_create(info->pbsd.pbi_ppid);
		case SYSMON_PROCESS_GROUP: return xpc_uint64_create(info->pbsd.pbi_pgid);
		case SYSMON_PROCESS_VIRTUAL_MEMORY: return xpc_uint64_create(info->ptinfo.pti_virtual_size);
		case SYSMON_PROCESS_REAL_MEMORY: return usage ? xpc_uint64_create(usage->ri_resident_size) : NULL;
		case SYSMON_PROCESS_MEMORY: return usage ? xpc_uint64_create(usage->ri_phys_footprint) : NULL;
		case SYSMON_PROCESS_UID: return xpc_uint64_create(info->pbsd.pbi_uid);
		case SYSMON_PROCESS_NAME:
			return xpc_string_create(info->pbsd.pbi_name[0] ? info->pbsd.pbi_name : info->pbsd.pbi_comm);
		// GUESS: which of the two is which. Activity Monitor adds them up.
		case SYSMON_PROCESS_USER_TIME: return xpc_uint64_create(nanoseconds(info->ptinfo.pti_total_user));
		case SYSMON_PROCESS_SYSTEM_TIME: return xpc_uint64_create(nanoseconds(info->ptinfo.pti_total_system));
		case SYSMON_PROCESS_THREADS: return xpc_uint64_create(info->ptinfo.pti_threadnum);
		default: return NULL;
	}
}

static OS_sysmon_row *createRow(NSIndexSet *attributes, xpc_object_t (^create)(NSUInteger attribute))
{
	NSMutableDictionary *values = [[NSMutableDictionary alloc] init];
	[attributes enumerateIndexesUsingBlock:^(NSUInteger attribute, BOOL *stop) {
		xpc_object_t value = create(attribute);
		if (!value) return;
		[values setObject:(id)value forKey:[NSNumber numberWithUnsignedInteger:attribute]];
		xpc_release(value);
	}];
	OS_sysmon_row *row = (OS_sysmon_row *)_os_object_alloc([OS_sysmon_row class], sizeof(Row));
	*valuesOf(row) = values;
	return row;
}

// Calls the block for each process that can be read.
static void eachProcess(void (^block)(const struct proc_taskallinfo *info))
{
	int capacity = proc_listallpids(NULL, 0);
	if (capacity <= 0) return;
	NSMutableData *pids = [NSMutableData dataWithLength:capacity * sizeof(pid_t)];
	int count = proc_listallpids([pids mutableBytes], (int)[pids length]);
	for (int i = 0; i < count; i++) {
		struct proc_taskallinfo info;
		// A process may have ended by now.
		if (proc_pidinfo(((const pid_t *)[pids bytes])[i], PROC_PIDTASKALLINFO, 0, &info, sizeof(info)) == sizeof(info)) block(&info);
	}
}

// The CPU time of a process at some time, both in nanoseconds, and when the process started.
typedef struct {
	uint64_t used, taken, startSeconds, startMicroseconds;
} Sample;

static NSArray *copyProcesses(Request *r)
{
	NSMutableArray *rows = [[NSMutableArray alloc] init];
	NSMutableDictionary *samples = [[NSMutableDictionary alloc] init];
	eachProcess(^(const struct proc_taskallinfo *info) {
		struct rusage_info_v2 usage;
		BOOL hasUsage = proc_pid_rusage(info->pbsd.pbi_pid, RUSAGE_INFO_V2, (rusage_info_t *)&usage) == 0;
		const struct rusage_info_v2 *usagePointer = hasUsage ? &usage : NULL;
		NSNumber *pid = [NSNumber numberWithUnsignedInt:info->pbsd.pbi_pid];
		Sample now = {
			nanoseconds(info->ptinfo.pti_total_user + info->ptinfo.pti_total_system), nanoseconds(mach_absolute_time()),
			info->pbsd.pbi_start_tvsec, info->pbsd.pbi_start_tvusec,
		};
		[samples setObject:[NSData dataWithBytes:&now length:sizeof(now)] forKey:pid];
		// Not in the first answer, and not if the ID belonged to another process then.
		Sample before = {0};
		NSData *data = [r->samples objectForKey:pid];
		[data getBytes:&before length:sizeof(before)];
		BOOL hasPercent = data && before.startSeconds == now.startSeconds && before.startMicroseconds == now.startMicroseconds
			&& now.taken > before.taken && now.used >= before.used;
		double percent = hasPercent ? 100.0 * (now.used - before.used) / (now.taken - before.taken) : 0;
		OS_sysmon_row *row = createRow(r->attributes, ^xpc_object_t(NSUInteger attribute) {
			if (attribute == SYSMON_PROCESS_CPU_PERCENT) return hasPercent ? xpc_double_create(percent) : NULL;
			return createValue(info, usagePointer, attribute);
		});
		[rows addObject:row];
		[row release];
	});
	[r->samples release];
	r->samples = samples;
	return rows;
}

// Sums of all network interfaces. GUESS: without the loopback interface.
static BOOL getTraffic(struct if_data64 *sum)
{
	int name[] = {CTL_NET, PF_ROUTE, 0, 0, NET_RT_IFLIST2, 0};
	size_t length = 0;
	memset(sum, 0, sizeof(*sum));
	if (sysctl(name, 6, NULL, &length, NULL, 0)) return NO;
	length += 4096; // An interface may appear between the calls.
	NSMutableData *data = [NSMutableData dataWithLength:length];
	if (sysctl(name, 6, [data mutableBytes], &length, NULL, 0)) return NO;
	const char *bytes = [data bytes];
	for (size_t offset = 0; offset + sizeof(struct if_msghdr) <= length;) {
		struct if_msghdr header;
		memcpy(&header, bytes + offset, sizeof(header));
		if (!header.ifm_msglen) return NO;
		struct if_msghdr2 interface;
		if (header.ifm_type == RTM_IFINFO2 && offset + sizeof(interface) <= length) {
			memcpy(&interface, bytes + offset, sizeof(interface));
			if (!(interface.ifm_flags & IFF_LOOPBACK)) {
				sum->ifi_ipackets += interface.ifm_data.ifi_ipackets;
				sum->ifi_ibytes += interface.ifm_data.ifi_ibytes;
				sum->ifi_opackets += interface.ifm_data.ifi_opackets;
				sum->ifi_obytes += interface.ifm_data.ifi_obytes;
			}
		}
		offset += header.ifm_msglen;
	}
	return YES;
}

// One row. The disk's numbers are missing, because Darling does not count them for the whole system.
static NSArray *copySystem(NSIndexSet *attributes)
{
	struct vm_statistics64 memory;
	mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
	mach_port_t host = mach_host_self();
	BOOL hasMemory = host_statistics64(host, HOST_VM_INFO64, (host_info64_t)&memory, &count) == KERN_SUCCESS;
	mach_port_deallocate(mach_task_self(), host);
	uint64_t size = 0;
	size_t length = sizeof(size);
	hasMemory = !sysctlbyname("hw.memsize", &size, &length, NULL, 0) && hasMemory;
	uint64_t physical = size / vm_page_size;
	struct if_data64 traffic;
	BOOL hasTraffic = getTraffic(&traffic);
	__block uint64_t threads = 0;
	if ([attributes containsIndex:SYSMON_SYSTEM_THREADS]) eachProcess(^(const struct proc_taskallinfo *info) { threads += info->ptinfo.pti_threadnum; });

	const struct vm_statistics64 *m = &memory;
	const struct if_data64 *t = &traffic;
	OS_sysmon_row *row = createRow(attributes, ^xpc_object_t(NSUInteger attribute) {
		switch (attribute) {
			case SYSMON_SYSTEM_THREADS: return xpc_uint64_create(threads);
			case SYSMON_SYSTEM_PACKETS_IN: return hasTraffic ? xpc_uint64_create(t->ifi_ipackets) : NULL;
			case SYSMON_SYSTEM_BYTES_IN: return hasTraffic ? xpc_uint64_create(t->ifi_ibytes) : NULL;
			case SYSMON_SYSTEM_PACKETS_OUT: return hasTraffic ? xpc_uint64_create(t->ifi_opackets) : NULL;
			case SYSMON_SYSTEM_BYTES_OUT: return hasTraffic ? xpc_uint64_create(t->ifi_obytes) : NULL;
		}
		if (!hasMemory) return NULL;
		switch (attribute) {
			case SYSMON_SYSTEM_PHYSICAL: return xpc_uint64_create(physical);
			// GUESS: everything that is not free.
			case SYSMON_SYSTEM_USED: return physical > m->free_count ? xpc_uint64_create(physical - m->free_count) : NULL;
			case SYSMON_SYSTEM_WIRED: return xpc_uint64_create(m->wire_count);
			case SYSMON_SYSTEM_PURGEABLE: return xpc_uint64_create(m->purgeable_count);
			case SYSMON_SYSTEM_COMPRESSED: return xpc_uint64_create(m->compressor_page_count);
			case SYSMON_SYSTEM_EXTERNAL: return xpc_uint64_create(m->external_page_count);
			// Darling counts all pages in use as active and does not tell files from the memory of applications.
			case SYSMON_SYSTEM_INTERNAL: return xpc_uint64_create(m->internal_page_count ? m->internal_page_count : m->active_count);
			default: return NULL;
		}
	});
	NSArray *rows = [[NSArray alloc] initWithObjects:row, nil];
	[row release];
	return rows;
}

void _sysmon_row_dispose(OS_sysmon_row *row)
{
	[*valuesOf(row) release];
}

void _sysmon_table_dispose(OS_sysmon_table *table)
{
	[*rowsOf(table) release];
}

size_t sysmon_table_get_count(OS_sysmon_table *table)
{
	return table ? [*rowsOf(table) count] : 0;
}

// What the result of the block means is not known, here and for rows.
void sysmon_table_apply(OS_sysmon_table *table, bool (^block)(OS_sysmon_row *))
{
	if (!table) return;
	for (OS_sysmon_row *row in *rowsOf(table)) block(row);
}

xpc_object_t sysmon_row_get_value(OS_sysmon_row *row, uint32_t attribute)
{
	return row ? (xpc_object_t)[*valuesOf(row) objectForKey:[NSNumber numberWithUnsignedInteger:attribute]] : NULL;
}

void sysmon_row_apply(OS_sysmon_row *row, bool (^block)(uint32_t, xpc_object_t))
{
	if (!row) return;
	[*valuesOf(row) enumerateKeysAndObjectsUsingBlock:^(NSNumber *attribute, id value, BOOL *stop) {
		block([attribute unsignedIntValue], (xpc_object_t)value);
	}];
}

// MARK: Requests

OS_sysmon_request *sysmon_request_create(uint32_t type, void (^handler)(OS_sysmon_table *))
{
	if (type < 1 || type > 3 || !handler) {
		// macOS aborts for such a type, at the latest when an attribute is added.
		NSLog(@"sysmon_request_create: %u is not a type of request, or there is no handler", type);
		return nil;
	}
	OS_sysmon_request *request = (OS_sysmon_request *)_os_object_alloc([OS_sysmon_request class], sizeof(Request));
	Request *r = contents(request);
	r->type = type;
	r->handler = [handler copy];
	r->attributes = [[NSMutableIndexSet alloc] init];
	r->queue = dispatch_queue_create("org.darlinghq.sysmon", NULL);
	return request;
}

void _sysmon_request_dispose(OS_sysmon_request *request)
{
	Request *r = contents(request);
	[r->handler release];
	[r->attributes release];
	[r->samples release];
	if (r->timer) dispatch_release(r->timer);
	dispatch_release(r->queue);
}

void sysmon_request_add_attribute(OS_sysmon_request *request, uint32_t attribute)
{
	if (!request) return;
	// Not dispatch_sync: a handler may call this.
	dispatch_async(contents(request)->queue, ^{ [contents(request)->attributes addIndex:attribute]; });
}

void sysmon_request_add_attributes(OS_sysmon_request *request, ...)
{
	va_list list;
	va_start(list, request);
	for (uint32_t attribute; (attribute = va_arg(list, uint32_t));) sysmon_request_add_attribute(request, attribute);
	va_end(list);
}

static void answer(OS_sysmon_request *request)
{
	@autoreleasepool {
		Request *r = contents(request);
		OS_sysmon_table *table = (OS_sysmon_table *)_os_object_alloc([OS_sysmon_table class], sizeof(Table));
		switch (r->type) {
			case SYSMON_REQUEST_PROCESSES: *rowsOf(table) = copyProcesses(r); break;
			case SYSMON_REQUEST_SYSTEM: *rowsOf(table) = copySystem(r->attributes); break;
			default: *rowsOf(table) = [[NSArray alloc] init];
		}
		r->handler(table);
		[table release];
	}
}

static void setTimer(Request *r)
{
	uint64_t interval = MIN(r->interval, UINT32_MAX) * NSEC_PER_MSEC;
	dispatch_source_set_timer(r->timer, interval ? dispatch_time(DISPATCH_TIME_NOW, interval) : DISPATCH_TIME_FOREVER, interval, interval / 10);
}

static void start(OS_sysmon_request *request)
{
	Request *r = contents(request);
	if (r->timer || r->cancelled || !r->executed || !r->interval) return;
	r->timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, r->queue);
	// The handler keeps the request until the timer is cancelled.
	dispatch_source_set_event_handler(r->timer, ^{ answer(request); });
	setTimer(r);
	dispatch_resume(r->timer);
}

// GUESS: that answers repeat. A hosted Mac, which gives no rows at all, answers only once for every interval.
// Activity Monitor sets another interval right after it executes a request.
void sysmon_request_set_interval(OS_sysmon_request *request, uint64_t interval)
{
	if (!request) return;
	Request *r = contents(request);
	dispatch_async(r->queue, ^{
		r->interval = interval;
		if (r->timer) setTimer(r);
		else start(request);
	});
}

// Like macOS this answers once for a request without an interval, also if it was cancelled before or is executed again.
// macOS aborts for a request without attributes, here the rows have no values.
void sysmon_request_execute(OS_sysmon_request *request)
{
	if (!request) return;
	Request *r = contents(request);
	dispatch_async(r->queue, ^{
		if (r->executed) return;
		r->executed = YES;
		if (r->type > SYSMON_REQUEST_SYSTEM) NSLog(@"STUB: libsysmon has no rows for requests of type %u", r->type);
		answer(request);
		start(request);
	});
}

void sysmon_request_cancel(OS_sysmon_request *request)
{
	if (!request) return;
	Request *r = contents(request);
	dispatch_async(r->queue, ^{
		if (r->cancelled) return;
		r->cancelled = YES;
		if (r->timer) dispatch_source_cancel(r->timer);
		(void)request;
	});
}

id sysmon_retain(id object)
{
	return [object retain];
}

void sysmon_release(id object)
{
	[object release];
}
