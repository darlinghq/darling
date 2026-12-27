// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#include <string>
#include <sys/sysctl.h>

namespace caulk { namespace platform {

// The name of a process as the kernel has it, at most 16 characters. Empty if there is no such process.
__attribute__((visibility("default"))) std::string process_name(int pid)
{
	int query[] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, pid };
	struct kinfo_proc process;
	size_t size = sizeof(process);
	if (sysctl(query, 4, &process, &size, NULL, 0) != 0 || size != sizeof(process)) return std::string();
	return process.kp_proc.p_comm;
}

} }
