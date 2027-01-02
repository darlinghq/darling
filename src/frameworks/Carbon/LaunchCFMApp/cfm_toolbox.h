/* SPDX-License-Identifier: GPL-3.0-only */
/* Classic Toolbox calls that Carbon replaced, as bridge routines (cfm_bridge.h): each maps onto the Carbon routine
   that took its place, which a guest runs as Mach-O code, and keeps the semantics of the Inside Macintosh volume
   for the classic call. The routine's arguments are the guest's own values (menus, ports, pointers into guest
   memory), so nothing is converted except where a classic record and its Carbon counterpart differ.

   The host supplies the way to reach Carbon (struct cfm_toolbox_source); a test supplies a fake. */
#ifndef CFM_TOOLBOX_H
#define CFM_TOOLBOX_H

#include <stdint.h>

struct cfm_bridge_env;

struct cfm_toolbox_source {
	void *ctx;
	/* The guest address of Darling's Carbon routine called name (its C name, with no leading underscore), for the
	   env's call (cfm_bridge.h). Nonzero if Carbon has it. */
	int (*carbon)(void *ctx, const char *name, uint32_t *address);
	/* length bytes of guest memory that a routine may use until it returns: the parameter block of a Carbon call.
	   0 if there is none. The routine does not rely on their contents. The bytes must not overlap the guest's stack
	   or anything the Carbon routine uses while env->call runs it. A host may give the same block every time: no
	   routine holds it across a call that runs guest code, so two never share it at once. */
	uint32_t (*scratch)(void *ctx, uint32_t length);
	/* The guest address of the application's heap Zone record, the same on every call and valid until the process
	   ends: Darling has no heap zones, so the host keeps one zeroed record, long enough for the whole of the
	   book's record (bkLim to heapData), as the address that stands for the application's zone. The routines never
	   read or write it. 0 if the host has none. */
	uint32_t (*application_zone)(void *ctx);
	/* The guest address of the name of the running application as a pascal string (CurApName, GUESS T9), the same on
	   every call and valid until the process ends; 32 bytes cover a Str31. 0 if the host does not know it. */
	uint32_t (*application_name)(void *ctx);
	/* The guest address of FinderName, the pascal string (a Str15) that names the Finder, "Finder" (LMGetFinderName), the same on every call and
	   valid until the process ends; 0 if the host has none. */
	uint32_t (*finder_name)(void *ctx);
	/* The guest address of the system heap zone record, as application_zone gives the application's: another zeroed record that the
	   routines never read or write (SystemZone, SysZone). 0 if the host has none. */
	uint32_t (*system_zone)(void *ctx);
	/* The guest address of CLASSIC_TB_STUB_AREA_BYTES (at most a page) bytes that nothing reads or writes, valid until the process ends: the trap
	   addresses and the routine descriptors of traps are addresses in it (Classic/classic_toolbox.h). 0 if the host has none. */
	uint32_t (*trap_area)(void *ctx);
	/* Starts (on != 0) or stops the 60 Hz timer on the main event loop that runs the vertical retrace tasks. Returns 0 if the host
	   cannot make one. */
	int (*vbl_timer)(void *ctx, int on);
};

/* The Carbon routines (C names) that the routines below ask struct cfm_toolbox_source for, so that a host binds them all at
   start instead of at the first call that needs one. A routine that asks for a name that is not here fails check_toolbox.c. */
/* The names of cfm_toolbox.c come first (BASE); each InterfaceLib package adds its own after them, in cfm_pkgN_carbon.inc. */
enum {
	CFM_TOOLBOX_CARBON_BASE_COUNT = 111,
	CFM_TOOLBOX_CARBON_COUNT = CFM_TOOLBOX_CARBON_BASE_COUNT + sizeof (const char *const[]){
#include "cfm_pkg1_carbon.inc"
#include "cfm_pkg2_carbon.inc"
#include "cfm_pkg3_carbon.inc"
#include "cfm_pkg4_carbon.inc"
#include "cfm_pkg5_carbon.inc"
#include "cfm_pkg6_carbon.inc"
#include "cfm_pkg7_carbon.inc"
		0 } / sizeof (const char *) - 1
};
/* Declared without a size on purpose: the definition in cfm_toolbox.c then has as many elements as it has names, and its _Static_assert can fail when
   CFM_TOOLBOX_CARBON_BASE_COUNT is not the number of names before the packages' (earlier, a name too many was cut off with only a warning). */
extern const char *const cfm_toolbox_carbon_names[];

/* The bridge routines. All have the signature of cfm_bridge_fn; the table is in cfm_bridge.c. */
#define CFM_TOOLBOX_ROUTINE(fn) \
	const char *fn(const struct cfm_bridge_env *env, const uint32_t *args, uint32_t *result)

/* The reverse thunk of a procedure pointer that guest code gave (a routine descriptor or a transition vector), in *proc: NULL, or why there
   is none, with routine in the message */
const char *cfm_tb_upp_to_thunk(const struct cfm_bridge_env *env, const char *routine, uint32_t *proc);

/* Sound Manager, Sound Input Manager (results that are structures) */
CFM_TOOLBOX_ROUTINE(cfm_tb_snd_sound_manager_version);
CFM_TOOLBOX_ROUTINE(cfm_tb_spb_version);

/* International Utilities: the string comparisons */
CFM_TOOLBOX_ROUTINE(cfm_tb_iu_comp_string);
CFM_TOOLBOX_ROUTINE(cfm_tb_iu_equal_string);

/* Dialog Manager */
CFM_TOOLBOX_ROUTINE(cfm_tb_close_dialog);

/* Menu Manager */
CFM_TOOLBOX_ROUTINE(cfm_tb_enable_item);
CFM_TOOLBOX_ROUTINE(cfm_tb_disable_item);
CFM_TOOLBOX_ROUTINE(cfm_tb_check_item);
CFM_TOOLBOX_ROUTINE(cfm_tb_count_mitems);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_mcinfo);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_mcinfo);
CFM_TOOLBOX_ROUTINE(cfm_tb_dispose_mcinfo);

/* Window Manager */
CFM_TOOLBOX_ROUTINE(cfm_tb_inval_rect);
CFM_TOOLBOX_ROUTINE(cfm_tb_valid_rect);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_wtitle);
CFM_TOOLBOX_ROUTINE(cfm_tb_update_dialog);

/* Control Manager */
CFM_TOOLBOX_ROUTINE(cfm_tb_set_control_font_style);

/* File Manager (the Desktop Manager too), Standard File Package, Desk Manager */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_vrefnum);
CFM_TOOLBOX_ROUTINE(cfm_tb_dt_add_appl);
CFM_TOOLBOX_ROUTINE(cfm_tb_dt_add_icon);
CFM_TOOLBOX_ROUTINE(cfm_tb_dt_flush);
CFM_TOOLBOX_ROUTINE(cfm_tb_dt_close_down);
CFM_TOOLBOX_ROUTINE(cfm_tb_open_desk_acc);

/* Memory Manager, low-memory globals, Font Manager, QuickDraw text */
CFM_TOOLBOX_ROUTINE(cfm_tb_application_zone);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_appl_limit);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_cur_ap_name);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_def_font_size);
CFM_TOOLBOX_ROUTINE(cfm_tb_measure_text);

/* Desk Manager, Operating System Utilities */
CFM_TOOLBOX_ROUTINE(cfm_tb_system_edit);
CFM_TOOLBOX_ROUTINE(cfm_tb_delay);
CFM_TOOLBOX_ROUTINE(cfm_tb_post_event);
CFM_TOOLBOX_ROUTINE(cfm_tb_ppost_event);

/* Scrap Manager */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_scrap);
CFM_TOOLBOX_ROUTINE(cfm_tb_put_scrap);
CFM_TOOLBOX_ROUTINE(cfm_tb_zero_scrap);
CFM_TOOLBOX_ROUTINE(cfm_tb_info_scrap);
CFM_TOOLBOX_ROUTINE(cfm_tb_system_task);

/* The classic layer's environment for the calls of one bridge environment */
struct classic_tb_env;
void cfm_tb_classic_env(const struct cfm_bridge_env *env, struct classic_tb_env *out);

/* The classic-only calls over the classic layer (cfm_classic_calls.c): Memory Manager, low-memory accessors, File Manager, Standard
   File, Device Manager, Vertical Retrace Manager, SysEnvirons, Trap Manager, Window Manager, MIDI Manager */
CFM_TOOLBOX_ROUTINE(cfm_tb_new_ptr_sys_clear);
CFM_TOOLBOX_ROUTINE(cfm_tb_lock_memory);
CFM_TOOLBOX_ROUTINE(cfm_tb_unlock_memory);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_zone);
CFM_TOOLBOX_ROUTINE(cfm_tb_device_loop);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_zone);
CFM_TOOLBOX_ROUTINE(cfm_tb_system_zone);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_cur_dir_store);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_sf_save_disk);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_rom85);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_window_list);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_ticks);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_mbar_height);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_key_thresh);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_key_rep_thresh);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_main_device);
CFM_TOOLBOX_ROUTINE(cfm_tb_return_zero);
/* cfm_classic_absent.c */
CFM_TOOLBOX_ROUTINE(cfm_tb_angle_from_slope);
CFM_TOOLBOX_ROUTINE(cfm_tb_appletalk_no_driver);
CFM_TOOLBOX_ROUTINE(cfm_tb_unimplemented);
CFM_TOOLBOX_ROUTINE(cfm_tb_cm_get_tool_name);
CFM_TOOLBOX_ROUTINE(cfm_tb_slot_out_of_bounds);
CFM_TOOLBOX_ROUTINE(cfm_tb_slot_no_more_resources);
CFM_TOOLBOX_ROUTINE(cfm_tb_delta_point);
CFM_TOOLBOX_ROUTINE(cfm_tb_hm_get_help_menu_handle);
CFM_TOOLBOX_ROUTINE(cfm_tb_di_bad_mount);
CFM_TOOLBOX_ROUTINE(cfm_tb_di_load);
CFM_TOOLBOX_ROUTINE(cfm_tb_drvr_install);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_dctl_entry);
CFM_TOOLBOX_ROUTINE(cfm_tb_init_edition_pack_version);
CFM_TOOLBOX_ROUTINE(cfm_tb_crm_get_header);
CFM_TOOLBOX_ROUTINE(cfm_tb_crm_remove);
CFM_TOOLBOX_ROUTINE(cfm_tb_no_such_drive);
CFM_TOOLBOX_ROUTINE(cfm_tb_no_error);
CFM_TOOLBOX_ROUTINE(cfm_tb_ram_sd_open);
CFM_TOOLBOX_ROUTINE(cfm_tb_adb_op);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_default_startup);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_os_default);
CFM_TOOLBOX_ROUTINE(cfm_tb_count_app_files);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_app_files);
CFM_TOOLBOX_ROUTINE(cfm_tb_clr_app_files);
CFM_TOOLBOX_ROUTINE(cfm_tb_make_data_executable);
CFM_TOOLBOX_ROUTINE(cfm_tb_environs);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_mmu_mode);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_vbl_q_hdr);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_fs_q_hdr);
CFM_TOOLBOX_ROUTINE(cfm_tb_delay_duration);
CFM_TOOLBOX_ROUTINE(cfm_tb_synchronize_io);
CFM_TOOLBOX_ROUTINE(cfm_tb_block_copy);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_logical_page_size);
CFM_TOOLBOX_ROUTINE(cfm_tb_registry_entry_id_init);
CFM_TOOLBOX_ROUTINE(cfm_tb_registry_entry_id_copy);
CFM_TOOLBOX_ROUTINE(cfm_tb_registry_entry_id_compare);
CFM_TOOLBOX_ROUTINE(cfm_tb_registry_iterate_create);
CFM_TOOLBOX_ROUTINE(cfm_tb_registry_iterate);
CFM_TOOLBOX_ROUTINE(cfm_tb_registry_not_found);
CFM_TOOLBOX_ROUTINE(cfm_tb_config_read_byte);
CFM_TOOLBOX_ROUTINE(cfm_tb_config_read_word);
CFM_TOOLBOX_ROUTINE(cfm_tb_config_read_long);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_current_a5);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_event_queue);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_fcbs_ptr);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_vcb_q_hdr);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_drv_q_hdr);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_sevt_enb);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_te_scrp_handle);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_te_scrp_length);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_set_sevt_enb);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_set_te_scrp_handle);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_set_te_scrp_length);
CFM_TOOLBOX_ROUTINE(cfm_tb_nbp_extract);
CFM_TOOLBOX_ROUTINE(cfm_tb_nbp_set_entity);
CFM_TOOLBOX_ROUTINE(cfm_tb_nothing_to_fill);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_win_color);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_aux_win);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_set_mbar_height);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_sys_evt_mask);
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_set_sys_evt_mask);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_os_event);
CFM_TOOLBOX_ROUTINE(cfm_tb_os_event_avail);
CFM_TOOLBOX_ROUTINE(cfm_tb_handle_zone);
CFM_TOOLBOX_ROUTINE(cfm_tb_pb_status);
CFM_TOOLBOX_ROUTINE(cfm_tb_pb_delete);
CFM_TOOLBOX_ROUTINE(cfm_tb_pb_get_wd_info);
CFM_TOOLBOX_ROUTINE(cfm_tb_pb_control);
CFM_TOOLBOX_ROUTINE(cfm_tb_pb_control_async);
CFM_TOOLBOX_ROUTINE(cfm_tb_pb_open);
CFM_TOOLBOX_ROUTINE(cfm_tb_open_wd);
CFM_TOOLBOX_ROUTINE(cfm_tb_close_wd);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_vol);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_vol);
CFM_TOOLBOX_ROUTINE(cfm_tb_free_mem);
CFM_TOOLBOX_ROUTINE(cfm_tb_max_block);
CFM_TOOLBOX_ROUTINE(cfm_tb_max_mem);
CFM_TOOLBOX_ROUTINE(cfm_tb_purge_space);
CFM_TOOLBOX_ROUTINE(cfm_tb_compact_mem);
/* The preferred partition of the program's 'SIZE' resource and the Memory Manager's count of allocated bytes (cfm_classic_calls.c) */
void cfm_tb_set_partition(uint32_t bytes, long (*in_use)(void));
/* The program has quit, by ExitToShell or by returning from main, and not by a failure: recorded for the update of its resource
   files (cfm_main.c) */
void cfm_tb_program_quits(void);
int cfm_tb_program_has_quit(void);
CFM_TOOLBOX_ROUTINE(cfm_tb_exit_to_shell);
CFM_TOOLBOX_ROUTINE(cfm_tb_fs_open);
CFM_TOOLBOX_ROUTINE(cfm_tb_fs_delete);
CFM_TOOLBOX_ROUTINE(cfm_tb_create);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_create);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_fs_open);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_fs_delete);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_fs_rename);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_get_finfo);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_set_finfo);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_set_flock);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_rst_flock);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_set_wtitle);
/* cfm_c_forms.c */
CFM_TOOLBOX_ROUTINE(cfm_tb_c_newcontrol);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_getcontroltitle);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_setcontroltitle);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_dragcontrol);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_findcontrol);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_trackcontrol);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_testcontrol);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_newdialog);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_newcolordialog);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_paramtext);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_getdialogitemtext);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_setdialogitemtext);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_finddialogitem);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_getfnum);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_getfontname);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_lnew);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_laddtocell);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_lclrcell);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_lgetcelldatalocation);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_lgetcell);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_lrect);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_lsetcell);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_lsetselect);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_ldraw);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_lclick);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_lcellsize);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_trackgoaway);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_findwindow);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_growwindow);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_pinrect);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_trackbox);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_draggrayrgn);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_dragwindow);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_newmenu);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_appendmenu);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_insertmenuitem);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_menuselect);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_setmenuitemtext);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_getmenuitemtext);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_ptinrect);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_pt2rect);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_pttoangle);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_ptinrgn);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_addpt);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_subpt);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_equalpt);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_stuffhex);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_shieldcursor);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_drawstring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_stringwidth);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_get1namedresource);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_openrfperm);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_openresfile);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_createresfile);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_getresinfo);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_setresinfo);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_addresource);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_teclick);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_setstring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_getindstring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_iudatestring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_iudatepstring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_iutimestring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_iutimepstring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_iuldatestring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_iultimestring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_opendeskacc);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_opendriver);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_getvinfo);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_getvol);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_setvol);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_unmountvol);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_eject);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_flushvol);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_openrf);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_debugstr);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_stringtonum);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_numtostring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_sfputfile);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_sfpputfile);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_sfgetfile);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_sfpgetfile);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_iucomppstring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_iuequalpstring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_iustringorder);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_iucompstring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_iuequalstring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_relstring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_equalstring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_stdline);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_newstring);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_dibadmount);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_dizero);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_get_wtitle);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_new_window);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_new_c_window);
CFM_TOOLBOX_ROUTINE(cfm_tb_c_get_named_resource);
CFM_TOOLBOX_ROUTINE(cfm_tb_pr_open);
CFM_TOOLBOX_ROUTINE(cfm_tb_pr_nothing);
CFM_TOOLBOX_ROUTINE(cfm_tb_pr_error);
CFM_TOOLBOX_ROUTINE(cfm_tb_pr_set_error);
CFM_TOOLBOX_ROUTINE(cfm_tb_pr_none);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_finfo);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_finfo);
CFM_TOOLBOX_ROUTINE(cfm_tb_sf_get_file);
CFM_TOOLBOX_ROUTINE(cfm_tb_sf_put_file);
CFM_TOOLBOX_ROUTINE(cfm_tb_sfp_get_file);
CFM_TOOLBOX_ROUTINE(cfm_tb_sfp_put_file);
CFM_TOOLBOX_ROUTINE(cfm_tb_custom_get_file);
CFM_TOOLBOX_ROUTINE(cfm_tb_custom_put_file);
CFM_TOOLBOX_ROUTINE(cfm_tb_standard_get_file);
CFM_TOOLBOX_ROUTINE(cfm_tb_standard_put_file);
CFM_TOOLBOX_ROUTINE(cfm_tb_open_driver);
CFM_TOOLBOX_ROUTINE(cfm_tb_close_driver);
CFM_TOOLBOX_ROUTINE(cfm_tb_vinstall);
CFM_TOOLBOX_ROUTINE(cfm_tb_vremove);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_finder_name);
CFM_TOOLBOX_ROUTINE(cfm_tb_slot_vinstall);
CFM_TOOLBOX_ROUTINE(cfm_tb_slot_vremove);
CFM_TOOLBOX_ROUTINE(cfm_tb_ptr_zone);
CFM_TOOLBOX_ROUTINE(cfm_tb_rename);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_flock);
CFM_TOOLBOX_ROUTINE(cfm_tb_rst_flock);
CFM_TOOLBOX_ROUTINE(cfm_tb_sys_environs);
CFM_TOOLBOX_ROUTINE(cfm_tb_n_get_trap_address);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_tool_trap_address);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_os_trap_address);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_tool_trap_address);
CFM_TOOLBOX_ROUTINE(cfm_tb_set_os_trap_address);
CFM_TOOLBOX_ROUTINE(cfm_tb_n_set_trap_address);
CFM_TOOLBOX_ROUTINE(cfm_tb_calc_vis);
CFM_TOOLBOX_ROUTINE(cfm_tb_calc_vis_behind);
CFM_TOOLBOX_ROUTINE(cfm_tb_paint_one);
CFM_TOOLBOX_ROUTINE(cfm_tb_paint_behind);
CFM_TOOLBOX_ROUTINE(cfm_tb_get_wmgr_port);
CFM_TOOLBOX_ROUTINE(cfm_tb_midi_sign_in);
CFM_TOOLBOX_ROUTINE(cfm_tb_midi_add_port);
CFM_TOOLBOX_ROUTINE(cfm_tb_midi_nothing);

/* Open Transport */
CFM_TOOLBOX_ROUTINE(cfm_tb_init_open_transport);
CFM_TOOLBOX_ROUTINE(cfm_tb_close_open_transport);
CFM_TOOLBOX_ROUTINE(cfm_tb_open_endpoint);
CFM_TOOLBOX_ROUTINE(cfm_tb_open_internet_services);
CFM_TOOLBOX_ROUTINE(cfm_tb_close_provider);
CFM_TOOLBOX_ROUTINE(cfm_tb_alloc_mem);

#endif
