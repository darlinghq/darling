/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 7: the Display Manager calls that Carbon does not have (imported from DisplayLib or InterfaceLib).
   Declarations of the bridge routines of cfm_pkg7.c that cfm_pkg7_rows.inc names. */
#ifndef CFM_PKG7_H
#define CFM_PKG7_H

#include "cfm_bridge.h"

CFM_TOOLBOX_ROUTINE(cfm_tb_dm_suspend_configure);
CFM_TOOLBOX_ROUTINE(cfm_tb_dm_resume_configure);
CFM_TOOLBOX_ROUTINE(cfm_tb_dm_get_a5_world);

#endif
