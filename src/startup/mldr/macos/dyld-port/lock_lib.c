/* SPDX-License-Identifier: GPL-3.0-only */
/* A dylib for lock_guest.c to load and unload: loading it keeps dyld's global lock long enough for two threads to meet there. */
int lock_lib_value(void) { return 7; }
