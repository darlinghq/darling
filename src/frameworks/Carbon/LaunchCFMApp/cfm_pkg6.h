/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 6: Window, Dialog, Control, Menu, Event and Desk Managers, Component, Translation and Help Managers, QuickDraw, fonts, printing, cursors, Sound Manager and input, Apple events.
   Declarations of the bridge routines of cfm_pkg6.c that cfm_pkg6_rows.inc names. */
#ifndef CFM_PKG6_H
#define CFM_PKG6_H

#include "cfm_bridge.h"

CFM_TOOLBOX_ROUTINE(cfm_tb_accept_high_level_event);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_specific_high_level_event);
CFM_TOOLBOX_ROUTINE(cfm_tb_post_high_level_event);
CFM_TOOLBOX_ROUTINE(cfm_tb_drag_the_rgn);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_component_instance_a5);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_component_instance_a5);
CFM_TOOLBOX_ROUTINE(cfm_tb_can_doc_be_opened);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_native_file_types);
CFM_TOOLBOX_ROUTINE(cfm_tb_extend_file_type_list);
CFM_TOOLBOX_ROUTINE(cfm_tb_translate_file);
CFM_TOOLBOX_ROUTINE(cfm_tb_update_translation_progress);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_translation_advertisement);
CFM_TOOLBOX_ROUTINE(cfm_tb_screen_res);
CFM_TOOLBOX_ROUTINE(cfm_tb_pr_dlg_main);
CFM_TOOLBOX_ROUTINE(cfm_tb_init_cursor_ctl);
CFM_TOOLBOX_ROUTINE(cfm_tb_rotate_cursor);
CFM_TOOLBOX_ROUTINE(cfm_tb_spin_cursor);
CFM_TOOLBOX_ROUTINE(cfm_tb_hide_cursor_mpw);
CFM_TOOLBOX_ROUTINE(cfm_tb_show_cursor_mpw);
CFM_TOOLBOX_ROUTINE(cfm_tb_audio_bad_instance);
CFM_TOOLBOX_ROUTINE(cfm_tb_hm_show_menu_balloon);
CFM_TOOLBOX_ROUTINE(cfm_tb_hm_balloon_pict);
CFM_TOOLBOX_ROUTINE(cfm_tb_hm_no_help_message);
CFM_TOOLBOX_ROUTINE(cfm_tb_hm_scan_template_items);

#endif
