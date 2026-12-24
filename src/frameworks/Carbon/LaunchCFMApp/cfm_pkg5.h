/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 5: Memory Manager, virtual memory and caches, OS and Toolbox utilities, traps, Gestalt, Mixed Mode, Segment Loader, Code Fragment Manager.
   Declarations of the bridge routines of cfm_pkg5.c that cfm_pkg5_rows.inc names. */
#ifndef CFM_PKG5_H
#define CFM_PKG5_H

#include "cfm_bridge.h"

CFM_TOOLBOX_ROUTINE(cfm_tb_call_os_trap_universal_proc);
CFM_TOOLBOX_ROUTINE(cfm_tb_clear_mem_error);
CFM_TOOLBOX_ROUTINE(cfm_tb_defer_user_fn);
CFM_TOOLBOX_ROUTINE(cfm_tb_flush_code_cache_range);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_current_isa);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_physical);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_sys_pptr);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_trap_address);
CFM_TOOLBOX_ROUTINE(cfm_tb_identity);
CFM_TOOLBOX_ROUTINE(cfm_tb_launch_desk_accessory);
CFM_TOOLBOX_ROUTINE(cfm_tb_lock_memory_contiguous);
CFM_TOOLBOX_ROUTINE(cfm_tb_long_mul);
CFM_TOOLBOX_ROUTINE(cfm_tb_new_fat_routine_descriptor);
CFM_TOOLBOX_ROUTINE(cfm_tb_new_gestalt);
CFM_TOOLBOX_ROUTINE(cfm_tb_no_port);
CFM_TOOLBOX_ROUTINE(cfm_tb_replace_gestalt);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_appl_base);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_trap_address);
CFM_TOOLBOX_ROUTINE(cfm_tb_swap_cache);
CFM_TOOLBOX_ROUTINE(cfm_tb_swap_mmu_mode);

#endif
