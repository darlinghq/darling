/* Copyright (C) 2026 Lubos Dolezel */

#ifndef LAUNCHD_SERVICE_STATS_H
#define LAUNCHD_SERVICE_STATS_H

#include <stdint.h>
#include <sys/types.h>
#include <xpc/launchd.h>

void launch_service_stats_record_exit(const char *label, pid_t pid, int status,
    uint64_t spawn_ms, uint64_t exit_ms, uint32_t last_ttr);
int launch_service_stats_demux(uint64_t op, const audit_token_t *audit,
    xpc_object_t request, xpc_object_t *reply);
void launch_service_stats_finish_reply(xpc_object_t reply, bool delivered);

#endif
