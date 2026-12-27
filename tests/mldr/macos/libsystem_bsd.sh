#!/bin/bash
# BSD pass-through calls of the private libSystem: differential against the host libSystem and
# per-stub mutation probes. Sourced by libsystem_run.sh (needs HERE, OUT, LIBSYS_DIR).
LIBSYS_EXPORTS="_NDR_record __Exit __NSGetArgc __NSGetArgv __NSGetEnviron __NSGetExecutablePath __NSGetMachExecuteHeader __NSGetProgname ___chkstk_darwin ___cxa_atexit ___cxa_finalize ___error ___exp10 ___progname ___sincos_stret ___stack_chk_fail ___stack_chk_guard ___stderrp ___stdinp ___stdoutp ___ulock_wait ___ulock_wake __dyld_find_unwind_sections __dyld_for_each_objc_class __dyld_for_each_objc_protocol __dyld_func_lookup __dyld_get_dlopen_image_header __dyld_get_image_header __dyld_get_image_name __dyld_get_image_slide __dyld_get_image_vmaddr_slide __dyld_get_objc_selector __dyld_get_shared_cache_range __dyld_image_count __dyld_is_memory_immutable __dyld_objc_notify_register __dyld_register_func_for_add_image __dyld_register_func_for_remove_image __exit __longjmp __pthread_workloop_destroy __setjmp __simple_asl_log __tlv_atexit __tlv_bootstrap _abort _abort_with_payload _abort_with_reason _abs _access _acos _aligned_alloc _arc4random _arc4random_buf _arc4random_uniform _asin _asprintf _atan _atan2 _atexit _atof _atoi _atol _atoll _backtrace _backtrace_symbols _backtrace_symbols_fd _bcmp _bcopy _bootstrap_check_in _bootstrap_look_up _bootstrap_port _bootstrap_register _bsearch _bzero _calloc _chdir _clearerr _clock_gettime _clock_gettime_nsec_np _close _closedir _cos _div _dladdr _dlclose _dlerror _dlopen _dlsym _dprintf _dup _dup2 _dyld_image_header_containing_address _dyld_image_path_containing_address _dyld_program_sdk_at_least _dyld_shared_cache_some_image_overridden _environ _exit _expf _fclose _fcntl _fdopen _feof _ferror _fflush _fgetc _fgets _fileno _fls _fmod _fopen _fprintf _fputc _fputs _fread _free _fseek _fseeko _fstat _fsync _ftell _ftello _ftruncate _fwrite _getc _getchar _getcwd _getdelim _getegid _getenv _geteuid _getgid _getline _getpid _getppid _getprogname _getsectdatafromheader_64 _getsectiondata _getsegmentdata _gettimeofday _getuid _guarded_close_np _guarded_kqueue_np _guarded_open_np _host_get_special_port _host_request_notification _ioctl _isalnum _isalpha _isascii _isatty _isblank _iscntrl _isdigit _isgraph _islower _isprint _ispunct _issetugid _isspace _isupper _isxdigit _kevent_qos _kill _labs _ldiv _llabs _lldiv _log _log10 _longjmp _lseek _lstat _mach_absolute_time _mach_continuous_time _mach_error_string _mach_get_times _mach_host_self _mach_make_memory_entry_64 _mach_msg _mach_msg_destroy _mach_msg_selftest _mach_port_allocate _mach_port_construct _mach_port_deallocate _mach_port_destruct _mach_port_extract_member _mach_port_insert_member _mach_port_insert_right _mach_port_mod_refs _mach_port_request_notification _mach_reply_port _mach_task_self _mach_task_self_ _mach_thread_self _mach_timebase_info _mach_vm_allocate _mach_vm_deallocate _mach_vm_map _mach_vm_remap _madvise _malloc _malloc_default_zone _malloc_engaged_nano _malloc_good_size _malloc_size _malloc_zone_batch_malloc _malloc_zone_calloc _malloc_zone_free _malloc_zone_from_ptr _malloc_zone_malloc _malloc_zone_memalign _malloc_zone_realloc _memccpy _memchr _memcmp _memcpy _memmem _memmove _memrchr _memset _memset_pattern16 _mk_timer_arm _mk_timer_cancel _mk_timer_create _mk_timer_destroy _mkdir _mmap _modf _mprotect _munmap _nanosleep _open _openat _opendir _os_feature_enabled_simple _os_unfair_lock_assert_not_owner _os_unfair_lock_assert_owner _os_unfair_lock_lock _os_unfair_lock_lock_with_options _os_unfair_lock_trylock _os_unfair_lock_unlock _os_unfair_recursive_lock_lock_with_options _os_unfair_recursive_lock_trylock _os_unfair_recursive_lock_tryunlock4objc _os_unfair_recursive_lock_unlock _os_variant_has_internal_diagnostics _perror _pipe _posix_memalign _pow _pread _printf _pthread_attr_destroy _pthread_attr_getdetachstate _pthread_attr_getschedparam _pthread_attr_getschedpolicy _pthread_attr_getstacksize _pthread_attr_init _pthread_attr_setdetachstate _pthread_attr_setschedparam _pthread_attr_setstacksize _pthread_cond_broadcast _pthread_cond_destroy _pthread_cond_init _pthread_cond_signal _pthread_cond_timedwait _pthread_cond_wait _pthread_create _pthread_detach _pthread_equal _pthread_exit _pthread_get_stackaddr_np _pthread_getname_np _pthread_getspecific _pthread_is_threaded_np _pthread_join _pthread_key_create _pthread_key_delete _pthread_key_init_np _pthread_mach_thread_np _pthread_main_np _pthread_mutex_destroy _pthread_mutex_init _pthread_mutex_lock _pthread_mutex_trylock _pthread_mutex_unlock _pthread_mutexattr_destroy _pthread_mutexattr_init _pthread_mutexattr_settype _pthread_once _pthread_qos_max_parallelism _pthread_rwlock_destroy _pthread_rwlock_init _pthread_rwlock_rdlock _pthread_rwlock_tryrdlock _pthread_rwlock_trywrlock _pthread_rwlock_unlock _pthread_rwlock_wrlock _pthread_self _pthread_setschedparam _pthread_setspecific _pthread_sigmask _putc _putchar _puts _pwrite _qsort _rand _rand_r _read _readdir _readlink _realloc _reallocf _rename _rewind _rmdir _sched_yield _semaphore_create _semaphore_destroy _semaphore_signal _semaphore_timedwait _semaphore_wait _setbuf _setjmp _setlocale _setvbuf _sigdelset _sigfillset _siglongjmp _sigsetjmp _sigsuspend _sin _sleep _snprintf _sprintf _sscanf _stat _stpcpy _stpncpy _strcasecmp _strcat _strchr _strcmp _strcpy _strcspn _strdup _strerror _strerror_r _strlcat _strlcpy _strlen _strncasecmp _strncat _strncmp _strncpy _strndup _strnlen _strpbrk _strrchr _strsep _strspn _strstr _strtod _strtof _strtoimax _strtok _strtok_r _strtol _strtold _strtoll _strtoul _strtoull _strtoumax _sysctl _sysctlbyname _syslog _tan _tanhf _task_get_special_port _task_set_special_port _task_threads _thread_destruct_special_reply_port _thread_get_special_reply_port _thread_get_state _thread_switch _time _toascii _tolower _toupper _ungetc _unlink _valloc _vasprintf _vfprintf _vm_allocate _vm_deallocate _vm_page_size _vm_remap _vprintf _vsnprintf _vsprintf _vsyslog _write dyld_stub_binder"

# libsys_bsd_build D: the guest (private libSystem) and the host-libSystem reference into D
libsys_bsd_build() {
	local d="$1"
	clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load \
		-DLIBSYS_PRIVATE -L"$d/tbd" -lSystem "$HERE/libsystem_bsd.c" -o "$d/bsd" || return 1
	clang -arch arm64 -O1 -fno-builtin -w -Wl,-e,_main "$HERE/libsystem_bsd.c" -o "$d/bsd_ref" || return 1
	codesign -s - -f "$d/bsd" "$d/bsd_ref" 2> /dev/null || return 1
}

# bsd_run OUTPREFIX CMD...: fresh scratch dir as the last argument; stdout to PREFIX.out; rc printed
bsd_run() {
	local pre="$1" scr="$1.scratch"; shift
	rm -rf "$scr"; mkdir -p "$scr"; scr="$(cd "$scr" && pwd -P)"
	local rc=0
	(umask 022; exec perl -e 'alarm 5; exec @ARGV' "$@" "$scr") > "$pre.out" 2> "$pre.err" || rc=$?
	echo "$rc" > "$pre.rc"
	return 0
}

# bsd_compare D DYLIB PREFIX: guest under the launcher vs the host build; 0 if identical and clean
bsd_compare() {
	local d="$1" dylib="$2" p="$3"
	bsd_run "$p.ref" "$d/bsd_ref"
	bsd_run "$p.gst" "$d/launcher" "$d/bsd" "$dylib"
	[ "$(cat "$p.ref.rc")" = 0 ] || { echo "reference rc=$(cat "$p.ref.rc"): $(grep FAIL "$p.ref.out" | head -3 | tr '\n' ' ')"; return 1; }
	[ "$(cat "$p.gst.rc")" = 0 ] || { echo "guest rc=$(cat "$p.gst.rc"): $(grep FAIL "$p.gst.out" | head -3 | tr '\n' ' ') $(head -c 200 "$p.gst.err")"; return 1; }
	cmp -s "$p.ref.out" "$p.gst.out" || { echo "stdout differs: $(diff "$p.ref.out" "$p.gst.out" | head -4 | tr '\n' ' ')"; return 1; }
	! grep -q FAIL "$p.gst.out" || { echo "guest reported FAIL"; return 1; }
	[ "$(wc -l < "$p.gst.out")" -ge 130 ] || { echo "guest printed too few checks"; return 1; }
	return 0
}

# bsd_probe NAME SRC_FILE SED_EXPR: mutate the dylib source, rebuild only the dylib, the check must fail
bsd_probe() {
	local name="$1" file="$2" expr="$3" src="$OUT/libsystem/bsdsrc_$1" d="$OUT/libsystem/main"
	rm -rf "$src"; cp -R "$LIBSYS_DIR" "$src"
	sed -i '' -e "$expr" "$src/$file"
	if cmp -s "$LIBSYS_DIR/$file" "$src/$file"; then echo "FAIL: bsd probe $name changed nothing"; exit 6; fi
	mkdir -p "$OUT/libsystem/bsdp_$name"
	if ! "$src/build.sh" "$src" "$OUT/libsystem/bsdp_$name" > "$OUT/libsystem/bsdp_$name.build" 2>&1 || [ ! -s "$OUT/libsystem/bsdp_$name/libSystem.B.dylib" ]; then
		echo "FAIL: bsd probe $name did not build (probe error, not a catch)"; exit 6
	fi
	if bsd_compare "$d" "$OUT/libsystem/bsdp_$name/libSystem.B.dylib" "$OUT/libsystem/bsdp_$name/run" > "$OUT/libsystem/bsdp_$name.msg" 2>&1; then
		echo "FAIL: bsd probe $name was not caught"; exit 6
	fi
}

run_libsystem_bsd() {
	local d="$OUT/libsystem/main" st
	echo "== BSD calls: differential, guest vs host libSystem (stdout and exit status), errors included"
	local tbd_syms; tbd_syms="$(sed -n '/symbols:/,/\]/p' "$LIBSYS_DIR/libSystem.tbd" | tr -d ' \n' | sed 's/symbols:\[//; s/\]//' | tr ',' '\n' | LC_ALL=C sort | tr '\n' ' ')"
	[ "$tbd_syms" = "$(echo "$LIBSYS_EXPORTS" | tr ' ' '\n' | tr '\n' ' ')" ] || { echo "FAIL: libSystem.tbd export list differs from the dylib export set"; exit 5; }
	bsd_compare "$d" "$d/libSystem.B.dylib" "$d/bsd" || { echo "FAIL: BSD differential"; exit 4; }
	echo "  ok: $(wc -l < "$d/bsd.gst.out" | tr -d ' ') lines identical to the host build, rc 0; .tbd list equals the dylib exports"
	grep -q '^mode = 33156$' "$d/bsd.gst.out" || { echo "FAIL: O_CREAT mode 0604 (33156) not seen: variadic mode argument lost"; exit 4; }

	echo "== BSD calls: mutation probes (each must be caught)"
	# every pass-through stub: wrong syscall number
	local n
	for n in read open openat close unlink chdir getuid geteuid access kill getppid dup getegid getgid ioctl munmap mprotect dup2 fcntl \
		gettimeofday pread pwrite lseek stat fstat lstat; do
		bsd_probe "num_$n" libsystem.s "s/^\(STUB[VC]* $n, \)[0-9]*/\\1999/"
	done
	# gap: the kill POSIX constant (x2 = 1) has no observable effect with signal 0, so no probe
	bsd_probe mmap_number libsystem.s 's/mov x16, #197/mov x16, #999/'
	bsd_probe mmap_len0 libsystem.s 's/cbnz x1, 1f/nop/'
	bsd_probe mmap_offset libsystem.s 's/^1:\tmov x16, #197/1:\tmov x5, #0\n\tmov x16, #197/'
	bsd_probe mmap_len32 libsystem.s 's/^1:\tmov x16, #197/1:\tmov w1, w1\n\tmov x16, #197/'
	bsd_probe sched_yield_ret libsystem.s '/^_sched_yield:/,/ret/ { /svc/,/ret/ s/mov x0, #0/mov x0, #1/; }'
	bsd_probe getcwd_null libsystem.s '/^_getcwd:/ { n; s/cbz x0, Lgetcwd_inval/nop/; }'
	bsd_probe pipe_number libsystem.s 's/mov x16, #42/mov x16, #999/'
	bsd_probe pipe_second_fd libsystem.s 's/stp w0, w1, \[x2\]/stp w0, w0, [x2]/'
	bsd_probe sched_yield_trap libsystem.s 's/mov x16, #-59/mov x16, #-999/'
	# variadic third argument read from the wrong place
	for n in open fcntl ioctl; do bsd_probe "va_$n" libsystem.s "s/^\(STUBV $n, [0-9]*, \)x2/\\1x9/"; done
	bsd_probe va_openat libsystem.s 's/^\(STUBV openat, [0-9]*, \)x3/\1x9/'
	bsd_probe gtod_arg3 libsystem.s 's/^STUBC gettimeofday, 116, x2, 0/STUBC gettimeofday, 116, x2, 1/'
	# getcwd: each of its syscalls and its bounds
	bsd_probe getcwd_open libsystem.s '/^_getcwd:/,/^Lgetcwd_inval/ s/mov x16, #5$/mov x16, #999/'
	bsd_probe getcwd_getpath libsystem.s '/^_getcwd:/,/^Lgetcwd_inval/ s/mov x1, #50/mov x1, #9999/'
	bsd_probe getcwd_close libsystem.s '/^_getcwd:/,/^Lgetcwd_inval/ s/mov x16, #6$/mov x16, #999/'
	bsd_probe getcwd_size0 libsystem.s 's/cbz x1, Lgetcwd_inval/nop/'
	bsd_probe getcwd_range libsystem.s 's/b.hi Lgetcwd_range/b.hs Lgetcwd_range/'
	bsd_probe getcwd_errno libsystem.s 's/mov x0, #34/mov x0, #12/'
	bsd_probe getcwd_nocopy libsystem.s 's/strb w4, \[x19, x3\]/nop/'
	bsd_probe carry_ignored libsystem.s 's/b.cs Lseterr/b.cc Lseterr/'
	bsd_probe errno_not_stored libsystem_thread.c 's/^\t\*libsystem_errno_ptr() = e;/\t*libsystem_errno_ptr() = 0;/'
	echo "  ok: all BSD probes caught"
}
