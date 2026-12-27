/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Rows of routines[] (cfm_bridge.c) for package 7: the Display Manager calls that Carbon does not have.
   One line each: { "InterfaceLib", "Name", cfm_tb_name }, */
	{ "DisplayLib", "DMSuspendConfigure", cfm_tb_dm_suspend_configure },
	{ "DisplayLib", "DMResumeConfigure", cfm_tb_dm_resume_configure },
	{ "DisplayLib", "DMGetDisplayMgrA5World", cfm_tb_dm_get_a5_world },
	{ "InterfaceLib", "DMSuspendConfigure", cfm_tb_dm_suspend_configure },
	{ "InterfaceLib", "DMResumeConfigure", cfm_tb_dm_resume_configure },
	{ "InterfaceLib", "DMGetDisplayMgrA5World", cfm_tb_dm_get_a5_world },
