// SPDX-License-Identifier: GPL-3.0-or-later
#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int boolean_t;
typedef int kern_return_t;
typedef unsigned int mach_port_t;
typedef unsigned int mach_msg_size_t;
typedef int mach_msg_id_t;
typedef uintptr_t vm_offset_t;

typedef struct {
    unsigned int val[8];
} audit_token_t;

typedef struct {
    audit_token_t msgh_audit;
} mach_msg_audit_trailer_t;

typedef struct {
    mach_msg_size_t msgh_size;
    mach_port_t msgh_local_port;
    mach_msg_id_t msgh_id;
} mach_msg_header_t;

typedef boolean_t (*mig_callback)(mach_msg_header_t *request,
                                  mach_msg_header_t *reply);

#define MACH_PORT_NULL 0
#define MACH_PORT_INDEX(name) ((name) >> 8)
#define MACH_PORT_FROM_INDEX(idx) (((mach_port_t) (idx)) << 8 | 0x03u)
#define KERN_SUCCESS 0
#define KERN_RESOURCE_SHORTAGE 6
#define MACH_NOTIFY_NO_SENDERS 70
#define LOG_DEBUG 7
#define LOG_ERR 3
#define likely(x) __builtin_expect(!!(x), 1)
#define unlikely(x) __builtin_expect(!!(x), 0)
#define round_msg(x) (((x) + 3u) & ~3u)

static mig_callback *mig_cb_table = NULL;
static size_t mig_cb_table_sz = 0;
static mach_port_t ipc_port_set = 1;
static mach_port_t demand_port_set = 2;
static uint64_t time_of_mach_msg_return = 0;

static int gLogErrCount = 0;
static char gLastErrLog[256];
static int gFailCalloc = 0;
static int gCbACalls = 0;
static int gCbBCalls = 0;
static int gNotifyCalls = 0;
static int gPass = 0;
static int gFail = 0;

// Poison malloc output so regressing calloc back to malloc triggers a crash
// or bad callback dispatch on unregistered in-range table slots.
__attribute__((unused)) static void *mock_malloc(size_t size) {
    void *p = malloc(size);
    if (p != NULL)
        memset(p, 0xAA, size);
    return p;
}

__attribute__((unused)) static void *mock_calloc(size_t nmemb, size_t size) {
    if (gFailCalloc)
        return NULL;
    return calloc(nmemb, size);
}

static uint64_t runtime_get_opaque_time(void) {
    return 1;
}

static mach_port_t mach_task_self(void) {
    return 1;
}

static kern_return_t mach_port_move_member(mach_port_t task, mach_port_t name,
                                           mach_port_t set)
{
    (void) task;
    (void) name;
    (void) set;
    return KERN_SUCCESS;
}

static void runtime_record_caller_creds(audit_token_t *token) {
    (void) token;
}

static void launchd_syslog(int pri, const char *fmt, ...) {
    if (pri == LOG_ERR) {
        gLogErrCount++;
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(gLastErrLog, sizeof(gLastErrLog), fmt, ap);
        va_end(ap);
    }
}

static boolean_t notify_server(mach_msg_header_t *req,
                               mach_msg_header_t *rep)
{
    (void) req;
    (void) rep;
    gNotifyCalls++;
    return false;
}

static boolean_t job_server(mach_msg_header_t *req, mach_msg_header_t *rep) {
    (void) req;
    (void) rep;
    return false;
}

static boolean_t xpc_domain_server(mach_msg_header_t *req,
                                   mach_msg_header_t *rep)
{
    (void) req;
    (void) rep;
    return false;
}

#define malloc mock_malloc
#define calloc mock_calloc
#include RUNTIME_INC
#undef malloc
#undef calloc

static boolean_t cb_a(mach_msg_header_t *req, mach_msg_header_t *rep) {
    (void) req;
    (void) rep;
    gCbACalls++;
    return true;
}

static boolean_t cb_b(mach_msg_header_t *req, mach_msg_header_t *rep) {
    (void) req;
    (void) rep;
    gCbBCalls++;
    return true;
}

static void check(int cond, const char *name) {
    if (cond) {
        gPass++;
    } else {
        gFail++;
        fprintf(stderr, "FAIL: %s (err=%d last='%s')\n", name, gLogErrCount,
                gLastErrLog);
    }
}

static boolean_t dispatch_idx(size_t idx, mach_msg_id_t id) {
    struct {
        mach_msg_header_t head;
        mach_msg_audit_trailer_t trailer;
    } req;
    mach_msg_header_t reply;
    memset(&req, 0, sizeof(req));
    memset(&reply, 0, sizeof(reply));
    req.head.msgh_size = sizeof(req.head);
    req.head.msgh_local_port = MACH_PORT_FROM_INDEX(idx);
    req.head.msgh_id = id;
    return launchd_mig_demux(&req.head, &reply);
}

int main(void) {
    // 1. Empty table safety.
    gLogErrCount = 0;
    check(runtime_remove_mport(MACH_PORT_FROM_INDEX(5)) == KERN_SUCCESS,
          "empty_remove_noop");
    check(!dispatch_idx(0, 0x100) && gLogErrCount == 1, "empty_demux_false");

    // 2. Grow via index 5; unregistered slots (0, 4, 6) must be NULL.
    check(runtime_add_mport(MACH_PORT_FROM_INDEX(5), cb_a) == KERN_SUCCESS,
          "add_idx_5");
    gLogErrCount = 0;
    check(!dispatch_idx(0, 0x101) && !dispatch_idx(4, 0x102) &&
                  !dispatch_idx(6, 0x103) && gLogErrCount == 3 &&
                  gCbACalls == 0,
          "unregistered_slots_zeroed");

    // 3. Registered index 5 dispatches; exact capacity boundary 12 is OOB.
    check(dispatch_idx(5, 0x104) && gCbACalls == 1, "dispatch_idx_5");
    gLogErrCount = 0;
    check(runtime_remove_mport(MACH_PORT_FROM_INDEX(12)) == KERN_SUCCESS &&
                  !dispatch_idx(12, 0x104) && gLogErrCount == 1,
          "boundary_idx_12_oob");

    // 4. Grow via index 20; old slot preserved, new slots zeroed, 42 is OOB.
    check(runtime_add_mport(MACH_PORT_FROM_INDEX(20), cb_b) == KERN_SUCCESS,
          "add_idx_20");
    gLogErrCount = 0;
    check(!dispatch_idx(19, 0x105) && !dispatch_idx(21, 0x106) &&
                  gLogErrCount == 2,
          "grown_slots_zeroed");
    gLogErrCount = 0;
    check(runtime_remove_mport(MACH_PORT_FROM_INDEX(42)) == KERN_SUCCESS &&
                  !dispatch_idx(42, 0x106) && gLogErrCount == 1,
          "boundary_idx_42_oob");
    check(dispatch_idx(5, 0x107) && gCbACalls == 2 &&
                  dispatch_idx(20, 0x108) && gCbBCalls == 1,
          "dispatch_after_grow");

    // 5-6. Out-of-bounds remove and demux.
    gLogErrCount = 0;
    check(runtime_remove_mport(MACH_PORT_FROM_INDEX(1000)) == KERN_SUCCESS,
          "oob_remove_noop");
    check(!dispatch_idx(1000, 0x109) && gLogErrCount == 1 &&
                  strstr(gLastErrLog, "No demux for port index 1000") != NULL,
          "oob_demux_false_and_logged");
    check(dispatch_idx(5, 0x10a) && gCbACalls == 3, "oob_remove_preserves_5");

    // 7. Remove registered slot 5; subsequent dispatch returns false.
    gLogErrCount = 0;
    check(runtime_remove_mport(MACH_PORT_FROM_INDEX(5)) == KERN_SUCCESS,
          "remove_idx_5");
    check(!dispatch_idx(5, 0x10b) && gCbACalls == 3 && gLogErrCount == 1,
          "removed_slot_not_called");

    // 8. NULL-demux port and MACH_NOTIFY_NO_SENDERS on NULL slot.
    gLogErrCount = 0;
    gNotifyCalls = 0;
    check(runtime_add_mport(MACH_PORT_FROM_INDEX(25), NULL) == KERN_SUCCESS &&
                  !dispatch_idx(25, MACH_NOTIFY_NO_SENDERS) &&
                  gNotifyCalls == 0 && gLogErrCount == 1,
          "null_demux_no_senders_false");

    // 9. Simulated calloc OOM preserves existing table.
    gFailCalloc = 1;
    check(runtime_add_mport(MACH_PORT_FROM_INDEX(200), cb_a) ==
                  KERN_RESOURCE_SHORTAGE,
          "oom_returns_shortage");
    gFailCalloc = 0;
    time_of_mach_msg_return = 0;
    check(dispatch_idx(20, 0x10c) && gCbBCalls == 2, "oom_preserves_idx_20");
    check(time_of_mach_msg_return == 1, "timestamp_updated");

    free(mig_cb_table);
    mig_cb_table = NULL;
    mig_cb_table_sz = 0;
    printf("SUMMARY: PASS=%d FAIL=%d\n", gPass, gFail);
    return gFail == 0 ? 0 : 1;
}
