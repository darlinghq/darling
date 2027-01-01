/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 2: AppleTalk and Ethernet, Slot Manager.
   Declarations of the bridge routines of cfm_pkg2.c that cfm_pkg2_rows.inc names. */
#ifndef CFM_PKG2_H
#define CFM_PKG2_H

#include "cfm_bridge.h"

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_appletalk_pb);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_ethernet_pb);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_get_node_address);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_mpp_open);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_open_xpp);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_transition_ok);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_at_event);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_no_resource);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_no_resource_result);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_no_resource_pointer);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_no_resource_size);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_no_resource_offset);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_empty_slot);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_empty_slot_result);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_insert);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_ptr_to_slot);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_done);

#endif
