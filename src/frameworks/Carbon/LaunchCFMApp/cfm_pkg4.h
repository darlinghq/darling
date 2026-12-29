/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 4: File Manager, Desktop Manager, Resource Manager.
   Declarations of the bridge routines of cfm_pkg4.c that cfm_pkg4_rows.inc names. */
#ifndef CFM_PKG4_H
#define CFM_PKG4_H

#include "cfm_bridge.h"
#include "cfm_classic_files.h"

CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTAddAPPLAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTAddIconAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTDeleteAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTFlushAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTGetAPPLAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTGetCommentAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTGetIconAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTGetIconInfoAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTGetInfoAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTRemoveAPPLAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTRemoveCommentAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTResetAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTSetCommentAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTCloseDownAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTGetPathAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTGetPathSync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTOpenInformAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBDTOpenInformSync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBGetForeignPrivsAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBSetForeignPrivsAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBGetUGEntryAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBHGetLogInInfoAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBShareAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBUnShareAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBVolumeMountAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBGetVolMountInfoAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBGetVolMountInfoSizeAsync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBUnShareSync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBVolumeMountSync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBGetVolMountInfoSync);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBGetVolMountInfoSizeSync);
CFM_TOOLBOX_ROUTINE(cfm_tb_init_resources);
CFM_TOOLBOX_ROUTINE(cfm_tb_rsrc_zone_init);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_app_parms);
CFM_TOOLBOX_ROUTINE(cfm_tb_finit_queue);
CFM_TOOLBOX_ROUTINE(cfm_tb_add_drive);

#endif
