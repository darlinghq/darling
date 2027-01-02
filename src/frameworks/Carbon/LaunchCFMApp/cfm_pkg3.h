/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 3: Power Manager, SCSI Manager, Data Access Manager, PPC Toolbox, Device Manager, Sound Driver.
   Declarations of the bridge routines of cfm_pkg3.c that cfm_pkg3_rows.inc names. */
#ifndef CFM_PKG3_H
#define CFM_PKG3_H

#include "cfm_bridge.h"

CFM_TOOLBOX_ROUTINE(cfm_tb_pm_nothing);
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_zero);
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_true);
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_cpu_speed);
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_idle_update);
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_battery_status);
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_modem_status);
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_battery_info);
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_battery_times);
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_get_wakeup_timer);
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_get_wu_time);
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_no_wakeup);
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_ok);
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_comm_err);
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_msg_in);
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_complete);
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_stat);
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_action);
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_register_bus);
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_bus_invalid);
CFM_TOOLBOX_ROUTINE(cfm_tb_db_absent);
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_init);
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_browser);
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_default_user);
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_delete_user);
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_not_init);
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_not_init_sync);
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_not_init_async);
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_secure_session);
CFM_TOOLBOX_ROUTINE(cfm_tb_pb_open_slot);
CFM_TOOLBOX_ROUTINE(cfm_tb_driver_status);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_timeout);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_timeout);
CFM_TOOLBOX_ROUTINE(cfm_tb_start_sound);
CFM_TOOLBOX_ROUTINE(cfm_tb_stop_sound);
CFM_TOOLBOX_ROUTINE(cfm_tb_sound_done);

#endif
