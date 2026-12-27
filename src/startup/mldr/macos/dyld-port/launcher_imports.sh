# SPDX-License-Identifier: GPL-3.0-only
# Sourced by every script that checks what launch.o imports from the host: the one list of names it may import, besides the
# mapper's _macho_*. tests/mldr/macos/launcher_imports.sh fails when the list and launch.c differ, or when a script keeps its own.
LAUNCHER_IMPORTS="
_free _malloc
_host_get_special_port _host_request_notification
_mach_make_memory_entry_64 _mach_msg _mach_msg_overwrite _mach_port_request_notification _mach_vm_map _mach_vm_remap
_pthread_attr_destroy _pthread_attr_init _pthread_attr_setstacksize _pthread_create _pthread_detach _pthread_exit
_pthread_join _pthread_self
_semaphore_create _semaphore_destroy
_task_get_special_port _task_set_special_port _thread_policy
"
# launcher_extra_imports OBJECT: prints the names that OBJECT imports and may not; fails when nm does
launcher_extra_imports() {
	local names
	names="$(nm -uj "$1")" || return 1
	printf '%s\n' "$names" | awk -v allowed="$(echo $LAUNCHER_IMPORTS)" '
		BEGIN { n = split(allowed, a); for (i = 1; i <= n; i++) ok[a[i]] = 1 }
		$1 != "" && $1 !~ /^_macho_/ && !($1 in ok) { print $1 }'
}
