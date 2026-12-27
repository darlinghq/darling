/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 1: Script Manager, Text Utilities (and their old names), Text Services Manager, Dictionary Manager.
   Declarations of the bridge routines of cfm_pkg1.c that cfm_pkg1_rows.inc names. */
#ifndef CFM_PKG1_H
#define CFM_PKG1_H

#include "cfm_bridge.h"

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_char_byte);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_char_type);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_parse_table);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_lower_text);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_upper_text);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_strip_text);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_strip_upper_text);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_iu_mag_string);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_portion_text);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_n_find_word);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_get_format_order);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_font_flag);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_no_patch);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_set_patch);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_text_service);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_new_service_window);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_close_service_window);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_get_front_service_window);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_find_service_window);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_send_ae_from_tsm);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_initialize_dictionary);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_open_dictionary);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_not_btree);
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_find_record_by_index);

#endif
