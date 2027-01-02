# Guest programs under tests/src that CTest runs for their frameworks. Added from the top CMakeLists.txt after src/, so
# that the framework targets exist.

set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
	"Command list used to execute Darwin regression programs")

# Every test that ctest starts gets a SANE set up with its "test" backend only, whatever the user's SANE_CONFIG_DIR is, so that
# no test scans from a real scanner or webcam. ctest reads the file before it runs the tests of either folder.
file(WRITE ${CMAKE_BINARY_DIR}/tests/ctest-environment.cmake
	"set(ENV{SANE_CONFIG_DIR} [==[${CMAKE_CURRENT_SOURCE_DIR}/sane]==])\n")
set_property(DIRECTORY ${CMAKE_SOURCE_DIR} APPEND PROPERTY TEST_INCLUDE_FILES ${CMAKE_BINARY_DIR}/tests/ctest-environment.cmake)
set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES ${CMAKE_BINARY_DIR}/tests/ctest-environment.cmake)

# darling_guest_test(<name> [DISPLAY] [ARC] [TEST_FONTS] [ARCHS <arch>...] LIBRARIES <framework>...)
# builds tests/src/<name>.m (or .c, .mm) for each enabled slice named and registers one test per slice. A DISPLAY test draws with
# OpenGL and is skipped without an X11 or Wayland display. A TEST_FONTS test sees only the fonts of the tests and those of
# Darling, not the host's (with-test-fonts.sh).
function(darling_guest_test name)
	cmake_parse_arguments(T "DISPLAY;ARC;TEST_FONTS" "" "ARCHS;LIBRARIES" ${ARGN})
	if (NOT T_ARCHS)
		set(T_ARCHS x86_64 i386)
	endif()
	set(runner ${DARLING_TEST_RUNNER})
	if (T_DISPLAY)
		set(runner sh ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/with-display.sh ${DARLING_TEST_RUNNER})
	endif()
	if (T_TEST_FONTS)
		set(runner sh ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/with-test-fonts.sh ${runner})
	endif()
	set(source ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/${name}.m)
	if (NOT EXISTS ${source})
		set(source ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/${name}.c)
	endif()
	if (NOT EXISTS ${source})
		set(source ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/${name}.mm)
	endif()
	foreach (arch IN LISTS T_ARCHS)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target ${name}_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${source})
		target_link_libraries(${target} objc Foundation ${T_LIBRARIES})
		if (T_ARC)
			target_compile_options(${target} PRIVATE -fobjc-arc)
		endif()
		add_test(NAME ${target} COMMAND ${runner} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endforeach()
endfunction()

# The version checks of dyld in a macOS process and in one that dyld makes a Mac Catalyst process.
if ("x86_64" IN_LIST DARLING_ARCHS)
	darling_guest_test(dyld_catalyst_version_checks ARCHS x86_64)
	set_property(TARGET dyld_catalyst_version_checks_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -Wl,-sectcreate,__DATA,__allow_alt_plat,${CMAKE_CURRENT_SOURCE_DIR}/dyld_catalyst_version_checks.m")
	list(GET DARLING_TEST_RUNNER 0 launcher)
	add_test(NAME dyld_catalyst_version_checks_forced_x86_64
		COMMAND ${launcher} shell /usr/bin/env DYLD_FORCE_PLATFORM=6
			/Volumes/SystemRoot$<TARGET_FILE:dyld_catalyst_version_checks_x86_64>)
	set_tests_properties(dyld_catalyst_version_checks_forced_x86_64 PROPERTIES TIMEOUT 120)
endif()

darling_guest_test(library_standard_folders)
darling_guest_test(contacts_change_history ARCHS x86_64 LIBRARIES Foundation Contacts)
# LaunchServices: the types of disk images (DiskImageMounter.app must be installed, it declares them)
if (COMPONENT_gui)
	darling_guest_test(disk_image_type_tags LIBRARIES CoreServices CoreFoundation)
endif()
# LaunchServices: the keyboard setup application (KeyboardSetupAssistant.app must be installed)
if (COMPONENT_gui)
	darling_guest_test(launchservices_keyboard_setup_assistant LIBRARIES AppKit)
endif()

darling_guest_test(photos_authorization LIBRARIES Foundation Photos)
# launchservicesd: requests with missing or wrong contents
darling_guest_test(launchservicesd_malformed_requests LIBRARIES CoreFoundation)

# LaunchServices: applications and documents named by relative paths, by open(1) and by the API
darling_guest_test(launchservices_open_relative_path LIBRARIES AppKit CoreServices)

# Which save operations leave an NSDocument edited and at its file.
darling_guest_test(appkit_document_save_copy ARCHS x86_64 i386 arm64 LIBRARIES AppKit)
# LaunchServices: items opened before launchservicesd has registered the applications, in a prefix of its own
set(first_lookups)
foreach (arch x86_64 i386)
	if (arch IN_LIST DARLING_ARCHS)
		add_darling_executable(launchservices_first_lookups_${arch} ARCHS ${arch} SOURCES launchservices_first_lookups.c)
		target_link_libraries(launchservices_first_lookups_${arch} CoreServices sqlite3)
		list(APPEND first_lookups $<TARGET_FILE:launchservices_first_lookups_${arch}>)
	endif()
endforeach()
add_test(NAME launchservices_first_start COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/../launchservices-first-start.sh darling ${first_lookups})
set_tests_properties(launchservices_first_start PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
# LaunchServices: the applications inside an application, and the types they declare
darling_guest_test(launchservices_nested_applications LIBRARIES CoreServices)
# LaunchServices: the kind of a file without an extension follows its Finder type
darling_guest_test(launchservices_kind_type_code ARC LIBRARIES Foundation CoreServices)
# File Manager: the startup volume as a classic program sees it (the parameter block calls exist only in the 32-bit interfaces)
darling_guest_test(file_manager_classic_volume ARCHS i386 LIBRARIES CoreServices)
# 68k programs for the classic launcher that need no window system (tests/m68k-classic), run through the darling of PATH
if (DARLING_PPC)
	foreach (fixture drvq1 gestalt68k1 macbin1 dcmp1 patchseg1 topmap1 unloadseg1 snddisp4 aevent1 dlgrec1 dlgstore1 dlgfilter1 ctlstore1 sndcalls1 pack1 dlgsel1)
		add_test(NAME classic_${fixture}_run COMMAND sh ${CMAKE_SOURCE_DIR}/tests/m68k-classic/run-fixture.sh
			${fixture} ${CMAKE_CURRENT_BINARY_DIR}/m68k/${fixture})
		set_tests_properties(classic_${fixture}_run PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endforeach()
	# more of them, which need no window system either; the rest of tests/m68k-classic is run by its run-all.sh
	foreach (fixture
		a5base1 adb1 async1 appfiles1 asyncfm1 blessed1 cdefpk1 centry1 copybounds1 cpal1 crsrvec1 cstack1 ctab24 cursres1 date1 dbgstr1 devmgr1
		devmgr2 devmgr3 errsnd1 fcache1 fcb1 fcbsc1 files1 fixconv1 fontfl1 fsp1 gmach1 gmenu1 gvp1 gworld1 heap32_1 help1 initpack1
		jswap1 launch1 lmq1 lowram1 lseg3 lseg5 mbar0 mbarlist1 meastext1 mem24 memfam1 memrealloc1 memutil1 menu1 menulist1 mmppc1
		mmppc2 mmppc3 mplock1 nm1 odoc1 onebit1 openapp1 openrf1 openwd1 osflags1 pal1 paramtext1 partition1 pbrec1 pixmap24 portrgn1 preload1 print1
		procinfo1 pt1 qderr1 qtmovie1 rec1 regs1 report1 reswrite1 rgn1 romver1 sane1 scrap1 screenclut1 scriptutil1 seghigh1 setvinfo1
		slotint1 slotvbl1 snd65 sndalign1 sndcmd1 sndrv1 sound1 strhandle1 strings1 strip1 swmmu1 sysfolder1 sysmap1 sysres1 tbutil1
		tedisp1 tejust1 tesel1 tm1 trace1 vbl1 vbltrap1 vblwait1 vinfo1 vols1 vpath1 vref1 vsize1)
		add_test(NAME classic_${fixture}_run COMMAND sh ${CMAKE_SOURCE_DIR}/tests/m68k-classic/run-fixture.sh
			${fixture} ${CMAKE_CURRENT_BINARY_DIR}/m68k/${fixture})
		set_tests_properties(classic_${fixture}_run PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endforeach()
	# and those that show windows: skipped without a display
	foreach (fixture
		callback1 carbon1 cdef0 cdef1 colordlg1 copybits1 cport1 cportmove1 ctlrec1 ctlvar1 dlgfont1 dlgitem1 dlgpk1 font1 gdev1
		getauxwin1 growclip1 killctl1 ldef0 lnew2 lowmem1 lseg1 lseg2 lseg4 pic32 portprocs1 qdmisc1 qtplay1 quitres1 rgncl1 rsrchook1 run2
		setwincolor1 showhide1 stdprocs1 tb1 wdefstore1 wdefstrip1 width1 widthcache1 winlist1 winrec1 wstorbits1 wstorport1)
		add_test(NAME classic_${fixture}_run COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh
			sh ${CMAKE_SOURCE_DIR}/tests/m68k-classic/run-fixture.sh ${fixture} ${CMAKE_CURRENT_BINARY_DIR}/m68k/${fixture})
		set_tests_properties(classic_${fixture}_run PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endforeach()
	# the Disk Driver over two attached floppy images, with 32-bit and 24-bit addressing: alone, since it counts the drives
	foreach (flags 0080 4000)
		add_test(NAME classic_floppy1_${flags}_run COMMAND sh ${CMAKE_SOURCE_DIR}/tests/m68k-classic/run-fixture.sh
			floppy1 ${CMAKE_CURRENT_BINARY_DIR}/m68k/floppy1-${flags})
		set_tests_properties(classic_floppy1_${flags}_run PROPERTIES TIMEOUT 400 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE
			ENVIRONMENT "SIZE_FLAGS=${flags}")
	endforeach()
	# the Standard File eject button over an attached floppy image: alone, since it counts the drives
	add_test(NAME classic_sfeject1_run COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh
		sh ${CMAKE_SOURCE_DIR}/tests/m68k-classic/run-fixture.sh sfeject1 ${CMAKE_CURRENT_BINARY_DIR}/m68k/sfeject1)
	set_tests_properties(classic_sfeject1_run PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
	add_test(NAME classic_scrap2_run COMMAND sh ${CMAKE_SOURCE_DIR}/tests/m68k-classic/scrap2/run.sh
		${CMAKE_CURRENT_BINARY_DIR}/m68k/scrap2)
	set_tests_properties(classic_scrap2_run PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
	# shuts the prefix down between two starts
	set_tests_properties(classic_macbin1_run PROPERTIES RUN_SERIAL TRUE)
	# the same own-file checks with a PEF program, on both PowerPC cores
	add_test(NAME cfm_macbinary_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_macbinary_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/macbinary-pef)
	set_tests_properties(cfm_macbinary_pef PROPERTIES TIMEOUT 600)
	add_test(NAME cfm_osa_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_osa_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/osa-pef)
	set_tests_properties(cfm_osa_pef PROPERTIES TIMEOUT 600)
	add_test(NAME cfm_upps_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_upps_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/upps-pef)
	set_tests_properties(cfm_upps_pef PROPERTIES TIMEOUT 600)
	# fragments at offsets of a data fork, named by cfrg 0: the launch, the disk locator, GetDiskFragment and UnmountVol
	add_test(NAME cfm_cfrgdisk_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_cfrgdisk_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/cfrgdisk-pef)
	set_tests_properties(cfm_cfrgdisk_pef PROPERTIES TIMEOUT 600)
	# import libraries in a program's own folder: the search, versions, initialization order, a weak one and GetSharedLibrary
	add_test(NAME cfm_applibs_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_applibs_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/applibs-pef)
	set_tests_properties(cfm_applibs_pef PROPERTIES TIMEOUT 600)
	# the MenuInfo records of an InterfaceLib program (PEF)
	add_test(NAME cfm_menus_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_menus_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/menus-pef)
	set_tests_properties(cfm_menus_pef PROPERTIES TIMEOUT 600)
	# windows and dialogs in storage of an InterfaceLib program (PEF)
	add_test(NAME cfm_winrecord_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_winrecord_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/winrecord-pef)
	set_tests_properties(cfm_winrecord_pef PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
	# the window list that an InterfaceLib program follows from LMGetWindowList through nextWindow (PEF)
	add_test(NAME cfm_winlist_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_winlist_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/winlist-pef)
	set_tests_properties(cfm_winlist_pef PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
	# the control, edit, list and item records of an InterfaceLib program, and the update events of its event filter (PEF)
	add_test(NAME cfm_ctlrecord_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_ctlrecord_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/ctlrecord-pef)
	set_tests_properties(cfm_ctlrecord_pef PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
	# a quit writes the resource files an InterfaceLib program left open, a crash writes nothing (PEF)
	add_test(NAME cfm_quitres_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_quit_res_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/quitres-pef)
	set_tests_properties(cfm_quitres_pef PROPERTIES TIMEOUT 900)
	add_test(NAME cfm_cwtitle_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_cwtitle_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/cwtitle-pef)
	set_tests_properties(cfm_cwtitle_pef PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
	add_test(NAME cfm_cforms_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_cforms_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/cforms-pef)
	set_tests_properties(cfm_cforms_pef PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
	# PEF code whose frame has a parameter area of 4 words calls a function of Darling that stores 8
	add_test(NAME cfm_shortframe_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_shortframe_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/shortframe-pef)
	set_tests_properties(cfm_shortframe_pef PROPERTIES TIMEOUT 600)
	# SANE in the 68K code of a PowerPC application (PEF)
	add_test(NAME cfm_sane68k_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_sane68k_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/sane68k-pef)
	set_tests_properties(cfm_sane68k_pef PROPERTIES TIMEOUT 600)
	# 68K code of a PowerPC application reads the globals that system initialization sets, and divides by one
	add_test(NAME cfm_lowmem68k_pef COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/tests/ppc-cfm/check_lowmem68k_pef.sh
		$<TARGET_FILE:make_pef_cfm_fixture> ${CMAKE_CURRENT_BINARY_DIR}/lowmem68k-pef)
	set_tests_properties(cfm_lowmem68k_pef PROPERTIES TIMEOUT 600)
	# CalcMenuSize on a menu record of the program's own
	add_test(NAME classic_menusize1_run COMMAND sh ${CMAKE_SOURCE_DIR}/tests/m68k-classic/run-fixture.sh
		menusize1 ${CMAKE_CURRENT_BINARY_DIR}/m68k/menusize1)
	set_tests_properties(classic_menusize1_run PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	# The standard menu definition, 'MDEF' 0, called by a program
	add_test(NAME classic_mdefstd1_run COMMAND sh ${CMAKE_SOURCE_DIR}/tests/m68k-classic/run-fixture.sh
		mdefstd1 ${CMAKE_CURRENT_BINARY_DIR}/m68k/mdefstd1)
	set_tests_properties(classic_mdefstd1_run PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
endif()

# Icon Services and NSWorkspace: icons from classic Mac resources and IIgs icon files
darling_guest_test(classic_file_icon LIBRARIES AppKit ApplicationServices CoreServices)
darling_guest_test(iigs_file_icon LIBRARIES AppKit ApplicationServices CoreServices)

# AE: the sender attributes of received Apple events
darling_guest_test(ae_sender_attributes LIBRARIES CoreServices CoreFoundation)
# For a moment each slice takes the Mach name of launchservicesd, which every process in the prefix looks up,
# so no other test may run at the same time.
foreach (arch IN ITEMS x86_64 i386 arm64)
	if (TEST ae_sender_attributes_${arch})
		set_tests_properties(ae_sender_attributes_${arch} PROPERTIES RUN_SERIAL TRUE)
	endif()
endforeach()

# AE calls the handlers of a program through the Mixed Mode Manager's converter of procedure pointers.
darling_guest_test(ae_handler_callable LIBRARIES CoreServices)
# AE: a receiver that has ended, for senders with and without a reply
darling_guest_test(ae_receiver_gone LIBRARIES CoreServices)
# Apple Event Manager: descriptors, lists, records and the built-in coercions
darling_guest_test(ae_descriptors LIBRARIES CoreServices)
darling_guest_test(coreservices_ae_dont_execute LIBRARIES CoreServices)
darling_guest_test(coreservices_seed_stubs ARCHS x86_64 i386 arm64 LIBRARIES CoreServices)

# The Resource Manager: the resource bit of the handles it keeps.
darling_guest_test(resource_handle_state LIBRARIES Carbon)
if (DARLING_PPC AND TARGET Carbon_ppc)
	darling_ppc_executable(resource_handle_state
		SOURCES resource_handle_state.c
		START_FILE crt1.10.5
		LIBRARIES Carbon system)
	add_custom_target(resource_handle_state_ppc_build ALL)
	add_dependencies(resource_handle_state_ppc_build resource_handle_state_ppc)
	add_test(NAME resource_handle_state_ppc COMMAND ${DARLING_TEST_RUNNER} "$<TARGET_PROPERTY:resource_handle_state_ppc,PPC_FILE>")
	set_tests_properties(resource_handle_state_ppc PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
endif()

# The Resource Manager: the Memory Manager's error after a lookup that gives a handle.
darling_guest_test(resource_manager_mem_error ARCHS i386 LIBRARIES CoreServices)
if (DARLING_PPC AND TARGET CoreServices_ppc)
	darling_ppc_executable(resource_manager_mem_error
		SOURCES resource_manager_mem_error.c
		START_FILE crt1.10.5
		LIBRARIES CoreServices system)
	add_custom_target(resource_manager_mem_error_ppc_build ALL)
	add_dependencies(resource_manager_mem_error_ppc_build resource_manager_mem_error_ppc)
	add_test(NAME resource_manager_mem_error_ppc COMMAND ${DARLING_TEST_RUNNER} "$<TARGET_PROPERTY:resource_manager_mem_error_ppc,PPC_FILE>")
	set_tests_properties(resource_manager_mem_error_ppc PROPERTIES TIMEOUT 240)
endif()

# HIServices: the element at a point of the screen, in the application that has the frontmost window there
darling_guest_test(accessibility_system_wide_position DISPLAY LIBRARIES AppKit ApplicationServices)
# Autosaving and closing keep a file that another program changed.
darling_guest_test(appkit_document_external_change ARCHS x86_64 i386 arm64 LIBRARIES AppKit)
darling_guest_test(appkit_document_failed_save ARCHS x86_64 i386 arm64 LIBRARIES AppKit)
# NSDocument's safe write; the library makes access() refuse
set(DYLIB_INSTALL_NAME "@executable_path/libappkit_document_safe_write_lib.dylib")
add_darling_library(appkit_document_safe_write_lib ${CMAKE_CURRENT_LIST_DIR}/appkit_document_safe_write_lib.c)
target_link_libraries(appkit_document_safe_write_lib system)
unset(DYLIB_INSTALL_NAME)
darling_guest_test(appkit_document_safe_write ARCHS x86_64 i386 arm64 LIBRARIES AppKit)
foreach (arch IN ITEMS x86_64 i386 arm64)
	if (TARGET appkit_document_safe_write_${arch})
		add_dependencies(appkit_document_safe_write_${arch} appkit_document_safe_write_lib)
	endif()
endforeach()
darling_guest_test(appkit_document_revert ARCHS x86_64 i386 arm64 LIBRARIES AppKit)
# CAMetalLayer: its frames show when OpenGL refuses a drawable's memory; the library makes the import fail. Metal is
# 64-bit only.
if ("x86_64" IN_LIST DARLING_ARCHS)
	set(source "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/quartzcore-metal-drawable-import-failure")
	set(DYLIB_INSTALL_NAME "@executable_path/libquartzcore_metal_import_failure_lib.dylib")
	set(DARLING_LIB_ARCHS x86_64)
	add_darling_library(quartzcore_metal_import_failure_lib "${source}-lib.c")
	target_link_libraries(quartzcore_metal_import_failure_lib system OpenGL)
	unset(DARLING_LIB_ARCHS)
	unset(DYLIB_INSTALL_NAME)
	set(target quartzcore_metal_drawable_import_failure_x86_64)
	add_darling_executable(${target} ARCHS x86_64 SOURCES "${source}.m")
	target_link_libraries(${target} system objc Foundation AppKit CoreGraphics Metal QuartzCore OpenGL
		quartzcore_metal_import_failure_lib)
	add_test(NAME ${target} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
endif()
darling_guest_test(appkit_document_undo_manager_ownership ARCHS x86_64 i386 arm64 LIBRARIES AppKit)

# LaunchServices: the accessibility ports that launchservicesd keeps
darling_guest_test(launchservices_accessibility_ports LIBRARIES CoreServices CoreFoundation)

# Carbon services and their Core Services and Application Services dependencies.
darling_guest_test(cb_services_ae LIBRARIES ApplicationServices)
darling_guest_test(cb_services_osservices ARCHS i386 LIBRARIES Carbon CoreServices Security AudioToolbox)
darling_guest_test(cb_services_carbon ARCHS i386 LIBRARIES Carbon)
darling_guest_test(cb_services_nsl_dialog DISPLAY ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_url_access ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_navigation_set_location DISPLAY ARCHS i386 LIBRARIES Carbon objc)
darling_guest_test(cb_services_content LIBRARIES ApplicationServices)
darling_guest_test(cb_services_web LIBRARIES CoreServices CFNetwork WebServicesCore)
darling_guest_test(cb_services_symbols LIBRARIES CoreServices)

# HIServices: the encoding of accessibility messages between processes
darling_guest_test(accessibility_codec LIBRARIES ApplicationServices CoreFoundation)

# HIServices: user info of notifications, whether anybody observes them, and elements that are destroyed
darling_guest_test(accessibility_observers LIBRARIES ApplicationServices CoreFoundation)

# HIToolbox: the classic launcher's wait for a new event
darling_guest_test(carbon_wait_for_new_event LIBRARIES Carbon)
darling_guest_test(carbon_window_dispose_events DISPLAY ARCHS i386 LIBRARIES Carbon)
# The Text Encoding Converter and the Unicode bases of the versions of the standard
darling_guest_test(carbon_tec_unicode_versions LIBRARIES Carbon)
# The same for the meta-encoding kTextEncodingMacUnicode
darling_guest_test(carbon_tec_mac_unicode LIBRARIES Carbon)
# Encodings of Mac scripts other than Roman, and of other systems
darling_guest_test(carbon_tec_mac_scripts LIBRARIES Carbon)
if (DARLING_PPC AND TARGET Carbon_ppc)
	darling_ppc_executable(carbon_tec_mac_unicode
		SOURCES carbon_tec_mac_unicode.c
		START_FILE crt1.10.5
		LIBRARIES Carbon CoreServices system)
	add_custom_target(carbon_tec_mac_unicode_ppc_build ALL)
	add_dependencies(carbon_tec_mac_unicode_ppc_build carbon_tec_mac_unicode_ppc)
	add_test(NAME carbon_tec_mac_unicode_ppc COMMAND ${DARLING_TEST_RUNNER} "$<TARGET_PROPERTY:carbon_tec_mac_unicode_ppc,PPC_FILE>")
	set_tests_properties(carbon_tec_mac_unicode_ppc PROPERTIES TIMEOUT 240)
endif()
# Internet Config; registers a throw-away application for a URL scheme of its own
darling_guest_test(internetconfig LIBRARIES Cocoa ApplicationServices CoreServices)
foreach (target internetconfig_x86_64 internetconfig_i386)
	if (TARGET ${target})
		# InternetConfig.h names its preference keys as Pascal string literals
		target_compile_options(${target} PRIVATE -fpascal-strings)
	endif()
endforeach()

# Carbon HIToolbox public API tests
set(carbon_hi_tests carbon_hiobject carbon_hiarchive carbon_hishape_clip carbon_hitextutils)
set(carbon_hi_display_tests carbon_hiview_apis carbon_higeometry carbon_hitoolbar carbon_hievent_tracking
	carbon_himacwindows carbon_himlte carbon_hiview_controls carbon_hievent_accessibility carbon_macapplication)
foreach(name IN LISTS carbon_hi_tests)
	darling_guest_test(${name} ARCHS i386 LIBRARIES Carbon CoreFoundation CoreGraphics)
endforeach()
foreach(name IN LISTS carbon_hi_display_tests)
	darling_guest_test(${name} DISPLAY ARCHS i386 LIBRARIES Carbon CoreFoundation CoreGraphics)
endforeach()
# The accessibility elements of the Data Browser, of an HIObject and of AppKit's place in HIServices, in one process
darling_guest_test(carbon_accessibility_providers DISPLAY ARCHS i386 LIBRARIES Carbon CoreFoundation)
darling_guest_test(carbon_hievent_core DISPLAY ARCHS i386 x86_64 LIBRARIES Carbon CoreFoundation)
darling_guest_test(carbon_hiview_exports ARCHS i386 LIBRARIES Carbon)
foreach(name IN LISTS carbon_hi_tests carbon_hi_display_tests)
	if (TARGET ${name}_i386)
		target_sources(${name}_i386 PRIVATE carbon_hiview_check.h)
		target_compile_definitions(${name}_i386 PRIVATE DARLING=1)
	endif()
endforeach()
foreach(arch IN ITEMS i386 x86_64)
	if (TARGET carbon_hievent_core_${arch})
		target_sources(carbon_hievent_core_${arch} PRIVATE carbon_hiview_check.h)
	endif()
endforeach()

# HIServices: a process that answers accessibility requests
darling_guest_test(accessibility_server LIBRARIES ApplicationServices CoreServices CoreFoundation)

# HIServices: a callback that releases its observer is not called again
darling_guest_test(accessibility_observer_released LIBRARIES ApplicationServices CoreFoundation)

# HIServices: accessibility requests to other processes
darling_guest_test(accessibility_requests LIBRARIES ApplicationServices CoreServices CoreFoundation)

# HIServices: whether the process is trusted, which is so if it can post input
darling_guest_test(accessibility_trusted DISPLAY LIBRARIES ApplicationServices CoreFoundation)

# Carbon Scrap Manager over the clipboard of a second process.
darling_guest_test(classic_foreign_scrap ARCHS i386 LIBRARIES Carbon AppKit)
if (TEST classic_foreign_scrap_i386)
	set_tests_properties(classic_foreign_scrap_i386 PROPERTIES RUN_SERIAL TRUE)
endif ()

# CoreGraphics offers a lazy UTF-8 view to native clipboard clients.
darling_guest_test(coregraphics_legacy_selection LIBRARIES CoreGraphics CoreFoundation)
foreach (arch IN ITEMS x86_64 i386)
	if (TEST coregraphics_legacy_selection_${arch})
		set_tests_properties(coregraphics_legacy_selection_${arch} PROPERTIES RUN_SERIAL TRUE)
	endif ()
endforeach ()

# HIToolbox: a window has at most one activate event waiting for the program
darling_guest_test(classic_activate_events DISPLAY ARCHS i386 LIBRARIES Carbon)

# QuickDraw: a port that draws into a BitMap of the program is not reported as changed until its own bits are back
darling_guest_test(qd_redirected_port_flush DISPLAY ARCHS i386 LIBRARIES Carbon)

# QuickDraw: a palette change of the screen composes the windows of a classic program again
darling_guest_test(qd_palette_recompose DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET qd_palette_recompose_i386)
	# SetDepth changes the screen only for a program linked against an SDK before 10.6
	target_link_options(qd_palette_recompose_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()

# truncl() and the other long double rounding functions, also the sign of a zero result
darling_guest_test(libm_rounding_signs ARCHS x86_64 i386 arm64 LIBRARIES system)

# pow(), powf(), powl() and the vForce and vfp forms: the sign of a power of a negative number
darling_guest_test(libm_pow_signs ARCHS x86_64 i386 arm64 LIBRARIES Accelerate)
if (DARLING_PPC AND TARGET Accelerate_ppc)
	darling_ppc_executable(libm_pow_signs_ppc
		SOURCES libm_pow_signs.c
		START_FILE crt1.10.5
		# above the lowest address that Linux allows by default (vm.mmap_min_addr)
		LINK_OPTIONS -pagezero_size 0x10000
		LIBRARIES Accelerate system)
	add_custom_target(libm_pow_signs_ppc_build ALL)
	add_dependencies(libm_pow_signs_ppc_build libm_pow_signs_ppc_ppc)
	add_test(NAME libm_pow_signs_ppc COMMAND ${DARLING_TEST_RUNNER} "$<TARGET_PROPERTY:libm_pow_signs_ppc_ppc,PPC_FILE>")
	set_tests_properties(libm_pow_signs_ppc PROPERTIES TIMEOUT 240)
endif()

# Foundation: decoding an archive leaves nothing behind when the pool around it is drained
darling_guest_test(foundation_unarchive_memory ARCHS x86_64 i386 arm64 LIBRARIES Foundation)
if (DARLING_PPC AND TARGET Foundation_ppc)
	# The headers from the copies that GCC reads (darling_ppc_mirror)
	darling_ppc_executable(foundation_unarchive_memory_ppc
		SOURCES foundation_unarchive_memory.m
		INCLUDE_DIRECTORIES
			"${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation/include"
			"${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror/corefoundation/include"
		START_FILE crt1.10.5
		LIBRARIES Foundation CoreFoundation objc system)
	add_dependencies(foundation_unarchive_memory_ppc_ppc foundation_ppc_mirror_target cf_ppc_mirror)
	add_custom_target(foundation_unarchive_memory_ppc_build ALL)
	add_dependencies(foundation_unarchive_memory_ppc_build foundation_unarchive_memory_ppc_ppc)
	add_test(NAME foundation_unarchive_memory_ppc COMMAND ${DARLING_TEST_RUNNER} "$<TARGET_PROPERTY:foundation_unarchive_memory_ppc_ppc,PPC_FILE>")
	set_tests_properties(foundation_unarchive_memory_ppc PROPERTIES TIMEOUT 240)
endif()

# QuickDraw: a row length the program stores in the pixel map of an offscreen world
darling_guest_test(qd_gworld_row_bytes ARCHS i386 LIBRARIES Carbon)
darling_guest_test(qd_text_synthetic_bold ARCHS i386 ppc LIBRARIES Carbon)
darling_guest_test(qd_gworld_depth_zero_origin ARCHS i386 ppc LIBRARIES ApplicationServices)
darling_guest_test(qd_default_palette_port ARCHS i386 ppc LIBRARIES Carbon)
darling_guest_test(qd_pixpat_palette_entries DISPLAY ARCHS i386 ppc LIBRARIES Carbon)

# QuickDraw: a pixel map stored in the portPixMap field of a port
darling_guest_test(qd_port_pixmap_field DISPLAY ARCHS i386 LIBRARIES Carbon)
# the same from a 68k program, with 32-bit and with 24-bit addresses; it makes a window, so it needs a display
if (DARLING_PPC)
	foreach (flags 0080 4000)
		add_test(NAME classic_portmap1_${flags}_run COMMAND sh -c "test -n \"$DISPLAY$WAYLAND_DISPLAY\" || exit 77; SIZE_FLAGS=${flags} exec sh \"$0\" portmap1 \"$1\""
			${CMAKE_SOURCE_DIR}/tests/m68k-classic/run-fixture.sh ${CMAKE_CURRENT_BINARY_DIR}/m68k/portmap1-${flags})
		set_tests_properties(classic_portmap1_${flags}_run PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endforeach()
	# Standard File: a folder name wider than its box stays inside the box
	add_test(NAME classic_sfname1_run COMMAND sh -c "test -n \"$DISPLAY$WAYLAND_DISPLAY\" || exit 77; exec bash \"$0\" \"$1\""
		${CMAKE_SOURCE_DIR}/tests/m68k-classic/sfname1/run.sh ${CMAKE_CURRENT_BINARY_DIR}/m68k/sfname1)
	set_tests_properties(classic_sfname1_run PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
endif()

# QuickDraw: what a picture records of CopyBits
darling_guest_test(qd_picture_bitmap_copy ARCHS i386 LIBRARIES Carbon)
darling_guest_test(qd_picture_reserved ARCHS i386 LIBRARIES Carbon)
# DrawPicture with packed rows longer or shorter than the row
darling_guest_test(qd_picture_row_length ARCHS i386 LIBRARIES Carbon)

# QuickDraw: SetPortBits on a GrafPort the program opened
darling_guest_test(qd_set_port_bits ARCHS i386 LIBRARIES Carbon)

# A program file that stands for a MacBinary file the program was started from
darling_guest_test(file_manager_program_content ARCHS i386 LIBRARIES Carbon)

# QuickDraw: CopyBits under complex regions, scaled and overlapping
darling_guest_test(qd_copybits_clip_scale ARCHS i386 LIBRARIES Carbon)

# HIToolbox: the last selected window stays active whenever the window system reports the focus
darling_guest_test(carbon_select_window_focus DISPLAY LIBRARIES Carbon)

# These check which of their windows is active, which a window that another test opens on the same display takes away.
foreach (test IN ITEMS classic_activate_events_i386 carbon_select_window_focus_x86_64 carbon_select_window_focus_i386)
	if (TEST ${test})
		set_tests_properties(${test} PROPERTIES RUN_SERIAL TRUE)
	endif()
endforeach()

# HIToolbox: the four substitution strings of the Dialog Manager
darling_guest_test(carbon_param_text ARCHS i386 LIBRARIES Carbon)

# HIToolbox: the default button of a dialog, outlined for a classic program and in the default look for another
darling_guest_test(carbon_dialog_default_button DISPLAY ARCHS i386 LIBRARIES Carbon)

# OpenGL: a surface that one context rendered into, taken as a texture by a context of another device
darling_guest_test(cgl_iosurface_other_device DISPLAY LIBRARIES AppKit OpenGL IOSurface)
# OpenGL: what QuartzCore asks about the host's OpenGL, whatever a context's profile reports
darling_guest_test(cgl_host_extension DISPLAY LIBRARIES OpenGL)
# HIToolbox: a window that changes size keeps what was drawn in it
darling_guest_test(carbon_window_resize DISPLAY ARCHS i386 LIBRARIES Carbon)
# HIToolbox: the content of a window that is shown is painted without any drawing of the program
darling_guest_test(carbon_window_background DISPLAY LIBRARIES Carbon)

# HIToolbox: the content color of a dialog and an alert from their color tables
darling_guest_test(carbon_dialog_color_table DISPLAY ARCHS i386 LIBRARIES Carbon)

# HIToolbox: the first edit text item of a dialog that is first shown has no selection
darling_guest_test(carbon_dialog_first_selection DISPLAY ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_dialog_text_record DISPLAY ARCHS i386 LIBRARIES Carbon)
# Dialog Manager: the update events that ModalDialog gives an event filter function
darling_guest_test(carbon_dialog_filter_updates DISPLAY ARCHS i386 LIBRARIES Carbon)

darling_guest_test(carbon_cb_dialogs DISPLAY ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_controls DISPLAY ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_control_definitions DISPLAY ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_menus DISPLAY ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_appearance DISPLAY ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_textedit ARCHS i386 LIBRARIES Carbon)
# TextEdit: the height of a range of lines
darling_guest_test(carbon_te_get_height DISPLAY ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_upps ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_drag ARCHS i386 LIBRARIES Carbon ApplicationServices)
darling_guest_test(carbon_cb_events ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_keyboards DISPLAY ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_lists DISPLAY ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_machelp DISPLAY ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_tsmte DISPLAY ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_text_services ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_translation ARCHS i386 LIBRARIES Carbon)
darling_guest_test(carbon_cb_type_select ARCHS i386 LIBRARIES Carbon)

# The same programs as PowerPC ones (built with the other Carbon window tests below)
set(carbon_api_tests carbon_param_text ${carbon_hi_tests} ${carbon_hi_display_tests} carbon_hievent_core carbon_hiview_exports
	carbon_cb_dialogs carbon_cb_controls carbon_cb_control_definitions carbon_cb_menus carbon_cb_appearance
	carbon_cb_textedit carbon_cb_upps carbon_cb_drag carbon_cb_events carbon_cb_keyboards carbon_cb_lists
	carbon_cb_machelp carbon_cb_tsmte carbon_cb_text_services carbon_cb_translation carbon_cb_type_select)
darling_guest_test(qd_color_tables ARCHS i386 LIBRARIES Carbon)
# QuickDraw: a copy of many colors to an indexed pixel map takes no seconds
darling_guest_test(qd_copybits_colors ARCHS i386 LIBRARIES Carbon)
# QuickDraw: the width of 9 point Monaco
darling_guest_test(qd_monaco_advance ARCHS i386 LIBRARIES Carbon)
# QuickDraw: null and return have no width and are not drawn
darling_guest_test(qd_text_control_codes ARCHS i386 LIBRARIES ApplicationServices)
# QuickDraw: dimmed text in the grayishTextOr mode
darling_guest_test(qd_text_grayish ARCHS i386 ppc LIBRARIES ApplicationServices)
foreach (arch IN ITEMS i386 ppc)
	if (TARGET qd_text_grayish_${arch})
		target_compile_options(qd_text_grayish_${arch} PRIVATE -fpascal-strings)
	endif()
endforeach()
# QuickDraw: the colors of an indexed screen follow the palette of the front window, else the application's default one
darling_guest_test(qd_window_palette DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET qd_window_palette_i386)
	# the 8-bit screen is offered to programs linked against an SDK before 10.6
	target_link_options(qd_window_palette_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()
darling_guest_test(qd_palette_update_events DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET qd_palette_update_events_i386)
	# the 8-bit screen is offered to programs linked against an SDK before 10.6
	target_link_options(qd_palette_update_events_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()

# QuickDraw: the pixel values in the port record are the ones drawn with
darling_guest_test(qd_port_pixel_value DISPLAY ARCHS i386 LIBRARIES Carbon)

# QuickDraw: worlds made with noNewDevice, and AnimatePalette on the screen of 256 colors
foreach (test IN ITEMS qd_gworld_no_new_device qd_animate_palette_batch qd_animated_entry_held qd_copybits_palette_entries)
	darling_guest_test(${test} DISPLAY ARCHS i386 LIBRARIES Carbon)
	if (TARGET ${test}_i386)
		# SetDepth is declared for SDKs before 10.6
		target_link_options(${test}_i386 PRIVATE -Wl,-sdk_version,10.5)
	endif ()
endforeach ()

# HIToolbox: each line of a TextEdit record with styles has its own height
darling_guest_test(carbon_te_line_heights ARCHS i386 LIBRARIES Carbon)
# HIToolbox: TETextBox erases its box
darling_guest_test(carbon_te_text_box_erases ARCHS i386 LIBRARIES Carbon)

# QuickDraw: the Boolean source modes combine the pixel values of indexed maps
darling_guest_test(qd_copybits_boolean_indexed ARCHS i386 LIBRARIES ApplicationServices)

# HIToolbox: the classic Event Manager (posted events, their times, masks, high-level events)
darling_guest_test(classic_event_manager DISPLAY ARCHS i386 LIBRARIES Carbon)

# Carbon: the windows are stacked as the window list has them; tests/carbon-window-list-order.sh looks at the screen
darling_guest_test(carbon_window_list_order DISPLAY ARCHS i386 LIBRARIES Carbon)

# HIToolbox: the update region of a window whose port has another origin
darling_guest_test(carbon_window_update_origin DISPLAY ARCHS i386 LIBRARIES Carbon)

# Carbon: a window has the frame of the program's own window definition; tests/carbon-window-own-definition.sh looks and clicks
darling_guest_test(carbon_window_own_definition DISPLAY ARCHS i386 LIBRARIES Carbon)

# A push button title on the classic screen is bounded by the control, not by the theme's label rectangle.
darling_guest_test(classic_screen_button_title DISPLAY ARCHS i386 LIBRARIES Carbon)

# The look of the controls on the classic screen: Automatic, Classic and Modern
darling_guest_test(classic_control_look DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET classic_control_look_i386)
	# as the programs of the classic launcher: the display memory has the depth that SetDepth gives it
	target_link_options(classic_control_look_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()

# The classic screen finds white and black in the color table that the program gave it
darling_guest_test(classic_screen_table_colors DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET classic_screen_table_colors_i386)
	# SetDepth changes the screen only for a program linked against an SDK before 10.6
	target_link_options(classic_screen_table_colors_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()

# The classic screen at another size, with pixels that are not square, and with square corners
darling_guest_test(classic_screen_mode DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET classic_screen_mode_i386)
	# SetDepth changes the screen only for a program linked against an SDK before 10.6
	target_link_options(classic_screen_mode_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()

# What a program writes into the screen on both sides of a window leaves what that window drew
darling_guest_test(classic_screen_writes_around_window DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET classic_screen_writes_around_window_i386)
	# SetDepth changes the screen only for a program linked against an SDK before 10.6
	target_link_options(classic_screen_writes_around_window_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()

# A window with a definition function of the program's own keeps its pixels while the window behind it is painted
darling_guest_test(classic_screen_definition_over_window DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET classic_screen_definition_over_window_i386)
	# as the programs of the classic launcher: linked against an SDK before 10.6, so the display's memory is what it shows
	target_link_options(classic_screen_definition_over_window_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()

# SizeWindow keeps the pixels of a window at every depth of the classic screen
darling_guest_test(classic_window_resize_pixels DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET classic_window_resize_pixels_i386)
	# SetDepth changes the screen only for a program linked against an SDK before 10.6
	target_link_options(classic_window_resize_pixels_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()

# The Apple event of the launch of a classic program waits while the program runs a modal dialog
darling_guest_test(classic_modal_dialog_apple_event DISPLAY ARCHS i386 LIBRARIES Carbon)

# QuickDraw: a copy into a window's portBits above the window, with the window system's windows and on the classic screen
darling_guest_test(classic_screen_copybits_above_window DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET classic_screen_copybits_above_window_i386)
	# as the programs of the classic launcher: linked against an SDK before 10.6, so the display's memory is what it shows
	target_link_options(classic_screen_copybits_above_window_i386 PRIVATE -Wl,-sdk_version,10.5)
	add_test(NAME classic_screen_copybits_above_window_classic_i386
		COMMAND /usr/bin/sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:classic_screen_copybits_above_window_i386> classic)
endif()

# HIToolbox: a window that comes in front on the classic screen has its own background
darling_guest_test(classic_screen_dialog DISPLAY ARCHS i386 LIBRARIES Carbon)
# HIToolbox: the clip region of the window's port limits what the controls and TextEdit draw
darling_guest_test(hitoolbox_control_port_clip DISPLAY ARCHS i386 LIBRARIES Carbon)
# HIToolbox: the lines of DrawGrowIcon are where the scroll bars have their border
darling_guest_test(classic_screen_grow_icon_lines DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET classic_screen_grow_icon_lines_i386)
	target_link_options(classic_screen_grow_icon_lines_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()
# HIToolbox: the title of a disabled menu is dimmed on the classic screen
darling_guest_test(classic_screen_disabled_title DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET classic_screen_disabled_title_i386)
	# the screen has a base address for a program linked against an SDK before 10.6
	target_link_options(classic_screen_disabled_title_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()
# HIToolbox: the icons of menu items
darling_guest_test(carbon_menu_item_icons DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET carbon_menu_item_icons_i386)
	target_link_options(carbon_menu_item_icons_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()
# HIToolbox: the style of menu items
darling_guest_test(carbon_menu_item_styles DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET carbon_menu_item_styles_i386)
	target_link_options(carbon_menu_item_styles_i386 PRIVATE -Wl,-sdk_version,10.5)
	target_compile_options(carbon_menu_item_styles_i386 PRIVATE -fpascal-strings)
endif()
# HIToolbox: color icons, icon suites, IconRefs and images of menu items
darling_guest_test(carbon_menu_item_color_icons DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET carbon_menu_item_color_icons_i386)
	target_link_options(carbon_menu_item_color_icons_i386 PRIVATE -Wl,-sdk_version,10.5)
	target_compile_options(carbon_menu_item_color_icons_i386 PRIVATE -fpascal-strings)
endif()
# HIToolbox: a menu that a definition procedure of the application draws hides what is under it
darling_guest_test(classic_screen_menu_definition_pixels DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET classic_screen_menu_definition_pixels_i386)
	# the screen has a base address for a program linked against an SDK before 10.6
	target_link_options(classic_screen_menu_definition_pixels_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()
# HIToolbox: the body of a scroll bar has one colour on a screen of 256 colours
darling_guest_test(carbon_scroll_bar_8bit DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET carbon_scroll_bar_8bit_i386)
	target_link_options(carbon_scroll_bar_8bit_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()
# HIToolbox: what a control draws with QuickDraw is kept on a screen of 256 colours
darling_guest_test(carbon_control_draw_8bit DISPLAY ARCHS i386 LIBRARIES Carbon)
if (TARGET carbon_control_draw_8bit_i386)
	target_link_options(carbon_control_draw_8bit_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()
darling_guest_test(classic_unexpected_quit DISPLAY)
if (TARGET classic_screen_dialog_i386)
	target_link_options(classic_screen_dialog_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()

# The order of tool windows and documents on the classic screen is the program's
darling_guest_test(classic_screen_tool_window_order DISPLAY ARCHS i386 LIBRARIES Carbon)

# The window and menu titles of these programs are Pascal string literals
foreach (test classic_modal_dialog_apple_event classic_screen_definition_over_window classic_screen_disabled_title
		classic_screen_tool_window_order classic_screen_writes_around_window)
	if (TARGET ${test}_i386)
		target_compile_options(${test}_i386 PRIVATE -fpascal-strings)
	endif()
endforeach()

# HIToolbox: NewControl with the classic definition IDs, and the auxiliary control record
darling_guest_test(hitoolbox_classic_controls DISPLAY ARCHS i386 LIBRARIES Carbon)

# File Manager, SystemConfiguration and HIToolbox calls that 64-bit applications import
darling_guest_test(carboncore_flush_volume ARCHS x86_64 i386 LIBRARIES CoreServices CoreFoundation)
darling_guest_test(systemconfiguration_console_user_key ARCHS x86_64 i386 LIBRARIES SystemConfiguration CoreFoundation)
darling_guest_test(hitoolbox_search_window ARCHS x86_64 i386 LIBRARIES Carbon CoreFoundation)

# UIFoundation: NSLayoutManager lays out bidirectional text in display order
darling_guest_test(uifoundation_bidi_layout DISPLAY LIBRARIES AppKit)
darling_guest_test(uifoundation_layoutmanager_glyph_location DISPLAY LIBRARIES AppKit)
darling_guest_test(uifoundation_indent_measurement DISPLAY LIBRARIES AppKit)
darling_guest_test(uifoundation_used_rect_extra_line DISPLAY LIBRARIES AppKit)
darling_guest_test(uifoundation_justified_last_line DISPLAY LIBRARIES AppKit)
darling_guest_test(uifoundation_rtl_trailing_space DISPLAY LIBRARIES AppKit)
darling_guest_test(appkit_label_text_overhang DISPLAY LIBRARIES AppKit)
darling_guest_test(uifoundation_justified_bidi DISPLAY LIBRARIES AppKit)
darling_guest_test(uifoundation_emoji_sequences DISPLAY TEST_FONTS LIBRARIES AppKit)
# UIFoundation: the scripting properties of NSTextStorage
darling_guest_test(uifoundation_text_storage_scripting LIBRARIES AppKit)
darling_guest_test(uifoundation_layoutmanager_background_runs DISPLAY LIBRARIES AppKit)
darling_guest_test(uifoundation_script_shaping DISPLAY LIBRARIES AppKit)
# UIFoundation: the flow layout keeps three private options that lay out nothing
darling_guest_test(uifoundation_flow_layout_options DISPLAY LIBRARIES AppKit)
darling_guest_test(uifoundation_paragraph_style_coding LIBRARIES AppKit)
darling_guest_test(uifoundation_writing_direction DISPLAY LIBRARIES AppKit)

# HIToolbox: the colors and metrics of Carbon menus as HITheme draws and reports them
darling_guest_test(carbon_menu_look LIBRARIES Carbon)

# HIToolbox: the CoreGraphics events of the process reach the Carbon event loop; pop-up menus; where the windows are put
set(carbon_window_tests carbon_cgevent_stream carbon_popup_quick_click carbon_window_placement carbon_menus_same_id carbon_menu_keys_after carbon_key_events
	carbon_window_focus carbon_menu_empty_bar_click carbon_window_screen_edge)
darling_guest_test(carbon_cgevent_stream LIBRARIES Carbon ApplicationServices CoreFoundation)
darling_guest_test(carbon_acquire_matching_cgevent ARCHS x86_64 i386 arm64 LIBRARIES Carbon)
darling_guest_test(carbon_popup_quick_click DISPLAY LIBRARIES Carbon)
darling_guest_test(carbon_window_placement DISPLAY LIBRARIES Carbon)
darling_guest_test(carbon_menus_same_id DISPLAY LIBRARIES Carbon)
darling_guest_test(carbon_menu_keys_after DISPLAY LIBRARIES Carbon)
darling_guest_test(carbon_key_events DISPLAY LIBRARIES Carbon)
darling_guest_test(carbon_window_focus DISPLAY LIBRARIES Carbon)
darling_guest_test(carbon_menu_empty_bar_click DISPLAY LIBRARIES Carbon)
# Windows that touch the screen or lie past it
darling_guest_test(carbon_window_screen_edge DISPLAY LIBRARIES Carbon)
# File dialogs leave no panels behind in a program that gets its events from the Carbon Event Manager
darling_guest_test(carbon_file_dialog_memory DISPLAY ARCHS i386 LIBRARIES Carbon objc)
# The menu bar hidden and shown again leaves the active window and the keys; Carbon windows are 32-bit only
darling_guest_test(carbon_menu_bar_focus DISPLAY ARCHS i386 LIBRARIES Carbon)
list(APPEND carbon_window_tests carbon_menu_bar_focus)
# The Close command of the standard application handler
darling_guest_test(carbon_command_close DISPLAY ARCHS i386 LIBRARIES Carbon)
list(APPEND carbon_window_tests carbon_command_close)
# Drawing, windows, menus and controls leave nothing on the heap of a program without an autorelease pool
darling_guest_test(carbon_drawing_memory DISPLAY ARCHS i386 LIBRARIES Carbon)
list(APPEND carbon_window_tests carbon_drawing_memory)
# The run loop sources of a program that posts an event on each turn of its event loop
darling_guest_test(carbon_event_post_run_loop_sources DISPLAY LIBRARIES Carbon)
list(APPEND carbon_window_tests carbon_event_post_run_loop_sources)
if (DARLING_PPC AND TARGET Carbon_ppc)
	foreach (name IN LISTS carbon_window_tests carbon_api_tests)
		darling_ppc_executable(${name}
			SOURCES ${name}.c
			START_FILE crt1.10.5
			LIBRARIES Carbon system)
		add_custom_target(${name}_ppc_build ALL)
		add_dependencies(${name}_ppc_build ${name}_ppc)
		set(runner ${DARLING_TEST_RUNNER})
		if (NOT name STREQUAL carbon_cgevent_stream)
			set(runner sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER})
		endif()
		add_test(NAME ${name}_ppc COMMAND ${runner} "$<TARGET_PROPERTY:${name}_ppc,PPC_FILE>")
		set_tests_properties(${name}_ppc PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
	endforeach()
endif()
# The two with windows click and drag on the screen, which another test's window on the same display would get
foreach (name IN ITEMS carbon_popup_quick_click carbon_window_placement carbon_menus_same_id
		carbon_menu_keys_after carbon_key_events carbon_window_focus carbon_menu_bar_focus carbon_menu_empty_bar_click
		carbon_command_close carbon_drawing_memory)
	foreach (arch IN ITEMS x86_64 i386 ppc)
		if (TEST ${name}_${arch})
			set_tests_properties(${name}_${arch} PROPERTIES RUN_SERIAL TRUE)
		endif()
	endforeach()
endforeach()

# HIToolbox: a floating window stays in front of the documents that are shown after it
if ("i386" IN_LIST DARLING_ARCHS)
	add_darling_executable(carbon_floating_over_documents_i386 ARCHS i386 SOURCES carbon_floating_over_documents.c)
	target_link_libraries(carbon_floating_over_documents_i386 Carbon)
	add_test(NAME carbon_floating_over_documents_i386 COMMAND /bin/bash
		${CMAKE_CURRENT_SOURCE_DIR}/../carbon_floating_over_documents_session.sh
		${DARLING_TEST_RUNNER} $<TARGET_FILE:carbon_floating_over_documents_i386>)
	set_tests_properties(carbon_floating_over_documents_i386 PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endif()

# The model names among the hw sysctls
darling_guest_test(sysctl_hw_product)

# CoreFoundation's functions on mutable strings that aren't its own; stripping combining marks and diacritics
darling_guest_test(cfstring_custom_mutable LIBRARIES Foundation)
darling_guest_test(cfstring_strip_marks LIBRARIES Foundation)

# kevent() with a wait of less than a millisecond in a process with many kqueues
darling_guest_test(kevent_short_wait_many)

# -[NSProcessInfo isMacCatalystApp] in a macOS process and in one that dyld makes a Mac Catalyst process
darling_guest_test(processinfo_mac_catalyst)
if ("x86_64" IN_LIST DARLING_ARCHS)
	set_property(TARGET processinfo_mac_catalyst_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -Wl,-sectcreate,__DATA,__allow_alt_plat,${CMAKE_CURRENT_SOURCE_DIR}/processinfo_mac_catalyst.m")
	list(GET DARLING_TEST_RUNNER 0 launcher)
	add_test(NAME processinfo_mac_catalyst_forced_x86_64
		COMMAND ${launcher} shell /usr/bin/env DYLD_FORCE_PLATFORM=6
			/Volumes/SystemRoot$<TARGET_FILE:processinfo_mac_catalyst_x86_64>)
	set_tests_properties(processinfo_mac_catalyst_forced_x86_64 PROPERTIES TIMEOUT 120)
endif()

# HIToolbox: the classic Window Manager of 32-bit programs
darling_guest_test(classic_window_manager DISPLAY ARCHS i386 LIBRARIES Carbon)

# QuartzCore
foreach (name IN ITEMS autoresizing contents_center contents_rect corner_radius_clip property_types
		remote_context_zero_bounds remote_layer_frame_memory sublayers_nil sublayer_transform_clip transformed_frame)
	darling_guest_test(quartzcore_${name} DISPLAY LIBRARIES QuartzCore CoreGraphics CoreFoundation IOSurface OpenGL AppKit)
endforeach()
darling_guest_test(quartzcore_shape_layer_render LIBRARIES QuartzCore CoreGraphics CoreFoundation)
darling_guest_test(quartzcore_render_in_context_flipped LIBRARIES QuartzCore CoreGraphics CoreFoundation)

# libsystem_kernel: attributes kept in AppleDouble files
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	foreach (name IN ITEMS xattr_appledouble xattr_overflow_hidden)
		set(target ${name}_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/${name}.c")
		target_link_libraries(${target} CoreServices)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endforeach()

if (DARLING_PPC AND TARGET CoreServices_ppc)
	foreach (name IN ITEMS xattr_appledouble xattr_overflow_hidden)
		darling_ppc_executable(${name}
			SOURCES ${name}.c
			START_FILE crt1.10.5
			LIBRARIES CoreServices system)
		add_custom_target(${name}_ppc_build ALL)
		add_dependencies(${name}_ppc_build ${name}_ppc)
		add_test(NAME ${name}_ppc COMMAND ${DARLING_TEST_RUNNER} "$<TARGET_PROPERTY:${name}_ppc,PPC_FILE>")
		set_tests_properties(${name}_ppc PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endforeach()
endif()

# libsystem_kernel: what holds overflowed attributes is no part of a signed bundle
list(GET DARLING_TEST_RUNNER 0 xattr_test_launcher)
add_test(NAME xattr_overflow_signature COMMAND ${xattr_test_launcher} shell /bin/sh
	/Volumes/SystemRoot${CMAKE_SOURCE_DIR}/tests/xattr-overflow-signature.sh)
set_tests_properties(xattr_overflow_signature PROPERTIES TIMEOUT 120)

# The files of Apple IIgs programs: their types and resource forks as the File Manager and ditto have them
if ("x86_64" IN_LIST DARLING_ARCHS)
	set(iigs "${CMAKE_SOURCE_DIR}/src/frameworks/Carbon/IIgs")
	add_darling_executable(iigs_files_x86_64 ARCHS x86_64 SOURCES iigs_files.c
		"${iigs}/iigs_file_type.c" "${iigs}/iigs_guest.c" "${iigs}/iigs_os.c" "${iigs}/iigs_os_control.c"
		"${iigs}/iigs_os_device.c" "${iigs}/iigs_os_files.c" "${iigs}/iigs_os_host.c" "${iigs}/iigs_os_metadata.c"
		"${iigs}/iigs_os_open.c" "${iigs}/iigs_os_path.c")
	target_include_directories(iigs_files_x86_64 PRIVATE "${iigs}")
	target_link_libraries(iigs_files_x86_64 CoreServices)
	add_test(NAME iigs_files_x86_64 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:iigs_files_x86_64>
		"/Volumes/SystemRoot${CMAKE_SOURCE_DIR}/tests/iigs/file_types.tsv")
	set_tests_properties(iigs_files_x86_64 PROPERTIES TIMEOUT 240)
endif()

# A ProDOS image and the copy of its files that ditto makes
if (TARGET bash)
	add_test(NAME iigs_disk_copy COMMAND python3 -I "${CMAKE_SOURCE_DIR}/tests/iigs/check_disk_copy.py" ${DARLING_TEST_RUNNER}
		$<TARGET_FILE:bash>)
	set_tests_properties(iigs_disk_copy PROPERTIES TIMEOUT 240)
endif()

# The tool sets of the Apple IIgs on Darling's own frameworks. The same tests run on the host, see src/frameworks/Carbon/IIgs.
include("${CMAKE_SOURCE_DIR}/src/frameworks/Carbon/IIgs/guest.cmake")
if (TARGET iigs_guest)
	foreach (test IN ITEMS math sane quickdraw text sound host_audio)
		set(target iigs_${test}_i386)
		add_darling_executable(${target} ARCHS i386 SOURCES "${CMAKE_SOURCE_DIR}/tests/iigs/check_${test}.c" $<TARGET_OBJECTS:iigs_guest>)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/frameworks/Carbon/IIgs")
		target_link_libraries(${target} cxx CoreServices Carbon CoreMIDI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 240)
	endforeach()
	# What is heard of it, recorded from an audio server of the test, and the same without one
	add_test(NAME iigs_host_audio_recording_i386 COMMAND python3 -I "${CMAKE_SOURCE_DIR}/tests/iigs/check_host_audio.py"
		${DARLING_TEST_RUNNER} $<TARGET_FILE:iigs_host_audio_i386>)
	set_tests_properties(iigs_host_audio_recording_i386 PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
	# The managers, on the classic screen in both modes of the Super Hi-Res screen; needs a display
	foreach (test IN ITEMS windows lineedit controls menus dialogs alert_window scrap standard_file print)
		set(target iigs_${test}_i386)
		add_darling_executable(${target} ARCHS i386 SOURCES "${CMAKE_SOURCE_DIR}/tests/iigs/check_${test}.c" $<TARGET_OBJECTS:iigs_guest>)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/frameworks/Carbon/IIgs")
		target_link_libraries(${target} cxx CoreServices Carbon CoreMIDI objc)
		target_link_options(${target} PRIVATE -Wl,-sdk_version,10.5)
		foreach (width IN ITEMS 320 640)
			add_test(NAME iigs_${test}_${width}_i386 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}> ${width})
			set_tests_properties(iigs_${test}_${width}_i386 PROPERTIES TIMEOUT 240)
		endforeach()
	endforeach()
	# How programs end in the launcher, and which ends bring an alert; needs a display
	add_test(NAME iigs_launcher_i386 COMMAND python3 -I "${CMAKE_SOURCE_DIR}/tests/iigs/check_launcher.py"
		${DARLING_TEST_RUNNER} $<TARGET_FILE:LaunchIIgsApp>)
	set_tests_properties(iigs_launcher_i386 PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
	if (TARGET bash)
		add_test(NAME iigs_documents_i386 COMMAND python3 -I "${CMAKE_SOURCE_DIR}/tests/iigs/check_documents.py"
			$<TARGET_FILE:LaunchIIgsApp> ${DARLING_TEST_RUNNER} $<TARGET_FILE:bash>)
		set_tests_properties(iigs_documents_i386 PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
	endif()
	# open and the applications of the Apple IIgs; needs a display
	add_test(NAME iigs_open COMMAND python3 -I "${CMAKE_SOURCE_DIR}/tests/iigs/check_open.py" ${DARLING_TEST_RUNNER} $<TARGET_FILE:open>)
	set_tests_properties(iigs_open PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
	# Starting them by their path; needs a display
	foreach (arch IN ITEMS i386 x86_64)
		add_darling_executable(iigs_exec_guest_${arch} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/tests/iigs/exec_guest.c")
		target_link_libraries(iigs_exec_guest_${arch} CoreServices CoreFoundation)
		add_test(NAME iigs_exec_${arch} COMMAND python3 -I "${CMAKE_SOURCE_DIR}/tests/iigs/check_exec.py" $<TARGET_FILE:iigs_exec_guest_${arch}>
			"${CMAKE_SOURCE_DIR}/tests/iigs/file_types.tsv" ${DARLING_TEST_RUNNER})
		set_tests_properties(iigs_exec_${arch} PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
	endforeach ()
endif()

# libsystem_kernel: <file>/..namedfork/rsrc, also of files on a mounted MFS image
set(namedfork_images "${CMAKE_CURRENT_BINARY_DIR}/classic-images")
add_custom_command(OUTPUT "${namedfork_images}/mfs.dsk"
	COMMAND python3 -I "${CMAKE_SOURCE_DIR}/tests/fixtures/make-classic-images.py" "${namedfork_images}"
	DEPENDS "${CMAKE_SOURCE_DIR}/tests/fixtures/make-classic-images.py")
add_custom_target(namedfork_images ALL DEPENDS "${namedfork_images}/mfs.dsk")
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target namedfork_rsrc_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/namedfork_rsrc.c")
	target_link_libraries(${target} system)
	add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}> "/Volumes/SystemRoot${namedfork_images}/mfs.dsk")
	set_tests_properties(${target} PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE)
endforeach()
if (DARLING_PPC)
	darling_ppc_executable(namedfork_rsrc_ppc
		SOURCES namedfork_rsrc.c
		START_FILE crt1.10.5
		LIBRARIES system)
	add_custom_target(namedfork_rsrc_ppc_build ALL)
	add_dependencies(namedfork_rsrc_ppc_build namedfork_rsrc_ppc_ppc)
	add_test(NAME namedfork_rsrc_ppc COMMAND ${DARLING_TEST_RUNNER} "$<TARGET_PROPERTY:namedfork_rsrc_ppc_ppc,PPC_FILE>"
		"/Volumes/SystemRoot${namedfork_images}/mfs.dsk")
	set_tests_properties(namedfork_rsrc_ppc PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
endif()

# Extended attributes on attached disk images: a "._" file on APFS says nothing about its neighbour, and an HFS+ image
# with large resource forks is attached twice. Alone, since both programs of a test mount the same volume name.
foreach (test apfs_sidecar:apfs-sidecar-test.dmg dmg_hfs_attach_again:hfs-large-fork-test.dmg)
	string(REPLACE ":" ";" test ${test})
	list(GET test 0 name)
	list(GET test 1 image)
	foreach (arch x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		add_darling_executable(${name}_${arch} ARCHS ${arch} SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/${name}.c")
		add_test(NAME ${name}_${arch} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${name}_${arch}>
			/Volumes/SystemRoot${CMAKE_SOURCE_DIR}/tests/fixtures/${image})
		set_tests_properties(${name}_${arch} PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE)
	endforeach()
endforeach()

# libsystem_kernel: the condition flags in the context of a signal
darling_guest_test(flags_across_signals ARCHS arm64 x86_64 LIBRARIES)

# Foundation: NSDecimal arithmetic and scanning, from the foundation submodule's tests
set(nsdecimal_test "${CMAKE_SOURCE_DIR}/src/external/foundation/tests/nsdecimal-arithmetic.m")
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target foundation_nsdecimal_arithmetic_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES "${nsdecimal_test}")
	target_link_libraries(${target} objc Foundation)
	add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 120)
endforeach()

# Networking, SystemConfiguration, Foundation and system call guest tests from those submodules
foreach (entry IN ITEMS
		"cfnetwork_header_fields|cfnetwork/tests/nsurlrequest-http-header-fields.m|CFNetwork"
		"configd_keylist_network_set|configd/darling/tests/sc-keylist-and-network-set.c|CoreFoundation,SystemConfiguration"
		"configd_store_copy_multiple_api|configd/darling/tests/sc-store-copy-multiple-api.c|CoreFoundation,SystemConfiguration"
		"foundation_nserror_properties|foundation/test/nserror-properties/NSErrorProperties.m|"
		"posix_spawn_exception_ports|xnu/darling/tests/posix-spawn-exception-ports.c|"
		"ifreq_path_properties|xnu/darling/tests/ifreq-path-properties.c|"
		"usb_host_devices|iokitd/tests/usb-host-devices.c|IOKit,CoreFoundation"
		"usb_released_service|iokitd/tests/usb-released-service.c|IOKit,CoreFoundation"
		"usb_registry|IOKitUser/tests/usb-registry.c|IOKit,CoreFoundation")
	string(REPLACE "|" ";" entry "${entry}")
	list(GET entry 0 name)
	list(GET entry 1 source)
	list(GET entry 2 frameworks)
	string(REPLACE "," ";" frameworks "${frameworks}")
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target ${name}_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/${source}")
		target_link_libraries(${target} system objc Foundation ${frameworks})
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
	endforeach()
endforeach()

# The dynamic store service of configd, called with the MIG stubs that the framework generates
foreach (name IN ITEMS copy-multiple notify)
	string(REPLACE "-" "_" target_name "configd_store_${name}")
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target ${target_name}_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES
			"${CMAKE_SOURCE_DIR}/src/external/configd/darling/tests/sc-store-${name}.c")
		target_include_directories(${target} PRIVATE
			"${CMAKE_BINARY_DIR}/src/external/configd/SystemConfiguration.fproj"
			"${CMAKE_SOURCE_DIR}/src/external/configd/SystemConfiguration.fproj")
		target_link_libraries(${target} system CoreFoundation SystemConfiguration)
		add_dependencies(${target} SystemConfiguration)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endforeach()

# installer and pkgutil with packages that the scripts make in the guest
if (TARGET darling-installer AND TARGET bash)
	foreach (name IN ITEMS nopayload-package scripted-package pkgutil-expand pkgutil-receipts pkgutil-signature pkgutil-verbose)
		string(REPLACE "-" "_" target "installer_${name}")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:bash>
			"/Volumes/SystemRoot${CMAKE_SOURCE_DIR}/src/external/installer/tests/${name}.sh")
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# madvise() of libsystem_kernel, and of mldr for ARM64 programs
darling_guest_test(madvise_contents ARCHS x86_64 i386 arm64)
foreach (name IN ITEMS reclaim rounding)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target madvise_${name}_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/xnu/tests/madvise_${name}.c")
		target_link_libraries(${target} system)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endforeach()

# The same in a ppc process, whose ioctl() requests mldr/emu32 translates
if (DARLING_PPC)
	darling_ppc_executable(madvise_reclaim_ppc
		SOURCES ${CMAKE_SOURCE_DIR}/src/external/xnu/tests/madvise_reclaim.c
		START_FILE crt1.10.5
		LIBRARIES system)
	add_custom_target(madvise_reclaim_ppc_build ALL)
	add_dependencies(madvise_reclaim_ppc_build madvise_reclaim_ppc_ppc)
	add_test(NAME madvise_reclaim_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:madvise_reclaim_ppc_ppc,PPC_FILE>")
	set_tests_properties(madvise_reclaim_ppc PROPERTIES TIMEOUT 120)
endif()

# The linear algebra tests of listed-tests.cmake in a ppc process, where OpenBLAS's big-endian C kernels are used
if (DARLING_PPC AND TARGET LAPACK_ppc)
	foreach (test accelerate_blas accelerate_blas_interface accelerate_lapack)
		darling_ppc_executable(${test}_ppc
			SOURCES ${test}.c
			INCLUDE_DIRECTORIES
				"${CMAKE_SOURCE_DIR}/src/frameworks/Accelerate/vecLib/BLAS/include"
				"${CMAKE_SOURCE_DIR}/src/frameworks/Accelerate/vecLib/LAPACK/include"
			START_FILE crt1.10.5
			# above the lowest address that Linux allows by default (vm.mmap_min_addr)
			LINK_OPTIONS -pagezero_size 0x10000
			LIBRARIES system BLAS LAPACK)
		add_custom_target(${test}_ppc_build ALL)
		add_dependencies(${test}_ppc_build ${test}_ppc_ppc)
		add_test(NAME ${test}_ppc COMMAND ${DARLING_TEST_RUNNER} "$<TARGET_PROPERTY:${test}_ppc_ppc,PPC_FILE>")
		set_tests_properties(${test}_ppc PROPERTIES TIMEOUT 1200)
	endforeach()
endif()

set(pending_submodule_tests
	appkit_layout_huge_intrinsic_size
	appkit_layout_huge_sizes
	appkit_layout_solver_rounding
	quartzcore_change_inside_layout
	coregraphics_one_bit_text_position
	coretext_feature_font_shaping_reuse
	coregraphics_tone_mapping_draw
	coretext_integer_line_metrics
	quartzcore_remote_external_effect
	appkit_window_titlebar_vc_appearance
	appkit_touchbar_item_coding
	appkit_view_clips_to_bounds_layer
	appkit_visual_effect_view_mask_image
	appkit_layer_inherits_contents_scale
	appkit_image_cgimage_scale
	quartzcore_contents_scale
	libnetwork_data_transfer_report_all_paths
	appkit_application_no_window_server
	appkit_event_loop_raise
	appkit_process_commands_handlers
	appkit_front_process_raise
	appkit_wayland_queued_raise
	appkit_workspace_front_from_threads
	cg_display_stream_420
	coredata_sqlite_schema
	coredata_store_files
	coredata_entity_in_block
	coredata_execute_request
	coredata_fetch_no_pending
	coredata_ordered
	coredata_primitive_accessors
	coredata_request_entity_after_use
	coredata_sort_by_expression
	coredata_value_transformers
	foundation_keyed_unarchiver_class_hints appkit_layer_backed_subview_order appkit_window_full_size_content_toolbar)

# AppKit, Foundation, CoreFoundation, system call, darlingserver and libxpc guest tests from those submodules. The third
# field lists frameworks; a DISPLAY test is skipped without an X11 or Wayland display.
foreach (entry IN ITEMS
		"appkit_system_symbol_svg_resources|cocotron/tests/appkit-system-symbol-adwaita-resources.m|AppKit|DISPLAY"
		"appkit_layout_huge_intrinsic_size|cocotron/tests/appkit-layout-huge-intrinsic-size.m|AppKit|DISPLAY"
		"appkit_layout_huge_sizes|cocotron/tests/appkit-layout-huge-sizes.m|AppKit|DISPLAY"
		"appkit_layout_wakeup|cocotron/tests/appkit-layout-wakeup.m|AppKit|DISPLAY"
		"appkit_layout_solver_rounding|cocotron/tests/appkit-layout-solver-rounding.m|AppKit|DISPLAY"
		"appkit_window_dealloc_views|cocotron/tests/appkit-window-dealloc-views.m|AppKit|DISPLAY"
		"quartzcore_change_inside_layout|cocotron/tests/quartzcore-change-inside-layout.m|QuartzCore|"
		"coregraphics_one_bit_text_position|cocotron/tests/coregraphics-one-bit-text-position.c|ApplicationServices|"
		"coretext_feature_font_shaping_reuse|cocotron/tests/coretext-feature-font-shaping-reuse.m|CoreText|"
		"coretext_value_equality|cocotron/tests/coretext-value-equality.m|CoreText,CoreGraphics,CoreFoundation|"
		"appkit_system_font_bundled|cocotron/tests/appkit-system-font-bundled.m|AppKit|DISPLAY"
		"appkit_system_font_line_metrics|cocotron/tests/appkit-system-font-line-metrics.m|AppKit,CoreText|DISPLAY"
		"coretext_system_font_release|cocotron/tests/coretext-system-font-release.m|CoreText,CoreGraphics|"
		"coretext_system_font_tracking|cocotron/tests/coretext-system-font-tracking.m|AppKit|DISPLAY"
		"appkit_control_click_context_menu|cocotron/tests/appkit-control-click-context-menu.m|AppKit|DISPLAY,ARC"
		"appkit_user_font|cocotron/tests/appkit-user-font.m|AppKit|DISPLAY"
		"appkit_focus_stack|cocotron/tests/appkit-focus-stack.m|AppKit|"
		"appkit_layout_conflict_keeps_size_floor|cocotron/tests/appkit-layout-conflict-keeps-size-floor.m|AppKit|DISPLAY"
		"appkit_layout_remove_duplicate_constraint|cocotron/tests/appkit-layout-remove-duplicate-constraint.m|AppKit|DISPLAY"
		"appkit_remove_view_layout_guide_constraint|cocotron/tests/appkit-remove-view-layout-guide-constraint.m|AppKit|DISPLAY"
		"appkit_view_safe_area_layout_guide|cocotron/tests/appkit-view-safe-area-layout-guide.m|AppKit|DISPLAY"
		"appkit_layout_repeat_passes|cocotron/tests/appkit-layout-repeat-passes.m|AppKit|DISPLAY"
		"appkit_layout_skip_equivalence|cocotron/tests/appkit-layout-skip-equivalence.m|AppKit|DISPLAY,ARC"
		"appkit_layout_wrapping_label_stale_width|cocotron/tests/appkit-layout-wrapping-label-stale-width.m|AppKit|DISPLAY,ARC"
		"appkit_nib_safe_area_guide|cocotron/tests/appkit-nib-safe-area-guide.m|AppKit|DISPLAY"
		"appkit_popup_selects_added_item|cocotron/tests/appkit-popup-selects-added-item.m|AppKit|DISPLAY"
		"appkit_pasteboard_api|cocotron/tests/appkit-pasteboard-api.m|AppKit,CoreFoundation|"
		"appkit_popup_item_targets|cocotron/tests/appkit-popup-item-targets.m|AppKit|"
		"appkit_system_info_popover_badge|cocotron/tests/appkit-system-info-popover-badge.m|AppKit|DISPLAY"
		"appkit_scroll_view_tile_and_clip|cocotron/tests/appkit-scroll-view-tile-and-clip.m|AppKit,QuartzCore|DISPLAY"
		"appkit_nib_window_titled|cocotron/tests/appkit-nib-window-titled.m|AppKit,Foundation|"
		"appkit_workspace_file_labels|cocotron/tests/appkit-workspace-file-labels.m|AppKit,Foundation|"
		"appkit_document_controller_edited|cocotron/tests/appkit-document-controller-edited.m|AppKit,Foundation|"
		"appkit_window_style_accessors|cocotron/tests/appkit-window-style-accessors.m|AppKit,Foundation|"
		"appkit_image_view_dynamic_range|cocotron/tests/appkit-image-view-dynamic-range.m|AppKit,Foundation|"
		"appkit_popup_button_bound_nil|cocotron/tests/appkit-popup-button-bound-nil.m|AppKit,Foundation|"
		"coregraphics_image_mask_wide_pixels|cocotron/tests/coregraphics-image-mask-wide-pixels.c|ApplicationServices|"
		"foundation_xml_namespaces|foundation/tests/xml-namespaces.m|Foundation|"
		"appkit_popup_archiving|cocotron/tests/appkit-popup-archiving.m|AppKit,Foundation|"
		"appkit_window_order_deferred_display|cocotron/tests/appkit-window-order-deferred-display.m|AppKit,Foundation|DISPLAY"
		"coregraphics_parser_font|cocotron/tests/coregraphics-parser-font.c|CoreGraphics|"
		"corefoundation_object_kind_functions|corefoundation/tests/object-kind-functions.m|Foundation,CoreFoundation|"
		"foundation_declared_properties|foundation/tests/declared-properties.m|Foundation,CFNetwork|"
		"coregraphics_private_fail_loud|cocotron/tests/coregraphics-private-fail-loud.c|CoreGraphics|"
		"appkit_textfield_cell_interior|cocotron/tests/appkit-textfield-cell-interior.m|AppKit|DISPLAY"
		"appkit_window_saved_frame_menu|cocotron/tests/appkit-window-saved-frame-menu.m|AppKit|DISPLAY"
		"foundation_nsxpc_reply_leak|foundation/tests/nsxpc-reply-leak.m||"
		"foundation_nsxpc_endpoint_leak|foundation/tests/nsxpc-endpoint-leak.m||"
		"coredata_scalar_accessors|cocotron/tests/coredata-scalar-accessors.m|CoreData|"
		"coredata_relationship_fault|cocotron/tests/coredata-relationship-fault.m|CoreData|"
		"quartzcore_layer_setneedsdisplay_dispatch|cocotron/tests/quartzcore-layer-setneedsdisplay-dispatch.m|QuartzCore,CoreGraphics|"
		"nsdatecomponents_equality|corefoundation/tests/nsdatecomponents-equality.m|CoreFoundation|"
		"coregraphics_one_bit_text|cocotron/tests/coregraphics-one-bit-text.c|CoreGraphics,CoreFoundation|"
		"coregraphics_pdf_page_rotation|cocotron/tests/coregraphics-pdf-page-rotation.m|CoreGraphics,AppKit|"
		"cfurl_bookmark_alias_record|corefoundation/tests/cfurl-bookmark-alias-record.m|CoreFoundation,CoreServices|"
		"exception_identity_protected|darlingserver/tests/exception-identity-protected.c||X86_64"
		"proc_pidpathinfo|xnu/darling/tests/proc-pidpathinfo.c||"
		"md5_path|text_cmds/tests/md5-path.c||"
		"xpc_decode_lifetime|libxpc/test/decode-lifetime.c||"
		"xpc_dictionary_dropped_reply|libxpc/test/dictionary-dropped-reply.c||"
		"xpc_dictionary_remove_value|libxpc/test/dictionary-remove-value.c||"
		"appkit_ctfont_layout|cocotron/tests/appkit-ctfont-layout.m|AppKit,CoreText|DISPLAY"
		"appkit_x11_drain_bounded|cocotron/tests/appkit-x11-drain-bounded.m|AppKit|DISPLAY"
		"appkit_window_key_order|cocotron/tests/appkit-window-key-order.m|AppKit|DISPLAY"
		"appkit_window_stacking|cocotron/tests/appkit-window-stacking.m|AppKit|X11"
		"appkit_alert_level_inactive|cocotron/tests/appkit-alert-level-inactive.m|AppKit|DISPLAY"
		"coregraphics_event_access|cocotron/tests/coregraphics-event-access.c|ApplicationServices|DISPLAY"
		"coredata_uuid_attribute|cocotron/tests/coredata-uuid-attribute.m|CoreData|ARC"
		"coredata_fetch_sort|cocotron/tests/coredata-fetch-sort.m|CoreData|ARC"
		"coredata_sqlite_schema|cocotron/tests/coredata-sqlite-schema.m|CoreData,sqlite3|"
		"coredata_store_files|cocotron/tests/coredata-store-files.m|CoreData,sqlite3|"
		"coredata_entity_in_block|cocotron/tests/coredata-entity-in-block.m|CoreData|"
		"coredata_execute_request|cocotron/tests/coredata-execute-request.m|CoreData|ARC"
		"coredata_fetch_no_pending|cocotron/tests/coredata-fetch-no-pending.m|CoreData|"
		"coredata_ordered|cocotron/tests/coredata-ordered.m|CoreData,sqlite3|"
		"coredata_primitive_accessors|cocotron/tests/coredata-primitive-accessors.m|CoreData|ARC"
		"coredata_request_entity_after_use|cocotron/tests/coredata-request-entity-after-use.m|CoreData|ARC"
		"coredata_sort_by_expression|cocotron/tests/coredata-sort-by-expression.m|CoreData|"
		"coredata_value_transformers|cocotron/tests/coredata-value-transformers.m|CoreData|ARC"
		"appkit_viewcontroller_presentation|cocotron/tests/appkit-viewcontroller-presentation.m|AppKit|DISPLAY"
		"appkit_stub_classes|cocotron/tests/appkit-stub-classes.m|AppKit|DISPLAY"
		"appkit_textview_commands_ask|cocotron/tests/appkit-textview-commands-ask.m|AppKit|DISPLAY"
		"appkit_textview_delete_undo|cocotron/tests/appkit-textview-delete-undo.m|AppKit|DISPLAY"
		"appkit_textview_should_change_undo|cocotron/tests/appkit-textview-should-change-undo.m|AppKit|DISPLAY"
		"appkit_textview_drop_complete|cocotron/tests/appkit-textview-drop-complete.m|AppKit|DISPLAY,X86_64"
		"appkit_textview_marked_undo|cocotron/tests/appkit-textview-marked-undo.m|AppKit|DISPLAY"
		"appkit_textview_character_steps|cocotron/tests/appkit-textview-character-steps.m|AppKit|DISPLAY"
		"appkit_table_modifier_clicks|cocotron/tests/appkit-table-modifier-clicks.m|AppKit|DISPLAY"
		"appkit_table_type_select|cocotron/tests/appkit-table-type-select.m|AppKit|DISPLAY"
		"appkit_tab_view_controller|cocotron/tests/appkit-tab-view-controller.m|AppKit|DISPLAY"
		"appkit_tab_view_controller_window|cocotron/tests/appkit-tab-view-controller-window.m|AppKit|DISPLAY"
		"appkit_tab_view_controller_toolbar|cocotron/tests/appkit-tab-view-controller-toolbar.m|AppKit|DISPLAY"
		"appkit_tabviewcontroller|cocotron/tests/appkit-tabviewcontroller.m|AppKit|DISPLAY"
		"appkit_control_writing_direction|cocotron/tests/appkit-control-writing-direction.m|AppKit|DISPLAY"
		"appkit_view_extended_range_gl_surface|cocotron/tests/appkit-view-extended-range-gl-surface.m|AppKit,CoreGraphics|DISPLAY"
		"quartzcore_animation_transforms|cocotron/tests/quartzcore-animation-transforms.m|AppKit,QuartzCore|DISPLAY,X86_64"
		"quartzcore_keyframe_animation_render|cocotron/tests/quartzcore-keyframe-animation-render.m|AppKit,QuartzCore,OpenGL|DISPLAY"
		"quartzcore_shape_layer_stroke_range|cocotron/tests/quartzcore-shape-layer-stroke-range.m|AppKit,QuartzCore|DISPLAY"
		"quartzcore_offscreen_reuse|cocotron/tests/quartzcore-offscreen-reuse.m|AppKit,QuartzCore,OpenGL,CoreGraphics|DISPLAY"
		"quartzcore_discrete_animation_frames|cocotron/tests/quartzcore-discrete-animation-frames.m|AppKit,QuartzCore|DISPLAY"
		"quartzcore_layer_contains_point|cocotron/tests/quartzcore-layer-contains-point.m|ApplicationServices,QuartzCore|ARC"
		"quartzcore_shape_layer_animation|cocotron/tests/quartzcore-shape-layer-animation.m|AppKit,QuartzCore,OpenGL|DISPLAY"
		"quartzcore_shape_layer_animation_release|cocotron/tests/quartzcore-shape-layer-animation-release.m|CoreGraphics,Foundation,QuartzCore|"
		"appkit_button_redraws_background|cocotron/tests/appkit-button-redraws-background.m|AppKit|DISPLAY,ARC"
		"appkit_menu_wheel_scroll|cocotron/tests/appkit-menu-wheel-scroll.m|AppKit,ApplicationServices|DISPLAY,ARC"
		"coregraphics_text_clip_mask|cocotron/tests/coregraphics-text-clip-mask.m|ApplicationServices|ARC"
		"coregraphics_pdf_text_scan|cocotron/tests/coregraphics-pdf-text-scan.m|CoreGraphics|"
		"cfstring_find_joiner|corefoundation/tests/cfstring-find-joiner.c|CoreFoundation|"
		"cfstring_find_canonical|corefoundation/tests/cfstring-find-canonical.c|CoreFoundation|"
		"foundation_date_interval_formatter|foundation/tests/date-interval-formatter.m|Foundation|"
		"libmalloc_huge_free|libmalloc/tests/darling_huge_free.c||"
		"appkit_box_title_geometry|cocotron/tests/appkit-box-title-geometry.m|AppKit|DISPLAY"
		"appkit_draw_first_line|cocotron/tests/appkit-draw-first-line.m|AppKit|DISPLAY"
		"appkit_grid_view|cocotron/tests/appkit-grid-view.m|AppKit|DISPLAY"
		"appkit_grid_view_layout|cocotron/tests/appkit-grid-view-layout.m|AppKit|DISPLAY"
		"appkit_grid_view_settling|cocotron/tests/appkit-grid-view-settling.m|AppKit|DISPLAY"
		"appkit_grid_view_identity|cocotron/tests/appkit-grid-view-identity.m|AppKit|DISPLAY"
		"appkit_grid_view_content|cocotron/tests/appkit-grid-view-content.m|AppKit|DISPLAY"
		"appkit_grid_in_stack_view|cocotron/tests/appkit-grid-in-stack-view.m|AppKit|DISPLAY"
		"appkit_grid_view_removed_content|cocotron/tests/appkit-grid-view-removed-content.m|AppKit|DISPLAY"
		"appkit_grid_view_nested_layout|cocotron/tests/appkit-grid-view-nested-layout.m|AppKit|DISPLAY"
		"appkit_layout_rtl_distances|cocotron/tests/appkit-layout-rtl-distances.m|AppKit|DISPLAY"
		"appkit_fix_paragraph_style|cocotron/tests/appkit-fix-paragraph-style.m|AppKit|"
		"appkit_image_flipped_draw|cocotron/tests/appkit-image-flipped-draw.m|AppKit|DISPLAY"
		"appkit_path_exact_box|cocotron/tests/appkit-path-exact-box.m|AppKit|"
		"appkit_path_huge_curves|cocotron/tests/appkit-path-huge-curves.m|AppKit|"
		"appkit_rtf_strikethrough|cocotron/tests/appkit-rtf-strikethrough.m|AppKit|"
		"appkit_rtf_superscript|cocotron/tests/appkit-rtf-superscript.m|AppKit|"
		"appkit_services_menu_updater|cocotron/tests/appkit-services-menu-updater.m|AppKit|"
		"appkit_textview_paragraph_style_edit|cocotron/tests/appkit-textview-paragraph-style-edit.m|AppKit|DISPLAY"
		"coredata_context_gone|cocotron/tests/coredata-context-gone.m|CoreData|ARC"
		"coredata_object_id_gone|cocotron/tests/coredata-object-id-gone.m|CoreData|ARC"
		"coredata_remove_foreign_store|cocotron/tests/coredata-remove-foreign-store.m|CoreData|ARC"
		"coregraphics_context_path_space|cocotron/tests/coregraphics-context-path-space.c|CoreFoundation,CoreGraphics|"
		"coregraphics_ellipse_points|cocotron/tests/coregraphics-ellipse-points.c|CoreFoundation,CoreGraphics|"
		"coregraphics_path_moves|cocotron/tests/coregraphics-path-moves.c|CoreFoundation,CoreGraphics|"
		"coregraphics_path_negative_size|cocotron/tests/coregraphics-path-negative-size.c|CoreFoundation,CoreGraphics|"
		"coregraphics_pdf_curves|cocotron/tests/coregraphics-pdf-curves.c|CoreFoundation,CoreGraphics|"
		"coretext_emoji_fallback|cocotron/tests/coretext-emoji-fallback.m|AppKit,CoreText|"
		"coretext_font_variation_axes_internal|cocotron/tests/coretext-font-variation-axes-internal.m|CoreText|"
		"nsstringcomparenonliteral|foundation/test/nsstring-compare-nonliteral/NSStringCompareNonliteral.m||"
		"nsstringrangenonliteral|foundation/test/nsstring-range-nonliteral/NSStringRangeNonliteral.m||"
		"foundation_hashtable_nil|foundation/tests/hashtable-nil.m||"
		"cfstring_compare_nul|corefoundation/tests/cfstring-compare-nul.c|CoreFoundation|"
		"cfstring_find_bounds|corefoundation/tests/cfstring-find-bounds.c|CoreFoundation|"
		"cftimezone_reset_env|corefoundation/tests/cftimezone-reset-env.c|CoreFoundation|"
		"methodsignature_unique|corefoundation/tests/methodsignature-unique.m||"
		"appkit_push_button_bezel_height|cocotron/tests/appkit-push-button-bezel-height.m|AppKit|DISPLAY,ARC"
		"coretext_font_smoothing_grey|cocotron/tests/coretext-font-smoothing-grey.c|CoreText,CoreGraphics,CoreFoundation|"
		"coretext_frame_alignment|cocotron/tests/coretext-frame-alignment.m|CoreText,CoreGraphics|"
		"coretext_line_bidi|cocotron/tests/coretext-line-bidi.m|CoreText|"
		"coretext_line_break_modes|cocotron/tests/coretext-line-break-modes.m|AppKit,CoreText,CoreGraphics|"
		"coretext_line_heights|cocotron/tests/coretext-line-heights.m|AppKit,CoreText,CoreGraphics|"
		"coretext_paragraph_indents|cocotron/tests/coretext-paragraph-indents.m|AppKit,CoreText,CoreGraphics|"
		"coretext_tab_stops|cocotron/tests/coretext-tab-stops.m|AppKit,CoreText,CoreGraphics|"
		"nsstring_ascii_search|foundation/tests/nsstring-ascii-search.m|CoreFoundation|"
		"appkit_accessibility_entry_point_names|cocotron/tests/appkit-accessibility-entry-point-names.m|AppKit|DISPLAY"
		"appkit_accessibility_window_attributes|cocotron/tests/appkit-accessibility-window-attributes.m|AppKit|DISPLAY"
		"appkit_arraycontroller_predicate_keypaths|cocotron/tests/appkit-arraycontroller-predicate-keypaths.m|AppKit|"
		"appkit_bezier_path_cgpath|cocotron/tests/appkit-bezier-path-cgpath.m|AppKit|"
		"appkit_bezier_path_close|cocotron/tests/appkit-bezier-path-close.m|AppKit|"
		"appkit_bezier_path_keyed_coding|cocotron/tests/appkit-bezier-path-keyed-coding.m|AppKit|"
		"appkit_bezier_path_quadratic|cocotron/tests/appkit-bezier-path-quadratic.m|AppKit,CoreGraphics|"
		"appkit_box_content_tiling|cocotron/tests/appkit-box-content-tiling.m|AppKit|DISPLAY"
		"appkit_button_perform_click_disabled|cocotron/tests/appkit-button-perform-click-disabled.m|AppKit|DISPLAY"
		"appkit_button_rounded_disclosure|cocotron/tests/appkit-button-rounded-disclosure.m|AppKit|DISPLAY"
		"appkit_cache_display_scaled_bounds|cocotron/tests/appkit-cache-display-scaled-bounds.m|AppKit|DISPLAY"
		"appkit_cache_display_focus_ring|cocotron/tests/appkit-cache-display-focus-ring.m|AppKit,CoreGraphics|DISPLAY"
		"appkit_color_panel_layout|cocotron/tests/appkit-color-panel-layout.m|AppKit|DISPLAY"
		"appkit_child_window_shown_with_parent|cocotron/tests/appkit-child-window-shown-with-parent.m|AppKit|DISPLAY"
		"appkit_ciimage_drawing|cocotron/tests/appkit-ciimage-drawing.m|AppKit,CoreGraphics,QuartzCore|"
		"appkit_control_ignores_multi_click|cocotron/tests/appkit-control-ignores-multi-click.m|Cocoa|DISPLAY"
		"appkit_cursor_seed|cocotron/tests/appkit-cursor-seed.m|AppKit,CoreGraphics|DISPLAY"
		"appkit_datepicker_default_date|cocotron/tests/appkit-datepicker-default-date.m|AppKit|ARC"
		"appkit_default_accent_color|cocotron/tests/appkit-default-accent-color.m|AppKit|"
		"appkit_document_controller_autosave_directory|cocotron/tests/appkit-document-controller-autosave-directory.m|AppKit|"
		"appkit_document_windows_did_show|cocotron/tests/appkit-document-windows-did-show.m|AppKit|"
		"appkit_escape_key_equivalent|cocotron/tests/appkit-escape-key-equivalent.m|AppKit|DISPLAY"
		"appkit_event_context|cocotron/tests/appkit-event-context.m|AppKit,CoreGraphics|DISPLAY"
		"appkit_font_line_height|cocotron/tests/appkit-font-line-height.m|AppKit,CoreText|"
		"appkit_font_width_constants|cocotron/tests/appkit-font-width-constants.m|AppKit|"
		"appkit_frame_rect|cocotron/tests/appkit-frame-rect.m|AppKit,CoreGraphics|"
		"appkit_gesture_recognizer_timed_failure|cocotron/tests/appkit-gesture-recognizer-timed-failure.m|AppKit|DISPLAY"
		"appkit_glass_adaptive_appearance|cocotron/tests/appkit-glass-adaptive-appearance.m|AppKit|"
		"appkit_image_resource_capital_extension|cocotron/tests/appkit-image-resource-capital-extension.m|AppKit|DISPLAY"
		"appkit_label_whole_pixels|cocotron/tests/appkit-label-whole-pixels.m|AppKit|DISPLAY"
		"appkit_launch_own_event_handlers|cocotron/tests/appkit-launch-own-event-handlers.m|AppKit,CoreServices|DISPLAY"
		"appkit_launch_events_before_run|cocotron/tests/appkit-launch-events-before-run.m|AppKit,CoreServices|DISPLAY"
		"appkit_layer_backed_translucent_window|cocotron/tests/appkit-layer-backed-translucent-window.m|AppKit,QuartzCore|DISPLAY"
		"appkit_mail_constants|cocotron/tests/appkit-mail-constants.m|AppKit|DISPLAY"
		"appkit_mail_private_classes|cocotron/tests/appkit-mail-private-classes.m|AppKit,CoreGraphics|DISPLAY"
		"appkit_menu_bar_first_screen|cocotron/tests/appkit-menu-bar-first-screen.m|AppKit|DISPLAY"
		"appkit_menu_bar_overflow|cocotron/tests/appkit-menu-bar-overflow.m|AppKit|DISPLAY"
		"appkit_menu_minimum_width|cocotron/tests/appkit-menu-minimum-width.m|AppKit|DISPLAY"
		"appkit_menu_title_colours|cocotron/tests/appkit-menu-title-colours.m|AppKit|DISPLAY"
		"appkit_run_update_rate|cocotron/tests/appkit-run-update-rate.m|AppKit|DISPLAY"
		"appkit_gl_flush_pacing|cocotron/tests/appkit-gl-flush-pacing.m|AppKit,OpenGL|DISPLAY"
		"appkit_window_menu_strip_app_name|cocotron/tests/appkit-window-menu-strip-app-name.m|AppKit|DISPLAY"
		"appkit_menu_top_bar_click|cocotron/tests/appkit-menu-top-bar-click.m|AppKit|DISPLAY"
		"appkit_nsimage_nowin_selectors|cocotron/tests/appkit-nsimage-nowin-selectors.m|AppKit|"
		"appkit_opengl_content_view_menu|cocotron/tests/appkit-opengl-content-view-menu.m|AppKit,CoreGraphics,OpenGL|DISPLAY"
		"appkit_opengl_swap_while_main_thread_waits|cocotron/tests/appkit-opengl-swap-while-main-thread-waits.m|AppKit,OpenGL|DISPLAY"
		"appkit_outline_view_column_indentation|cocotron/tests/appkit-outline-view-column-indentation.m|AppKit|DISPLAY"
		"appkit_posted_pointer_event_window|cocotron/tests/appkit-posted-pointer-event-window.m|AppKit,ApplicationServices,CoreGraphics|DISPLAY"
		"appkit_print_info_settings|cocotron/tests/appkit-print-info-settings.m|AppKit|"
		"appkit_progress_intrinsic_size|cocotron/tests/appkit-progress-intrinsic-size.m|AppKit|DISPLAY"
		"appkit_ruler_mark_color|cocotron/tests/appkit-ruler-mark-color.m|AppKit|"
		"appkit_screen_display_link|cocotron/tests/appkit-screen-display-link.m|AppKit,QuartzCore|DISPLAY"
		"appkit_carbon_menu_bar_visibility|cocotron/tests/appkit-carbon-menu-bar-visibility.m|AppKit,Carbon,CoreGraphics|DISPLAY"
		"appkit_screen_visible_frame_menu_bar|cocotron/tests/appkit-screen-visible-frame-menu-bar.m|AppKit|DISPLAY"
		"appkit_screens_have_separate_spaces|cocotron/tests/appkit-screens-have-separate-spaces.m|AppKit|DISPLAY"
		"appkit_scroll_view_content_under_legacy_scrollers|cocotron/tests/appkit-scroll-view-content-under-legacy-scrollers.m|AppKit|DISPLAY"
		"appkit_scroll_view_live_scroll_notification|cocotron/tests/appkit-scroll-view-live-scroll-notification.m|AppKit|DISPLAY,ARC"
		"appkit_segmented_control_constructors|cocotron/tests/appkit-segmented-control-constructors.m|AppKit|DISPLAY"
		"appkit_splitviewitem_accessories|cocotron/tests/appkit-splitviewitem-accessories.m|AppKit|DISPLAY,ARC"
		"appkit_string_draw_in_rect|cocotron/tests/appkit-string-draw-in-rect.m|Cocoa,CoreGraphics|"
		"appkit_string_drawing_baselines|cocotron/tests/appkit-string-drawing-baselines.m|AppKit,CoreGraphics|"
		"appkit_tabview_archived_selected_view|cocotron/tests/appkit-tabview-archived-selected-view.m|AppKit|DISPLAY"
		"appkit_textkit2_container_layout_manager|cocotron/tests/appkit-textkit2-container-layout-manager.m|AppKit|DISPLAY"
		"appkit_textview_programmatic_undo|cocotron/tests/appkit-textview-programmatic-undo.m|AppKit|DISPLAY"
		"appkit_theme_widget_placeholder|cocotron/tests/appkit-theme-widget-placeholder.m|AppKit|DISPLAY"
		"appkit_toolbar_sidebar_separator|cocotron/tests/appkit-toolbar-sidebar-separator.m|AppKit|DISPLAY,ARC,X86_64"
		"appkit_view_controller_preferred_size|cocotron/tests/appkit-view-controller-preferred-size.m|AppKit|DISPLAY"
		"appkit_view_shadow|cocotron/tests/appkit-view-shadow.m|AppKit,CoreGraphics,QuartzCore|DISPLAY"
		"appkit_viewcontroller_transition|cocotron/tests/appkit-viewcontroller-transition.m|AppKit|DISPLAY"
		"appkit_wayland_after_dispatch_raise|cocotron/tests/appkit-wayland-after-dispatch-raise.m|AppKit|DISPLAY"
		"appkit_window_aspect_ratio_and_increments|cocotron/tests/appkit-window-aspect-ratio-and-increments.m|Cocoa|DISPLAY"
		"appkit_window_buttons_over_layer_content|cocotron/tests/appkit-window-buttons-over-layer-content.m|AppKit,CoreGraphics,OpenGL,QuartzCore|DISPLAY"
		"appkit_layer_backed_subview_order|cocotron/tests/appkit-layer-backed-subview-order.m|AppKit,QuartzCore|DISPLAY"
		"appkit_window_full_size_content_toolbar|cocotron/tests/appkit-window-full-size-content-toolbar.m|AppKit|DISPLAY"
		"appkit_window_close_widget_action|cocotron/tests/appkit-window-close-widget-action.m|AppKit|DISPLAY"
		"appkit_window_init_frame|cocotron/tests/appkit-window-init-frame.m|AppKit|DISPLAY"
		"appkit_window_restorable_state_encoding|cocotron/tests/appkit-window-restorable-state-encoding.m|AppKit|DISPLAY"
		"appkit_workspace_application_for_content_type|cocotron/tests/appkit-workspace-application-for-content-type.m|AppKit,CoreServices,UniformTypeIdentifiers|"
		"appkit_workspace_desktop_image|cocotron/tests/appkit-workspace-desktop-image.m|AppKit|DISPLAY"
		"appkit_workspace_running_applications|cocotron/tests/appkit-workspace-running-applications.m|AppKit|DISPLAY"
		"cg_screen_capture_sharing|cocotron/tests/cg-screen-capture-sharing.m|Cocoa,CoreGraphics,IOSurface|X11"
		"cg_screen_capture_sharing_new|cocotron/tests/cg-screen-capture-sharing-new.m|Cocoa,CoreGraphics|X11"
		"cg_screen_capture_sharing_gone|cocotron/tests/cg-screen-capture-sharing-gone.m|Cocoa,CoreGraphics,IOSurface|X11"
		"cg_screen_capture_sharing_stale|cocotron/tests/cg-screen-capture-sharing-stale.m|Cocoa,CoreGraphics,OpenGL|X11"
		"cg_screen_capture_window|cocotron/tests/cg-screen-capture-window.m|Cocoa,CoreGraphics,IOSurface|X11"
		"cgbitmapcontext_16bit|cocotron/tests/cgbitmapcontext-16bit.m|CoreGraphics|"
		"coredata_accessor_race|cocotron/tests/coredata-accessor-race.m|CoreData|"
		"coredata_change_memory|cocotron/tests/coredata-change-memory.m|CoreData|"
		"coregraphics_glyph_origin_row|cocotron/tests/coregraphics-glyph-origin-row.c|CoreGraphics,CoreText|"
		"coregraphics_pdf_broken_file|cocotron/tests/coregraphics-pdf-broken-file.m|CoreGraphics|"
		"coregraphics_pdf_context_tags|cocotron/tests/coregraphics-pdf-context-tags.m|CoreGraphics|"
		"coregraphics_pdf_context_text|cocotron/tests/coregraphics-pdf-context-text.m|CoreGraphics|"
		"coregraphics_pdf_decryption|cocotron/tests/coregraphics-pdf-decryption.m|CoreGraphics|"
		"coregraphics_pdf_version_and_printing|cocotron/tests/coregraphics-pdf-version-and-printing.m|CoreGraphics|"
		"coregraphics_preview_spi|cocotron/tests/coregraphics-preview-spi.c|CoreFoundation,CoreGraphics|"
		"coregraphics_rect_infinite|cocotron/tests/coregraphics-rect-infinite.m|CoreGraphics|"
		"coregraphics_rect_intersects|cocotron/tests/coregraphics-rect-intersects.c|CoreGraphics|"
		"coregraphics_rect_negative_size|cocotron/tests/coregraphics-rect-negative-size.c|CoreGraphics|"
		"coregraphics_shading_alpha|cocotron/tests/coregraphics-shading-alpha.c|CoreGraphics|"
		"coretext_color_glyphs|cocotron/tests/coretext-color-glyphs.m|CoreGraphics,CoreText|"
		"coretext_font_book_names|cocotron/tests/coretext-font-book-names.m|CoreGraphics,CoreText|"
		"coretext_font_collection_copy_attribute|cocotron/tests/coretext-font-collection-copy-attribute.m|CoreText|"
		"coretext_font_compare|cocotron/tests/coretext-font-compare.m|CoreText|X86_64"
		"coretext_font_manager_bundle_identifier|cocotron/tests/coretext-font-manager-bundle-identifier.c|CoreText,CoreFoundation|"
		"coretext_font_for_uncovered_text|cocotron/tests/coretext-font-for-uncovered-text.c|CoreGraphics,CoreText|"
		"coretext_font_weight_class|cocotron/tests/coretext-font-weight-class.m|CoreText|TEST_FONTS"
		"coretext_line_kerning|cocotron/tests/coretext-line-kerning.m|CoreGraphics,CoreText|"
		"coretext_quartzcore_names|cocotron/tests/coretext-quartzcore-names.m|CoreText,QuartzCore|"
		"coretext_sample_strings|cocotron/tests/coretext-sample-strings.m|CoreText|"
		"coretext_standard_postscript_names|cocotron/tests/coretext-standard-postscript-names.m|CoreText|"
		"imageio_gif_properties|cocotron/tests/imageio-gif-properties.m|ImageIO|"
		"quartzcore_animation_frame_rate_range|cocotron/tests/quartzcore-animation-frame-rate-range.m|QuartzCore|"
		"quartzcore_animation_values|cocotron/tests/quartzcore-animation-values.m|AppKit,CoreGraphics,QuartzCore|DISPLAY"
		"quartzcore_corner_radii_equal|cocotron/tests/quartzcore-corner-radii-equal.m|QuartzCore|"
		"quartzcore_emitter_cell_key_paths|cocotron/tests/quartzcore-emitter-cell-key-paths.m|CoreGraphics,QuartzCore|"
		"quartzcore_emitter_cell|cocotron/tests/quartzcore-emitter-cell.m|AppKit,CoreGraphics,QuartzCore|"
		"quartzcore_layer_lifetime|cocotron/tests/quartzcore-layer-lifetime.m|Foundation,CoreGraphics,OpenGL,QuartzCore|DISPLAY"
		"quartzcore_layer_mask|cocotron/tests/quartzcore-layer-mask.m|CoreGraphics,OpenGL,QuartzCore|"
		"quartzcore_layer_own_surface_copy|cocotron/tests/quartzcore-layer-own-surface-copy.m|CoreGraphics,QuartzCore|"
		"quartzcore_layer_shadow|cocotron/tests/quartzcore-layer-shadow.m|CoreGraphics,OpenGL,QuartzCore|"
		"quartzcore_layer_threads|cocotron/tests/quartzcore-layer-threads.m|Foundation,CoreGraphics,OpenGL,QuartzCore|DISPLAY"
		"quartzcore_metal_layer_busy_main_thread|cocotron/tests/quartzcore-metal-layer-busy-main-thread.m|AppKit,CoreGraphics,Metal,QuartzCore|DISPLAY"
		"quartzcore_metal_layer_no_window|cocotron/tests/quartzcore-metal-layer-no-window.m|AppKit,CoreGraphics,Metal,QuartzCore|DISPLAY"
		"quartzcore_metal_layer_plane_flipped|cocotron/tests/quartzcore-metal-layer-plane-flipped.m|AppKit,CoreGraphics,Metal,QuartzCore|DISPLAY"
		"quartzcore_named_key_paths|cocotron/tests/quartzcore-named-key-paths.m|CoreGraphics,QuartzCore|"
		"quartzcore_opengl_layer_flipped|cocotron/tests/quartzcore-opengl-layer-flipped.m|AppKit,CoreGraphics,OpenGL,QuartzCore|DISPLAY"
		"quartzcore_opengl_layer_gravity|cocotron/tests/quartzcore-opengl-layer-gravity.m|AppKit,CoreGraphics,OpenGL,QuartzCore|DISPLAY"
		"quartzcore_opengl_layer_keeps_frame|cocotron/tests/quartzcore-opengl-layer-keeps-frame.m|AppKit,CoreGraphics,OpenGL,QuartzCore|DISPLAY"
		"quartzcore_render_in_context_shadow|cocotron/tests/quartzcore-render-in-context-shadow.m|CoreGraphics,QuartzCore|"
		"quartzcore_scroll_layer|cocotron/tests/quartzcore-scroll-layer.m|CoreGraphics,QuartzCore|"
		"quartzcore_spring_perceptual_duration|cocotron/tests/quartzcore-spring-perceptual-duration.m|QuartzCore|"
		"foundation_abbreviate_tilde_paths|foundation/tests/abbreviate-tilde-paths.m||"
		"foundation_allocate_scanned_uncollectable|foundation/tests/allocate-scanned-uncollectable.m||"
		"foundation_extension_point_ui_services|foundation/tests/extension-point-ui-services.m||"
		"foundation_filecoordinator_non_file_url|foundation/tests/filecoordinator-non-file-url.m||"
		"foundation_function_expression_format|foundation/tests/function-expression-format.m||"
		"foundation_home_directory_override|foundation/tests/home-directory-override.m||"
		"foundation_json_number_digits|foundation/tests/json-number-digits.m||"
		"foundation_kvc_set_values_null|foundation/tests/kvc-set-values-null.m||X86_64"
		"nsfilecoordinator_access_rules|foundation/tests/nsfilecoordinator-access-rules.m||"
		"nsfilecoordinator_error|foundation/tests/nsfilecoordinator-error.m||"
		"nsfilecoordinator_presenter_order|foundation/tests/nsfilecoordinator-presenter-order.m||"
		"nsfilehandle_close_in_handler|foundation/tests/nsfilehandle-close-in-handler.m||"
		"nsfilewrapper_subclass_alloc|foundation/tests/nsfilewrapper-subclass-alloc.m||"
		"nspredicate_properties|foundation/tests/nspredicate-properties.m||"
		"nsstring_resolve_symlinks_cache|foundation/tests/nsstring-resolve-symlinks-cache.m||"
		"nstask_inherited_stdio|foundation/tests/nstask-inherited-stdio.m||"
		"nsxpc_custom_transport|foundation/tests/nsxpc-custom-transport.m||ARC,X86_64"
		"foundation_predicate_bit_operators|foundation/tests/predicate-bit-operators.m||"
		"foundation_predicate_format_functions|foundation/tests/predicate-format-functions.m||"
		"foundation_predicate_format_values|foundation/tests/predicate-format-values.m||"
		"foundation_predicate_operator_precedence|foundation/tests/predicate-operator-precedence.m||"
		"foundation_predicate_string_literals|foundation/tests/predicate-string-literals.m||"
		"foundation_tilde_user_paths|foundation/tests/tilde-user-paths.m||"
		"foundation_userdefaults_volatile_domains_cfpreferences|foundation/tests/userdefaults-volatile-domains-cfpreferences.m||"
		"foundation_userdefaults_volatile_domains|foundation/tests/userdefaults-volatile-domains.m||"
		"appkit_activate_focused_application|cocotron/tests/appkit-activate-focused-application.m|AppKit,ApplicationServices|X11"
		"appkit_arraycontroller_selection_range|cocotron/tests/appkit-arraycontroller-selection-range.m|AppKit|"
		"appkit_bitmap_size_in_points|cocotron/tests/appkit-bitmap-size-in-points.m|AppKit|DISPLAY"
		"appkit_bitmapimagerep_integer_types|cocotron/tests/appkit-bitmapimagerep-integer-types.m|AppKit|"
		"appkit_colorlist_insert_color|cocotron/tests/appkit-colorlist-insert-color.m|AppKit|"
		"appkit_control_events|cocotron/tests/appkit-control-events.m|AppKit|DISPLAY"
		"appkit_dash_from_context|cocotron/tests/appkit-dash-from-context.m|AppKit,QuartzCore,CoreGraphics|DISPLAY"
		"appkit_glass_backing|cocotron/tests/appkit-glass-backing.m|AppKit|DISPLAY"
		"appkit_glass_content_layout|cocotron/tests/appkit-glass-content-layout.m|AppKit|DISPLAY"
		"appkit_glyph_arrays|cocotron/tests/appkit-glyph-arrays.m|AppKit|DISPLAY"
		"appkit_graphics_state_without_context|cocotron/tests/appkit-graphics-state-without-context.m|AppKit|"
		"appkit_imagerep_integer_types|cocotron/tests/appkit-imagerep-integer-types.m|AppKit|"
		"appkit_layout_anchor_distances|cocotron/tests/appkit-layout-anchor-distances.m|AppKit|DISPLAY"
		"appkit_panel_named_key_while_made|cocotron/tests/appkit-panel-named-key-while-made.m|AppKit|DISPLAY"
		"appkit_split_view_missing_divider|cocotron/tests/appkit-split-view-missing-divider.m|AppKit|DISPLAY"
		"appkit_svg_image|cocotron/tests/appkit-svg-image.m|AppKit,CoreGraphics|"
		"appkit_viewcontroller_add_existing_child|cocotron/tests/appkit-viewcontroller-add-existing-child.m|AppKit|DISPLAY"
		"appkit_window_key_status_overridden_application|cocotron/tests/appkit-window-key-status-overridden-application.m|AppKit|DISPLAY"
		"appkit_window_size_from_first_layout|cocotron/tests/appkit-window-size-from-first-layout.m|AppKit|X11"
		"appkit_window_undo_first_responder|cocotron/tests/appkit-window-undo-first-responder.m|AppKit|DISPLAY"
		"coregraphics_cgs_window_notifications|cocotron/tests/coregraphics-cgs-window-notifications.m|AppKit|X11"
		"coregraphics_cps_key_focus|cocotron/tests/coregraphics-cps-key-focus.m|AppKit|X11"
		"coregraphics_dash_odd_count|cocotron/tests/coregraphics-dash-odd-count.c|CoreGraphics,CoreFoundation|"
		"coregraphics_wayland_minimize_before_configure|cocotron/tests/coregraphics-wayland-minimize-before-configure.m|CoreGraphics|WAYLAND"
		"coregraphics_window_titles_of_other_processes|cocotron/tests/coregraphics-window-titles-of-other-processes.m|AppKit,CoreGraphics,CoreFoundation|X11"
		"quartzcore_animation_copy|cocotron/tests/quartzcore-animation-copy.m|QuartzCore,CoreGraphics|"
		"quartzcore_animation_values_released|cocotron/tests/quartzcore-animation-values-released.m|QuartzCore|"
		"appkit_tabview_item_controllers|cocotron/tests/appkit-tabview-item-controllers.m|AppKit|DISPLAY"
		"coregraphics_wayland_window_list|cocotron/tests/coregraphics-wayland-window-list.m|AppKit,CoreGraphics,CoreFoundation|DISPLAY"
		"onyx2d_inline_image|cocotron/tests/onyx2d-inline-image.m|CoreGraphics|"
		"quartzcore_animation_timing_function|cocotron/tests/quartzcore-animation-timing-function.m|QuartzCore,CoreGraphics,OpenGL|"
		"quartzcore_spring_settling_duration|cocotron/tests/quartzcore-spring-settling-duration.m|QuartzCore|"
		"viewcontroller_without_nib|cocotron/tests/viewcontroller-without-nib.m|AppKit|DISPLAY"
		"foundation_appleevent_descriptor_round_trip|foundation/tests/appleevent-descriptor-round-trip.m|Foundation|"
		"network_nw_protocol_stack|libnetwork/tests/nw-protocol-stack.c|Network|"
		"xnu_local_peerpid|xnu/darling/tests/local-peerpid.c||"
		"xnu_open_lock|xnu/darling/tests/open-lock.c||"
		"appkit_modal_escape|cocotron/tests/appkit-modal-escape.m|AppKit|DISPLAY"
		"appkit_panel_escape|cocotron/tests/appkit-panel-escape.m|AppKit|DISPLAY"
		"appkit_popover_keyboard|cocotron/tests/appkit-popover-keyboard.m|AppKit|DISPLAY"
		"appkit_popover_parent_window|cocotron/tests/appkit-popover-parent-window.m|AppKit|DISPLAY"
		"appkit_table_selected_row|cocotron/tests/appkit-table-selected-row.m|AppKit|DISPLAY"
		"appkit_textview_page_move|cocotron/tests/appkit-textview-page-move.m|AppKit|DISPLAY"
		"appkit_textview_untracked_container|cocotron/tests/appkit-textview-untracked-container.m|AppKit|DISPLAY"
		"appkit_textview_vertical_move|cocotron/tests/appkit-textview-vertical-move.m|AppKit|DISPLAY,TEST_FONTS"
		"appkit_toolbar_item_identifiers|cocotron/tests/appkit-toolbar-item-identifiers.m|AppKit|DISPLAY ARC"
		"coregraphics_cgs_display_modes_count|cocotron/tests/coregraphics-cgs-display-modes-count.c|CoreGraphics|DISPLAY"
		"coregraphics_context_stroked_path|cocotron/tests/coregraphics-context-stroked-path.c|CoreGraphics,CoreFoundation|"
		"coregraphics_font_smoothing_baseline|cocotron/tests/coregraphics-font-smoothing-baseline.m|Foundation,ApplicationServices|"
		"coregraphics_pdf_form_limits|cocotron/tests/coregraphics-pdf-form-limits.m|Foundation,CoreGraphics|"
		"quartzcore_shadow_reuse|cocotron/tests/quartzcore-shadow-reuse.m|Foundation,QuartzCore,OpenGL,CoreGraphics|DISPLAY"
		"quartzcore_shadow_shapes|cocotron/tests/quartzcore-shadow-shapes.m|Foundation,QuartzCore,OpenGL,CoreGraphics|DISPLAY"
		"foundation_nsbundle_localizations_matching|foundation/tests/nsbundle-localizations-matching.m|Foundation|"
		"network_nw_framer|libnetwork/tests/nw-framer.c|Network|"
		"foundation_nstask_spawned_process_disclaimed|foundation/tests/nstask-spawned-process-disclaimed.m||"
		"xnu_ignored_signal_writes|xnu/darling/tests/ignored-signal-writes.c||"
		"xnu_stop_continue_order|xnu/darling/tests/stop-continue-order.c||"
		"xnu_tracer_exit_status|xnu/darling/tests/tracer-exit-status.c||"
		"xnu_ptrace_attach_starting|xnu/darling/tests/ptrace-attach-starting.c||"
		"libkqueue_signal_two_kqueues|libkqueue/tests/signal-two-kqueues.c||"
		"libkqueue_signal_filter_observes|libkqueue/tests/signal-filter-observes.c||"
		"appkit_bitmap_context_defaults|cocotron/tests/appkit-bitmap-context-defaults.m|AppKit|"
		"appkit_font_descriptor_matching|cocotron/tests/appkit-font-descriptor-matching.m|AppKit,CoreText|DISPLAY"
		"foundation_nsusernotification_properties|foundation/tests/nsusernotification-properties.m|AppKit|"
		"appkit_application_no_window_server|cocotron/tests/appkit-application-no-window-server.m|AppKit,CoreGraphics|X86_64"
		"appkit_application_delay_reopening|cocotron/tests/appkit-application-delay-reopening.m|AppKit|DISPLAY X86_64"
		"appkit_click_gesture_recognizer|cocotron/tests/appkit-click-gesture-recognizer.m|AppKit|DISPLAY"
		"appkit_event_window_location|cocotron/tests/appkit-event-window-location.m|AppKit,ApplicationServices|DISPLAY"
		"appkit_form_entries|cocotron/tests/appkit-form-entries.m|AppKit|DISPLAY"
		"appkit_mail_compose_messages|cocotron/tests/appkit-mail-compose-messages.m|Cocoa|DISPLAY"
		"appkit_matrix_decoding|cocotron/tests/appkit-matrix-decoding.m|AppKit|DISPLAY"
		"appkit_matrix_editing|cocotron/tests/appkit-matrix-editing.m|AppKit|DISPLAY"
		"appkit_matrix_selection|cocotron/tests/appkit-matrix-selection.m|AppKit|DISPLAY"
		"appkit_text_begin_editing|cocotron/tests/appkit-text-begin-editing.m|AppKit|DISPLAY"
		"appkit_textview_transpose|cocotron/tests/appkit-textview-transpose.m|AppKit|DISPLAY"
		"appkit_window_perform_close|cocotron/tests/appkit-window-perform-close.m|AppKit|DISPLAY"
		"appkit_opengl_unpresented_surface|cocotron/tests/appkit-opengl-unpresented-surface.m|Cocoa,OpenGL,QuartzCore|DISPLAY X11"
		"coregraphics_cgs_window_lifetime|cocotron/tests/coregraphics-cgs-window-lifetime.c|CoreGraphics,CoreFoundation,AppKit|DISPLAY"
		"coregraphics_cgs_app_unresponsive|cocotron/tests/coregraphics-cgs-app-unresponsive.c|CoreGraphics|DISPLAY"
		"coregraphics_cgs_session_properties|cocotron/tests/coregraphics-cgs-session-properties.c|CoreGraphics,CoreFoundation|"
		"cg_display_stream_windows|cocotron/tests/cg-display-stream-windows.m|Cocoa,CoreGraphics,IOSurface|DISPLAY X11"
		"cg_display_stream_uncovered|cocotron/tests/cg-display-stream-uncovered.m|Cocoa,CoreGraphics,IOSurface|DISPLAY X11"
		"cg_display_stream_own_window|cocotron/tests/cg-display-stream-own-window.m|Cocoa,CoreGraphics,IOSurface|DISPLAY X11"
		"cfurlcredential|cfnetwork/tests/cfurlcredential.m|CFNetwork,CoreFoundation|"
		"cfurlrequest_http_message|cfnetwork/tests/cfurlrequest-http-message.m|CFNetwork,CoreFoundation|"
		"cfurlresponse_expiration_time|cfnetwork/tests/cfurlresponse-expiration-time.m|CFNetwork,CoreFoundation|"
		"xnu_memorystatus_pressure|xnu/darling/tests/memorystatus-pressure.c||"
		"foundation_nsbundle_principal_class_main|foundation/tests/nsbundle-principal-class-main.m|Foundation|"
		"foundation_nsbundle_url_arguments|foundation/tests/nsbundle-url-arguments.m|Foundation|"
		"foundation_nsfilehandle_handler_when_closed|foundation/tests/nsfilehandle-handler-when-closed.m|Foundation|"
		"foundation_nsfilehandle_read_to_end_in_background|foundation/tests/nsfilehandle-read-to-end-in-background.m|Foundation|"
		"foundation_nsindexset_add_remove_range|foundation/tests/nsindexset-add-remove-range.m|Foundation|"
		"foundation_kvc_set_proxy_member|foundation/tests/kvc-set-proxy-member.m|Foundation|"
		"foundation_kvc_struct_getters|foundation/tests/kvc-struct-getters.m|Foundation|"
		"corefoundation_preferences_current_application_name|corefoundation/tests/preferences-current-application-name.m|Foundation|ARC"
		"corefoundation_preferences_two_writers|corefoundation/tests/preferences-two-writers.m|Foundation|ARC"
		"xnu_posix_spawn_disclaim|xnu/darling/tests/posix-spawn-disclaim.c||"
		"xnu_utimensat_times|xnu/darling/tests/utimensat-times.c||"
		"xnu_mount_root_paths|xnu/darling/tests/mount-root-paths.c||"
		"metalkit_view_layer|metal/test/guest/metalkit_view_layer.m|AppKit,MetalKit,QuartzCore|X86_64"
		"metalkit_view_pause|metal/test/guest/metalkit_view_pause.m|AppKit,MetalKit|X86_64"
		"appkit_characters_by_applying_modifiers|cocotron/tests/appkit-characters-by-applying-modifiers.m|Foundation,AppKit,Carbon|DISPLAY"
		"appkit_collection_view_drop_options|cocotron/tests/appkit-collection-view-drop-options.m|Foundation,AppKit|DISPLAY"
		"appkit_color_archive_format|cocotron/tests/appkit-color-archive-format.m|Foundation,AppKit|DISPLAY"
		"appkit_draw_trailing_spacing|cocotron/tests/appkit-draw-trailing-spacing.m|AppKit|DISPLAY"
		"appkit_fix_font_sequences|cocotron/tests/appkit-fix-font-sequences.m|Cocoa|DISPLAY,TEST_FONTS"
		"appkit_fix_font_uifont|cocotron/tests/appkit-fix-font-uifont.m|Cocoa|DISPLAY,TEST_FONTS"
		"coretext_emoji_font_identity|cocotron/tests/coretext-emoji-font-identity.m|AppKit,CoreText|TEST_FONTS"
		"coretext_emoji_sequences|cocotron/tests/coretext-emoji-sequences.m|Foundation,CoreGraphics,CoreText|TEST_FONTS"
		"appkit_popup_cell_perform_click|cocotron/tests/appkit-popup-cell-perform-click.m|AppKit|DISPLAY"
		"appkit_post_event_to_process|cocotron/tests/appkit-post-event-to-process.m|Foundation,AppKit,ApplicationServices|DISPLAY"
		"coregraphics_post_event_ended_process|cocotron/tests/coregraphics-post-event-ended-process.c|ApplicationServices|DISPLAY"
		"appkit_responder_accessibility_actions|cocotron/tests/appkit-responder-accessibility-actions.m|AppKit|DISPLAY"
		"appkit_accessibility_entry_points|cocotron/tests/appkit-accessibility-entry-points.m|AppKit|DISPLAY"
		"appkit_window_sharing_type|cocotron/tests/appkit-window-sharing-type.m|Foundation,AppKit,CoreGraphics,CoreFoundation|DISPLAY"
		"corefoundation_percent_escapes_at_end|corefoundation/tests/percent-escapes-at-end.m|Foundation|"
		"foundation_nsstring_number_value_bounds|foundation/tests/nsstring-number-value-bounds.m|Foundation|"
		"foundation_nstask_launch_after_failure|foundation/tests/nstask-launch-after-failure.m|Foundation|"
		"xnu_f_setnosigpipe_pipe|xnu/darling/tests/f-setnosigpipe-pipe.c||"
		"libxpc_endpoint_connection_end|libxpc/test/endpoint-connection-end.c||"
		"objc4_tagged_pointer_class|objc4/tests/tagged-pointer-class.m|Foundation|"
		"appkit_initial_values|cocotron/tests/appkit-initial-values.m|Foundation,AppKit|DISPLAY"
		"appkit_level_indicator_integers|cocotron/tests/appkit-level-indicator-integers.m|Foundation,AppKit|DISPLAY"
		"appkit_pdf_image_rep_pages|cocotron/tests/appkit-pdf-image-rep-pages.m|Foundation,AppKit|DISPLAY"
		"appkit_bezier_path_integers|cocotron/tests/appkit-bezier-path-integers.m|Foundation,AppKit|DISPLAY"
		"quartzcore_gradient_layer_corners|cocotron/tests/quartzcore-gradient-layer-corners.m|Foundation,AppKit,QuartzCore,OpenGL|DISPLAY"
		"quartzcore_sublayer_change_cost|cocotron/tests/quartzcore-sublayer-change-cost.m|Foundation,AppKit,QuartzCore|DISPLAY"
		"appkit_nonactivating_panel|cocotron/tests/appkit-nonactivating-panel.m|Foundation,AppKit|X11"
		"appkit_event_tap_posted_modifiers|cocotron/tests/appkit-event-tap-posted-modifiers.m|AppKit,Carbon|DISPLAY"
		"foundation_nsxml_namespace_lifetime|foundation/tests/nsxml-namespace-lifetime.m|Foundation|"
		"foundation_text_checking_result_subclass_coding|foundation/tests/text-checking-result-subclass-coding.m|Foundation|"
		"foundation_text_checking_result_adjust_ranges|foundation/tests/text-checking-result-adjust-ranges.m|Foundation|"
		"xnu_local_peertoken|xnu/darling/tests/local-peertoken.c||"
		"coregraphics_screen_capture_access|cocotron/tests/coregraphics-screen-capture-access.m|AppKit,ApplicationServices|DISPLAY"
		"appkit_visual_format|cocotron/tests/appkit-visual-format.m|Foundation,AppKit|DISPLAY"
		"xpc_string_wire|libxpc/test/string-wire.c||"
		"appkit_box_content_view|cocotron/tests/appkit-box-content-view.m|AppKit|DISPLAY"
		"appkit_nib_custom_view_attributes|cocotron/tests/appkit-nib-custom-view-attributes.m|AppKit,QuartzCore|DISPLAY"
		"coregraphics_style_create_shadow|cocotron/tests/coregraphics-style-create-shadow.c|CoreGraphics,CoreFoundation|"
		"coregraphics_cgs_event_port|cocotron/tests/coregraphics-cgs-event-port.m|AppKit,CoreGraphics|DISPLAY"
		"coregraphics_targa_image_source|cocotron/tests/coregraphics-targa-image-source.m|CoreGraphics,ImageIO,CoreFoundation|"
		"appkit_ci_color_from_ns_color|cocotron/tests/appkit-ci-color-from-ns-color.m|AppKit,QuartzCore|DISPLAY"
		"appkit_accessibility_value_types|cocotron/tests/appkit-accessibility-value-types.m|AppKit|DISPLAY"
		"appkit_textview_accessibility_element|cocotron/tests/appkit-textview-accessibility-element.m|AppKit|DISPLAY"
		"appkit_textview_sequence_selection|cocotron/tests/appkit-textview-sequence-selection.m|AppKit|DISPLAY"
		"appkit_string_wrapped_trailing_space|cocotron/tests/appkit-string-wrapped-trailing-space.m|AppKit|DISPLAY"
		"appkit_subview_change_cost|cocotron/tests/appkit-subview-change-cost.m|AppKit,QuartzCore|DISPLAY"
		"quartzcore_filter_key_paths|cocotron/tests/quartzcore-filter-key-paths.m|QuartzCore,CoreImage|"
		"quartzcore_layer_filters|cocotron/tests/quartzcore-layer-filters.m|Foundation,CoreGraphics,CoreImage,OpenGL,QuartzCore|DISPLAY"
		"quartzcore_backdrop_shapes|cocotron/tests/quartzcore-backdrop-shapes.m|Foundation,CoreGraphics,CoreImage,OpenGL,QuartzCore|DISPLAY"
		"quartzcore_backdrop_reuse|cocotron/tests/quartzcore-backdrop-reuse.m|Foundation,CoreGraphics,OpenGL,QuartzCore|DISPLAY"
		"quartzcore_partial_frames|cocotron/tests/quartzcore-partial-frames.m|Foundation,CoreGraphics,CoreImage,OpenGL,QuartzCore|DISPLAY"
		"quartzcore_window_partial_frames|cocotron/tests/quartzcore-window-partial-frames.m|AppKit,CoreGraphics,CoreImage,IOSurface,Metal,OpenGL,QuartzCore|DISPLAY"
		"quartzcore_window_uncovered|cocotron/tests/quartzcore-window-uncovered.m|AppKit,CoreGraphics,QuartzCore|DISPLAY"
		"quartzcore_renderer_clip_half_points|cocotron/tests/quartzcore-renderer-clip-half-points.m|AppKit,CoreGraphics,Foundation,OpenGL,QuartzCore|DISPLAY"
		"foundation_nsxml_resolve_namespaces|foundation/tests/nsxml-resolve-namespaces.m|Foundation|"
		"xnu_sendfile_no_sigpipe|xnu/darling/tests/sendfile-no-sigpipe.c||"
		"xnu_siginfo_handler|xnu/darling/tests/siginfo-handler.c||"
		"libxpc_listener_cancel_ends_peers|libxpc/test/listener-cancel-ends-peers.c||"
		"libkqueue_kevent_interrupted_timeout|libkqueue/tests/kevent-interrupted-timeout.c||"
		"network_nw_framer_message|libnetwork/tests/nw-framer-message.c|Network|"
		"network_nw_framer_not_ready|libnetwork/tests/nw-framer-not-ready.c|Network|"
		"network_nw_framer_object_values|libnetwork/tests/nw-framer-object-values.m|Network|"
		"appkit_accessibility_actions|cocotron/tests/appkit-accessibility-actions.m|AppKit|DISPLAY"
		"appkit_collection_view_display_calls|cocotron/tests/appkit-collection-view-display-calls.m|AppKit|DISPLAY"
		"appkit_list_selector_coverage|cocotron/tests/appkit-list-selector-coverage.m|AppKit,Foundation|"
		"appkit_list_collection_apis|cocotron/tests/appkit-list-collection-apis.m|AppKit,Foundation|DISPLAY"
		"appkit_list_controller_apis|cocotron/tests/appkit-list-controller-apis.m|AppKit,Foundation,CoreData|DISPLAY"
		"appkit_scrubber_control|cocotron/tests/appkit-scrubber-control.m|AppKit,Foundation|DISPLAY"
		"appkit_browser_paths|cocotron/tests/appkit-browser-paths.m|AppKit,Foundation|DISPLAY"
		"appkit_matrix_form_settings|cocotron/tests/appkit-matrix-form-settings.m|AppKit,Foundation|DISPLAY"
		"appkit_table_hidden_rows|cocotron/tests/appkit-table-hidden-rows.m|AppKit,Foundation|DISPLAY"
		"appkit_diffable_data_source|cocotron/tests/appkit-diffable-data-source.m|AppKit,Foundation|DISPLAY"
		"appkit_collection_view_updates|cocotron/tests/appkit-collection-view-updates.m|AppKit,Foundation|DISPLAY"
		"appkit_tree_controller_editing|cocotron/tests/appkit-tree-controller-editing.m|AppKit,Foundation|DISPLAY"
		"appkit_dictionary_controller_pairs|cocotron/tests/appkit-dictionary-controller-pairs.m|AppKit,Foundation|DISPLAY"
		"appkit_page_controller_transitions|cocotron/tests/appkit-page-controller-transitions.m|AppKit,Foundation|DISPLAY"
		"appkit_rule_editor_choices|cocotron/tests/appkit-rule-editor-choices.m|AppKit,Foundation|DISPLAY"
		"appkit_collection_layout_geometry|cocotron/tests/appkit-collection-layout-geometry.c||"
		"appkit_diffable_data_source_plan|cocotron/tests/appkit-diffable-data-source-plan.c||"
		"appkit_light_system_font|cocotron/tests/appkit-light-system-font.m|AppKit|DISPLAY"
		"appkit_menu_keys_empty_submenu|cocotron/tests/appkit-menu-keys-empty-submenu.m|AppKit|DISPLAY"
		"appkit_popover_touchbar_item|cocotron/tests/appkit-popover-touchbar-item.m|AppKit|DISPLAY"
		"appkit_image_iconref|cocotron/tests/appkit-image-iconref.m|AppKit,ApplicationServices|DISPLAY"
		"appkit_secure_event_input|cocotron/tests/appkit-secure-event-input.m|AppKit,Carbon|DISPLAY"
		"appkit_segmented_control_alignment|cocotron/tests/appkit-segmented-control-alignment.m|AppKit|DISPLAY"
		"appkit_system_symbol_glyphs|cocotron/tests/appkit-system-symbol-glyphs.m|AppKit|DISPLAY"
		"appkit_table_column_autobinding|cocotron/tests/appkit-table-column-autobinding.m|AppKit|DISPLAY"
		"appkit_table_scroll_document|cocotron/tests/appkit-table-scroll-document.m|AppKit|DISPLAY"
		"appkit_table_view_reuse|cocotron/tests/appkit-table-view-reuse.m|AppKit|DISPLAY"
		"appkit_touchbar_customization|cocotron/tests/appkit-touchbar-customization.m|AppKit|DISPLAY"
		"appkit_unbound_keys_insert_nothing|cocotron/tests/appkit-unbound-keys-insert-nothing.m|AppKit|DISPLAY"
		"appkit_window_application_defined_event|cocotron/tests/appkit-window-application-defined-event.m|AppKit|DISPLAY"
		"appkit_argument_documents_non_document_apps|cocotron/tests/appkit-argument-documents-non-document-apps.m|AppKit|DISPLAY"
		"quartzcore_metal_layer_change_while_rendering|cocotron/tests/quartzcore-metal-layer-change-while-rendering.m|AppKit,Metal,QuartzCore|DISPLAY"
		"xnu_terminal_stop|xnu/darling/tests/terminal-stop.c||"
		"xnu_sigcont_handler|xnu/darling/tests/sigcont-handler.c||"
		"darlingserver_raise_stop|darlingserver/tests/raise-stop.c||"
		"appkit_delegates_optional|cocotron/tests/appkit-delegates-optional.m|AppKit|DISPLAY"
		"appkit_function_row_names|cocotron/tests/appkit-function-row-names.m|AppKit|DISPLAY"
		"appkit_private_messages|cocotron/tests/appkit-private-messages.m|AppKit|DISPLAY"
		"appkit_protocols_by_name|cocotron/tests/appkit-protocols-by-name.m|AppKit|DISPLAY"
		"appkit_split_view_private_messages|cocotron/tests/appkit-split-view-private-messages.m|AppKit|DISPLAY"
		"appkit_workspace_open_apple_event|cocotron/tests/appkit-workspace-open-apple-event.m|AppKit,CoreServices|DISPLAY"
		"appkit_x11_metal_window_follows_resize|cocotron/tests/appkit-x11-metal-window-follows-resize.m|AppKit,QuartzCore|X11"
		"quartzcore_carenderer_frame|cocotron/tests/quartzcore-carenderer-frame.m|AppKit,QuartzCore,OpenGL,CoreGraphics|DISPLAY"
		"quartzcore_filter_framebuffers|cocotron/tests/quartzcore-filter-framebuffers.m|Foundation,QuartzCore,CoreImage,OpenGL,CoreGraphics|DISPLAY"
		"quartzcore_renderer_update_region|cocotron/tests/quartzcore-renderer-update-region.m|Foundation,QuartzCore,OpenGL,CoreGraphics|DISPLAY"
		"quartzcore_shadow_shapes_threads|cocotron/tests/quartzcore-shadow-shapes-threads.m|Foundation,QuartzCore,CoreImage,OpenGL,CoreGraphics|DISPLAY"
		"coregraphics_path_is_rect|cocotron/tests/coregraphics-path-is-rect.c|CoreGraphics,CoreFoundation|"
		"foundation_datecomponentsformatter_rounding|foundation/tests/datecomponentsformatter-rounding.m|Foundation|"
		"xnu_ignored_signal_calls|xnu/darling/tests/ignored-signal-calls.c||"
		"xnu_select_unix2003|xnu/darling/tests/select-unix2003.c||"
		"xnu_thread_names|xnu/darling/tests/thread-names.c||"
		"appkit_button_alternate_title|cocotron/tests/appkit-button-alternate-title.m|AppKit|DISPLAY"
		"coregraphics_cgevent_source_flags_window_system|cocotron/tests/cgevent-source-flags-window-system.m|ApplicationServices|DISPLAY"
		"appkit_scroll_view_delegate|cocotron/tests/appkit-scroll-view-delegate.m|AppKit|DISPLAY"
		"appkit_popup_set_title|cocotron/tests/appkit-popup-set-title.m|AppKit|DISPLAY"
		"appkit_tracking_area_no_moved_during_drag|cocotron/tests/appkit-tracking-area-no-moved-during-drag.m|AppKit,ApplicationServices|X11"
		"appkit_image_item_provider|cocotron/tests/appkit-image-item-provider.m|AppKit|X86_64,ARC"
		"appkit_text_delegate_protocols|cocotron/tests/appkit-text-delegate-protocols.m|AppKit|DISPLAY"
		"quartzcore_layer_animation_redraws|cocotron/tests/quartzcore-layer-animation-redraws.m|AppKit,QuartzCore|DISPLAY"
		"quartzcore_layer_dynamic_overrides|cocotron/tests/quartzcore-layer-dynamic-overrides.m|QuartzCore,CoreGraphics|"
		"quartzcore_layer_dynamic_properties|cocotron/tests/quartzcore-layer-dynamic-properties.m|AppKit,QuartzCore|DISPLAY"
		"foundation_nsitemprovider_type_conformance|foundation/tests/nsitemprovider-type-conformance.m|CoreServices|X86_64,ARC"
		"foundation_nsitemprovider_load_object|foundation/tests/nsitemprovider-load-object.m|CoreServices|X86_64"
		"appkit_unreadable_nib|cocotron/tests/appkit-unreadable-nib.m|AppKit|"
		"appkit_about_panel_options|cocotron/tests/appkit-about-panel-options.m|AppKit|DISPLAY"
		"appkit_spelling_panel|cocotron/tests/appkit-spelling-panel.m|AppKit|DISPLAY"
		"coregraphics_tone_mapping_draw|cocotron/tests/coregraphics-tone-mapping-draw.c|CoreGraphics,CoreFoundation|X86_64"
		"coretext_integer_line_metrics|cocotron/tests/coretext-integer-line-metrics.c|CoreText,CoreFoundation|"
		"quartzcore_remote_external_effect|cocotron/tests/quartzcore-remote-external-effect.m|QuartzCore|"
		"appkit_window_titlebar_vc_appearance|cocotron/tests/appkit-window-titlebar-vc-appearance.m|AppKit|DISPLAY"
		"appkit_touchbar_item_coding|cocotron/tests/appkit-touchbar-item-coding.m|AppKit|"
		"appkit_view_clips_to_bounds_layer|cocotron/tests/appkit-view-clips-to-bounds-layer.m|AppKit,QuartzCore|DISPLAY"
		"appkit_visual_effect_view_mask_image|cocotron/tests/appkit-visual-effect-view-mask-image.m|AppKit|DISPLAY"
		"appkit_layer_inherits_contents_scale|cocotron/tests/appkit-layer-inherits-contents-scale.m|AppKit,QuartzCore|DISPLAY"
		"appkit_image_cgimage_scale|cocotron/tests/appkit-image-cgimage-scale.m|AppKit,CoreGraphics|"
		"appkit_image_files_for_scales|cocotron/tests/appkit-image-files-for-scales.m|AppKit|"
		"appkit_accessibility_hit_test|cocotron/tests/appkit-accessibility-hit-test.m|AppKit,ApplicationServices|DISPLAY"
		"appkit_ib_custom_formatter_nib|cocotron/tests/appkit-ib-custom-formatter-nib.m|AppKit|"
		"appkit_opengl_update_second_thread|cocotron/tests/appkit-opengl-update-second-thread.m|AppKit,OpenGL|DISPLAY"
		"appkit_system_symbol_filter_bar|cocotron/tests/appkit-system-symbol-filter-bar.m|AppKit|DISPLAY"
		"appkit_textfield_textview_command|cocotron/tests/appkit-textfield-textview-command.m|AppKit|DISPLAY"
		"appkit_textfield_placeholder_font|cocotron/tests/appkit-textfield-placeholder-font.m|AppKit|DISPLAY"
		"appkit_view_invalidate_tells_superview|cocotron/tests/appkit-view-invalidate-tells-superview.m|AppKit|DISPLAY"
		"appkit_view_update_constraints_flag|cocotron/tests/appkit-view-update-constraints-flag.m|AppKit|DISPLAY"
		"quartzcore_calayer_subclass_ivars|cocotron/tests/quartzcore-calayer-subclass-ivars.m|QuartzCore|"
		"quartzcore_nested_transaction_values|cocotron/tests/quartzcore-nested-transaction-values.m|Foundation,QuartzCore|"
		"quartzcore_contents_scale|cocotron/tests/quartzcore-contents-scale.m|QuartzCore,CoreGraphics|"
		"xnu_proc_info_memory_diskio|xnu/darling/tests/proc-info-memory-diskio.c||"
		"libnetwork_data_transfer_report_all_paths|libnetwork/tests/nw_data_transfer_report_all_paths.c|Network|"
		"appkit_event_loop_raise|cocotron/tests/appkit-event-loop-raise.m|AppKit|DISPLAY"
		"appkit_process_commands_handlers|cocotron/tests/appkit-process-commands-handlers.m|AppKit|DISPLAY"
		"appkit_front_process_raise|cocotron/tests/appkit-front-process-raise.m|AppKit|DISPLAY"
		"appkit_process_command_at_start|cocotron/tests/appkit-process-command-at-start.m|AppKit|DISPLAY"
		"appkit_accessibility_server|cocotron/tests/appkit-accessibility-server.m|AppKit,ApplicationServices|DISPLAY"
		"appkit_wayland_queued_raise|cocotron/tests/appkit-wayland-queued-raise.m|AppKit,CoreGraphics|DISPLAY"
		"appkit_wayland_attached_sheet|cocotron/tests/appkit-wayland-attached-sheet.m|AppKit|DISPLAY"
		"appkit_workspace_front_from_threads|cocotron/tests/appkit-workspace-front-from-threads.m|AppKit,ApplicationServices|DISPLAY"
		"cg_display_stream_420|cocotron/tests/cg-display-stream-420.m|Cocoa,CoreGraphics,IOSurface|DISPLAY X11"
		"foundation_keyed_unarchiver_class_hints|foundation/tests/keyed-unarchiver-class-hints.m|Foundation|")
	string(REPLACE "|" ";" entry "${entry};")
	list(GET entry 0 name)
	list(GET entry 1 source)
	list(GET entry 2 frameworks)
	list(GET entry 3 options)
	# The test of a submodule change that the pin does not have yet
	if (name IN_LIST pending_submodule_tests AND NOT EXISTS "${CMAKE_SOURCE_DIR}/src/external/${source}")
		continue()
	endif()
	string(REPLACE "," ";" frameworks "${frameworks}")
	set(runner ${DARLING_TEST_RUNNER})
	if (options MATCHES DISPLAY)
		set(runner sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER})
	endif()
	# An X11 test is skipped on Wayland, where a program cannot restack its windows.
	if (options MATCHES X11)
		set(runner sh ${CMAKE_CURRENT_SOURCE_DIR}/with-x11.sh ${DARLING_TEST_RUNNER})
	endif()
	# A Wayland test is skipped without a Wayland compositor.
	if (options MATCHES WAYLAND)
		set(runner sh ${CMAKE_CURRENT_SOURCE_DIR}/with-wayland.sh ${DARLING_TEST_RUNNER})
	endif()
	# The result must not depend on the host's fonts.
	if (options MATCHES TEST_FONTS)
		set(runner sh ${CMAKE_CURRENT_SOURCE_DIR}/with-test-fonts.sh ${runner})
	endif()
	set(archs x86_64 i386)
	# The exception test knows 64-bit thread states only, so it is built for x86_64 alone.
	if (options MATCHES X86_64)
		set(archs x86_64)
	endif()
	foreach (arch IN LISTS archs)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target ${name}_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/${source}")
		target_link_libraries(${target} system objc Foundation ${frameworks})
		# Tests may name their own functions check(), which AssertMacros.h would take over.
		target_compile_definitions(${target} PRIVATE __ASSERT_MACROS_DEFINE_VERSIONS_WITHOUT_UNDERSCORES=0)
		if (options MATCHES ARC)
			target_compile_options(${target} PRIVATE -fobjc-arc)
		endif()
		add_test(NAME ${target} COMMAND ${runner} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endforeach()
endforeach()

# It draws thousands of frames, each with another thread changing the layers: 239 s on a slow host with a software
# renderer. Fewer rounds would catch the race less often.
foreach (arch IN ITEMS x86_64 i386)
	if (TEST quartzcore_shadow_shapes_threads_${arch})
		set_tests_properties(quartzcore_shadow_shapes_threads_${arch} PROPERTIES TIMEOUT 600)
	endif()
endforeach()

# On X11 a window that another test opens on top and closes again makes them draw whole frames, and hides what one of them
# reads from the screen.
foreach (arch IN ITEMS x86_64 i386)
	foreach (test IN ITEMS quartzcore_window_partial_frames_${arch} quartzcore_window_uncovered_${arch})
		if (TEST ${test})
			set_tests_properties(${test} PROPERTIES RUN_SERIAL TRUE)
		endif()
	endforeach()
endforeach()

# Screen capture through a ScreenCast portal, with the stand-in of cocotron's coregraphics-portal-displays/run.py, whose
# cases follow the frameworks.
list(GET DARLING_TEST_RUNNER 0 launcher)
foreach (entry IN ITEMS
		"coregraphics_portal_displays|coregraphics-portal-displays.m|CoreGraphics,IOSurface|both,main,other,scaled,nopos,refused,desktop,placed,part,small"
		"cg_display_stream_frame_time|cg-display-stream-frame-time.m|CoreGraphics,IOSurface|rate"
		"cg_portal_capture_allowed|cg-portal-capture-allowed.m|Cocoa,CoreGraphics,IOSurface|main"
		"cg_portal_window_pictures|cg-portal-window-pictures.m|Cocoa,CoreGraphics|both,main,other,scaled")
	string(REPLACE "|" ";" entry "${entry}")
	list(GET entry 0 name)
	list(GET entry 1 source)
	list(GET entry 2 frameworks)
	list(GET entry 3 cases)
	string(REPLACE "," ";" frameworks "${frameworks}")
	string(REPLACE "," ";" cases "${cases}")
	# The test of a submodule change that the pin does not have yet
	if (NOT EXISTS "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/${source}")
		continue()
	endif()
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target ${name}_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/${source}")
		target_link_libraries(${target} system objc Foundation ${frameworks})
		add_test(NAME ${target} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-portal-stand-in.sh "${ENABLE_PIPEWIRE_CAPTURE}" ${launcher}
			"${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/coregraphics-portal-displays/run.py" $<TARGET_FILE:${target}> ${cases})
		set_tests_properties(${target} PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
	endforeach()
endforeach()

# Events posted through a RemoteDesktop portal, with a stand-in portal in a compositor of its own (needs sway).
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS OR NOT EXISTS "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/cg-event-post-portal.m")
		continue()
	endif()
	set(target cg_event_post_portal_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/cg-event-post-portal.m")
	target_link_libraries(${target} system objc Foundation Cocoa)
	add_test(NAME ${target} COMMAND sh -c "command -v sway >/dev/null && command -v wayland-scanner >/dev/null && { [ -n \"$WLR_PROTOCOLS\" ] || pkg-config wlr-protocols; } || exit 77; exec \"$@\"" sh
		python3 "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/cg-event-post-portal/run.py" $<TARGET_FILE:${target}> ${launcher} shell)
	set_tests_properties(${target} PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endforeach()

# sys/socket.h declares sendfile() only without _POSIX_C_SOURCE. Undeclared, a 32-bit program passes its offset as an int.
foreach (arch IN ITEMS x86_64 i386)
	if (TARGET xnu_sendfile_no_sigpipe_${arch})
		target_compile_options(xnu_sendfile_no_sigpipe_${arch} PRIVATE -U_POSIX_C_SOURCE)
	endif()
endforeach()

# sys/ptrace.h needs caddr_t, which sys/types.h defines only without _POSIX_C_SOURCE.
foreach (arch IN ITEMS x86_64 i386)
	if (TARGET xnu_ptrace_attach_starting_${arch})
		target_compile_options(xnu_ptrace_attach_starting_${arch} PRIVATE -U_POSIX_C_SOURCE "SHELL:-include sys/types.h")
	endif()
endforeach()

# These check more than on macOS when they know that they run on Darling.
foreach (name IN ITEMS appkit_image_item_provider foundation_nsitemprovider_type_conformance)
	if (TARGET ${name}_x86_64)
		target_compile_definitions(${name}_x86_64 PRIVATE DARLING=1)
	endif()
endforeach()

# Both write the same image files beside the program.
if (TARGET appkit_image_files_for_scales_x86_64 AND TARGET appkit_image_files_for_scales_i386)
	set_tests_properties(appkit_image_files_for_scales_x86_64 appkit_image_files_for_scales_i386 PROPERTIES
		RESOURCE_LOCK appkit_image_files_for_scales)
endif()

# With the capture backend built in, a capture can still fail where access is granted.
foreach (arch IN ITEMS x86_64 i386)
	if (HAVE_PIPEWIRE AND TARGET coregraphics_screen_capture_access_${arch})
		target_compile_definitions(coregraphics_screen_capture_access_${arch} PRIVATE CAPTURE_BACKEND)
	endif()
endforeach()

# These read a nib next to the program.
foreach (name IN ITEMS box_content_view nib_custom_view_attributes)
	string(REPLACE "_" "-" nib "appkit-${name}.nib")
	foreach (arch IN ITEMS x86_64 i386)
		if (TARGET appkit_${name}_${arch})
			add_custom_command(TARGET appkit_${name}_${arch} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
				"${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/${nib}" "$<TARGET_FILE_DIR:appkit_${name}_${arch}>/${nib}")
		endif()
	endforeach()
endforeach()

foreach (arch IN ITEMS x86_64 i386)
	if (TARGET appkit_activate_focused_application_${arch})
		set_tests_properties(appkit_activate_focused_application_${arch} PROPERTIES RUN_SERIAL TRUE)
	endif()
	# It posts keys and clicks, which go to whichever window has the focus.
	if (TARGET appkit_nonactivating_panel_${arch})
		set_tests_properties(appkit_nonactivating_panel_${arch} PROPERTIES RUN_SERIAL TRUE)
	endif()
endforeach()

# AppKit: screen fonts are the default of a layout manager only in programs linked against an SDK older than 10.8, so
# the same test is built for both sides.
foreach (variant IN ITEMS "" _old_sdk)
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target appkit_screen_font_metrics${variant}_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES ${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-screen-font-metrics.m)
		target_link_libraries(${target} system objc Foundation AppKit CoreText)
		if (variant)
			target_link_options(${target} PRIVATE "LINKER:-sdk_version,10.7")
		endif()
		add_test(NAME ${target} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER}
			$<TARGET_FILE:${target}> /Volumes/SystemRoot${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/fixtures/fonts/DejaVuSans.ttf)
		set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endforeach()
endforeach()

# AppKit: the menu bar window of an application without windows. Each test is written for one backend and skips
# itself on the other.
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target appkit_menu_bar_without_windows_${arch})
	add_darling_executable(${target} ARCHS ${arch}
		SOURCES ${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-menu-bar-without-windows.m)
	target_link_libraries(${target} system objc Foundation AppKit)
	foreach (backend IN ITEMS x11 wayland)
		set(test appkit_menu_bar_without_windows_${backend}_${arch})
		add_test(NAME ${test} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER}
			$<TARGET_FILE:${target}> ${backend})
		set_tests_properties(${test} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 SKIP_REGULAR_EXPRESSION "^SKIP:")
		# It checks application activation, which another test on the same display takes away.
		set_tests_properties(${test} PROPERTIES RUN_SERIAL TRUE)
	endforeach()
endforeach()

# CoreGraphics: a placed toplevel window is exactly at its frame and, when it takes keyboard input, gets the keyboard by a
# click only. The test runs its own KWin with two outputs (the click is checked by hand, see coregraphics.py).
list(GET DARLING_TEST_RUNNER 0 darling_launcher)
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target coregraphics_wayland_placed_windows_${arch})
	set(dir ${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/wayland-placed-windows)
	add_darling_executable(${target} ARCHS ${arch} SOURCES ${dir}/coregraphics.m)
	target_link_libraries(${target} system objc Foundation CoreGraphics)
	add_test(NAME ${target} COMMAND sh -c
		"command -v kwin_wayland && command -v kscreen-doctor && command -v gdbus || exit 77; [ -f \"$KWIN_FAKE_INPUT_XML\" ] || { echo 'skipped: the protocol XML of KWin fake input was not found at configure time'; exit 77; }; exec python3 \"$@\""
		sh ${dir}/coregraphics.py $<TARGET_FILE:${target}> kwin)
	set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE
		# The test reads the window stack from what KWin's scripts print, which Qt logs only when told to.
		ENVIRONMENT "DARLING=${darling_launcher};PYTHONUNBUFFERED=1;QT_LOGGING_RULES=kwin_scripting.debug=true;QT_FORCE_STDERR_LOGGING=1;KWIN_FAKE_INPUT_XML=${KWIN_FAKE_INPUT_XML}")
endforeach()

# libdispatch: data objects are destroyed with their last reference, dispatch's or Objective-C's
darling_guest_test(libdispatch_data_release LIBRARIES CoreFoundation)
# libdispatch: global and created queues run their work with the class that was asked for
darling_guest_test(libdispatch_queue_classes ARCHS x86_64 i386 arm64)

# libm: the functions behind the simd round()
foreach (arch IN ITEMS x86_64 i386 arm64)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target libm_simd_round_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/simd_round.c")
	add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 60)
endforeach()

# launchd: the XPC services bundled in an application
foreach (arch IN ITEMS x86_64 i386 arm64)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target xpc_bundled_services_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/xpc_bundled_services.c)
	add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 120)
endforeach()

# darlingserver: EVFILT_PROC exit status, real-time thread policy, special ports, work intervals
foreach (name IN ITEMS kqueue_exit_status thread_policy_realtime thread_special_port_guarded work_interval_flags)
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target ${name}_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/${name}.c")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endforeach()

# launchd: a registered service outlasts the per-user launchd's idle exit
foreach (arch IN ITEMS x86_64 i386 arm64)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target launchd_registration_idle_exit_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/launchd_registration_idle_exit.c)
	add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 90)
endforeach()

# mldr: no process outlives its darlingserver (kills the server of a private prefix without a PID namespace)
list(GET DARLING_TEST_RUNNER 0 darling_launcher)
foreach (arch IN ITEMS x86_64 i386 arm64)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target mldr_server_death_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mldr_server_death.c)
	# /bin/bash: "bash" alone would name the guest's bash target
	add_test(NAME ${target} COMMAND /bin/bash ${CMAKE_CURRENT_SOURCE_DIR}/../mldr-server-death-host.sh
		${darling_launcher} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 600)
endforeach()

# OpenGL
darling_guest_test(opengl_iosurface_cpu_writes DISPLAY LIBRARIES OpenGL IOSurface CoreFoundation)
darling_guest_test(opengl_viewless_flush DISPLAY LIBRARIES AppKit OpenGL)
darling_guest_test(opengl_viewless_flush_cgl DISPLAY LIBRARIES OpenGL)

# AppKit: view to backing store conversions
darling_guest_test(appkit_view_backing_flipped DISPLAY LIBRARIES AppKit Foundation)
# Headers that must not hide the protocols of AppKit
darling_guest_test(coreaudiokit_appkit_protocols LIBRARIES AppKit Foundation)
darling_guest_test(iobluetoothui_appkit_protocols LIBRARIES AppKit Foundation)
darling_guest_test(appkit_text_content_type DISPLAY LIBRARIES AppKit Foundation)

# Activating a color well sends no action
darling_guest_test(appkit_color_well_activation DISPLAY ARCHS x86_64 i386 arm64 LIBRARIES AppKit Foundation)
# A control and its cell bound to one key write the object once
darling_guest_test(appkit_slider_bound_twice DISPLAY ARCHS x86_64 i386 arm64 LIBRARIES AppKit Foundation)
# A color panel with no color leaves its picker as it was
darling_guest_test(appkit_color_panel_nil_color DISPLAY ARCHS x86_64 i386 arm64 LIBRARIES AppKit Foundation)
darling_guest_test(mapkit_pitch_button DISPLAY LIBRARIES MapKit AppKit Foundation)

# AuthenticationServices
foreach (name IN ITEMS constants controller passkey_configuration web_session_error_domain)
	darling_guest_test(authenticationservices_${name} LIBRARIES AuthenticationServices)
endforeach()
darling_guest_test(authenticationservices_web_session_request ARC ARCHS x86_64 LIBRARIES AuthenticationServices)
darling_guest_test(authservices_scope_callback LIBRARIES AuthenticationServices)

# libSystem: fork() and posix_spawn() while other threads are in kevent
darling_guest_test(kqueue_fork_locks ARCHS x86_64 i386 arm64)

# WebKit's legacy classes for a macOS bundle loaded into a macOS process and into a Mac Catalyst one
if (COMPONENT_gui AND "x86_64" IN_LIST DARLING_ARCHS)
	darling_guest_test(catalyst_legacy_webkit ARCHS x86_64)
	set_property(TARGET catalyst_legacy_webkit_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -Wl,-sectcreate,__DATA,__allow_alt_plat,${CMAKE_CURRENT_SOURCE_DIR}/catalyst_legacy_webkit.m")
	list(GET DARLING_TEST_RUNNER 0 launcher)
	add_test(NAME catalyst_legacy_webkit_forced_x86_64
		COMMAND ${launcher} shell /usr/bin/env DYLD_FORCE_PLATFORM=6
			/Volumes/SystemRoot$<TARGET_FILE:catalyst_legacy_webkit_x86_64>)
	set_tests_properties(catalyst_legacy_webkit_forced_x86_64 PROPERTIES TIMEOUT 120)

	set(bundle_dir ${CMAKE_CURRENT_BINARY_DIR}/catalyst_legacy_webkit.bundle/Contents)
	file(WRITE ${bundle_dir}/Info.plist
"<?xml version=\"1.0\" encoding=\"UTF-8\"?>
<plist version=\"1.0\"><dict>
	<key>CFBundleExecutable</key><string>catalyst_legacy_webkit</string>
	<key>CFBundlePackageType</key><string>BNDL</string>
	<key>NSPrincipalClass</key><string>LegacyWebKitCheck</string>
</dict></plist>
")
	add_darling_bundle(catalyst_legacy_webkit_bundle "" ${CMAKE_CURRENT_LIST_DIR}/catalyst_legacy_webkit_bundle.m)
	target_link_libraries(catalyst_legacy_webkit_bundle system objc Foundation WebKit)
	set_target_properties(catalyst_legacy_webkit_bundle PROPERTIES
		OUTPUT_NAME catalyst_legacy_webkit PREFIX "" SUFFIX "" LIBRARY_OUTPUT_DIRECTORY ${bundle_dir}/MacOS)
	add_dependencies(catalyst_legacy_webkit_x86_64 catalyst_legacy_webkit_bundle)
endif()

# libkqueue: the child of fork() keeps its standard input whatever the parent's kqueues watch
darling_guest_test(kqueue_fork_keeps_stdin ARCHS x86_64 i386 arm64)

# dyld: the __interpose section of a library in the format of Mac OS X 10.5, without bind opcodes
set(DYLIB_INSTALL_NAME "@executable_path/libinterpose_classic_lib.dylib")
set(DARLING_LIB_ARCHS ${DARLING_ARCHS})
list(FILTER DARLING_LIB_ARCHS INCLUDE REGEX "^(x86_64|i386)$")
if (DARLING_LIB_ARCHS)
	add_darling_library(interpose_classic_lib ${CMAKE_CURRENT_LIST_DIR}/interpose_classic_lib.c)
	target_link_libraries(interpose_classic_lib system)
	set_property(TARGET interpose_classic_lib APPEND_STRING PROPERTY LINK_FLAGS " -mmacosx-version-min=10.5")
	darling_guest_test(interpose_classic ARCHS ${DARLING_LIB_ARCHS} LIBRARIES interpose_classic_lib)
endif()
unset(DARLING_LIB_ARCHS)
unset(DYLIB_INSTALL_NAME)
if (DARLING_PPC)
	darling_ppc_library(interpose_classic_lib
		SOURCES interpose_classic_lib.c
		INSTALL_NAME "@executable_path/libinterpose_classic_lib.dylib"
		LIBRARIES system)
	darling_ppc_executable(interpose_classic
		SOURCES interpose_classic.c
		START_FILE crt1.10.5
		LIBRARIES interpose_classic_lib system)
	add_custom_target(interpose_classic_ppc_build ALL)
	add_dependencies(interpose_classic_ppc_build interpose_classic_ppc)
	add_test(NAME interpose_classic_ppc COMMAND ${DARLING_TEST_RUNNER} "$<TARGET_PROPERTY:interpose_classic_ppc,PPC_FILE>")
	set_tests_properties(interpose_classic_ppc PROPERTIES TIMEOUT 120)
endif()

# dyld: fork() while dlopen() runs an initializer
set(DYLIB_INSTALL_NAME "@executable_path/libfork_dlopen_initializer_lib.dylib")
add_darling_library(fork_dlopen_initializer_lib ${CMAKE_CURRENT_LIST_DIR}/fork_dlopen_initializer_lib.c)
target_link_libraries(fork_dlopen_initializer_lib system)
unset(DYLIB_INSTALL_NAME)
darling_guest_test(fork_dlopen_initializer ARCHS x86_64 i386 arm64)
foreach (arch IN ITEMS x86_64 i386 arm64)
	if (TARGET fork_dlopen_initializer_${arch})
		add_dependencies(fork_dlopen_initializer_${arch} fork_dlopen_initializer_lib)
	endif()
endforeach()

# dyld: a library path spelt in another case than the file system has it
set(DYLIB_INSTALL_NAME "@rpath/libdyld_name_lookup_lib.dylib")
add_darling_library(dyld_name_lookup_lib ${CMAKE_CURRENT_LIST_DIR}/dyld_name_lookup_lib.c)
target_link_libraries(dyld_name_lookup_lib system)
unset(DYLIB_INSTALL_NAME)
foreach (arch IN ITEMS x86_64 i386 arm64)
	if ("${arch}" IN_LIST DARLING_ARCHS)
		add_darling_executable(dyld_name_lookup_${arch} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_LIST_DIR}/dyld_name_lookup.c)
		target_link_libraries(dyld_name_lookup_${arch} system)
		set_property(TARGET dyld_name_lookup_${arch} APPEND_STRING PROPERTY LINK_FLAGS
			" -Wl,-rpath,@executable_path/../Plugins")
		add_dependencies(dyld_name_lookup_${arch} dyld_name_lookup_lib)
		add_test(NAME dyld_name_lookup_${arch} COMMAND ${DARLING_TEST_RUNNER}
			$<TARGET_FILE:dyld_name_lookup_${arch}> $<TARGET_FILE:dyld_name_lookup_lib>)
		set_tests_properties(dyld_name_lookup_${arch} PROPERTIES TIMEOUT 240)
	endif()
endforeach()
if (DARLING_PPC)
	darling_ppc_library(dyld_name_lookup_ppc_lib
		SOURCES dyld_name_lookup_lib.c
		INSTALL_NAME "@rpath/libdyld_name_lookup_lib.dylib"
		LIBRARIES system)
	darling_ppc_executable(dyld_name_lookup
		SOURCES dyld_name_lookup.c
		START_FILE crt1.10.5
		LINK_OPTIONS -rpath @executable_path/../Plugins
		LIBRARIES system)
	add_custom_target(dyld_name_lookup_ppc_build ALL)
	add_dependencies(dyld_name_lookup_ppc_build dyld_name_lookup_ppc dyld_name_lookup_ppc_lib_ppc)
	add_test(NAME dyld_name_lookup_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:dyld_name_lookup_ppc,PPC_FILE>" "$<TARGET_PROPERTY:dyld_name_lookup_ppc_lib_ppc,PPC_FILE>")
	set_tests_properties(dyld_name_lookup_ppc PROPERTIES TIMEOUT 240)
endif()

# libsystem_kernel: joined threads leave no memory mapped behind
darling_guest_test(thread_exit_memory ARCHS x86_64 i386 arm64)

# the message handlers of the host libtiff; i386 and ppc programs get no error handlers
darling_guest_test(tiff_message_handlers ARCHS x86_64 arm64)

# what follows the tag of TIFFSetField and TIFFGetField, and a directory printed to a FILE
darling_guest_test(tiff_fields ARCHS x86_64 arm64)

# proc_info: the listed threads can be asked about
darling_guest_test(proc_list_threads ARCHS x86_64 i386 arm64)

# the host's CPU type, for each architecture a program can run as
darling_guest_test(host_info_cpu_subtype ARCHS x86_64 i386 arm64)

# libpthread: the work queue features of the emulated kernel
darling_guest_test(pthread_workqueue_features ARCHS x86_64 i386 arm64)

# a signal to a thread that sleeps in the kernel
darling_guest_test(signal_interrupts_wait ARCHS x86_64 i386 arm64)

# POSIX named semaphores
darling_guest_test(posix_named_semaphore ARCHS x86_64 i386 arm64)

# libsystem_kernel: both ends of a pseudo-terminal are terminals
darling_guest_test(isatty_pty_master ARCHS x86_64 i386 arm64)

# getsockopt(TCP_CONNECTION_INFO)
darling_guest_test(tcp_connection_info ARCHS x86_64 i386 arm64)

# vm_remap() of darlingserver
darling_guest_test(vm_remap_protection LIBRARIES CoreFoundation)

# CoreFoundation
darling_guest_test(cfnumber_small_types ARC LIBRARIES CoreFoundation)
darling_guest_test(cfnumber_boolean LIBRARIES CoreFoundation)

# The audio output unit has its device buffer frame size range
darling_guest_test(auhal_buffer_frame_size_range LIBRARIES AudioToolbox AudioUnit CoreAudio CoreFoundation)

darling_guest_test(audioconverter_surplus ARCHS x86_64 i386 arm64 LIBRARIES AudioToolbox CoreFoundation)
darling_guest_test(audioconverter_fill_buffer ARCHS x86_64 i386 arm64 LIBRARIES AudioToolbox CoreFoundation)
darling_guest_test(audiounit_surplus_render ARCHS x86_64 i386 arm64 LIBRARIES AudioToolbox AudioUnit CoreFoundation)
darling_guest_test(audiounit_callback_buffer ARCHS x86_64 i386 arm64 LIBRARIES AudioToolbox AudioUnit CoreFoundation)

# libsqlite3
darling_guest_test(sqlite_wal_synchronous LIBRARIES sqlite3)
darling_guest_test(sqlite_modules LIBRARIES sqlite3)

# AddressBookCore re-exports AddressBook
if (TARGET AddressBookCore AND DARLING_ARCHS_64BIT)
	darling_guest_test(addressbookcore_names ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(addressbookcore_names_${arch} AddressBookCore)
	endforeach()
endif()

# EAP8021X
if (TARGET EAP8021X)
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target eap8021x_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/eap8021x.c)
		add_dependencies(${target} EAP8021X)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# APFS
if (TARGET APFS)
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target apfs_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/apfs.c)
		add_dependencies(${target} APFS)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# Weakly imported calls of libnetwork, libsqlite3, libxar and Metal
darling_guest_test(weak_imports LIBRARIES Metal libnetwork sqlite3 xar)

# TailspinSymbolication
if (TARGET TailspinSymbolication)
	darling_guest_test(tailspinsymbolication ARCHS x86_64 i386)
	foreach (arch IN ITEMS x86_64 i386)
		if (TARGET tailspinsymbolication_${arch})
			add_dependencies(tailspinsymbolication_${arch} TailspinSymbolication)
		endif()
	endforeach()
endif()

# SymptomShared
if (TARGET SymptomShared)
	darling_guest_test(symptomshared ARCHS x86_64 i386 arm64)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (TARGET symptomshared_${arch})
			add_dependencies(symptomshared_${arch} SymptomShared)
		endif()
	endforeach()
endif()

# OpenGL and AppKit
darling_guest_test(opengl_window_surface_visual DISPLAY LIBRARIES AppKit CoreGraphics OpenGL)
darling_guest_test(opengl_context_set_view DISPLAY LIBRARIES AppKit OpenGL)

# libchannel minimal stub
if (TARGET channel)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target libchannel_test_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/libchannel.c)
		target_compile_options(${target} PRIVATE -std=c11)
		add_dependencies(${target} channel)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# libChineseTokenizer minimal stub
if (TARGET ChineseTokenizer)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target libchinesetokenizer_test_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/libchinesetokenizer.c)
		target_compile_options(${target} PRIVATE -std=c11)
		add_dependencies(${target} ChineseTokenizer)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CSExattrCrypto minimal stub
if (TARGET CSExattrCrypto)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target csexattrcrypto_test_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/csexattrcrypto.c)
		target_compile_options(${target} PRIVATE -std=c11)
		add_dependencies(${target} CSExattrCrypto)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# AutoLoop minimal stub
if (TARGET AutoLoop)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target autoloop_test_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/autoloop.c)
		target_compile_options(${target} PRIVATE -std=c11)
		target_link_libraries(${target} CoreFoundation)
		add_dependencies(${target} AutoLoop)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# ChunkingLibrary minimal stub
if (TARGET ChunkingLibrary)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target chunkinglibrary_test_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/chunkinglibrary.c)
		target_compile_options(${target} PRIVATE -std=c11)
		target_link_libraries(${target} CoreFoundation)
		add_dependencies(${target} ChunkingLibrary)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# InertiaCam minimal stub
if (TARGET InertiaCam)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target inertiacam_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/inertiacam.m)
		add_dependencies(${target} InertiaCam)
		target_link_libraries(${target} objc Foundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# SidecarCore minimal stub
if (TARGET SidecarCore)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target sidecarcore_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/sidecarcore.m)
		add_dependencies(${target} SidecarCore)
		target_link_libraries(${target} objc Foundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# SidecarUI minimal stub (64-bit only)
if (TARGET SidecarUI)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target sidecarui_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/sidecarui.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/SidecarUI/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit SidecarUI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# SharedWebCredentials minimal stub
if (TARGET SharedWebCredentials)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target sharedwebcredentials_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/sharedwebcredentials.m)
		add_dependencies(${target} SharedWebCredentials)
		target_link_libraries(${target} objc Foundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# NetAppsUtilities minimal stub
if (TARGET NetAppsUtilities)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target netappsutilities_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/netappsutilities.m)
		add_dependencies(${target} NetAppsUtilities)
		target_link_libraries(${target} objc Foundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
	darling_guest_test(netapps_safe_add ARCHS x86_64 i386 arm64)
	foreach(arch x86_64 i386 arm64)
		if (TARGET netapps_safe_add_${arch})
			add_dependencies(netapps_safe_add_${arch} NetAppsUtilities)
		endif()
	endforeach()
endif()

# CaptiveNetwork (plain-C dlopen stub test; no Objective-C or Foundation dependency)
if (TARGET CaptiveNetwork)
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target captivenetwork_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/captivenetwork.c)
		add_dependencies(${target} CaptiveNetwork)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# libSMC dynamic symbol and safe-stub smoke test
if (TARGET SMC)
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target libsmc_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/libsmc.c)
		add_dependencies(${target} SMC)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# libCRFSuite
if (TARGET CRFSuite)
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target libcrfsuite_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/libcrfsuite.c)
		add_dependencies(${target} CRFSuite)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# libmecab
if (TARGET mecab)
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target libmecab_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/libmecab.c")
		add_dependencies(${target} mecab)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# libCTGreenTeaLogger minimal stub
if (TARGET CTGreenTeaLogger)
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target libctgreentealogger_test_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/libctgreentealogger.c)
		add_dependencies(${target} CTGreenTeaLogger)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# The Swift API: the Swift runtime has no i386 slice
if (SWIFT_TOOLCHAIN_FOUND AND TARGET AuthenticationServices_x86_64)
	set(as_dir "${CMAKE_SOURCE_DIR}/src/frameworks/AuthenticationServices")
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(authenticationservices_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/authenticationservices_swift.swift"
		FLAGS -Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/external/swift/overlays/shims/overlay-shims.modulemap
			-Xcc "-fmodule-map-file=${as_dir}/swift/module.modulemap" -Xcc "-I${as_dir}/include")
	add_darling_executable(authenticationservices_swift_x86_64 ARCHS x86_64 SOURCES ${authenticationservices_swift_test_OBJECT})
	set_target_properties(authenticationservices_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET authenticationservices_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(authenticationservices_swift_x86_64 AuthenticationServices_x86_64 swiftFoundation swiftCryptoKit)
	target_link_libraries(authenticationservices_swift_x86_64 AuthenticationServices Foundation objc
		"${swift_dir}/libswiftCore.dylib" swiftFoundation swiftCryptoKit)
	add_test(NAME authenticationservices_swift_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:authenticationservices_swift_x86_64>)
	set_tests_properties(authenticationservices_swift_x86_64 PROPERTIES TIMEOUT 120)
endif()

# The Swift API of CoreSpotlight
if (SWIFT_TOOLCHAIN_FOUND AND TARGET CoreSpotlight_x86_64 AND TARGET swiftFoundation)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(corespotlight_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/corespotlight_swift_results.swift"
		MODULES CoreSpotlight Foundation
		FLAGS -DDARLING)
	add_darling_executable(corespotlight_swift_results_x86_64 ARCHS x86_64 SOURCES ${corespotlight_swift_test_OBJECT})
	set_target_properties(corespotlight_swift_results_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET corespotlight_swift_results_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(corespotlight_swift_results_x86_64 CoreSpotlight swiftFoundation)
	target_link_libraries(corespotlight_swift_results_x86_64 CoreSpotlight Foundation objc
		"${swift_dir}/libswiftCore.dylib" swiftFoundation)
	add_test(NAME corespotlight_swift_results_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:corespotlight_swift_results_x86_64>)
	set_tests_properties(corespotlight_swift_results_x86_64 PROPERTIES TIMEOUT 120)
endif()

# The Swift API of CloudKitCode
if (SWIFT_TOOLCHAIN_FOUND AND TARGET CloudKit_x86_64 AND TARGET swiftCloudKit AND TARGET swiftCloudKitCode)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(cloudkitcode_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/cloudkitcode_swift.swift")
	add_darling_executable(cloudkitcode_swift_x86_64 ARCHS x86_64 SOURCES ${cloudkitcode_swift_test_OBJECT})
	set_target_properties(cloudkitcode_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET cloudkitcode_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(cloudkitcode_swift_x86_64 swiftCloudKitCode swiftFoundation)
	target_link_libraries(cloudkitcode_swift_x86_64 swiftCloudKitCode CloudKit Foundation objc
		"${swift_dir}/libswiftCore.dylib" swiftFoundation)
	add_test(NAME cloudkitcode_swift_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:cloudkitcode_swift_x86_64>)
	set_tests_properties(cloudkitcode_swift_x86_64 PROPERTIES TIMEOUT 120)
endif()

# The functions of GeoServicesCore
if (TARGET GeoServicesCore AND DARLING_ARCHS_64BIT)
	darling_guest_test(geoservicescore ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(geoservicescore_${arch} GeoServicesCore)
	endforeach()
endif()

# The Swift API of DeviceRegulatoryInfo
if (TARGET swiftDeviceRegulatoryInfo AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(deviceregulatoryinfo_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/deviceregulatoryinfo_swift.swift"
		MODULES DeviceRegulatoryInfo Foundation
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	add_darling_executable(deviceregulatoryinfo_swift_x86_64 ARCHS x86_64 SOURCES ${deviceregulatoryinfo_swift_test_OBJECT})
	set_target_properties(deviceregulatoryinfo_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET deviceregulatoryinfo_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(deviceregulatoryinfo_swift_x86_64 swiftDeviceRegulatoryInfo swiftFoundation)
	target_link_libraries(deviceregulatoryinfo_swift_x86_64 swiftDeviceRegulatoryInfo Foundation objc
		"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation)
	add_test(NAME deviceregulatoryinfo_swift_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:deviceregulatoryinfo_swift_x86_64>)
	set_tests_properties(deviceregulatoryinfo_swift_x86_64 PROPERTIES TIMEOUT 60)
endif()

# The classes, constants and functions of TelephonyUtilities
if (TARGET swiftTelephonyUtilities)
	foreach (test telephonyutilities_names telephonyutilities_functions)
		darling_guest_test(${test} ARCHS ${DARLING_ARCHS_64BIT})
		foreach (arch IN LISTS DARLING_ARCHS_64BIT)
			add_dependencies(${test}_${arch} swiftTelephonyUtilities)
		endforeach()
	endforeach()
endif()

# The WidgetKit values and calls that applications import besides WidgetCenter, in a macOS and a Mac Catalyst process.
# The Swift modules are for macOS only, so dyld makes the second one a Catalyst process: DYLD_FORCE_PLATFORM works for a
# program that has a section __allow_alt_plat, whatever is in it.
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftWidgetKit AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	set(source "${CMAKE_CURRENT_SOURCE_DIR}/widgetkit_values.swift")
	foreach (name IN ITEMS widgetkit_values widgetkit_values_catalyst)
		set(flags -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
		# WidgetKit imports SwiftUI where that is built, so what imports WidgetKit needs the module maps of SwiftUI.
		if (TARGET swiftSwiftUI)
			get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
			list(APPEND flags ${swiftui_flags})
		endif()
		set(link_flags)
		if (name STREQUAL widgetkit_values_catalyst)
			list(APPEND flags -D TEST_AS_CATALYST)
			set(link_flags "\"-Wl,-sectcreate,__DATA,__allow_alt_plat,${source}\"")
		endif()
		add_darling_swift_object(${name}_test PROGRAM SOURCES "${source}" MODULES Darwin WidgetKit FLAGS ${flags})
		add_darling_executable(${name}_x86_64 ARCHS x86_64 SOURCES ${${name}_test_OBJECT})
		set_target_properties(${name}_x86_64 PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${name}_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\" ${link_flags}")
		add_dependencies(${name}_x86_64 swiftWidgetKit swiftFoundation)
		target_link_libraries(${name}_x86_64 swiftWidgetKit Foundation objc
			"${swift_dir}/libswiftCore.dylib" swiftFoundation)
	endforeach()
	add_test(NAME widgetkit_values_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:widgetkit_values_x86_64>)
	list(GET DARLING_TEST_RUNNER 0 launcher)
	add_test(NAME widgetkit_values_catalyst_x86_64
		COMMAND ${launcher} shell /usr/bin/env DYLD_FORCE_PLATFORM=6
			/Volumes/SystemRoot$<TARGET_FILE:widgetkit_values_catalyst_x86_64>)
	set_tests_properties(widgetkit_values_x86_64 widgetkit_values_catalyst_x86_64 PROPERTIES TIMEOUT 120)
endif()

# The timeline types of WidgetKit and what it adds to SwiftUI
if (TARGET swiftSwiftUI AND TARGET swiftWidgetKit AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(widgetkit_timelines_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/widgetkit_timelines.swift"
		MODULES SwiftUI WidgetKit Foundation Darwin
		PROGRAM
		FLAGS -parse-as-library -D OWN_WIDGETKIT -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols ${swiftui_flags})
	add_darling_executable(widgetkit_timelines_x86_64 ARCHS x86_64 SOURCES ${widgetkit_timelines_test_OBJECT})
	set_target_properties(widgetkit_timelines_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET widgetkit_timelines_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(widgetkit_timelines_x86_64 swiftWidgetKit swiftSwiftUI swiftFoundation)
	target_link_libraries(widgetkit_timelines_x86_64 swiftWidgetKit Foundation CoreFoundation objc
		"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftSwiftUI)
	add_test(NAME widgetkit_timelines_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:widgetkit_timelines_x86_64>)
	set_tests_properties(widgetkit_timelines_x86_64 PROPERTIES TIMEOUT 120)
endif()

# The widget configurations of WidgetKit and its providers that take an intent
if (TARGET swiftSwiftUI AND TARGET swiftWidgetKit AND TARGET swiftAppIntents AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(widgetkit_configurations_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/widgetkit_configurations.swift"
		MODULES SwiftUI AppIntents WidgetKit Foundation Darwin
		PROGRAM
		FLAGS -parse-as-library -D OWN_WIDGETKIT -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols ${swiftui_flags})
	add_darling_executable(widgetkit_configurations_x86_64 ARCHS x86_64 SOURCES ${widgetkit_configurations_test_OBJECT})
	set_target_properties(widgetkit_configurations_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET widgetkit_configurations_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(widgetkit_configurations_x86_64 swiftWidgetKit swiftSwiftUI swiftAppIntents swiftFoundation)
	target_link_libraries(widgetkit_configurations_x86_64 swiftWidgetKit Foundation CoreFoundation objc
		"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftSwiftUI swiftAppIntents)
	add_test(NAME widgetkit_configurations_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:widgetkit_configurations_x86_64>)
	set_tests_properties(widgetkit_configurations_x86_64 PROPERTIES TIMEOUT 120)
endif()

# The Swift API of TelephonyUtilities
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftTelephonyUtilities AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(telephonyutilities_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/telephonyutilities_swift.swift"
		MODULES Foundation TelephonyUtilities)
	add_darling_executable(telephonyutilities_swift_x86_64 ARCHS x86_64 SOURCES ${telephonyutilities_swift_test_OBJECT})
	set_target_properties(telephonyutilities_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET telephonyutilities_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(telephonyutilities_swift_x86_64 swiftTelephonyUtilities swiftFoundation)
	target_link_libraries(telephonyutilities_swift_x86_64 swiftTelephonyUtilities Foundation objc
		"${swift_dir}/libswiftCore.dylib" swiftFoundation)
	add_test(NAME telephonyutilities_swift_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:telephonyutilities_swift_x86_64>)
	set_tests_properties(telephonyutilities_swift_x86_64 PROPERTIES TIMEOUT 120)
endif()

# What RemindersAppIntents answers without reminders
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftRemindersAppIntents AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	set(rai_dir "${CMAKE_SOURCE_DIR}/src/private-frameworks/RemindersAppIntents")
	add_darling_swift_object(remindersappintents_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/reminders_appintents_swift.swift"
		MODULES Foundation AppKit AppIntents RemindersAppIntents
		FLAGS
			-Xcc -fmodule-map-file=${rai_dir}/shims/module.modulemap
			-Xcc -I${rai_dir}/../ReminderKit/include
			-D DARLING)
	add_darling_executable(remindersappintents_swift_x86_64 ARCHS x86_64 SOURCES ${remindersappintents_swift_test_OBJECT})
	set_target_properties(remindersappintents_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET remindersappintents_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(remindersappintents_swift_x86_64 swiftRemindersAppIntents swiftFoundation)
	target_link_libraries(remindersappintents_swift_x86_64 swiftRemindersAppIntents swiftAppIntents swiftAppKit Foundation
		ReminderKit objc "${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation)
	add_test(NAME remindersappintents_swift_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:remindersappintents_swift_x86_64>)
	set_tests_properties(remindersappintents_swift_x86_64 PROPERTIES TIMEOUT 120)
endif()

# Handles of LiveCommunicationKit
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftLiveCommunicationKit AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(livecommunicationkit_handle_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/livecommunicationkit_handle.swift"
		MODULES Foundation LiveCommunicationKit
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target livecommunicationkit_handle_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${livecommunicationkit_handle_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftLiveCommunicationKit swiftFoundation)
		target_link_libraries(${target} swiftLiveCommunicationKit Foundation objc "${swift_dir}/libswiftCore.dylib" swiftFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# The weakly imported Swift API of the system frameworks
if (SWIFT_TOOLCHAIN_FOUND AND TARGET Accessibility_x86_64)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(weak_imports_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/weak_imports_swift.swift"
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	add_darling_executable(weak_imports_swift_x86_64 ARCHS x86_64 SOURCES ${weak_imports_swift_test_OBJECT})
	set_target_properties(weak_imports_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET weak_imports_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	set(frameworks Accessibility ScreenCaptureKit Speech)
	add_dependencies(weak_imports_swift_x86_64 ${frameworks} swiftFoundation swiftExtensionFoundation)
	target_link_libraries(weak_imports_swift_x86_64 ${frameworks} Foundation objc
		"${swift_dir}/libswiftCore.dylib" swiftFoundation swiftExtensionFoundation)
	add_test(NAME weak_imports_swift_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:weak_imports_swift_x86_64>)
	set_tests_properties(weak_imports_swift_x86_64 PROPERTIES TIMEOUT 120)
endif()

# The questions about protocol conformances that the Swift runtime answers from the loaded libraries
if (SWIFT_TOOLCHAIN_FOUND AND DARLING_ARCHS_64BIT AND TARGET swiftFoundation)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	foreach (part swift_conformance_lookup swift_conformance_lookup_plugin)
		add_darling_swift_object(${part}_test
			SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/${part}.swift"
			FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	endforeach ()
	set(targets swift_conformance_lookup_plugin)
	set(DARLING_LIB_ARCHS ${DARLING_ARCHS_64BIT})
	add_darling_library(swift_conformance_lookup_plugin SHARED ${swift_conformance_lookup_plugin_test_OBJECT})
	unset(DARLING_LIB_ARCHS)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target swift_conformance_lookup_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${swift_conformance_lookup_test_OBJECT})
		add_dependencies(${target} swift_conformance_lookup_plugin)
		add_test(NAME ${target}
			COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}> "/Volumes/SystemRoot$<TARGET_FILE:swift_conformance_lookup_plugin>")
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
		list(APPEND targets ${target})
	endforeach ()
	foreach (target IN LISTS targets)
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftFoundation)
		target_link_libraries(${target} Foundation CoreFoundation objc system
			"${swift_dir}/libswiftCore.dylib" swiftFoundation)
	endforeach ()
endif()

# The UUIDs of the displays (ColorSync asks CoreGraphics)
darling_guest_test(colorsync_display_uuid DISPLAY LIBRARIES ColorSync CoreGraphics CoreFoundation)

# ContactsPersistence minimal stub (LP64-only)
if (TARGET ContactsPersistence AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target contactspersistence_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/contactspersistence.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/ContactsPersistence/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/ContactsFoundation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CoreData ContactsFoundation ContactsPersistence)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# EasyConfig minimal stub (LP64-only)
if (TARGET EasyConfig AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target easyconfig_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/easyconfig.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/EasyConfig/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation EasyConfig)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# EmbeddedOSSupportHost
if (TARGET EmbeddedOSSupportHost)
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target embeddedossupporthost_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/embeddedossupporthost.c)
		add_dependencies(${target} EmbeddedOSSupportHost)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# libSystem: every page of the data segments of the loaded images can be read
darling_guest_test(libsystem_image_data_readable ARCHS x86_64 i386 arm64)
# CoreAudio: its own threads can be suspended
darling_guest_test(coreaudio_monitor_thread_suspend LIBRARIES CoreAudio CoreFoundation)
# libDisplayWarpSupport
if (TARGET DisplayWarpSupport)
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target libdisplaywarpsupport_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/libdisplaywarpsupport.c)
		add_dependencies(${target} DisplayWarpSupport)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# No data section of a system image lies inside one word (conservative garbage collectors)
darling_guest_test(image_data_sections_words ARCHS i386)

# AGL: window, view, buffer and full-screen drawables
darling_guest_test(agl_drawables DISPLAY LIBRARIES Carbon AGL OpenGL CoreGraphics)

# AGL: textures from the windows of other contexts
darling_guest_test(agl_surface_texture DISPLAY LIBRARIES Carbon AGL OpenGL)

# AGL: the drawable of a window that is hidden
darling_guest_test(agl_hidden_window_surface DISPLAY LIBRARIES Carbon AGL OpenGL)

# AGL: renderer information is CGL's
darling_guest_test(agl_renderer_info DISPLAY LIBRARIES Carbon AGL OpenGL)

# OpenGL: i386 and PowerPC programs find the same renderer as x86_64 ones
if ("i386" IN_LIST DARLING_ARCHS AND "x86_64" IN_LIST DARLING_ARCHS)
	set(cgl_renderer_programs "")
	foreach(arch x86_64 i386)
		add_darling_executable(cgl_renderer_accelerated_${arch} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/cgl_renderer_accelerated.c)
		target_link_libraries(cgl_renderer_accelerated_${arch} system OpenGL)
		list(APPEND cgl_renderer_programs $<TARGET_FILE:cgl_renderer_accelerated_${arch}>)
	endforeach()
	if (DARLING_PPC AND TARGET OpenGL_ppc)
		darling_ppc_executable(cgl_renderer_accelerated_ppc
			SOURCES cgl_renderer_accelerated.c
			START_FILE crt1.10.5
			LIBRARIES OpenGL system)
		add_custom_target(cgl_renderer_accelerated_ppc_build ALL)
		add_dependencies(cgl_renderer_accelerated_ppc_build cgl_renderer_accelerated_ppc_ppc)
		list(APPEND cgl_renderer_programs "$<TARGET_PROPERTY:cgl_renderer_accelerated_ppc_ppc,PPC_FILE>")
	endif()
	string(REPLACE ";" " " cgl_renderer_runner "${DARLING_TEST_RUNNER}")
	add_test(NAME cgl_renderer_accelerated COMMAND ${CMAKE_COMMAND} -E env "DARLING_RUNNER=${cgl_renderer_runner}"
		sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh sh ${CMAKE_CURRENT_SOURCE_DIR}/cgl_renderer_accelerated.sh
		${cgl_renderer_programs})
	set_tests_properties(cgl_renderer_accelerated PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240)
endif()

# objc: weak references at addresses in every part of the 32-bit space
darling_guest_test(objc_weak_referrer_addresses ARCHS x86_64 i386 LIBRARIES objc)
if (DARLING_PPC AND TARGET objc_ppc)
	darling_ppc_executable(objc_weak_referrer_addresses_ppc
		SOURCES objc_weak_referrer_addresses.c
		START_FILE crt1.10.5
		LIBRARIES objc system)
	add_custom_target(objc_weak_referrer_addresses_ppc_build ALL)
	add_dependencies(objc_weak_referrer_addresses_ppc_build objc_weak_referrer_addresses_ppc_ppc)
	add_test(NAME objc_weak_referrer_addresses_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:objc_weak_referrer_addresses_ppc_ppc,PPC_FILE>")
	set_tests_properties(objc_weak_referrer_addresses_ppc PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
endif()

# X11: 32-bit pixel words in both byte orders (window icon, screen capture)
set(word_order_variants "")
foreach (arch IN ITEMS x86_64 i386)
	if (arch IN_LIST DARLING_ARCHS)
		list(APPEND word_order_variants ${arch})
		add_darling_executable(appkit_x11_word_order_${arch} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/appkit_x11_word_order.c)
		target_link_libraries(appkit_x11_word_order_${arch} system objc CoreFoundation ApplicationServices AppKit)
		set(word_order_program_${arch} $<TARGET_FILE:appkit_x11_word_order_${arch}>)
	endif()
endforeach()
if (DARLING_PPC AND TARGET AppKit_ppc)
	list(APPEND word_order_variants ppc)
	darling_ppc_executable(appkit_x11_word_order_ppc
		SOURCES appkit_x11_word_order.c
		START_FILE crt1.10.5
		LIBRARIES AppKit ApplicationServices CoreFoundation objc system)
	add_custom_target(appkit_x11_word_order_ppc_build ALL)
	add_dependencies(appkit_x11_word_order_ppc_build appkit_x11_word_order_ppc_ppc)
	set(word_order_program_ppc "$<TARGET_PROPERTY:appkit_x11_word_order_ppc_ppc,PPC_FILE>")
endif()
string(REPLACE ";" " " word_order_runner "${DARLING_TEST_RUNNER}")
foreach (arch IN LISTS word_order_variants)
	add_test(NAME appkit_x11_word_order_${arch} COMMAND ${CMAKE_COMMAND} -E env "DARLING_RUNNER=${word_order_runner}"
		sh ${CMAKE_CURRENT_SOURCE_DIR}/appkit_x11_word_order.sh ${word_order_program_${arch}})
	set_tests_properties(appkit_x11_word_order_${arch} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
endforeach()

# AppKit: a window with a layer-backed content view draws and keeps running
darling_guest_test(appkit_layer_backed_window DISPLAY LIBRARIES AppKit QuartzCore CoreGraphics Foundation)
if (DARLING_PPC AND TARGET AppKit_ppc AND TARGET QuartzCore_ppc)
	# The frameworks' headers from the copies that GCC reads (darling_ppc_mirror)
	set(ppc_cocotron "${CMAKE_BINARY_DIR}/src/external/cocotron")
	set(ppc_foundation "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	set(ppc_corefoundation "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror/corefoundation")
	darling_ppc_executable(appkit_layer_backed_window_ppc
		SOURCES appkit_layer_backed_window.m
		INCLUDE_DIRECTORIES
			"${ppc_cocotron}/AppKit/ppc-mirror/cocotron/AppKit/include"
			"${CMAKE_BINARY_DIR}/src/private-frameworks/UIFoundation/ppc-mirror/uifoundation/include"
			"${ppc_cocotron}/QuartzCore/ppc-mirror/quartzcore/include"
			"${ppc_cocotron}/AppKit/ppc-mirror/coreimage-include"
			"${ppc_cocotron}/AppKit/ppc-mirror/corevideo-include"
			"${ppc_cocotron}/CoreData/ppc-mirror/coredata/include"
			"${ppc_cocotron}/CoreText/ppc-mirror/coretext/include"
			"${ppc_cocotron}/CoreGraphics/ppc-mirror/coregraphics/include"
			"${ppc_cocotron}/Onyx2D/ppc-mirror/onyx2d/include"
			"${ppc_corefoundation}/include"
			"${ppc_foundation}/include"
		START_FILE crt1.10.5
		LIBRARIES AppKit QuartzCore CoreImage CoreGraphics Foundation CoreFoundation objc system)
	foreach (mirror IN ITEMS appkit_ppc_mirror_target appkit_ci_ppc_mirror_target appkit_cv_ppc_mirror_target
			uifoundation_ppc_mirror_target quartzcore_ppc_mirror_target coredata_ppc_mirror_target
			coretext_ppc_mirror_target coregraphics_ppc_mirror_target onyx2d_ppc_mirror_target cf_ppc_mirror
			foundation_ppc_mirror_target)
		add_dependencies(appkit_layer_backed_window_ppc_ppc ${mirror})
	endforeach()
	add_custom_target(appkit_layer_backed_window_ppc_build ALL)
	add_dependencies(appkit_layer_backed_window_ppc_build appkit_layer_backed_window_ppc_ppc)
	add_test(NAME appkit_layer_backed_window_ppc COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh
		${DARLING_TEST_RUNNER} "$<TARGET_PROPERTY:appkit_layer_backed_window_ppc_ppc,PPC_FILE>")
	set_tests_properties(appkit_layer_backed_window_ppc PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
endif()

# CoreGraphics: the display calls leave nothing on the heap of a program without an autorelease pool
darling_guest_test(coregraphics_display_calls_memory DISPLAY LIBRARIES ApplicationServices)
# CoreGraphics: processes of every architecture share the window server's state
set(shared_state_programs "")
set(shared_state_variants "")
foreach (arch IN ITEMS x86_64 i386)
	if (arch IN_LIST DARLING_ARCHS)
		add_darling_executable(coregraphics_shared_state_${arch} ARCHS ${arch}
			SOURCES ${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/coregraphics-shared-state-architectures.c)
		target_link_libraries(coregraphics_shared_state_${arch} system CoreFoundation CoreGraphics)
		list(APPEND shared_state_variants ${arch})
		list(APPEND shared_state_programs $<TARGET_FILE:coregraphics_shared_state_${arch}>)
	endif()
endforeach()
if (DARLING_PPC AND TARGET CoreGraphics_ppc)
	darling_ppc_executable(coregraphics_shared_state_ppc
		SOURCES ${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/coregraphics-shared-state-architectures.c
		START_FILE crt1.10.5
		LIBRARIES CoreGraphics CoreFoundation system)
	add_custom_target(coregraphics_shared_state_ppc_build ALL)
	add_dependencies(coregraphics_shared_state_ppc_build coregraphics_shared_state_ppc_ppc)
	list(APPEND shared_state_variants ppc)
	list(APPEND shared_state_programs "$<TARGET_PROPERTY:coregraphics_shared_state_ppc_ppc,PPC_FILE>")
endif()
# the programs that it starts, by the paths they have in the prefix
list(TRANSFORM shared_state_programs PREPEND /Volumes/SystemRoot OUTPUT_VARIABLE shared_state_guest_programs)
foreach (arch program IN ZIP_LISTS shared_state_variants shared_state_programs)
	add_test(NAME coregraphics_shared_state_${arch} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER}
		${program} ${shared_state_guest_programs})
	# it sets the pointer size and holds the display fade reservation, which every program shares
	set_tests_properties(coregraphics_shared_state_${arch} PROPERTIES RUN_SERIAL TRUE TIMEOUT 400 SKIP_RETURN_CODE 77)
endforeach()

# AppKit: a Cocoa window's WindowRef works with AGL
darling_guest_test(appkit_window_ref DISPLAY LIBRARIES Cocoa Carbon AGL OpenGL CoreGraphics)
# CoreGraphics: windows that own each other do not end the connection to the window system
darling_guest_test(cgs_window_owner_cycle DISPLAY LIBRARIES CoreGraphics CoreFoundation)
# OpenGL: drawing into a surface reaches its memory, whatever the length of its rows
darling_guest_test(opengl_iosurface_render_rows DISPLAY LIBRARIES IOSurface OpenGL Foundation CoreFoundation)
# NSLayoutManager: the baseline of a line of the system font
darling_guest_test(appkit_layout_baseline DISPLAY LIBRARIES AppKit Foundation CoreFoundation)
# UIKit, the Objective-C tests. Each needs a display.
foreach (name IN ITEMS
	uikit_accessibility_controls uikit_accessibility_protocol uikit_alert_controller_model
	uikit_animation_dynamics_behaviors uikit_animation_dynamics_interactive uikit_animation_dynamics_properties
	uikit_api_remainder uikit_application_launch uikit_application_state uikit_appservices2_focus_state
	uikit_appservices2_services uikit_appservices_application uikit_appservices_device_screen
	uikit_appservices_layout_guides uikit_appservices_pasteboard uikit_appservices_restoration
	uikit_autolayout_constraints uikit_backdrop_render_mode uikit_bar_item_appearance uikit_bitmap_context uikit_bundle_identifiers uikit_button_titles
	uikit_color_archive uikit_compositional_repeating uikit_constant_values uikit_content_size_adjusting
	uikit_control_target_action
	uikit_controller_initializers uikit_controllers_animation uikit_controllers_bars_edges uikit_controllers_bars_items
	uikit_controllers_bars_presentation uikit_controllers_bars_tabs uikit_controllers_bars_viewcontroller uikit_controllers_observable_scrollview
	uikit_controllers_containers uikit_controllers_presentation uikit_controls_text_images uikit_coverage_classes
	uikit_coverage_constants uikit_coverage_legacy uikit_coverage_members uikit_default_png uikit_device
	uikit_documents_pickers_controllers uikit_documents_pickers_document uikit_documents_pickers_more
	uikit_documents_pickers_printing uikit_documents_pickers_sharing uikit_font_scaled_value uikit_extended_launch_time uikit_font_symbolic_width uikit_geometry uikit_graphics_context uikit_hello_window uikit_image_empty uikit_image_flat_color uikit_image_thumbnail uikit_image_values uikit_input_gesture_recognizers
	uikit_input_menus uikit_input_scroll_physics uikit_insets_offset uikit_key_command_repeat_behavior
	uikit_keyboard_notifications uikit_label_layout uikit_label_system_font uikit_label_text uikit_label_size_to_fit uikit_layout_areas uikit_layout_passes_by_change uikit_layout_random_changes uikit_popover_click_outside uikit_bundle_version uikit_layout_margins uikit_layout_values uikit_legacy_size_with_font
	uikit_lists-leftovers_models uikit_lists-leftovers_views uikit_mac_idiom_setting uikit_nav_clip_underlap uikit_navbar_background_effects uikit_navbar_hides_shadow uikit_nested_collection_view uikit_pasteboard_content_size uikit_label_truncation
	uikit_presentation_window_resize uikit_private_classes uikit_private_constants uikit_private_functions
	uikit_private_geometry uikit_private_methods uikit_private_symbols uikit_remainder_dynamics uikit_remainder_members uikit_scene_configuration uikit_screens
	uikit_scrolling_collectionview uikit_scrolling_indicators uikit_scrolling_scrollview uikit_scrolling_tableview uikit_split_separators uikit_subview_insets uikit_system_color_values uikit_system_black_color
	uikit_table_cell_style uikit_double_pass_frames uikit_first_responder_window uikit_button_same_values uikit_cell_same_values uikit_dynamic_color_class uikit_bar_custom_views uikit_cells_laid_out_alone uikit_text_input_traits_object uikit_mac_idiom uikit_layout_transform uikit_layout_requests uikit_system_spacing uikit_baselines uikit_toolbar_safe_area
	uikit_invalidate_size uikit_search_bar_metrics uikit_tab_sidebar uikit_text_view_font uikit_table_estimated_heights uikit_popover_balloon uikit_presentation_context uikit_presentation_context_area uikit_blur_backgrounds uikit_table_index_headings uikit_view_initializer_chains uikit_sheet_size uikit_table_grouped_sections uikit_text_field_background_view uikit_search_bar_stacked
	uikit_text_attachments uikit_text_drawing uikit_text_formatting_configuration uikit_text_input uikit_navigation_overrides uikit_tab_bar_controller_load
	uikit_text_styles uikit_textkit2_navigation uikit_textleft_search uikit_textleft_services
	uikit_textleft_tokenizer uikit_super_delegates uikit_fitting_size uikit_text_placeholder uikit_view_render uikit_menu_repeat uikit_view_additive uikit_view_descendant uikit_view_disable_animation uikit_view_hierarchy uikit_view_nil_subview
	uikit_views_visual uikit_visual_effect_capture_group uikit_visual_effect_group_name uikit_window_root_sheet uikit_window_scene uikit_trait_change_order uikit_system_symbols)

	if (TARGET UIKitCore AND "x86_64" IN_LIST DARLING_ARCHS)
		add_darling_executable(${name}_x86_64 ARCHS x86_64 SOURCES ${name}.m)
		if (NOT name STREQUAL uikit_textkit2_navigation) # written without ARC
			target_compile_options(${name}_x86_64 PRIVATE -fobjc-arc)
		endif()
		if (name STREQUAL uikit_color_archive)
			target_compile_options(${name}_x86_64 PRIVATE -DDARLING_ONLY)
		endif()
		target_compile_options(${name}_x86_64 PRIVATE -iframework "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks")
		foreach (reexport IN ITEMS UIKitCore PrintKitUI ShareSheet DocumentManager)
			set_property(TARGET ${name}_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
				" -Wl,-dylib_file,/System/iOSSupport/System/Library/PrivateFrameworks/${reexport}.framework/Versions/A/${reexport}:${CMAKE_BINARY_DIR}/src/private-frameworks/${reexport}/${reexport}")
		endforeach()
		add_dependencies(${name}_x86_64 UIKit)
		target_link_libraries(${name}_x86_64 UIKit Foundation CoreGraphics CoreFoundation QuartzCore objc)
		if (name STREQUAL uikit_blur_backgrounds)
			target_link_libraries(${name}_x86_64 OpenGL)
		endif()
		if (name STREQUAL uikit_toolbar_safe_area)
			target_link_libraries(${name}_x86_64 AppKit)
		endif()
		add_test(NAME ${name}_x86_64 COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:${name}_x86_64>)
		set_tests_properties(${name}_x86_64 PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endif()
endforeach()
# The Swift API of UIKit. Each test is a program with its statements at the top level.
if (SWIFT_TOOLCHAIN_FOUND AND TARGET UIKitCore AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	set(uikit_frameworks "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks")
	# The linker has to find what UIKit re-exports by install name.
	set(reexports)
	foreach (name IN ITEMS UIKitCore PrintKitUI ShareSheet DocumentManager)
		string(APPEND reexports " -Wl,-dylib_file,/System/iOSSupport/System/Library/PrivateFrameworks/${name}.framework/Versions/A/${name}:${CMAKE_BINARY_DIR}/src/private-frameworks/${name}/${name}")
	endforeach()
	# darling_uikit_swift_test(<name> [DISPLAY] [ARGS <arg>...])
	function(darling_uikit_swift_test name)
		cmake_parse_arguments(T "DISPLAY" "" "ARGS" ${ARGN})
		set(flags -F "${uikit_frameworks}" -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
		set(frameworks UIKit)
		if (name STREQUAL uikit_trait_bridged_environment_key)
			list(APPEND flags "@${CMAKE_BINARY_DIR}/src/external/swift/openswiftui-test-flags.rsp")
			list(APPEND frameworks swiftSwiftUI)
		endif()
		set(modules)
		set(subdir_modules iOSSupport/UIKit)
		if (name STREQUAL appintents_uikit)
			set(modules AppIntents)
			list(APPEND subdir_modules iOSSupport/_AppIntents_UIKit)
			list(APPEND flags -D PRIVATE_API)
			list(APPEND frameworks swiftAppIntents _AppIntents_UIKit)
		endif()
		add_darling_swift_object(${name}_object PROGRAM
			SOURCES "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/${name}.swift"
			MODULES ${modules} Foundation CoreGraphics Dispatch CoreFoundation ObjectiveC Darwin Symbols
				DeveloperToolsSupport
			SUBDIR_MODULES ${subdir_modules}
			FLAGS ${flags})
		set(target ${name}_x86_64)
		add_darling_executable(${target} ARCHS x86_64 SOURCES ${${name}_object_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			"${reexports}")
		add_dependencies(${target} UIKit swiftFoundation)
		target_link_libraries(${target} ${frameworks} Foundation objc "${swift_dir}/libswiftCore.dylib" swiftFoundation
			swiftCoreGraphics swiftCoreFoundation swiftDispatch swiftObjectiveC swiftDarwin swiftSymbols
			swiftDeveloperToolsSupport)
		set(runner ${DARLING_TEST_RUNNER})
		if (T_DISPLAY)
			set(runner sh ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/with-display.sh ${DARLING_TEST_RUNNER})
		endif()
		add_test(NAME ${target} COMMAND ${runner} $<TARGET_FILE:${target}> ${T_ARGS})
		set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endfunction()

	foreach (name IN ITEMS api_remainder_swift swift_configurations swift_overlay text_formatting_swift
			text_traits_swift)
		darling_uikit_swift_test(uikit_${name})
	endforeach()
	foreach (name IN ITEMS content_unavailable_swift shapes_swift slider_track swift_books swift_books_private
			swift_small_additions swift_scroll_view_menu symbol_effects)
		darling_uikit_swift_test(uikit_${name} DISPLAY)
	endforeach()
	darling_uikit_swift_test(uikit_asset_catalog_swift
		ARGS "/Volumes/SystemRoot${CMAKE_SOURCE_DIR}/tests/coreui-asset-catalog")
	if (TARGET swiftSwiftUI)
		darling_uikit_swift_test(uikit_trait_bridged_environment_key)
	endif()
	if (TARGET _AppIntents_UIKit)
		darling_uikit_swift_test(appintents_uikit DISPLAY)
	endif()
endif()

# Security: a keychain file another process replaced, and what darling-hostcerts-import writes.
foreach (arch IN ITEMS x86_64 i386)
	if ("${arch}" IN_LIST DARLING_ARCHS)
		add_darling_executable(keychain_replaced_${arch} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_LIST_DIR}/keychain_replaced.c)
		target_link_libraries(keychain_replaced_${arch} system Security CoreFoundation)
		add_test(NAME keychain_replaced_${arch}
			COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:keychain_replaced_${arch}>)
		set_tests_properties(keychain_replaced_${arch} PROPERTIES TIMEOUT 240)
	endif()
endforeach()

if ("x86_64" IN_LIST DARLING_ARCHS)
	# Both need the prefix's own services, so they run in its shell rather than through "exec".
	list(GET DARLING_TEST_RUNNER 0 launcher)
	add_darling_executable(hostcerts_import ARCHS x86_64 SOURCES ${CMAKE_CURRENT_LIST_DIR}/hostcerts_import.c)
	target_link_libraries(hostcerts_import system Security CoreFoundation)
	add_test(NAME hostcerts_import
		COMMAND ${launcher} shell /Volumes/SystemRoot$<TARGET_FILE:hostcerts_import> /usr/libexec/darling-hostcerts-import)
	set_tests_properties(hostcerts_import PROPERTIES TIMEOUT 600)

	# Changes the guest's own root certificates for a moment, so nothing else runs beside it.
	add_test(NAME hostcerts_root_store
		COMMAND ${launcher} shell /bin/bash /Volumes/SystemRoot${CMAKE_CURRENT_LIST_DIR}/hostcerts_root_store.sh)
	set_tests_properties(hostcerts_root_store PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
endif()

# HeroDataClient
if (TARGET HeroDataClient AND DARLING_ARCHS_64BIT)
	darling_guest_test(herodataclient ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES ProtocolBuffer HeroDataClient)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		if (TARGET herodataclient_${arch})
			target_include_directories(herodataclient_${arch} PRIVATE
				"${CMAKE_SOURCE_DIR}/src/private-frameworks/HeroDataClient/include")
		endif()
	endforeach()
endif()

# JetPack (LP64 only)
if (ENABLE_TESTS AND TARGET JetPack AND DARLING_ARCHS_64BIT)
	darling_guest_test(jetpack ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES JetPack)
endif()

# ARKitFoundation minimal stub (LP64 only)
if (ENABLE_TESTS AND TARGET ARKitFoundation AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target arkitfoundation_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/arkitfoundation.m")
		target_include_directories(${target} PRIVATE
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/ARKitFoundation/include")
		target_link_libraries(${target} system objc Foundation CoreFoundation ARKitFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# BiometricKit minimal stub (64-bit guest contract test)
if (TARGET BiometricKit AND DARLING_ARCHS_64BIT)
	darling_guest_test(biometrickit ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES BiometricKit)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		if (TARGET biometrickit_${arch})
			target_include_directories(biometrickit_${arch} PRIVATE
				"${CMAKE_SOURCE_DIR}/src/private-frameworks/BiometricKit/include")
		endif()
	endforeach()
endif()

# NetworkExtension personal VPN API (64-bit only)
if (TARGET NetworkExtension AND DARLING_ARCHS_64BIT)
	darling_guest_test(networkextension_vpn ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES NetworkExtension)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		if (TARGET networkextension_vpn_${arch})
			target_include_directories(networkextension_vpn_${arch} PRIVATE
				"${CMAKE_SOURCE_DIR}/src/frameworks/NetworkExtension/include")
		endif()
	endforeach()
endif()

# WritingTools minimal stub (LP64-only)
if (TARGET WritingTools AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target writingtools_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/writingtools.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/WritingTools/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation WritingTools)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# AppleMediaServicesUI minimal stub (LP64-only)
if (TARGET AppleMediaServicesUI AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target applemediaservicesui_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/applemediaservicesui.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/AppleMediaServicesUI/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit AppleMediaServicesUI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# DataAccess minimal stub (LP64-only)
if (TARGET DataAccess AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target dataaccess_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/dataaccess.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/DataAccess/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/DataAccessExpress/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation DataAccessExpress DataAccess)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# The Swift API of AppleMediaServicesUI
if (TARGET AppleMediaServicesUI AND TARGET swiftAppKit AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(applemediaservicesui_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/applemediaservicesui_swift.swift"
		MODULES AppKit Foundation
		SUBDIR_MODULES AppleMediaServicesUI/AppleMediaServicesUI
		FLAGS -Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/AppleMediaServicesUI/swift/shims/module.modulemap"
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/AppleMediaServices/swift/shims/module.modulemap"
			-Xcc "-I${CMAKE_SOURCE_DIR}/src/private-frameworks/AppleMediaServices/swift/shims"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	add_darling_executable(applemediaservicesui_swift_x86_64 ARCHS x86_64 SOURCES ${applemediaservicesui_swift_test_OBJECT})
	set_target_properties(applemediaservicesui_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET applemediaservicesui_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(applemediaservicesui_swift_x86_64 AppleMediaServicesUI swiftFoundation swiftAppKit)
	target_link_libraries(applemediaservicesui_swift_x86_64 AppleMediaServicesUI AppKit Foundation CoreFoundation objc
		"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation)
	add_test(NAME applemediaservicesui_swift_x86_64
		COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:applemediaservicesui_swift_x86_64>)
	set_tests_properties(applemediaservicesui_swift_x86_64 PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()

# CloudPhotoServices minimal stub (LP64-only)
if (TARGET CloudPhotoServices AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target cloudphotoservices_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/cloudphotoservices.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CloudPhotoServices/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CloudPhotoServices)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# BridgeXPC minimal stub (LP64-only)
if (TARGET BridgeXPC AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target bridgexpc_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/bridgexpc.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/BridgeXPC/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation BridgeXPC)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# DistributedSensing minimal stub (LP64-only)
if (TARGET DistributedSensing AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target distributedsensing_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/distributedsensing.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/DistributedSensing/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation DistributedSensing)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# DataAccessExpress minimal stub (LP64-only)
if (TARGET DataAccessExpress AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target dataaccessexpress_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/dataaccessexpress.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/DataAccessExpress/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation DataAccessExpress)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CoreDuet minimal stub (LP64-only)
if (TARGET CoreDuet AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target coreduet_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/coreduet.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CoreDuet/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CloudKit CoreData ProtocolBuffer CoreDuet)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CoreCDPUI forwarding classes (LP64-only)
if (TARGET CoreCDPUI AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target corecdpui_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/corecdpui.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CoreCDPUI/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CoreCDPUI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# The macOS PhotosUI, not the iOSSupport one of the same name (LP64-only)
if (TARGET PhotosUI_macOS AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		foreach (name IN ITEMS project picker)
			set(target photosui_${name}_${arch})
			add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/photosui_${name}.m)
			target_include_directories(${target} BEFORE PRIVATE "${CMAKE_SOURCE_DIR}/src/frameworks/PhotosUI/macos/include")
			target_compile_options(${target} PRIVATE -fobjc-arc)
			target_link_libraries(${target} system objc Foundation AppKit Photos PhotosUI_macOS)
			add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
			set_tests_properties(${target} PROPERTIES TIMEOUT 60)
		endforeach()
	endforeach()
endif()

# The Swift API of the photo picker
if (SWIFT_TOOLCHAIN_FOUND AND TARGET PhotosUI_macOS AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(photosui_picker_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/photosui_picker_swift.swift"
		MODULES Foundation PhotosUI)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target photosui_picker_swift_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${photosui_picker_swift_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} PhotosUI_macOS swiftFoundation)
		target_link_libraries(${target} PhotosUI_macOS AppKit Photos Foundation objc "${swift_dir}/libswiftCore.dylib" swiftFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Folder keyboard selection through the window and both item views.
if (TARGET Finder)
	darling_guest_test(finder_window DISPLAY ARC ARCHS x86_64 LIBRARIES AppKit CoreServices ImageIO)
	if (TARGET finder_window_x86_64)
		set(folder_view_sources "${CMAKE_SOURCE_DIR}/src/Finder")
		# darling/commpage_caps.h, for LSUnsupportedReason.h
		target_include_directories(finder_window_x86_64 PRIVATE "${folder_view_sources}"
			"${CMAKE_SOURCE_DIR}/src/external/xnu/darling/include")
		target_sources(finder_window_x86_64 PRIVATE
			"${folder_view_sources}/FinderContextMenu.m"
			"${folder_view_sources}/FinderDirectory.m"
			"${folder_view_sources}/FinderDrop.m"
			"${folder_view_sources}/FinderDSStore.m"
			"${folder_view_sources}/FinderFileOperation.m"
			"${folder_view_sources}/FinderFolderStyle.m"
			"${folder_view_sources}/FinderFreeformLayout.m"
			"${folder_view_sources}/FinderIconViewController.m"
			"${folder_view_sources}/FinderInfoPanelController.m"
			"${folder_view_sources}/FinderInfoResourceDecoder.c"
			"${folder_view_sources}/FinderItemActions.m"
			"${folder_view_sources}/FinderListViewController.m"
			"${folder_view_sources}/FinderTypeSelect.m"
			"${folder_view_sources}/FinderOperationQueue.m"
			"${folder_view_sources}/FinderSidebarController.m"
			"${folder_view_sources}/FinderWindowController.m")
	endif()
endif()

# FinderKit stub (LP64-only)
if (TARGET FinderKit AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target finderkit_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/finderkit.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/FinderKit/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit FinderKit)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# Hydra stub (LP64-only)
if (TARGET Hydra AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target hydra_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/hydra.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/Hydra/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation Hydra)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# InAppMessagesCore minimal stub (LP64-only)
if (TARGET InAppMessagesCore AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target inappmessagescore_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/inappmessagescore.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/InAppMessagesCore/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation InAppMessagesCore)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# MediaRemote minimal stub (LP64-only)
if (TARGET MediaRemote AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target mediaremote_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mediaremote.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/MediaRemote/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/MediaServices/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation MediaServices ProtocolBuffer MediaRemote)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# Lookup minimal stub (LP64-only)
if (TARGET Lookup AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target lookup_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/lookup.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/Lookup/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit Lookup)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# LocalAuthenticationUI minimal stub (LP64-only)
if (TARGET LocalAuthenticationUI AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target localauthenticationui_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/localauthenticationui.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/LocalAuthenticationUI/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit QuartzCore ViewBridge LocalAuthenticationUI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CalendarUIKit minimal stub (LP64-only)
if (TARGET CalendarUIKit AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target calendaruikit_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/calendaruikit.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CalendarUIKit/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/CalendarFoundation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit CalendarFoundation IconServices CalendarUIKit)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# IncomingCallFilter minimal stub (LP64-only)
if (TARGET IncomingCallFilter AND DARLING_ARCHS_64BIT)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target incomingcallfilter_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/incomingcallfilter.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/IncomingCallFilter/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation IncomingCallFilter)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# STSXPCHelperClient minimal stub (64-bit Mach-O checker)
if (TARGET STSXPCHelperClient)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target stsxpchelperclient_test_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/stsxpchelperclient.m)
		target_include_directories(${target} PRIVATE
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/STSXPCHelperClient/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc -Wall -Wextra -Werror)
		target_link_libraries(${target} system objc Foundation STSXPCHelperClient)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# Synapse minimal stub (LP64-only)
if (TARGET Synapse AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target synapse_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/synapse.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/Synapse/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation Synapse)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CalendarFoundation minimal stub (LP64-only)
if (TARGET CalendarFoundation AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target calendarfoundation_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/calendarfoundation.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CalendarFoundation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CalendarFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)

		set(target calendarfoundation_runtime_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/calendarfoundation_runtime.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CalendarFoundation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CalendarFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

if (TARGET CalendarFoundation AND TARGET CalendarUI AND TARGET CalendarUIKit AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target calendar_window_methods_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/calendar_window_methods.m)
		target_include_directories(${target} PRIVATE
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/CalendarFoundation/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/CalendarUI/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/CalendarUIKit/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit CalendarFoundation CalendarUI CalendarUIKit)
		if (TARGET swiftCalendarUIKitInternal)
			target_compile_definitions(${target} PRIVATE HAVE_CALENDAR_UIKIT_INTERNAL)
			add_dependencies(${target} swiftCalendarUIKitInternal)
		endif()
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# MediaStream minimal stub (LP64-only)
if (TARGET MediaStream AND DARLING_ARCHS_64BIT)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target mediastream_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mediastream.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/MediaStream/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc -Wall -Wextra -Werror)
		target_link_libraries(${target} system objc Foundation MediaStream)
		add_dependencies(${target} MediaStream)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# AVFoundationCF minimal stub (LP64-only)
if (TARGET AVFoundationCF AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target avfoundationcf_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/avfoundationcf.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/AVFoundationCF/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation MediaToolbox QuartzCore AVFoundationCF)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# Recap minimal stub (LP64-only)
if (TARGET Recap AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target recap_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/recap.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/Recap/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc -Wall -Wextra -Werror --system-header-prefix=AppKit/ --system-header-prefix=QuartzCore/)
		target_link_libraries(${target} system objc Foundation AppKit QuartzCore Recap)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# The Swift API of ContactsUICore
if (TARGET swiftSwiftUI AND TARGET swiftAppIntents AND TARGET swiftContacts AND TARGET ContactsUICore AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(contactsuicore_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/contactsuicore_swift.swift"
		MODULES SwiftUI AppIntents AppKit Contacts Foundation
		SUBDIR_MODULES ContactsUICore/ContactsUICore
		PROGRAM
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols ${swiftui_flags})
	add_darling_executable(contactsuicore_swift_x86_64 ARCHS x86_64 SOURCES ${contactsuicore_swift_test_OBJECT})
	set_target_properties(contactsuicore_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET contactsuicore_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(contactsuicore_swift_x86_64 ContactsUICore swiftAppIntents swiftSwiftUI swiftAppKit swiftFoundation)
	target_link_libraries(contactsuicore_swift_x86_64 ContactsUICore Contacts AppKit CoreGraphics Foundation CoreFoundation objc
		"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib"
		swiftFoundation swiftAppKit swiftSwiftUI swiftAppIntents)
	add_test(NAME contactsuicore_swift_x86_64
		COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:contactsuicore_swift_x86_64>)
	set_tests_properties(contactsuicore_swift_x86_64 PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()

# ContactsDonation minimal stub (LP64-only)
if (TARGET ContactsDonation AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target contactsdonation_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/contactsdonation.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/ContactsDonation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation ContactsDonation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CalendarUI minimal stub (LP64-only)
if (TARGET CalendarUI AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target calendarui_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/calendarui.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CalendarUI/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit MapKit CalendarUI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# AccountsUI minimal stub (LP64-only)
if (TARGET AccountsUI AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target accountsui_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/accountsui.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/AccountsUI/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc -Wall -Wextra -Werror --system-header-prefix=AppKit/)
		target_link_libraries(${target} system objc Foundation AppKit AccountsUI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# IOSurface shared by Metal and OpenGL. The target Metal comes later than these tests, so the condition is that of src/CMakeLists.txt.
if (COMPONENT_dev_gui_common AND BUILD_METAL)
	darling_guest_test(cgl_iosurface_metal_write ARCHS x86_64 i386 arm64 LIBRARIES Metal IOSurface OpenGL CoreFoundation)
endif()

# Draws and dispatches by the thousand, in consecutive frames and with command buffers in flight together
if (COMPONENT_dev_gui_common AND BUILD_METAL)
	darling_guest_test(metal_many_draws ARCHS x86_64 i386 arm64 LIBRARIES Metal Foundation)
endif()

# Image to columns and its adjoint in MPSGraph
if (TARGET MetalPerformanceShadersGraph)
	darling_guest_test(mpsgraph_imtocol ARCHS x86_64 i386 arm64 LIBRARIES Metal MetalPerformanceShaders MetalPerformanceShadersGraph)
endif()

# PencilKit (64-bit only)
if (TARGET PencilKit)
	darling_guest_test(pencilkit_metal ARC ARCHS x86_64 arm64 LIBRARIES Metal PencilKit)
	darling_guest_test(pencilkit_steps ARC ARCHS x86_64 arm64 LIBRARIES PencilKit AppKit CoreGraphics Foundation)
	darling_guest_test(pencilkit_textview ARC ARCHS x86_64 arm64 LIBRARIES AppKit)
endif()

# Private EventKit names that Calendar links
if (TARGET EventKit)
	darling_guest_test(eventkit_calendar_app_classes ARCHS x86_64 LIBRARIES EventKit)
endif()

# Private AddressBook names that Contacts links
if (TARGET AddressBook)
	darling_guest_test(addressbook_contacts_names ARCHS x86_64 LIBRARIES AddressBook)
endif()

# +[ABView viewsByIdentifierInViewHierarchy:]
if (TARGET AddressBook)
	darling_guest_test(addressbook_views_by_identifier DISPLAY ARCHS x86_64 LIBRARIES AddressBook AppKit)
endif()

# What Print Center asks PrintKit for
if (TARGET PrintKit)
	darling_guest_test(printkit_browser_defaults ARCHS x86_64 arm64)
endif()

# Private names that the Photos app links, and the parents of the Photos classes
if (TARGET Photos)
	darling_guest_test(photos_app_names ARCHS x86_64 LIBRARIES Photos)
endif()

# Private names of Mac Catalyst frameworks that single applications link (64-bit only)
if (TARGET MessageUI AND TARGET IntentsUI)
	darling_guest_test(apps_private_catalyst_names ARCHS x86_64)
endif()

# The names of EventKit, CalendarLink and CalendarUIKitInternal that are Swift
if (TARGET swiftCalendarLink AND TARGET swiftCalendarUIKitInternal)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(calendar_leftovers_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/calendar_leftovers.swift"
		MODULES Foundation EventKit CalendarLink CalendarUIKitInternal
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-F "${DARLING_SWIFT_SDK}/System/Library/PrivateFrameworks")
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT arch IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target calendar_leftovers_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${calendar_leftovers_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftCalendarLink swiftCalendarUIKitInternal EventKit ReminderKit swiftFoundation)
		target_link_libraries(${target} swiftCalendarLink swiftCalendarUIKitInternal EventKit ReminderKit Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# The drawing model of PencilKit, from Swift
if (SWIFT_TOOLCHAIN_FOUND AND TARGET PencilKit AND TARGET swiftAppKit)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(pencilkit_drawing_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/pencilkit_drawing.swift"
		MODULES PencilKit Foundation CoreGraphics AppKit
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target pencilkit_drawing_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${pencilkit_drawing_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		target_link_libraries(${target} PencilKit AppKit CoreGraphics Foundation objc
			"${swift_dir}/libswiftCore.dylib" swiftFoundation swiftCoreGraphics swiftAppKit)
		add_test(NAME ${target}
			COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# The Mac Catalyst StoreKit: the StoreKit 2 test on UIKit, which adds AppStore.requestReview(in:)
if (SWIFT_TOOLCHAIN_FOUND AND TARGET StoreKit_iOSSupport AND TARGET swiftAppKit AND TARGET swiftCoreText)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(storekit_swift_catalyst_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/storekit_swift_stub.swift"
		MODULES Foundation
		SUBDIR_MODULES iOSSupport/StoreKit iOSSupport/UIKit
		FLAGS -D TEST_AS_CATALYST -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	# The linker has to find what UIKit re-exports by install name.
	set(reexports)
	foreach (name IN ITEMS UIKitCore PrintKitUI ShareSheet DocumentManager)
		string(APPEND reexports " -Wl,-dylib_file,/System/iOSSupport/System/Library/PrivateFrameworks/${name}.framework/Versions/A/${name}:${CMAKE_BINARY_DIR}/src/private-frameworks/${name}/${name}")
	endforeach()
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target storekit_swift_catalyst_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${storekit_swift_catalyst_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\" ${reexports}")
		# UIKit's Swift module needs the overlays of AppKit and CoreText.
		add_dependencies(${target} StoreKit_iOSSupport swiftFoundation swiftAppKit swiftCoreText)
		target_link_libraries(${target} StoreKit_iOSSupport UIKit Foundation objc
			"${swift_dir}/libswiftCore.dylib" swiftFoundation swiftAppKit swiftCoreText)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# The Mac Catalyst PencilKit: the same test on UIKit, and the tool picker
if (SWIFT_TOOLCHAIN_FOUND AND TARGET PencilKit_iOSSupport)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(pencilkit_drawing_catalyst_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/pencilkit_drawing.swift"
		MODULES Foundation CoreGraphics
		SUBDIR_MODULES iOSSupport/PencilKit iOSSupport/UIKit
		FLAGS -D PENCILKIT_UIKIT -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	# The linker has to find what UIKit re-exports by install name.
	set(reexports)
	foreach (name IN ITEMS UIKitCore PrintKitUI ShareSheet DocumentManager)
		string(APPEND reexports " -Wl,-dylib_file,/System/iOSSupport/System/Library/PrivateFrameworks/${name}.framework/Versions/A/${name}:${CMAKE_BINARY_DIR}/src/private-frameworks/${name}/${name}")
	endforeach()
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target pencilkit_drawing_catalyst_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${pencilkit_drawing_catalyst_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\" ${reexports}")
		target_link_libraries(${target} PencilKit_iOSSupport UIKit CoreGraphics Foundation objc
			"${swift_dir}/libswiftCore.dylib" swiftFoundation swiftCoreGraphics)

		set(picker pencilkit_toolpicker_${arch})
		add_darling_executable(${picker} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/pencilkit_toolpicker.m)
		target_compile_options(${picker} PRIVATE -fobjc-arc)
		target_include_directories(${picker} BEFORE PRIVATE "${CMAKE_SOURCE_DIR}/src/frameworks/PencilKit/iOSSupport/include"
			"${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include")
		set_property(TARGET ${picker} APPEND_STRING PROPERTY LINK_FLAGS "${reexports}")
		target_link_libraries(${picker} PencilKit_iOSSupport UIKit CoreGraphics Foundation objc)
		foreach (name IN ITEMS ${target} ${picker})
			add_test(NAME ${name} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${name}>)
			set_tests_properties(${name} PROPERTIES TIMEOUT 120)
		endforeach()
	endforeach()
endif()

# The Mac Catalyst PaperKit. UIKit asks for a screen, so the test needs a display.
if (TARGET PaperKit_iOSSupport)
	add_darling_swift_object(paperkit_markup_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/paperkit_markup.swift"
		MODULES Foundation CoreGraphics
		SUBDIR_MODULES iOSSupport/PaperKit iOSSupport/PencilKit iOSSupport/UIKit
		FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target paperkit_markup_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${paperkit_markup_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\" ${reexports}")
		target_link_libraries(${target} PaperKit_iOSSupport PencilKit_iOSSupport UIKit CoreGraphics Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftCoreGraphics)
		add_test(NAME ${target}
			COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
	endforeach()
endif()

# The Mac Catalyst ContactsUI is 64-bit only
if (TARGET ContactsUI_iOSSupport)
	darling_guest_test(contactsui_catalyst_names ARCHS x86_64)
endif()

# The Mac Catalyst MetalKit, where MTKView is a UIView (64-bit only)
# MetalKit is added after this directory, so its target is named here before it exists.
if (COMPONENT_dev_gui_common AND TARGET UIKitCore AND "x86_64" IN_LIST DARLING_ARCHS)
	darling_guest_test(metalkit_catalyst_view DISPLAY ARC ARCHS x86_64 LIBRARIES UIKitCore QuartzCore CoreGraphics)
	target_compile_definitions(metalkit_catalyst_view_x86_64 PRIVATE DARLING_IOSSUPPORT=1)
	target_include_directories(metalkit_catalyst_view_x86_64 BEFORE PRIVATE "${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include")
	target_link_libraries(metalkit_catalyst_view_x86_64 MetalKit_iOSSupport)
endif()

# The Mac Catalyst AVKit is 64-bit only
if (TARGET AVKit_iOSSupport)
	darling_guest_test(avkit_catalyst_route_picker ARCHS x86_64)
endif()

# The Mac Catalyst OnBoardingKit (64-bit only)
if (TARGET OnBoardingKit_iOSSupport)
	darling_guest_test(onboardingkit_catalyst DISPLAY ARC ARCHS x86_64 arm64 LIBRARIES UIKitCore CoreGraphics)
	foreach (arch IN ITEMS x86_64 arm64)
		if (TARGET onboardingkit_catalyst_${arch})
			target_include_directories(onboardingkit_catalyst_${arch} BEFORE PRIVATE "${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include")
		endif()
	endforeach()
endif()

# The Mac Catalyst MediaPlayer and AVKit are 64-bit only
if (TARGET MediaPlayer_iOSSupport AND TARGET AVKit_iOSSupport)
	darling_guest_test(mediaplayer_podcasts_classes ARCHS x86_64)
endif()

# Private frameworks that Books, Podcasts and Weather link in /System/iOSSupport (64-bit only)
if (TARGET AppleMediaServicesUI_iOSSupport AND TARGET MediaPlaybackCore_iOSSupport AND TARGET CoreSuggestionsUI_iOSSupport
	AND DARLING_ARCHS_64BIT)
	darling_guest_test(catalyst_private_stubs ARCHS ${DARLING_ARCHS_64BIT})
endif()

# AppSupportUI: the AppKit and the Mac Catalyst copy (64-bit only)
if (TARGET AppSupportUI_iOSSupport AND DARLING_ARCHS_64BIT)
	foreach (name IN ITEMS appsupportui_layout appsupportui_grid)
		darling_guest_test(${name} ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES CoreGraphics)
		foreach (arch IN LISTS DARLING_ARCHS_64BIT)
			set(target ${name}_catalyst_${arch})
			add_darling_executable(${target} ARCHS ${arch} SOURCES ${name}.m)
			target_compile_definitions(${target} PRIVATE APPSUPPORTUI_CATALYST)
			target_link_libraries(${target} objc Foundation CoreGraphics)
			# UIKit asks the screen for its scale.
			add_test(NAME ${target} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
			set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
		endforeach()
	endforeach()
endif()

# DocumentCamera: page orientations, and placeholder classes (64-bit only)
if (TARGET DocumentCamera)
	darling_guest_test(documentcamera ARCHS x86_64 arm64 LIBRARIES DocumentCamera)
	foreach (arch IN ITEMS x86_64 arm64)
		if (TARGET documentcamera_${arch})
			target_include_directories(documentcamera_${arch} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/DocumentCamera/include")
		endif()
	endforeach()
endif()

# CoreSuggestionsUI minimal stub (LP64-only)
if (TARGET CoreSuggestionsUI AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target coresuggestionsui_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/coresuggestionsui.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CoreSuggestionsUI/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit CoreSuggestionsUI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# VisionKitCore minimal stub (LP64-only)
if (TARGET VisionKitCore AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target visionkitcore_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/visionkitcore.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/VisionKitCore/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc -Wall -Wextra -Werror --system-header-prefix=AppKit/)
		target_link_libraries(${target} system objc Foundation AppKit VisionKitCore)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# VisionKitCore's image analyzer, for images in which there is nothing to find
if (TARGET VisionKitCore AND DARLING_ARCHS_64BIT)
	darling_guest_test(visionkitcore_analyzer DISPLAY ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES AppKit CoreGraphics)
endif()

# iCloudQuotaUI minimal stub (LP64-only)
if (TARGET iCloudQuotaUI AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target icloudquotaui_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/icloudquotaui.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/iCloudQuotaUI/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc -Wall -Wextra -Werror --system-header-prefix=AppKit/)
		target_link_libraries(${target} system objc Foundation AppKit iCloudQuotaUI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# The classes and constants of small private frameworks that are 64-bit only
if (TARGET ApplePushService AND TARGET ApplicationFirewall AND TARGET AskPermission AND TARGET BiomeLibrary
		AND TARGET ChronoServices AND TARGET ContactsAutocomplete AND TARGET CoreSuggestions AND TARGET FamilyCircle
		AND TARGET IntlPreferences AND TARGET PhotosFormats AND TARGET SocialAppsCore AND TARGET SystemDesktopAppearance
		AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_names ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_names_${arch} ApplePushService ApplicationFirewall AskPermission BiomeLibrary
			ChronoServices ContactsAutocomplete CoreSuggestions FamilyCircle IntlPreferences PhotosFormats SocialAppsCore
			SystemDesktopAppearance)
	endforeach()
endif()

# The same for frameworks that use AppKit or exist only for Mac Catalyst
if (TARGET AOSUI AND TARGET CallsSearch AND TARGET CharacterPicker AND TARGET ContactsAutocompleteUI AND TARGET IntentsCore
		AND TARGET LoginUIKit AND TARGET TeaSnappy AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_views ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES AppKit CoreGraphics)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_views_${arch} AOSUI CallsSearch CharacterPicker ContactsAutocompleteUI IntentsCore
			LoginUIKit TeaSnappy)
	endforeach()
endif()

# Libraries that export nothing: each one has to load from its install path
if (TARGET AppStoreDaemon AND TARGET ManagedConfiguration AND TARGET NewsDaemon AND TARGET NewsKit
		AND TARGET NewsUserEvents AND TARGET ProactiveEventTracker AND TARGET ShareKit AND TARGET SilexVideo
		AND TARGET SilexWeb AND TARGET SocialLayer AND TARGET TVAppServices AND TARGET Weather
		AND TARGET SoundAnalysis AND TARGET AppContainer AND TARGET ASEProcessing
		AND TARGET GenerativeFunctionsFoundation AND TARGET TokenGeneration AND TARGET TokenGenerationCore
		AND DARLING_ARCHS_64BIT)
	darling_guest_test(load_only_libraries ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(load_only_libraries_${arch} AppStoreDaemon ManagedConfiguration NewsDaemon NewsKit
			NewsUserEvents ProactiveEventTracker ShareKit SilexVideo
			SilexWeb SocialLayer TVAppServices Weather SoundAnalysis AppContainer ASEProcessing
			GenerativeFunctionsFoundation TokenGeneration TokenGenerationCore)
	endforeach()
endif()

# Private frameworks of News, Stocks, FaceTime, Phone, Books and VoiceMemos
if (TARGET AudioToolboxCore AND TARGET CallsDialer AND TARGET NewsUI AND TARGET PhoneKit
		AND TARGET Silex AND TARGET UIAccessibility AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_apps ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_apps_${arch} AudioToolboxCore CallsDialer NewsUI PhoneKit Silex
			UIAccessibility)
	endforeach()
endif()

# The names and functions of GeoServices
if (TARGET GeoServices AND DARLING_ARCHS_64BIT)
	foreach (test geoservices geoservices_names)
		darling_guest_test(${test} ARCHS ${DARLING_ARCHS_64BIT})
		foreach (arch IN LISTS DARLING_ARCHS_64BIT)
			add_dependencies(${test}_${arch} GeoServices)
		endforeach()
	endforeach()
endif()

# Swift APIs of MapsSuggestions and GeoServices
if (SWIFT_TOOLCHAIN_FOUND AND TARGET MapsSuggestions AND TARGET GeoServices AND TARGET swiftFoundation AND TARGET swiftos AND TARGET swiftDarwin AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(mapssuggestions_geoservices_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/mapssuggestions_geoservices_swift.swift"
		MODULES Foundation os Darwin
		SUBDIR_MODULES MapsSuggestions/MapsSuggestions GeoServices/GeoServices
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/GeoServices/shim/module.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test mapssuggestions_geoservices_swift_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${mapssuggestions_geoservices_swift_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} MapsSuggestions GeoServices swiftFoundation swiftos swiftDarwin)
		target_link_libraries(${test} MapsSuggestions GeoServices Foundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftos>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Private frameworks of Migration Assistant, Audio MIDI Setup, Disk Utility and System Information
if (TARGET AboutSettings AND TARGET ExpansionSlotSupport AND TARGET FindMyDeviceUI AND TARGET MobileObliteration AND TARGET Restore
		AND TARGET SPSupport AND TARGET Seeding AND TARGET SetupAssistantFramework AND TARGET apfs_boot_mount AND TARGET caulk
		AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_utilities ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES cxx)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_utilities_${arch} AboutSettings ExpansionSlotSupport FindMyDeviceUI MobileObliteration Restore
			SPSupport Seeding SetupAssistantFramework apfs_boot_mount caulk)
	endforeach()
endif()

# Private frameworks of Clock
if (TARGET MobileTimer AND TARGET MobileTimerSupport AND TARGET MobileTimerUI AND TARGET NetAppsUtilitiesUI AND DARLING_ARCHS_64BIT)
	# DISPLAY: UIKit asks the screen for its scale.
	darling_guest_test(private_stub_clock DISPLAY ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_clock_${arch} MobileTimer MobileTimerSupport MobileTimerUI NetAppsUtilitiesUI)
	endforeach()
endif()

# Private frameworks of Print Center
if (TARGET PrintKit AND TARGET LinkMetadata AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_print ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_print_${arch} PrintKit LinkMetadata)
	endforeach()
endif()

# Private frameworks of Tips, Messages, System Settings and TV
if (TARGET CoreFollowUpUI AND TARGET FTServices AND TARGET HelpData AND TARGET IDSFoundation AND TARGET PreferencePanesSupport AND TARGET SymptomDiagnosticReporter AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_help ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_help_${arch} CoreFollowUpUI FTServices HelpData IDSFoundation PreferencePanesSupport SymptomDiagnosticReporter)
	endforeach()
endif()

# CallHistory, for Phone and FaceTime
if (TARGET CallHistory AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_callhistory ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_callhistory_${arch} CallHistory)
	endforeach()
	if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftFoundation)
		set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
		set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
		add_darling_swift_object(callhistory_swift_test
			SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/callhistory_swift.swift"
			MODULES Foundation
			SUBDIR_MODULES CallHistory/CallHistory
			FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
				-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CallHistory/swift/shims/module.modulemap"
				-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
		foreach (arch IN LISTS DARLING_ARCHS_64BIT)
			set(target callhistory_swift_${arch})
			add_darling_executable(${target} ARCHS ${arch} SOURCES ${callhistory_swift_test_OBJECT})
			set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
			set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
				" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
			add_dependencies(${target} CallHistory swiftFoundation)
			target_link_libraries(${target} CallHistory Foundation CoreFoundation objc
				"${swift_dir}/libswiftCore.dylib" "$<TARGET_FILE:swiftFoundation>")
			add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
			set_tests_properties(${target} PROPERTIES TIMEOUT 60)
		endforeach()
	endif()
endif()

# Names and texts of ScreenReaderCore
if (TARGET ScreenReaderCore AND DARLING_ARCHS_64BIT)
	darling_guest_test(screenreadercore ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(screenreadercore_${arch} ScreenReaderCore)
	endforeach()
endif()

# Names, texts and functions of ScreenReader and the frameworks in it
if (TARGET ScreenReaderFramework AND DARLING_ARCHS_64BIT)
	darling_guest_test(screenreader ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES CoreGraphics)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(screenreader_${arch} ScreenReaderFramework ScreenReaderOutput BrailleTranslation)
	endforeach()
endif()

# The names of TipsCore that the Tips app imports
if ((TARGET swiftTipsCore OR TARGET TipsCore) AND DARLING_ARCHS_64BIT)
	# The target of the framework has the other name when it has a Swift half.
	if (TARGET swiftTipsCore)
		set(tips_target swiftTipsCore)
	else()
		set(tips_target TipsCore)
	endif()
	darling_guest_test(tipscore ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES ${tips_target})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		target_include_directories(tipscore_${arch} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/TipsCore/include")
	endforeach()
endif()

if (TARGET swiftTipsCore)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(tipscore_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tipscore_swift.swift"
		MODULES TipsCore Foundation Darwin
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TipsCore/include/module.modulemap
			-Xcc -I${CMAKE_SOURCE_DIR}/src/private-frameworks/TipsCore/include)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target tipscore_swift_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${tipscore_swift_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftTipsCore swiftFoundation swiftDarwin)
		target_link_libraries(${target} swiftTipsCore Foundation objc swiftFoundation swiftDarwin
			"${swift_dir}/libswiftCore.dylib")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# The names of TipsUI that the Tips app imports, and its models without content. No window is made.
if (TARGET TipsUI AND TARGET swiftDarwin AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	set(modules Foundation Darwin AppIntents Combine SwiftUI)
	add_darling_swift_object(tipsui_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tipsui_swift.swift"
		MODULES ${modules} TipsCore
		SUBDIR_MODULES PegasusAPI/PegasusAPI TipsUI/TipsUI
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TipsCore/include/module.modulemap
			-Xcc -I${CMAKE_SOURCE_DIR}/src/private-frameworks/TipsCore/include
			${swiftui_flags})
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target tipsui_swift_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${tipsui_swift_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} TipsUI swiftTipsCore PegasusAPI)
		target_link_libraries(${target} TipsUI swiftTipsCore PegasusAPI Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib")
		foreach (module IN LISTS modules)
			target_link_libraries(${target} "$<TARGET_FILE:swift${module}>")
			add_dependencies(${target} swift${module})
		endforeach()
		if (TARGET OpenSwiftUILogging)
			target_link_libraries(${target} "$<TARGET_FILE:OpenSwiftUILogging>")
		endif()
		target_link_options(${target} PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# ImagePlaygroundInternal without an image model. No window is made.
if (TARGET ImagePlaygroundInternal AND TARGET swiftDarwin AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	set(modules Foundation ObjectiveC Darwin Observation CoreTransferable SwiftUI)
	set(ipi_dir "${CMAKE_SOURCE_DIR}/src/private-frameworks/ImagePlaygroundInternal")
	add_darling_swift_object(imageplaygroundinternal_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/imageplaygroundinternal.swift"
		MODULES ${modules}
		SUBDIR_MODULES ImagePlaygroundInternal/ImagePlaygroundInternal
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${ipi_dir}/include/module.modulemap
			-Xcc -I${ipi_dir}/include
			${swiftui_flags})
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target imageplaygroundinternal_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${imageplaygroundinternal_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} ImagePlaygroundInternal)
		target_link_libraries(${target} ImagePlaygroundInternal Foundation objc "${swift_dir}/libswiftCore.dylib")
		foreach (module IN LISTS modules)
			add_dependencies(${target} swift${module})
		endforeach()
		foreach (module IN ITEMS Foundation ObjectiveC Observation CoreTransferable SwiftUI)
			target_link_libraries(${target} "$<TARGET_FILE:swift${module}>")
		endforeach()
		target_link_options(${target} PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# The classes and constants of small private frameworks
if (TARGET FMCoreLite AND TARGET FMF AND TARGET FindMyDevice AND TARGET BluetoothManager AND TARGET BluetoothServices AND TARGET BackgroundTaskManagement AND TARGET CloudDocs AND TARGET CloudSharing AND TARGET FamilyCircleUI AND TARGET CoreBluetoothUI AND TARGET CoreMediaStream
		AND DARLING_ARCHS_64BIT)
	darling_guest_test(small_private_frameworks ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(small_private_frameworks_${arch} FMCoreLite FMF FindMyDevice BluetoothManager BluetoothServices BackgroundTaskManagement CloudDocs CloudSharing FamilyCircleUI CoreBluetoothUI CoreMediaStream)
	endforeach()
	# the functions of the small private frameworks
	darling_guest_test(small_private_functions ARC ARCHS ${DARLING_ARCHS_64BIT})
endif()

# The names and functions of Navigation
if (TARGET Navigation AND DARLING_ARCHS_64BIT)
	darling_guest_test(navigation ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(navigation_${arch} Navigation)
	endforeach()
endif()

# The names and functions of six small libraries of Maps
if (TARGET CoreRoutine AND TARGET GeoAnalytics AND TARGET MapsSupport AND TARGET PeopleSuggester AND TARGET SAObjects
		AND TARGET VirtualGarage AND DARLING_ARCHS_64BIT)
	darling_guest_test(maps_small_libraries ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(maps_small_libraries_${arch} CoreRoutine GeoAnalytics MapsSupport PeopleSuggester SAObjects VirtualGarage)
	endforeach()
endif()


# AMPDesktopUI, for Music and TV
if (TARGET AMPDesktopUI AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_ampdesktopui DISPLAY ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES AppKit QuartzCore CoreGraphics)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_ampdesktopui_${arch} AMPDesktopUI)
	endforeach()
endif()

# Private frameworks of Maps, News and Weather
if (TARGET MapsSync AND (TARGET swiftTeaFoundation OR TARGET TeaFoundation) AND DARLING_ARCHS_64BIT)
	# The target of the framework has the other name when it has a Swift half.
	if (TARGET swiftTeaFoundation)
		set(tea_target swiftTeaFoundation)
	else()
		set(tea_target TeaFoundation)
	endif()
	darling_guest_test(private_stub_mapssync ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_mapssync_${arch} MapsSync ${tea_target})
	endforeach()
endif()

# URLSession.bytes and URL.resourceBytes of the Foundation overlay, with the Foundation names the test is written against
# (URLSessionConfiguration.ephemeral, Process.run)
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftFoundation AND "x86_64" IN_LIST DARLING_ARCHS
		AND EXISTS "${CMAKE_SOURCE_DIR}/src/external/swift/overlays/tests/urlsession_bytes.swift")
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(urlsession_bytes_test PROGRAM
		SOURCES "${swift_dir}/overlays/tests/urlsession_bytes.swift"
		MODULES Foundation
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	add_darling_executable(urlsession_bytes_swift_x86_64 ARCHS x86_64 SOURCES ${urlsession_bytes_test_OBJECT})
	set_target_properties(urlsession_bytes_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET urlsession_bytes_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(urlsession_bytes_swift_x86_64 swiftFoundation)
	target_link_libraries(urlsession_bytes_swift_x86_64 swiftFoundation Foundation objc "${swift_dir}/libswiftCore.dylib")
	add_test(NAME urlsession_bytes_swift_x86_64 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:urlsession_bytes_swift_x86_64>)
	set_tests_properties(urlsession_bytes_swift_x86_64 PROPERTIES TIMEOUT 300)
endif()

# The Swift names of TeaFoundation
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftTeaFoundation AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	foreach (topic di async lifecycle collections)
		add_darling_swift_object(teafoundation_${topic}_test PROGRAM
			SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/teafoundation_${topic}_swift.swift"
			MODULES Foundation Combine TeaFoundation
			FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
				-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TeaFoundation/shim/module.modulemap)
		set(test teafoundation_${topic}_swift_x86_64)
		add_darling_executable(${test} ARCHS x86_64 SOURCES ${teafoundation_${topic}_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} swiftTeaFoundation)
		target_link_libraries(${test} swiftTeaFoundation swiftCombine Foundation objc "${swift_dir}/libswiftCore.dylib" swiftFoundation)
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Names that programs import from NewsUI2, NewsFeed, NewsArticles, NewsAssemblies and PersonalizationPortrait
if (TARGET NewsPersonalization AND TARGET NewsAds AND TARGET NewsAnalytics AND TARGET NewsEngagement
		AND TARGET NewsSubscription AND TARGET PersonalizationPortrait AND DARLING_ARCHS_64BIT)
	darling_guest_test(news_ui_libraries ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(news_ui_libraries_${arch} NewsPersonalization NewsAds
			NewsAnalytics NewsEngagement NewsSubscription PersonalizationPortrait)
		if (TARGET NewsUI2 AND TARGET NewsFeed AND TARGET NewsArticles)
			target_compile_definitions(news_ui_libraries_${arch} PRIVATE HAVE_NEWS_SWIFT_FRAMEWORKS)
			add_dependencies(news_ui_libraries_${arch} NewsUI2 NewsFeed NewsArticles)
		endif()
	endforeach()
endif()

# The Swift names of NewsArticles, NewsFeed and NewsUI2
if (SWIFT_TOOLCHAIN_FOUND AND TARGET NewsArticles AND TARGET NewsFeed AND TARGET NewsUI2
		AND TARGET swiftTeaFoundation AND TARGET swiftTeaSettings AND TARGET swiftAppIntents
		AND TARGET swiftFoundation AND TARGET swiftDispatch AND TARGET swiftCoreGraphics
		AND TARGET swiftQuartzCore AND TARGET UIKitCore AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(news_ui_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/news_ui_swift.swift"
		MODULES Foundation Dispatch CoreGraphics QuartzCore Combine AppIntents TeaFoundation TeaSettings
		SUBDIR_MODULES iOSSupport/UIKit iOSSupport/NewsArticles iOSSupport/NewsFeed iOSSupport/NewsUI2
		FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-disable-cross-import-overlays
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TeaFoundation/shim/module.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test news_ui_swift_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${news_ui_swift_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} NewsArticles NewsFeed NewsUI2 UIKitCore swiftTeaFoundation swiftTeaSettings
			swiftAppIntents swiftFoundation swiftDispatch swiftCoreGraphics swiftQuartzCore)
		target_link_libraries(${test} NewsArticles NewsFeed NewsUI2 UIKitCore QuartzCore CoreGraphics
			swiftTeaFoundation swiftTeaSettings swiftAppIntents swiftCombine Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib"
			swiftFoundation swiftDispatch swiftCoreGraphics swiftQuartzCore)
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Expanded Swift APIs of NewsArticles and NewsFeed
if (SWIFT_TOOLCHAIN_FOUND AND TARGET NewsArticles AND TARGET NewsFeed
		AND TARGET swiftTeaFoundation AND TARGET swiftTeaSettings AND TARGET swiftAppIntents
		AND TARGET swiftFoundation AND TARGET swiftDispatch AND TARGET swiftCoreGraphics
		AND TARGET swiftQuartzCore AND TARGET swiftDarwin AND TARGET UIKitCore AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(newsfeed_articles_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/newsfeed_articles_swift.swift"
		MODULES Darwin Foundation Dispatch CoreGraphics QuartzCore Combine AppIntents TeaFoundation TeaSettings
		SUBDIR_MODULES iOSSupport/UIKit iOSSupport/NewsArticles iOSSupport/NewsFeed
		FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-disable-cross-import-overlays
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TeaFoundation/shim/module.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test newsfeed_articles_swift_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${newsfeed_articles_swift_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous})
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} NewsArticles NewsFeed UIKitCore swiftTeaFoundation swiftTeaSettings swiftAppIntents
			swiftFoundation swiftDispatch swiftCoreGraphics swiftQuartzCore swiftDarwin)
		target_link_libraries(${test} NewsArticles NewsFeed UIKitCore QuartzCore CoreGraphics Foundation objc system
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib"
			swiftTeaFoundation swiftTeaSettings swiftAppIntents swiftFoundation swiftDispatch swiftCoreGraphics swiftQuartzCore swiftDarwin)
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Swift APIs of NewsAds, NewsEngagement, NewsPersonalization, and NewsSubscription
if (SWIFT_TOOLCHAIN_FOUND AND TARGET NewsAds AND TARGET NewsEngagement AND TARGET NewsPersonalization
		AND TARGET NewsSubscription AND TARGET swiftTeaFoundation AND TARGET swiftTeaSettings
		AND TARGET swiftCoreGraphics AND TARGET swiftFoundation AND TARGET swiftDarwin AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(news_assemblies_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/news_assemblies_swift.swift"
		MODULES Darwin Foundation CoreGraphics Combine TeaFoundation TeaSettings
		SUBDIR_MODULES iOSSupport/NewsAds iOSSupport/NewsEngagement iOSSupport/NewsPersonalization iOSSupport/NewsSubscription
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TeaFoundation/shim/module.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test news_assemblies_swift_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${news_assemblies_swift_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous})
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} NewsAds NewsEngagement NewsPersonalization NewsSubscription swiftTeaFoundation swiftTeaSettings swiftCoreGraphics swiftFoundation swiftDarwin)
		target_link_libraries(${test} NewsAds NewsEngagement NewsPersonalization NewsSubscription
			swiftTeaFoundation swiftTeaSettings CoreGraphics Foundation objc system
			"${swift_dir}/libswiftCore.dylib" swiftFoundation swiftCoreGraphics swiftDarwin)
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# The private framework of Voice Memos
if (TARGET VoiceMemos AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_voicememos ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES CoreMedia QuartzCore)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_voicememos_${arch} VoiceMemos)
	endforeach()
endif()

# Private frameworks of Shortcuts
if (TARGET VoiceShortcutClient AND TARGET ContentKit AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_shortcuts ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_shortcuts_${arch} VoiceShortcutClient ContentKit)
	endforeach()
endif()

# Swift APIs of ToolKit and VoiceShortcutClient
if (SWIFT_TOOLCHAIN_FOUND AND TARGET ToolKit AND TARGET VoiceShortcutClient AND TARGET swiftos AND TARGET swiftDarwin AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(shortcuts_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/shortcuts_swift.swift"
		MODULES Darwin os
		SUBDIR_MODULES ToolKit/ToolKit VoiceShortcutClient/VoiceShortcutClient
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/VoiceShortcutClient/shim/module.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target shortcuts_swift_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${shortcuts_swift_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} ToolKit VoiceShortcutClient swiftos swiftDarwin)
		target_link_libraries(${target} ToolKit VoiceShortcutClient objc system
			"${swift_dir}/libswiftCore.dylib" "$<TARGET_FILE:swiftos>" "$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# The names that Tips imports from PegasusAPI
if (SWIFT_TOOLCHAIN_FOUND AND TARGET PegasusAPI AND TARGET swiftDarwin AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(pegasusapi_names_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/pegasusapi_names.swift"
		MODULES Darwin
		SUBDIR_MODULES PegasusAPI/PegasusAPI
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target pegasusapi_names_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${pegasusapi_names_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} PegasusAPI swiftDarwin)
		target_link_libraries(${target} PegasusAPI objc system
			"${swift_dir}/libswiftCore.dylib" "$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# The names and functions of NewsCore
if (TARGET NewsCore AND DARLING_ARCHS_64BIT)
	darling_guest_test(newscore ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(newscore_${arch} NewsCore)
	endforeach()
endif()

# Private frameworks of News
if (TARGET NewsFoundation AND TARGET NewsServicesInternal AND TARGET NewsTransport AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_news ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_news_${arch} NewsFoundation NewsServicesInternal NewsTransport)
	endforeach()
endif()

# Startup methods of NewsCore and NewsFoundation
if (TARGET NewsCore AND TARGET NewsFoundation AND DARLING_ARCHS_64BIT)
	darling_guest_test(news_startup_methods ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(news_startup_methods_${arch} NewsCore NewsFoundation)
	endforeach()
endif()

# CommunicationsFilter: the items of the block list
if (TARGET CommunicationsFilter AND DARLING_ARCHS_64BIT)
	darling_guest_test(communicationsfilter ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(communicationsfilter_${arch} CommunicationsFilter)
	endforeach()
endif()

# Swift APIs of FindMyBase
if (SWIFT_TOOLCHAIN_FOUND AND TARGET FindMyBase AND TARGET swiftFeatureFlags AND TARGET swiftos AND TARGET swiftDarwin AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(findmybase_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/findmybase_swift.swift"
		MODULES FeatureFlags os Darwin
		SUBDIR_MODULES FindMyBase/FindMyBase
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test findmybase_swift_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${findmybase_swift_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} FindMyBase swiftFeatureFlags swiftos swiftDarwin)
		target_link_libraries(${test} FindMyBase objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			swiftFeatureFlags
			swiftos
			swiftDarwin)
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# libsysmon: requests, tables and the rows for processes
darling_guest_test(sysmon_processes ARCHS x86_64 i386 arm64)

# The names and functions of MapsSuggestions
if (TARGET MapsSuggestions AND DARLING_ARCHS_64BIT)
	darling_guest_test(mapssuggestions ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES CoreLocation)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(mapssuggestions_${arch} MapsSuggestions)
	endforeach()
endif()

# The names and functions of MapsUI
if (TARGET MapsUI AND DARLING_ARCHS_64BIT)
	darling_guest_test(mapsui ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES CoreGraphics)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(mapsui_${arch} MapsUI)
	endforeach()
endif()

# Swift APIs of MapsUI
if (SWIFT_TOOLCHAIN_FOUND AND TARGET MapsUI AND TARGET swiftFoundation AND TARGET swiftDarwin AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(mapsui_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/mapsui_swift.swift"
		MODULES Foundation Darwin
		SUBDIR_MODULES iOSSupport/MapsUI
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/MapsUI/shim/module.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test mapsui_swift_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${mapsui_swift_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} MapsUI swiftFoundation swiftDarwin)
		target_link_libraries(${test} MapsUI Foundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			swiftFoundation
			swiftDarwin)
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# The names of PassKitCore, and that PassKit re-exports them
if (TARGET PassKitCore AND TARGET PassKit AND DARLING_ARCHS_64BIT)
	darling_guest_test(passkitcore ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(passkitcore_${arch} PassKitCore PassKit)
	endforeach()
endif()

# The small private frameworks that FaceTime and Phone import
if (SWIFT_TOOLCHAIN_FOUND AND TARGET FaceTimeAuthentication AND TARGET swiftCommunicationTrust AND TARGET swiftFaceTimeNotificationCore
		AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(calls_frameworks_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/calls_frameworks.swift"
		MODULES Foundation LiveCommunicationKit CommunicationTrust FaceTimeAuthentication FaceTimeNotificationCore
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target calls_frameworks_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${calls_frameworks_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} FaceTimeDockSupport FaceTimeSettingsUI swiftFoundation)
		target_link_libraries(${target} swiftCommunicationTrust FaceTimeAuthentication swiftFaceTimeNotificationCore
			swiftLiveCommunicationKit Foundation objc "${swift_dir}/libswiftCore.dylib" swiftFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Five small private frameworks of VoiceOver Utility, Home and Shortcuts
if (TARGET AXAssetLoader AND TARGET AccessibilitySharedSupport AND TARGET HMFoundation AND TARGET
		IntelligencePlatform AND TARGET MultitouchSupport AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_small ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_small_${arch} AXAssetLoader AccessibilitySharedSupport HMFoundation
			IntelligencePlatform MultitouchSupport)
	endforeach()
endif()

# Names and functions of Home
if (TARGET Home AND DARLING_ARCHS_64BIT)
	darling_guest_test(home_framework ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(home_framework_${arch} Home)
	endforeach()
endif()

# More private frameworks of Photos
if (TARGET GridZero AND TARGET LibraryRepair AND TARGET Mondrian AND TARGET NeutrinoCore AND TARGET
		PhotoFoundation AND TARGET PhotosPlayer AND TARGET PhotosUIPrivate AND TARGET Tungsten AND TARGET
		UXKit AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_photos2 ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES CoreGraphics)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_photos2_${arch} GridZero LibraryRepair Mondrian NeutrinoCore PhotoFoundation PhotosPlayer PhotosUIPrivate Tungsten
			UXKit)
	endforeach()
endif()

# Private frameworks of Photos for image editing
if (TARGET NeutrinoCore AND TARGET NeutrinoKit AND TARGET PAImaging AND TARGET PAImagingCore AND TARGET PhotoImaging
		AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_imaging ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_imaging_${arch} NeutrinoCore NeutrinoKit PAImaging PAImagingCore PhotoImaging)
	endforeach()
endif()

# Private frameworks of Photos for libraries, slideshows and print products
if (TARGET PhotoLibraryServices AND TARGET PhotoPrintProduct AND TARGET Slideshows AND TARGET UXKit AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_slideshows ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_slideshows_${arch} PhotoLibraryServices PhotoPrintProduct Slideshows UXKit)
	endforeach()
endif()

# PhotosUIEdit and small frameworks of Books, Home, App Store and others
if (TARGET BookLibrary AND TARGET DataDetectorsUI AND TARGET FMCoreUI AND TARGET HelpKit AND TARGET
		HomeRecommendationEngine AND TARGET NewsAnalytics AND TARGET PhotosUIEdit AND TARGET Portrait
		AND TARGET ScreenTimeUI AND TARGET StoreFoundation AND TARGET StoreJavaScript AND TARGET StoreUI
		AND TARGET TSReading AND TARGET TextToSpeech AND TARGET TranslationUI AND TARGET UIKitServices
		AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_small2 ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES CoreGraphics)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_small2_${arch} BookLibrary DataDetectorsUI FMCoreUI HelpKit
			HomeRecommendationEngine NewsAnalytics PhotosUIEdit Portrait ScreenTimeUI StoreFoundation
			StoreJavaScript StoreUI TSReading TextToSpeech TranslationUI UIKitServices)
	endforeach()
endif()

# The functions of PhotosFormats
if (TARGET PhotosFormats AND DARLING_ARCHS_64BIT)
	darling_guest_test(photosformats_functions ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES UniformTypeIdentifiers)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(photosformats_functions_${arch} PhotosFormats)
	endforeach()
endif()

# The C functions of CorePhoneNumbers
if (TARGET CorePhoneNumbers AND DARLING_ARCHS_64BIT)
	darling_guest_test(corephonenumbers ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(corephonenumbers_${arch} CorePhoneNumbers)
	endforeach()
endif()

# Swift APIs of CorePhoneNumbers
if (SWIFT_TOOLCHAIN_FOUND AND TARGET CorePhoneNumbers AND TARGET swiftFoundation AND TARGET swiftDarwin AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(corephonenumbers_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/corephonenumbers_swift.swift"
		MODULES Darwin
		SUBDIR_MODULES CorePhoneNumbers/CorePhoneNumbers
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test corephonenumbers_swift_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${corephonenumbers_swift_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} CorePhoneNumbers swiftDarwin)
		target_link_libraries(${test} CorePhoneNumbers system
			"${swift_dir}/libswiftCore.dylib"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()


# The addresses and names of IDS
if (TARGET IDS AND DARLING_ARCHS_64BIT)
	darling_guest_test(ids_addresses ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(ids_addresses_${arch} IDS)
	endforeach()
endif()
# IDSKVStore minimal stub (LP64-only)
if (TARGET IDSKVStore AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target idskvstore_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/idskvstore.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/IDSKVStore/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation IDSKVStore)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# ReminderKit minimal stub (LP64-only)
if (TARGET ReminderKit AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target reminderkit_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/reminderkit.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/ReminderKit/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation ReminderKit)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# Swift APIs of SnippetUI and AppleMediaServicesKitInternal
if (SWIFT_TOOLCHAIN_FOUND AND TARGET SnippetUI AND TARGET AppleMediaServicesKitInternal AND TARGET AppKit AND TARGET swiftAppKit AND TARGET swiftFoundation AND TARGET swiftDarwin AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(snippetui_amskit_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/snippetui_amskit_swift.swift"
		MODULES AppKit Foundation Darwin
		SUBDIR_MODULES SnippetUI/SnippetUI AppleMediaServicesKitInternal/AppleMediaServicesKitInternal
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test snippetui_amskit_swift_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${snippetui_amskit_swift_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} SnippetUI AppleMediaServicesKitInternal AppKit swiftAppKit swiftFoundation swiftDarwin)
		target_link_libraries(${test} SnippetUI AppleMediaServicesKitInternal AppKit Foundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# vCard minimal stub (LP64-only)
if (TARGET vCard AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target vcard_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/vcard.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/vCard/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation vCard)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# Reveal minimal stub (LP64-only)
if (TARGET Reveal AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target reveal_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/reveal.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/Reveal/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation Reveal)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# SiriKitInvocation minimal stub (LP64-only)
if (TARGET SiriKitInvocation AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target sirikitinvocation_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/sirikitinvocation.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/SiriKitInvocation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation SiriKitInvocation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# GameCenterFoundation minimal stub (LP64-only)
if (TARGET GameCenterFoundation AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target gamecenterfoundation_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/gamecenterfoundation.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/GameCenterFoundation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation GameKit GameCenterFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# FTClientServices minimal stub (LP64-only)
if (TARGET FTClientServices AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target ftclientservices_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/ftclientservices.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/FTClientServices/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation FTClientServices)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# PIP minimal stub (LP64-only)
if (TARGET PIP AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target pip_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/pip.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/PIP/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit PIP)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# PassKitUI stub (LP64-only)
if (TARGET PassKitUI AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target passkitui_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/passkitui.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/PassKitUI/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation PassKitUI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# Backup minimal stub (LP64-only)
if (TARGET Backup AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target backup_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/backup.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/Backup/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation QuartzCore Backup)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# SearchFoundation stub (LP64-only)
if (TARGET SearchFoundation AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target searchfoundation_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/searchfoundation.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/SearchFoundation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation SearchFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# EmailAddressing minimal stub (LP64-only)
if (TARGET EmailAddressing AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target emailaddressing_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/emailaddressing.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailAddressing/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation EmailAddressing)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CalendarDraw minimal stub (LP64-only)
if (TARGET CalendarDraw AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target calendardraw_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/calendardraw.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CalendarDraw/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CalendarDraw)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# UserSafety minimal stub (LP64-only)
if (TARGET UserSafety AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target usersafety_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/usersafety.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/UserSafety/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation UserSafety)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# MediaPlaybackCore minimal stub (LP64-only)
if (TARGET MediaPlaybackCore AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target mediaplaybackcore_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mediaplaybackcore.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/MediaPlaybackCore/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation MediaPlayer MediaPlaybackCore)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CalendarWeatherKit minimal stub (LP64-only)
if (TARGET CalendarWeatherKit AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target calendarweatherkit_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/calendarweatherkit.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CalendarWeatherKit/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CalendarWeatherKit)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# PassKitMacHelperTemp minimal stub (LP64-only)
if (TARGET PassKitMacHelperTemp AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target passkitmachelpertemp_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/passkitmachelpertemp.m)
		target_include_directories(${target} PRIVATE
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/PassKitMacHelperTemp/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/ViewBridge/include"
		)
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit ViewBridge PassKitMacHelperTemp)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CoreDAV minimal stub (LP64-only)
if (TARGET CoreDAV AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target coredav_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/coredav.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CoreDAV/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CoreDAV)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# The Swift API of ScreenSharingUI
if (TARGET swiftSwiftUI AND TARGET ScreenSharingUI AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(screensharingui_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/screensharingui_swift.swift"
		MODULES SwiftUI AppKit Foundation
		SUBDIR_MODULES ScreenSharingUI/ScreenSharingUI
		PROGRAM
		FLAGS -Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/ScreenSharingUI/swift/shims/module.modulemap"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols ${swiftui_flags})
	add_darling_executable(screensharingui_swift_x86_64 ARCHS x86_64 SOURCES ${screensharingui_swift_test_OBJECT})
	set_target_properties(screensharingui_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET screensharingui_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(screensharingui_swift_x86_64 ScreenSharingUI swiftSwiftUI swiftAppKit swiftFoundation)
	target_link_libraries(screensharingui_swift_x86_64 ScreenSharingUI AppKit CoreGraphics Foundation CoreFoundation objc
		"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib"
		swiftFoundation swiftAppKit swiftSwiftUI)
	add_test(NAME screensharingui_swift_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:screensharingui_swift_x86_64>)
	set_tests_properties(screensharingui_swift_x86_64 PROPERTIES TIMEOUT 120)
endif()

# MailKit minimal stub (LP64-only)
if (TARGET MailKit AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target mailkit_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mailkit.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/frameworks/MailKit/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit MailKit)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# ClassKit (LP64-only)
if (TARGET ClassKit AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target classkit_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/classkit.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/frameworks/ClassKit/include")
		target_compile_options(${target} PRIVATE -fobjc-arc)
		target_link_libraries(${target} system objc Foundation CoreGraphics ClassKit)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# MarkupUI minimal stub (LP64-only)
if (TARGET MarkupUI AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target markupui_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/markupui.m)
		target_include_directories(${target} PRIVATE
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/MarkupUI/include"
			"${CMAKE_SOURCE_DIR}/src/frameworks/PDFKit/include"
			"${CMAKE_SOURCE_DIR}/src/frameworks/Quartz/ImageKit/include"
		)
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit PDFKit ImageKit MarkupUI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CalDAV minimal stub (LP64-only)
if (TARGET CalDAV AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target caldav_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/caldav.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CalDAV/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/CoreDAV/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CoreDAV CalDAV)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CVNLP minimal stub (LP64-only)
if (TARGET CVNLP AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target cvnlp_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/cvnlp.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CVNLP/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CVNLP)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# AccountsDaemon minimal stub (LP64-only)
if (TARGET AccountsDaemon AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target accountsdaemon_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/accountsdaemon.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/AccountsDaemon/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation Accounts AccountsDaemon)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# NetworkServiceProxy minimal stub (LP64-only)
if (TARGET NetworkServiceProxy AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target networkserviceproxy_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/networkserviceproxy.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/NetworkServiceProxy/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation ProtocolBuffer NetworkServiceProxy)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# RTCReporting minimal stub (LP64-only)
if (TARGET RTCReporting AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target rtcreporting_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/rtcreporting.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/RTCReporting/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation RTCReporting)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CoreRecognition minimal stub (LP64-only)
if (TARGET CoreRecognition AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target corerecognition_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/corerecognition.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CoreRecognition/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit QuartzCore CoreRecognition)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# iTunesCloud minimal stub (LP64-only)
if (TARGET iTunesCloud AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target itunescloud_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/itunescloud.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/iTunesCloud/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation ProtocolBuffer iTunesCloud)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# AMPLibrary minimal stub (LP64-only)
if (TARGET AMPLibrary AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target amplibrary_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/amplibrary.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/AMPLibrary/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AMPLibrary)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# AMPDevices minimal stub (LP64-only)
if (TARGET AMPDevices AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target ampdevices_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/ampdevices.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/AMPDevices/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit AMPDevices)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# WatchListKit minimal stub (LP64-only)
if (TARGET WatchListKit AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target watchlistkit_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/watchlistkit.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/WatchListKit/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation WatchListKit)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# MediaServices minimal stub (LP64-only)
if (TARGET MediaServices AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target mediaservices_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mediaservices.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/MediaServices/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation MediaServices)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# ContactsFoundation minimal stub (LP64-only)
if (TARGET ContactsFoundation AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target contactsfoundation_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/contactsfoundation.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/ContactsFoundation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation ContactsFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CNWrappedDictionary as a base class (LP64-only)
if (TARGET ContactsFoundation AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target contactsfoundation_wrapped_dictionary_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/contactsfoundation_wrapped_dictionary.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/ContactsFoundation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation ContactsFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# VectorKit minimal stub (LP64-only)
if (TARGET VectorKit AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target vectorkit_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/vectorkit.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/VectorKit/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation QuartzCore VectorKit)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CoreRecents minimal stub (LP64-only)
if (TARGET CoreRecents AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target corerecents_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/corerecents.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CoreRecents/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CoreRecents)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# CoreSDB minimal stub (dlopen-based test; add_dependencies ensures build ordering)
if (TARGET CoreSDB)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target coresdb_test_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/coresdb.c)
		target_compile_options(${target} PRIVATE -std=c11)
		target_link_libraries(${target} CoreFoundation)
		add_dependencies(${target} CoreSDB)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# MobileBluetooth minimal stub
if (TARGET MobileBluetooth)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target mobilebluetooth_test_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mobilebluetooth.c)
		target_compile_options(${target} PRIVATE -std=c11 -Wall -Wextra -Werror)
		add_dependencies(${target} MobileBluetooth)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# libnfshared forwarding stub
if (TARGET nfshared AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target libnfshared_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/libnfshared.m")
		add_dependencies(${target} nfshared)
		target_link_libraries(${target} objc Foundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# PhotosUI (64-bit only, like the framework)
if (TARGET PhotosUI AND "x86_64" IN_LIST DARLING_ARCHS)
	darling_guest_test(photosui_framework ARCHS x86_64 LIBRARIES AppKit)
	add_dependencies(photosui_framework_x86_64 PhotosUI)
endif()
# TeaUI, a Mac Catalyst framework written in Swift (64-bit only, and only with a Swift toolchain)
if (TARGET TeaUI)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	set(teaui_test_modules Foundation CoreGraphics ObjectiveC Darwin Dispatch TeaFoundation TeaSettings)
	set(teaui_test_flags
		-F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
		-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TeaFoundation/shim/module.modulemap
		-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
	)
	set(teaui_test_libs TeaUI UIKit Foundation objc "${swift_dir}/libswiftCore.dylib" swiftFoundation
		swiftCoreGraphics swiftObjectiveC swiftDarwin swiftDispatch swiftTeaFoundation swiftTeaSettings)
	if (TARGET swiftSwiftUI)
		get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
		list(APPEND teaui_test_modules SwiftUI)
		list(APPEND teaui_test_flags ${swiftui_flags} -DHAVE_SWIFTUI)
		list(APPEND teaui_test_libs swiftSwiftUI)
	endif()
	add_darling_swift_object(teaui_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/teaui_swift.swift"
		MODULES ${teaui_test_modules}
		SUBDIR_MODULES iOSSupport/TeaUI iOSSupport/UIKit
		FLAGS ${teaui_test_flags})
	# The linker has to find what UIKit re-exports by install name.
	set(reexports)
	foreach (name IN ITEMS UIKitCore PrintKitUI ShareSheet DocumentManager)
		string(APPEND reexports " -Wl,-dylib_file,/System/iOSSupport/System/Library/PrivateFrameworks/${name}.framework/Versions/A/${name}:${CMAKE_BINARY_DIR}/src/private-frameworks/${name}/${name}")
	endforeach()
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target teaui_swift_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${teaui_swift_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\" ${reexports}")
		add_dependencies(${target} TeaUI)
		target_link_libraries(${target} ${teaui_test_libs})
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# PromotedContentUI (64-bit only, and only with a Swift toolchain)
if (TARGET PromotedContentUI AND "x86_64" IN_LIST DARLING_ARCHS)
	darling_guest_test(promoted_content_ui ARCHS x86_64)
	add_dependencies(promoted_content_ui_x86_64 PromotedContentUI)
endif()

# ImageIO destination types; the encoders are host libraries, which ARM64 programs reach another way
foreach (arch IN ITEMS x86_64 i386 arm64)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target imageio_destination_types_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/imageio_destination_types.c)
	target_link_libraries(${target} ImageIO CoreGraphics CoreFoundation)
	add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 120)
endforeach()

darling_guest_test(imageio_copy_image_source LIBRARIES ImageIO CoreGraphics)
darling_guest_test(imageio_private_create LIBRARIES ImageIO CoreGraphics CoreFoundation)
# ImageIO: thumbnail sizes and formats; the properties written to JPEG, PNG and TIFF and copied between them
darling_guest_test(imageio_thumbnail_sizes LIBRARIES ImageIO CoreGraphics CoreFoundation)
darling_guest_test(imageio_write_properties LIBRARIES ImageIO CoreGraphics CoreFoundation)

# CoreVideo, Contacts, Intents, CloudKit, ProtocolBuffer, Vision and QuickLookUI
darling_guest_test(contacts_constants LIBRARIES Contacts)
darling_guest_test(contacts_contact ARC ARCHS x86_64 LIBRARIES Contacts)
darling_guest_test(contacts_store ARC ARCHS x86_64 LIBRARIES Contacts)
darling_guest_test(contacts_postal_formatter ARCHS x86_64 LIBRARIES Contacts)
darling_guest_test(contacts_vcard ARC ARCHS x86_64 LIBRARIES Contacts)
darling_guest_test(contacts_private_symbols LIBRARIES Contacts)
darling_guest_test(contactsui_card ARC ARCHS x86_64 DISPLAY LIBRARIES AppKit Contacts ContactsUI)
darling_guest_test(contactsui_picker ARC ARCHS x86_64 DISPLAY LIBRARIES AppKit Contacts ContactsUI)
darling_guest_test(contactsui_convert_person ARC ARCHS x86_64 arm64 LIBRARIES AddressBook Contacts ContactsUI)
darling_guest_test(corelocation_placemarks ARCHS x86_64 LIBRARIES CoreLocation Contacts MapKit)
darling_guest_test(intents-object ARC ARCHS x86_64 LIBRARIES Intents)
if (TARGET Intents)
	darling_guest_test(intents_home_timer_classes ARC ARCHS x86_64 LIBRARIES Intents)
	darling_guest_test(intents_media ARC ARCHS x86_64 LIBRARIES Intents)
	darling_guest_test(intents_restaurants ARC ARCHS x86_64 LIBRARIES Intents CoreLocation)
	darling_guest_test(intents_placemark ARC ARCHS x86_64 LIBRARIES Intents CoreLocation Contacts)
	darling_guest_test(intents_rides ARC ARCHS x86_64 LIBRARIES Intents CoreLocation MapKit)
endif()
if (TARGET swiftCloudKit)
	darling_guest_test(cloudkit_reexports_swift_overlay ARCHS x86_64 i386 arm64 LIBRARIES CloudKit)
endif()
darling_guest_test(cloudkit_private_symbols LIBRARIES CloudKit)
darling_guest_test(cloudkit_record_kvc ARC LIBRARIES CloudKit)

# CoreServices: FSEvents
darling_guest_test(fsevents_exclusion_paths LIBRARIES CoreServices)
darling_guest_test(mapkit_string_constants LIBRARIES MapKit)
darling_guest_test(mapkit_multi_shapes LIBRARIES MapKit Foundation)
darling_guest_test(mapkit_geometry LIBRARIES MapKit AppKit CoreLocation CoreGraphics Foundation)
darling_guest_test(mapkit_map_view_state DISPLAY LIBRARIES MapKit AppKit CoreLocation CoreGraphics Foundation)
darling_guest_test(mapkit_annotation_drawing DISPLAY LIBRARIES MapKit AppKit CoreLocation CoreGraphics Foundation)
darling_guest_test(mapkit_map_view_mouse DISPLAY LIBRARIES MapKit AppKit CoreLocation CoreGraphics Foundation)
darling_guest_test(mapkit_maps_app_names ARCHS x86_64 LIBRARIES MapKit)
# The Mac Catalyst MapKit is 64-bit only
if (TARGET MapKit_iOSSupport)
	darling_guest_test(mapkit_catalyst ARCHS x86_64 LIBRARIES CoreGraphics)
endif()
darling_guest_test(cloudkit_expression_value ARC LIBRARIES CloudKit)
darling_guest_test(cloudkit_create_guid ARC LIBRARIES CloudKit)
darling_guest_test(cloudkit_acceptable_values ARC LIBRARIES CloudKit CoreLocation)
darling_guest_test(cloudkit_yes_no_functions ARC LIBRARIES CloudKit)
darling_guest_test(cloudkit_container_init_options ARC LIBRARIES CloudKit)
darling_guest_test(cloudkit_serialize_modifications ARC LIBRARIES CloudKit CoreLocation)
darling_guest_test(cloudkit_value_names ARC LIBRARIES CloudKit)
darling_guest_test(cloudkit_participant_id ARC LIBRARIES CloudKit)
darling_guest_test(cloudkit_value_conversions ARC LIBRARIES CloudKit)
darling_guest_test(protocolbuffer_reader ARC)
darling_guest_test(vision_track_legacy_facecore LIBRARIES Vision CoreGraphics)
if (TARGET Vision AND TARGET CoreImage)
	darling_guest_test(vision_person_segmentation_masks ARCHS arm64 x86_64 i386
		LIBRARIES Vision CoreGraphics CoreImage CoreMedia CoreVideo ImageIO IOSurface)
	set(vision_portrait "${CMAKE_SOURCE_DIR}/src/libdarlinginference/tests/portrait.rgb")
	set_source_files_properties("${vision_portrait}" PROPERTIES HEADER_FILE_ONLY TRUE)
	foreach (arch IN ITEMS arm64 x86_64 i386)
		if (TARGET vision_person_segmentation_masks_${arch})
			set(target vision_person_segmentation_masks_${arch})
			# Exercise the supported Vision selectors on every slice Darling builds.
			target_compile_options(${target} PRIVATE -Wno-unguarded-availability-new)
			target_sources(${target} PRIVATE "${vision_portrait}")
			set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${vision_portrait}")
			target_link_options(${target} PRIVATE "LINKER:-sectcreate,__DATA,__vnportrait,${vision_portrait}")
		endif()
	endforeach()
endif()
darling_guest_test(quicklookui_warping_window_effect LIBRARIES QuickLookUI)
darling_guest_test(quartz_scene_source_trigger_key ARCHS arm64 x86_64 i386 LIBRARIES Foundation)
foreach (arch IN ITEMS x86_64 i386)
	if ("${arch}" IN_LIST DARLING_ARCHS)
		set(target corevideo_opengl_buffer_and_format_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_LIST_DIR}/corevideo_opengl_buffer_and_format.c)
		target_link_libraries(${target} system CoreFoundation CoreVideo)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endif()
endforeach()

# ToneLibrary minimal forwarding stub
if (ENABLE_TESTS AND DARLING_ARCHS_64BIT AND TARGET ToneLibrary)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target tonelibrary_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tonelibrary.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/ToneLibrary/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} objc Foundation ToneLibrary)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# PaperKit: the protocols that applications conform to, and the view controller
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftPaperKit AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(paperkit_protocols_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/paperkit_protocols.swift"
		MODULES PaperKit Foundation CoreGraphics
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	add_darling_executable(paperkit_protocols_x86_64 ARCHS x86_64 SOURCES ${paperkit_protocols_test_OBJECT})
	set_target_properties(paperkit_protocols_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET paperkit_protocols_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(paperkit_protocols_x86_64 swiftPaperKit swiftFoundation swiftCoreGraphics)
	target_link_libraries(paperkit_protocols_x86_64 swiftPaperKit CoreGraphics Foundation objc
		"${swift_dir}/libswiftCore.dylib" swiftFoundation swiftCoreGraphics)
	add_test(NAME paperkit_protocols_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:paperkit_protocols_x86_64>)
	set_tests_properties(paperkit_protocols_x86_64 PROPERTIES TIMEOUT 120)

	if (TARGET swiftAppKit)
		add_darling_swift_object(paperkit_view_test PROGRAM
			SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/paperkit_view.swift"
			MODULES PaperKit Foundation CoreGraphics AppKit
			FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
		set(previous)
		foreach (arch IN LISTS DARLING_ARCHS_64BIT)
			set(target paperkit_view_${arch})
			add_darling_executable(${target} ARCHS ${arch} SOURCES ${paperkit_view_test_OBJECT})
			set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
			if (previous)
				add_dependencies(${target} ${previous}) # they share the Swift object
			endif()
			set(previous ${target})
			set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
				" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
			add_dependencies(${target} swiftPaperKit swiftFoundation swiftCoreGraphics swiftAppKit)
			target_link_libraries(${target} swiftPaperKit AppKit CoreGraphics Foundation objc
				"${swift_dir}/libswiftCore.dylib" swiftFoundation swiftCoreGraphics swiftAppKit)
			add_test(NAME ${target}
				COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
			set_tests_properties(${target} PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
		endforeach()
	endif()
endif()

# CalendarDatabase minimal stub (LP64-only)
if (TARGET CalendarDatabase AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target calendardatabase_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/calendardatabase.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/CalendarDatabase/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CalendarDatabase)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# ExchangeWebServices minimal stub (LP64-only)
if (TARGET ExchangeWebServices AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target exchangewebservices_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/exchangewebservices.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/ExchangeWebServices/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation ExchangeWebServices)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# PDS minimal stub (LP64 only)
if (TARGET PDS AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target pds_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/pds.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/PDS/include")
		target_link_libraries(${target} system objc Foundation PDS)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# Montreal minimal stub
if (TARGET Montreal)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target montreal_test_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/montreal.c)
		target_link_libraries(${target} CoreFoundation)
		add_dependencies(${target} Montreal)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# Constants and small functions of several frameworks
darling_guest_test(configurationprofiles_constants LIBRARIES ConfigurationProfiles)
darling_guest_test(skylight_plugin_power LIBRARIES SkyLight CoreFoundation)
darling_guest_test(skylight_display_preset_count LIBRARIES CoreFoundation)
darling_guest_test(coredisplay_info_dictionary LIBRARIES CoreFoundation)
darling_guest_test(sharedfilelist_private_constants LIBRARIES CoreServices CoreFoundation)
darling_guest_test(sharedfilelist_app_recent_documents LIBRARIES CoreServices CoreFoundation)
darling_guest_test(sharedfilelist_item_before_first LIBRARIES CoreServices CoreFoundation)
darling_guest_test(lssharedfilelist_observers LIBRARIES CoreServices CoreFoundation)
darling_guest_test(launchservices_referrer_url_key LIBRARIES CoreServices CoreFoundation)
darling_guest_test(launchservices_running_apps LIBRARIES CoreServices CoreFoundation)
darling_guest_test(launchservices_application_information LIBRARIES CoreServices CoreFoundation)
darling_guest_test(mediaplayer_library LIBRARIES MediaPlayer)
darling_guest_test(mediaplayer_string_constants LIBRARIES MediaPlayer)
darling_guest_test(launchservices_calendar_mail_symbols ARC LIBRARIES CoreServices CoreFoundation)
darling_guest_test(mobileasset_constants LIBRARIES MobileAsset)
darling_guest_test(quicklook_constants LIBRARIES QuickLook CoreFoundation)
darling_guest_test(quicklook_thumbnails ARCHS x86_64 i386 arm64 LIBRARIES QuickLook QuickLookThumbnailing UniformTypeIdentifiers ImageIO CoreGraphics)
darling_guest_test(avfoundation_asset_downloads LIBRARIES AVFoundation)
if (TARGET AVFoundation AND TARGET MobileGestalt AND TARGET CoreServices)
	darling_guest_test(avf_mobilegestalt_ls_strings)
	foreach (arch IN ITEMS x86_64 i386)
		if (TARGET avf_mobilegestalt_ls_strings_${arch})
			add_dependencies(avf_mobilegestalt_ls_strings_${arch} AVFoundation MobileGestalt CoreServices)
		endif()
	endforeach()
endif()
if (TARGET MobileGestalt)
	darling_guest_test(mobilegestalt_copy_ownership LIBRARIES MobileGestalt CoreFoundation)
endif()
darling_guest_test(avfoundation_quicktime_constants LIBRARIES AVFoundation)
# AVFoundation re-exports AVFAudio, which the linker has to find in the build tree
foreach (target IN ITEMS avfoundation_quicktime_constants_x86_64 avfoundation_quicktime_constants_i386
		avfoundation_asset_downloads_x86_64 avfoundation_asset_downloads_i386)
	if (TARGET ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -Wl,-dylib_file,/System/Library/Frameworks/AVFAudio.framework/Versions/A/AVFAudio:${CMAKE_BINARY_DIR}/src/frameworks/AVFAudio/AVFAudio")
		add_dependencies(${target} AVFAudio)
	endif()
endforeach()
darling_guest_test(avrouting_classes LIBRARIES AVFoundation Foundation)
foreach (arch IN ITEMS x86_64 i386)
	if (TARGET avrouting_classes_${arch})
		set_property(TARGET avrouting_classes_${arch} APPEND_STRING PROPERTY LINK_FLAGS
			" -Wl,-dylib_file,/System/Library/Frameworks/AVFAudio.framework/Versions/A/AVFAudio:${CMAKE_BINARY_DIR}/src/frameworks/AVFAudio/AVFAudio")
		add_dependencies(avrouting_classes_${arch} AVFAudio)
	endif()
endforeach()
darling_guest_test(avrouting_output_context_notifications ARC ARCHS x86_64 i386 arm64 LIBRARIES AVRouting AVFoundation)
foreach (arch IN ITEMS x86_64 i386 arm64)
	if (TARGET avrouting_output_context_notifications_${arch})
		set_property(TARGET avrouting_output_context_notifications_${arch} APPEND_STRING PROPERTY LINK_FLAGS
			" -Wl,-dylib_file,/System/Library/Frameworks/AVFAudio.framework/Versions/A/AVFAudio:${CMAKE_BINARY_DIR}/src/frameworks/AVFAudio/AVFAudio")
		add_dependencies(avrouting_output_context_notifications_${arch} AVFAudio)
	endif()
endforeach()
darling_guest_test(avrouting_route_constants ARCHS x86_64 i386 arm64 LIBRARIES Foundation)
darling_guest_test(coremedia_block_buffer_ranges LIBRARIES CoreMedia CoreFoundation)
darling_guest_test(coremedia_fig_video_alpha LIBRARIES CoreMedia CoreFoundation)
darling_guest_test(coremedia_byte_stream_names LIBRARIES CoreMedia CoreFoundation)
darling_guest_test(coremedia_sample_buffer_data LIBRARIES CoreMedia CoreVideo CoreFoundation)
darling_guest_test(audiotoolbox_spatialization_mode LIBRARIES AudioToolbox)
darling_guest_test(avkit_timeline_classes LIBRARIES AppKit AVKit)
# PrintCore: the printer list of the local server
darling_guest_test(printcore_printer_list LIBRARIES ApplicationServices CoreFoundation)
foreach (arch IN ITEMS x86_64 i386)
	if (TARGET printcore_printer_list_${arch} AND TARGET PrintCore)
		add_dependencies(printcore_printer_list_${arch} PrintCore)
	endif()
endforeach()

darling_guest_test(printcore_printer_uuid LIBRARIES ApplicationServices CoreFoundation)
foreach (arch IN ITEMS x86_64 i386)
	if (TARGET printcore_printer_uuid_${arch} AND TARGET PrintCore)
		add_dependencies(printcore_printer_uuid_${arch} PrintCore)
	endif()
endforeach()
if (TARGET PrintingPrivate)
	darling_guest_test(printingprivate_symbols LIBRARIES AppKit)
	foreach (arch IN ITEMS x86_64 i386)
		if (TARGET printingprivate_symbols_${arch})
			add_dependencies(printingprivate_symbols_${arch} PrintingPrivate)
		endif()
	endforeach()
endif()
if (TARGET IconFoundation)
	darling_guest_test(iconfoundation_symbol_classes ARC)
	foreach (arch IN ITEMS x86_64 i386)
		if (TARGET iconfoundation_symbol_classes_${arch})
			add_dependencies(iconfoundation_symbol_classes_${arch} IconFoundation)
		endif()
	endforeach()
endif()
darling_guest_test(videotoolbox_decoder_extension_props LIBRARIES VideoToolbox CoreFoundation)
darling_guest_test(file_manager_unicode LIBRARIES CoreServices CoreFoundation)
foreach (test IN ITEMS carboncore_lowmem_accessors carboncore_memory_zones carboncore_file_parameter_blocks
		carboncore_resource_accessors carboncore_alias_accessors carboncore_folder_accessors
		carboncore_collection_handles carboncore_pascal_strings carboncore_component_calls
		carboncore_file_security_accessors carboncore_text_encoding_queries carboncore_legacy_callbacks carboncore_clock_setters)
	darling_guest_test(${test} ARCHS i386 LIBRARIES CoreServices CoreFoundation)
endforeach ()
darling_guest_test(carboncore_volume_identity ARCHS x86_64 i386 LIBRARIES CoreServices CoreFoundation)
foreach (test IN ITEMS carboncore_avl_tree carboncore_collection_stream carboncore_folder_tables carboncore_async_parameter_blocks
		carboncore_volume_operations carboncore_fork_parameters carboncore_multiprocessing_info carboncore_classic_records)
	darling_guest_test(${test} ARCHS i386 LIBRARIES CoreServices CoreFoundation)
endforeach ()
foreach (test IN ITEMS carboncore_component_registration carboncore_text_paths carboncore_file_operations)
	darling_guest_test(${test} ARCHS x86_64 i386 LIBRARIES CoreServices CoreFoundation)
endforeach ()
darling_guest_test(carboncore_export_audit ARCHS i386 LIBRARIES system)
darling_guest_test(fs_move_copy_options LIBRARIES CoreServices CoreFoundation)
darling_guest_test(fs_copy_metadata LIBRARIES CoreServices CoreFoundation)
# Both architectures move files of the same names to the one Trash of the prefix.
foreach (arch IN ITEMS x86_64 i386)
	if (TEST file_manager_unicode_${arch})
		set_tests_properties(file_manager_unicode_${arch} PROPERTIES RESOURCE_LOCK trash)
	endif()
endforeach()
darling_guest_test(avkit_quicktime_classes LIBRARIES AVKit AppKit)
if (TARGET PreferencePanes)
	darling_guest_test(preferencepanes_private_classes ARC)
	foreach (arch IN ITEMS x86_64 i386)
		if (TARGET preferencepanes_private_classes_${arch})
			add_dependencies(preferencepanes_private_classes_${arch} PreferencePanes)
		endif()
	endforeach()
endif()
if (TARGET SpeechObjects)
	darling_guest_test(speechobjects_voice_object ARC)
	foreach (arch IN ITEMS x86_64 i386)
		if (TARGET speechobjects_voice_object_${arch})
			add_dependencies(speechobjects_voice_object_${arch} SpeechObjects)
		endif()
	endforeach()
endif()
if (COMPONENT_gui AND TARGET UniversalAccess)
	darling_guest_test(universalaccess_shortcut_picker ARC)
	foreach (arch IN ITEMS x86_64 i386)
		if (TARGET universalaccess_shortcut_picker_${arch})
			add_dependencies(universalaccess_shortcut_picker_${arch} UniversalAccess)
		endif()
	endforeach()
endif()
darling_guest_test(cachedelete_copy_purgeable_space LIBRARIES CacheDelete CoreFoundation)
darling_guest_test(cachedelete_purge_space LIBRARIES CacheDelete CoreFoundation)
darling_guest_test(coreui_draw_options LIBRARIES CoreFoundation)
foreach (arch IN ITEMS x86_64 i386)
	if (TARGET coreui_draw_options_${arch} AND TARGET CoreUI)
		add_dependencies(coreui_draw_options_${arch} CoreUI)
	endif()
endforeach()
darling_guest_test(pdfkit_document LIBRARIES PDFKit CoreGraphics)
darling_guest_test(pdfkit_encryption LIBRARIES PDFKit)
darling_guest_test(pdfkit_permissions LIBRARIES PDFKit)
darling_guest_test(pdfkit_view DISPLAY LIBRARIES PDFKit CoreGraphics AppKit)
darling_guest_test(pdfkit_outline DISPLAY LIBRARIES PDFKit CoreGraphics AppKit)
darling_guest_test(pdfkit_constants LIBRARIES PDFKit)
darling_guest_test(pdfkit_destination LIBRARIES PDFKit)
darling_guest_test(pdfkit_documented_constants LIBRARIES PDFKit)
darling_guest_test(pdfkit_preview_constants LIBRARIES PDFKit AppKit)
foreach (arch IN ITEMS x86_64 i386)
	if (TARGET CFOpenDirectory AND "${arch}" IN_LIST DARLING_ARCHS)
		add_darling_executable(opendirectory_record_details_${arch} ARCHS ${arch} SOURCES ${CMAKE_SOURCE_DIR}/tests/opendirectory/record-details.c)
		target_link_libraries(opendirectory_record_details_${arch} CFOpenDirectory CoreFoundation)
		add_test(NAME opendirectory_record_details_${arch} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:opendirectory_record_details_${arch}>)
		set_tests_properties(opendirectory_record_details_${arch} PROPERTIES TIMEOUT 120)
	endif()
endforeach()
darling_guest_test(pdfkit_page_image_options LIBRARIES PDFKit)
darling_guest_test(pdfkit_text LIBRARIES PDFKit CoreGraphics)
darling_guest_test(pdfkit_selection LIBRARIES PDFKit CoreGraphics)
darling_guest_test(pdfkit_find LIBRARIES PDFKit CoreGraphics)
darling_guest_test(pdfkit_view_selection LIBRARIES PDFKit CoreGraphics AppKit)
darling_guest_test(pdfkit_links DISPLAY LIBRARIES PDFKit CoreGraphics AppKit)
darling_guest_test(pdfkit_appearances LIBRARIES PDFKit CoreGraphics AppKit)
darling_guest_test(pdfkit_annotation_editing DISPLAY LIBRARIES PDFKit CoreGraphics AppKit)
darling_guest_test(pdfkit_page_thumbnail LIBRARIES PDFKit AppKit)
darling_guest_test(pdfkit_save LIBRARIES PDFKit CoreGraphics AppKit)
# Accounts: a request for accounts gets an answer
darling_guest_test(accounts_store_completion ARCHS x86_64 i386 arm64 LIBRARIES Accounts)
# Classes and constants that the tests look up with dlopen
foreach (entry IN ITEMS Accounts:accounts-extra-constants AuthKit:authkit-symbols
		DataDetectors:datadetectors-constants DataDetectorsCore:datadetectorscore-constants
		LinkPresentation:linkpresentation-classes ContactsUI:contactsui-stub-classes
		Accessibility:accessibility-technology-constants CoreSpotlight:corespotlight-extra-symbols)
	string(REPLACE ":" ";" entry ${entry})
	list(GET entry 0 framework)
	list(GET entry 1 test)
	if (NOT TARGET ${framework})
		continue()
	endif()
	set(archs x86_64 i386)
	if (framework STREQUAL "AuthKit")
		list(APPEND archs arm64)
	endif()
	# the classes are built for 64-bit only
	if (framework STREQUAL "LinkPresentation")
		set(archs x86_64)
	endif()
	darling_guest_test(${test} ARCHS ${archs})
	foreach (arch IN LISTS archs)
		if (TARGET ${test}_${arch})
			add_dependencies(${test}_${arch} ${framework})
		endif()
	endforeach()
endforeach()
darling_guest_test(contactsui_launch_notification LIBRARIES ContactsUI)
darling_guest_test(coreimage_filter_name_copy LIBRARIES CoreImage)
darling_guest_test(coreimage_register_filter LIBRARIES CoreImage)
darling_guest_test(coreimage_generators LIBRARIES CoreImage CoreGraphics)
darling_guest_test(coreimage_gaussian_blur LIBRARIES CoreImage CoreGraphics)
darling_guest_test(coreimage_color_invert LIBRARIES CoreImage CoreGraphics)
darling_guest_test(coreimage_color_filters LIBRARIES CoreImage CoreGraphics)
darling_guest_test(coreimage_generator_filters LIBRARIES CoreImage CoreGraphics)
darling_guest_test(coreimage_compositing_filters LIBRARIES CoreImage CoreGraphics)
darling_guest_test(coreimage_filter_methods LIBRARIES CoreImage CoreGraphics)
darling_guest_test(coreimage_area_filters LIBRARIES CoreImage CoreGraphics)
darling_guest_test(coreimage_planar_buffer LIBRARIES CoreImage CoreGraphics CoreVideo)
darling_guest_test(coreimage_render_planar LIBRARIES CoreImage CoreGraphics CoreVideo)
darling_guest_test(coreimage_render_bounds LIBRARIES CoreImage CoreGraphics CoreVideo)
# these include headers of private frameworks
foreach (name IN ITEMS ConfigurationProfiles:configurationprofiles_constants SkyLight:skylight_plugin_power
		MobileAsset:mobileasset_constants CacheDelete:cachedelete_copy_purgeable_space CacheDelete:cachedelete_purge_space)
	string(REPLACE ":" ";" name ${name})
	list(GET name 0 framework)
	list(GET name 1 test)
	foreach (arch IN ITEMS x86_64 i386)
		if (TARGET ${test}_${arch})
			target_include_directories(${test}_${arch} PRIVATE ${CMAKE_SOURCE_DIR}/src/private-frameworks/${framework}/include)
		endif()
	endforeach()
endforeach()

# libclosure: the block classes without any framework, and the runtime's own copy and release of captured objects,
# which only the slices with the modern Objective-C runtime have (libsystem_blocks has no block classes of its own
# in the 32-bit slice)
if ("x86_64" IN_LIST DARLING_ARCHS)
	set(target libclosure_block_classes_x86_64)
	add_darling_executable(${target} ARCHS x86_64 SOURCES "${CMAKE_SOURCE_DIR}/src/external/libclosure/tests/block-classes-without-corefoundation.c")
	target_link_libraries(${target} system objc)
	add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 120)
endif()
if ("x86_64" IN_LIST DARLING_ARCHS)
	add_darling_executable(libclosure_generic_helpers_x86_64 ARCHS x86_64 SOURCES "${CMAKE_SOURCE_DIR}/src/external/libclosure/tests/generic-helpers.m")
	target_link_libraries(libclosure_generic_helpers_x86_64 system objc Foundation)
	add_test(NAME libclosure_generic_helpers_x86_64 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:libclosure_generic_helpers_x86_64>)
	set_tests_properties(libclosure_generic_helpers_x86_64 PROPERTIES TIMEOUT 120)
endif()

# CoreData: the framework re-exports the Swift overlay
if (TARGET swiftCoreData AND TARGET CoreData AND "x86_64" IN_LIST DARLING_ARCHS)
	add_darling_executable(coredata_reexports_swift_overlay_x86_64 ARCHS x86_64 SOURCES "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/coredata-reexports-swift-overlay.c")
	target_link_libraries(coredata_reexports_swift_overlay_x86_64 system CoreData)
	add_test(NAME coredata_reexports_swift_overlay_x86_64 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:coredata_reexports_swift_overlay_x86_64>)
	set_tests_properties(coredata_reexports_swift_overlay_x86_64 PROPERTIES TIMEOUT 120)
endif()

# xnu: a host test of the emulation's reading of the mount table
# the host's shell: "bash" alone names the guest target
add_test(NAME xnu_mount_table_host COMMAND /usr/bin/env bash ${CMAKE_SOURCE_DIR}/src/external/xnu/darling/tests/run-mount-table-host.sh)
set_tests_properties(xnu_mount_table_host PROPERTIES TIMEOUT 300)

# CoreAutoLayout: the layout engine built for the host, under the address and undefined behaviour sanitizers; skipped
# without clang and GNUstep Base
add_test(NAME coreautolayout_engine_host COMMAND /usr/bin/env bash
	${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/coreautolayout-engine-host.sh)
set_tests_properties(coreautolayout_engine_host PROPERTIES TIMEOUT 1200 SKIP_RETURN_CODE 77)
# The same engine changing what it solved against one that solves everything again
add_test(NAME coreautolayout_solve_compare COMMAND /usr/bin/env bash
	${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/coreautolayout-solve-compare.sh)
set_tests_properties(coreautolayout_solve_compare PROPERTIES TIMEOUT 1200 SKIP_RETURN_CODE 77)

# Foundation: tests of the foundation submodule
foreach (name IN ITEMS nsxpc-custom-transport nsstring-resolve-symlinks-cache filecoordinator-non-file-url
		nsfilecoordinator-error home-directory-override tilde-user-paths nsfilecoordinator-access-rules
		nsfilecoordinator-presenter-order abbreviate-tilde-paths)
	foreach (arch IN ITEMS x86_64 i386)
		# the transport test declares its instance variables in a class extension: no 32-bit layout
		if (NOT "${arch}" IN_LIST DARLING_ARCHS OR (arch STREQUAL i386 AND name STREQUAL nsxpc-custom-transport))
			continue()
		endif()
		set(target foundation_${name}_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/foundation/tests/${name}.m")
		target_link_libraries(${target} objc Foundation)
		if (name STREQUAL nsxpc-custom-transport)
			target_compile_options(${target} PRIVATE -fobjc-arc)
		endif()
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endforeach()
# libsystem_kernel: the last byte of accessx_np()'s table
foreach (arch IN ITEMS x86_64 i386 arm64)
	if ("${arch}" IN_LIST DARLING_ARCHS)
		add_darling_executable(accessx_last_byte_${arch} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/xnu/darling/tests/accessx-last-byte.c")
		target_link_libraries(accessx_last_byte_${arch} system)
		add_test(NAME accessx_last_byte_${arch} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:accessx_last_byte_${arch}>)
		set_tests_properties(accessx_last_byte_${arch} PROPERTIES TIMEOUT 120)
	endif()
endforeach()

# libsystem_kernel: chflags(), also on files the owner may not write
foreach (arch IN ITEMS x86_64 i386 arm64)
	if ("${arch}" IN_LIST DARLING_ARCHS)
		add_darling_executable(libsystem_kernel_chflags_${arch} ARCHS ${arch} SOURCES libsystem_kernel_chflags.c)
		target_link_libraries(libsystem_kernel_chflags_${arch} system)
		add_test(NAME libsystem_kernel_chflags_${arch} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:libsystem_kernel_chflags_${arch}>)
		set_tests_properties(libsystem_kernel_chflags_${arch} PROPERTIES TIMEOUT 120)
	endif()
endforeach()

# libsystem_kernel: mach_vm_purgable_control()
foreach (arch IN ITEMS x86_64 i386 arm64)
	if ("${arch}" IN_LIST DARLING_ARCHS)
		add_darling_executable(vm_purgable_control_${arch} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/xnu/darling/tests/vm-purgable-control.c")
		target_link_libraries(vm_purgable_control_${arch} system)
		add_test(NAME vm_purgable_control_${arch} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:vm_purgable_control_${arch}>)
		set_tests_properties(vm_purgable_control_${arch} PROPERTIES TIMEOUT 120)
	endif()
endforeach()
# libsystem_kernel: fsgetpath()
darling_guest_test(fsgetpath_by_id LIBRARIES CoreFoundation)
darling_guest_test(fsgetpath_rename_stat_race ARCHS x86_64 i386 arm64)
darling_guest_test(iohid_service_ancestry DISPLAY LIBRARIES Carbon IOKit CoreFoundation)
if ("i386" IN_LIST DARLING_ARCHS)
	darling_guest_test(drawsprocket_context DISPLAY ARCHS i386 LIBRARIES DrawSprocket Carbon)
	# as the programs that have DrawSprocket were: linked against an SDK before 10.6, so the screen takes other depths than 32 bits
	target_link_options(drawsprocket_context_i386 PRIVATE -Wl,-sdk_version,10.5)
endif()

# QuickDraw: the row copy of CopyBits
darling_guest_test(qd_copybits_rows DISPLAY ARCHS i386 LIBRARIES Carbon)

darling_guest_test(mach_msg_ool_rpc_signal ARCHS x86_64 i386 arm64)
darling_guest_test(mach_msg_receive_signal ARCHS x86_64 i386 arm64)
darling_guest_test(mach_msg_unreadable_send ARCHS x86_64 i386 arm64)
foreach (name IN ITEMS differential gaps receive_stall semantics sets stopped_receiver)
	darling_guest_test(mach_sq_${name} ARCHS x86_64 i386 arm64)
endforeach()
# these look at the shared region themselves
foreach (name IN ITEMS races set_races)
	darling_guest_test(mach_sq_${name} ARCHS x86_64 i386 arm64)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (TARGET mach_sq_${name}_${arch})
			target_include_directories(mach_sq_${name}_${arch} PRIVATE
				${CMAKE_SOURCE_DIR}/src/external/darlingserver/include)
		endif()
	endforeach()
endforeach()

# mldr: loads and stores of ARM64 programs that fault, and are made again after the signal handler returns
if ("arm64" IN_LIST DARLING_ARCHS)
	add_darling_executable(dynarmic_fault_access_arm64 ARCHS arm64 SOURCES "${CMAKE_SOURCE_DIR}/tests/mldr/dynarmic-fault-access-guest.c")
	add_test(NAME dynarmic_fault_access_arm64 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:dynarmic_fault_access_arm64>)
	set_tests_properties(dynarmic_fault_access_arm64 PROPERTIES TIMEOUT 240)
endif()

# the signal for an access to an address without a mapping, and to one whose protection forbids it
darling_guest_test(bad_address_signal ARCHS x86_64 arm64)

if ("i386" IN_LIST DARLING_ARCHS)
	darling_guest_test(sound_manager_info ARCHS i386 LIBRARIES Carbon CoreFoundation)
	darling_guest_test(sound_manager_rate_cmd ARCHS i386 LIBRARIES Carbon)
	darling_guest_test(sound_manager_compressed_header ARCHS i386 LIBRARIES Carbon CoreFoundation AudioToolbox)
	darling_guest_test(sound_manager_mace ARCHS i386 LIBRARIES Carbon CoreFoundation AudioToolbox)
	darling_guest_test(sound_manager_qdesign ARCHS i386 LIBRARIES Carbon CoreFoundation AudioToolbox)
	# the samples of a sound are read when they are played: a helper library hands the output unit's render callback to the test
	if ("i386" IN_LIST DARLING_ARCHS)
		set(DARLING_LIB_ARCHS i386)
		set(DYLIB_INSTALL_NAME "@executable_path/libsound_manager_live_buffer_device.dylib")
		add_darling_library(sound_manager_live_buffer_device ${CMAKE_CURRENT_LIST_DIR}/sound_manager_live_buffer_device.c)
		target_link_libraries(sound_manager_live_buffer_device system AudioToolbox)
		unset(DYLIB_INSTALL_NAME)
		unset(DARLING_LIB_ARCHS)
		darling_guest_test(sound_manager_live_buffer ARCHS i386 LIBRARIES Carbon AudioToolbox sound_manager_live_buffer_device)
	endif()
endif()

# ScreenCaptureKit: a new configuration while an output is busy
darling_guest_test(screencapturekit_restart DISPLAY ARCHS x86_64 LIBRARIES ScreenCaptureKit CoreGraphics CoreMedia CoreVideo Foundation)
# ScreenCaptureKit: a stop while the stream starts
darling_guest_test(screencapturekit_stop_while_starting DISPLAY ARCHS x86_64 LIBRARIES ScreenCaptureKit CoreMedia Foundation)
# ScreenCaptureKit: starts, stops and updates in the order of the calls
darling_guest_test(screencapturekit_stop_order DISPLAY ARCHS x86_64 LIBRARIES ScreenCaptureKit CoreMedia Foundation)
# ScreenCaptureKit: updates while frames are made
darling_guest_test(screencapturekit_update_while_running DISPLAY ARCHS x86_64 LIBRARIES ScreenCaptureKit AppKit CoreMedia Foundation)
# ScreenCaptureKit: stream outputs, applications and windows
darling_guest_test(screencapturekit_stream_outputs DISPLAY ARCHS x86_64 LIBRARIES ScreenCaptureKit CoreGraphics CoreMedia CoreVideo Foundation)
darling_guest_test(screencapturekit_pixel_scale_type DISPLAY ARCHS x86_64 LIBRARIES ScreenCaptureKit CoreGraphics Foundation)
darling_guest_test(screencapturekit_shareable_content DISPLAY ARCHS x86_64 LIBRARIES ScreenCaptureKit AppKit)
# The rectangles in the attachments of a frame
darling_guest_test(screencapturekit_frame_rectangles DISPLAY ARCHS x86_64 LIBRARIES ScreenCaptureKit AppKit CoreGraphics
	CoreMedia CoreVideo)
# Screenshots: one frame of a stream
darling_guest_test(screencapturekit_screenshot DISPLAY ARCHS x86_64 LIBRARIES ScreenCaptureKit AppKit CoreGraphics
	CoreMedia CoreVideo)

# CommonCrypto: one buffer for CCCrypt input and output
darling_guest_test(commoncrypto_cbc_in_place)

# Constants that a single app of macOS imports
darling_guest_test(single_app_constants LIBRARIES CoreBluetooth UserNotifications Vision Foundation)

# NSUserNotification: what usernoted is handed, and what it asks the application about a scheduled one
darling_guest_test(nsusernotification_delivery LIBRARIES AppKit Foundation)
darling_guest_test(nsusernotification_scheduled LIBRARIES Foundation)

# SharedWithYou: the collaboration view and its popover, and the highlight center
if (TARGET SharedWithYou)
	darling_guest_test(sharedwithyou_collaboration_view DISPLAY ARC ARCHS x86_64 arm64 LIBRARIES SharedWithYou AppKit)
	darling_guest_test(sharedwithyou_highlights ARC ARCHS x86_64 arm64 LIBRARIES SharedWithYou AppKit)
endif()

# The Swift API of SharedWithYou
if (TARGET swiftSwiftUI AND TARGET SharedWithYou AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(sharedwithyou_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/sharedwithyou_swift.swift"
		MODULES SharedWithYou SwiftUI AppKit Foundation
		FLAGS ${swiftui_flags})
	add_darling_executable(sharedwithyou_swift_x86_64 ARCHS x86_64 SOURCES ${sharedwithyou_swift_test_OBJECT})
	set_target_properties(sharedwithyou_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET sharedwithyou_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(sharedwithyou_swift_x86_64 SharedWithYou swiftSwiftUI swiftAppKit swiftFoundation)
	target_link_libraries(sharedwithyou_swift_x86_64 SharedWithYou AppKit Foundation objc
		"${swift_dir}/libswiftCore.dylib" swiftFoundation swiftAppKit swiftSwiftUI)
	add_test(NAME sharedwithyou_swift_x86_64
		COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:sharedwithyou_swift_x86_64>)
	set_tests_properties(sharedwithyou_swift_x86_64 PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()

# AppKit: events posted to the window system, seen by a program of the host (needs an X server and xev)
if ("x86_64" IN_LIST DARLING_ARCHS)
	add_darling_executable(cg_event_post_window_system_x86_64 ARCHS x86_64
		SOURCES "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/cg-event-post-window-system.m")
	target_link_libraries(cg_event_post_window_system_x86_64 system objc Foundation AppKit ApplicationServices)
	add_test(NAME cg_event_post_window_system_x86_64 COMMAND sh -c "[ -n \"$DISPLAY\" ] && command -v xev >/dev/null || exit 77; exec \"$@\"" sh
		bash "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/cg-event-post-window-system-x11.sh" ${DARLING_TEST_RUNNER}
		$<TARGET_FILE:cg_event_post_window_system_x86_64>)
	set_tests_properties(cg_event_post_window_system_x86_64 PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endif()
# The flags of keys typed with XTest (X11) or a virtual keyboard (Wayland), from cocotron's tests
foreach (arch IN ITEMS x86_64 i386)
	set(source "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-keyboard-numeric-pad.m")
	if (NOT "${arch}" IN_LIST DARLING_ARCHS OR NOT EXISTS "${source}")
		continue()
	endif()
	set(target cocotron_appkit_keyboard_numeric_pad_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES "${source}")
	target_link_libraries(${target} system objc Foundation AppKit ApplicationServices)
	add_test(NAME cocotron_appkit_keyboard_numeric_pad_x11_${arch} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-x11.sh
		sh -c "command -v xdotool >/dev/null || exit 77; exec \"$@\"" sh
		bash "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-keyboard-numeric-pad-x11.sh" ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	add_test(NAME cocotron_appkit_keyboard_numeric_pad_wayland_${arch} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-wayland.sh
		sh -c "command -v wtype >/dev/null && [ -n \"$SWAYSOCK\" ] || exit 77; exec \"$@\"" sh
		bash "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-keyboard-numeric-pad-wayland.sh" ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(cocotron_appkit_keyboard_numeric_pad_x11_${arch} cocotron_appkit_keyboard_numeric_pad_wayland_${arch}
		PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endforeach()

# coreaudiod, asked over Mach like a simulator runtime asks it; it plays silence
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS OR NOT EXISTS "${CMAKE_SOURCE_DIR}/tests/coreaudio/test_coreaudiod.c")
		continue()
	endif()
	set(target coreaudiod_service_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/tests/coreaudio/test_coreaudiod.c")
	target_link_libraries(${target} system CoreAudio CoreFoundation)
	add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
endforeach()

# CoreGraphics: listening event taps see the input of other processes (needs an X server with a window manager and xdotool)
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target appkit_event_tap_other_process_${arch})
	add_darling_executable(${target} ARCHS ${arch}
		SOURCES "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-event-tap-other-process.m")
	target_link_libraries(${target} system objc Foundation AppKit Carbon)
	add_test(NAME ${target} COMMAND sh -c "[ -n \"$DISPLAY\" ] && command -v xdotool >/dev/null || exit 77; exec \"$@\"" sh
		bash "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-event-tap-other-process.sh" ${DARLING_TEST_RUNNER}
		$<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endforeach()
# AppKit: a window is not presented before it has drawn its new size (a small Wayland compositor of the test's own)
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target appkit_wayland_reconfigure_during_resize_${arch})
	add_darling_executable(${target} ARCHS ${arch}
		SOURCES "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-wayland-reconfigure-during-resize.m")
	target_link_libraries(${target} system objc Foundation AppKit)
	list(JOIN DARLING_TEST_RUNNER " " runner)
	add_test(NAME ${target} COMMAND sh -c "command -v wayland-scanner >/dev/null && pkg-config wayland-server wayland-protocols || exit 77; exec \"$@\"" sh
		bash "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-wayland-reconfigure-during-resize.sh"
		$<TARGET_FILE:${target}> "${runner}" ${CMAKE_CURRENT_BINARY_DIR}/${target}.out)
	set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endforeach()
# AppKit: tests of the Wayland backend that run against a small compositor of their own, not against the session's
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	list(JOIN DARLING_TEST_RUNNER " " runner)
	foreach (program IN ITEMS ping release-after-done stale-configure)
		string(REPLACE "-" "_" name ${program})
		set(target cocotron_appkit_wayland_${name}_${arch})
		add_darling_executable(${target} ARCHS ${arch}
			SOURCES "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-wayland-${program}.m")
		target_link_libraries(${target} system objc Foundation AppKit)
		# the modes of the script; "-" is the one without an argument (ping's is "stall")
		if (program STREQUAL ping)
			set(modes - fork order)
		elseif (program STREQUAL release-after-done)
			set(modes - syncobj syncobj-sway syncobj-never reject-dmabuf covered)
		else()
			set(modes -)
		endif()
		foreach (mode IN LISTS modes)
			if (mode STREQUAL "-")
				set(test_name ${target})
				set(argument "")
			else()
				string(REPLACE "-" "_" suffix ${mode})
				set(test_name cocotron_appkit_wayland_${name}_${suffix}_${arch})
				set(argument ${mode})
			endif()
			add_test(NAME ${test_name} COMMAND sh -c "command -v wayland-scanner >/dev/null && pkg-config wayland-server wayland-protocols || exit 77; exec \"$@\"" sh
				bash "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-wayland-${program}.sh"
				$<TARGET_FILE:${target}> "${runner}" ${CMAKE_CURRENT_BINARY_DIR}/${test_name}.out ${argument})
			set_tests_properties(${test_name} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
		endforeach()
	endforeach()
endforeach()
# CoreGraphics: posted keys pass the event taps of each process once
foreach (arch IN ITEMS x86_64 i386)
	set(source "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-event-tap-posted-keys.m")
	if (NOT "${arch}" IN_LIST DARLING_ARCHS OR NOT EXISTS "${source}")
		continue()
	endif()
	set(target appkit_event_tap_posted_keys_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES "${source}")
	target_link_libraries(${target} system objc Foundation AppKit Carbon)
	add_test(NAME ${target} COMMAND sh -c "[ -n \"$DISPLAY\" ] && command -v xdotool >/dev/null || exit 77; exec \"$@\"" sh
		bash "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-event-tap-other-process.sh" ${DARLING_TEST_RUNNER}
		$<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endforeach()
# vchroot: a rename onto a name that another process is replacing
darling_guest_test(rename_replaced_target)
# libsystem_kernel: getattrlist()'s attributes that identify and place an object, dup2() during another thread's open()
foreach (name IN ITEMS getattrlist-extended-attributes dup2-during-open)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if ("${arch}" IN_LIST DARLING_ARCHS)
			string(REPLACE "-" "_" target ${name}_${arch})
			add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/xnu/darling/tests/${name}.c")
			target_link_libraries(${target} system)
			add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
			set_tests_properties(${target} PROPERTIES TIMEOUT 120)
		endif()
	endforeach()
endforeach()

# System Preferences: slice choice without AppKit, then document and URL delivery across real slices.
if (TARGET SystemPreferences AND TARGET PreferencePanes)
	set(preferences_dir "${CMAKE_SOURCE_DIR}/src/SystemPreferences")
	darling_arch_from_processor("${CMAKE_SYSTEM_PROCESSOR}" preferences_test_arch)
	if (NOT preferences_test_arch IN_LIST DARLING_ARCHS_64BIT)
		darling_executable_archs(preferences_test_archs)
		list(GET preferences_test_archs 0 preferences_test_arch)
	endif ()
	add_darling_executable(systempreferences_architecture ARCHS ${preferences_test_arch}
		SOURCES systempreferences_architecture.c "${preferences_dir}/SPArchitecture.c")
	target_include_directories(systempreferences_architecture PRIVATE "${preferences_dir}")
	add_test(NAME systempreferences_architecture COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:systempreferences_architecture>)

	function(systempreferences_test_pane arch)
		set(DARLING_LIB_ARCHS ${arch})
		set(target systempreferences_pane_${arch})
		add_darling_bundle(${target} "" "${CMAKE_SOURCE_DIR}/tests/systempreferences/RelaunchPane.m")
		target_link_libraries(${target} system objc AppKit Foundation PreferencePanes)
	endfunction()

	set(preferences_test_pane_args "")
	set(preferences_test_pane_targets "")
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (arch IN_LIST DARLING_ARCHS)
			systempreferences_test_pane(${arch})
			list(APPEND preferences_test_pane_args "/Volumes/SystemRoot$<TARGET_FILE:systempreferences_pane_${arch}>")
			list(APPEND preferences_test_pane_targets systempreferences_pane_${arch})
		else ()
			list(APPEND preferences_test_pane_args "-")
		endif ()
	endforeach ()
	if (DARLING_PPC)
		include("${preferences_dir}/PPC.cmake")
		sp_ppc_image(systempreferences_pane BUNDLE SOURCES "${CMAKE_SOURCE_DIR}/tests/systempreferences/RelaunchPane.m")
		list(APPEND preferences_test_pane_args "/Volumes/SystemRoot$<TARGET_PROPERTY:systempreferences_pane_ppc,PPC_FILE>")
		list(APPEND preferences_test_pane_targets systempreferences_pane_ppc)
	else ()
		list(APPEND preferences_test_pane_args "-")
	endif ()

	add_darling_executable(systempreferences_relaunch ARCHS ${preferences_test_arch} SOURCES systempreferences_relaunch.m)
	target_link_libraries(systempreferences_relaunch system objc AppKit Foundation CoreFoundation AE)
	add_dependencies(systempreferences_relaunch SystemPreferences ${preferences_test_pane_targets})
	add_test(NAME systempreferences_relaunch COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh" ${DARLING_TEST_RUNNER}
		$<TARGET_FILE:systempreferences_relaunch> "/Volumes/SystemRoot$<TARGET_FILE:SystemPreferences>"
		${preferences_test_pane_args})
	set_tests_properties(systempreferences_relaunch PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endif ()

# Exercise the helper protocol from a real AppKit window. The x86_64 helper
# is a test executable and is never installed.
if (TARGET SystemPreferences AND TARGET PreferencePanes)
	add_darling_executable(systempreferences_remote_protocol ARCHS ${preferences_test_arch}
		SOURCES systempreferences_remote_protocol.c "${preferences_dir}/SPRemoteProtocol.c")
	target_include_directories(systempreferences_remote_protocol PRIVATE "${preferences_dir}")
	add_test(NAME systempreferences_remote_protocol COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:systempreferences_remote_protocol>)

	set(pane_test "${CMAKE_SOURCE_DIR}/tests/systempreferences/RemotePane.m")
	set(remote_private "${CMAKE_SOURCE_DIR}/src/external/cocotron/AppKit/private-include")
	set(remote_sources)
	foreach (file IN ITEMS SPRemoteProtocol.c SPRemoteConnection.m SPRemoteView.m SPRemoteSurface.m SPRemoteMenu.m)
		list(APPEND remote_sources "${preferences_dir}/${file}")
	endforeach ()
	function(preferences_remote_test_bundle architecture source)
		set(DARLING_LIB_ARCHS ${architecture})
		add_darling_bundle(preferences_remote_pane_${architecture} "" "${source}")
		target_link_libraries(preferences_remote_pane_${architecture} system objc AppKit Foundation PreferencePanes)
	endfunction()
	foreach (arch IN ITEMS x86_64 i386)
		if (arch IN_LIST DARLING_ARCHS)
			preferences_remote_test_bundle(${arch} "${pane_test}")
		endif ()
	endforeach ()
	if (DARLING_PPC)
		sp_ppc_image(preferences_remote_pane BUNDLE SOURCES "${pane_test}")
	endif ()
	if ("x86_64" IN_LIST DARLING_ARCHS)
		add_darling_executable(preferences_remote_helper_test ARCHS x86_64 SOURCES
			"${preferences_dir}/SPPaneHelper.m" ${remote_sources})
		target_include_directories(preferences_remote_helper_test PRIVATE "${remote_private}")
		target_link_libraries(preferences_remote_helper_test AppKit Foundation CoreFoundation CoreGraphics PreferencePanes objc)
	endif ()

	add_darling_executable(systempreferences_remote ARCHS ${preferences_test_arch} SOURCES
		systempreferences_remote.m "${preferences_dir}/SPRemotePane.m"
		"${preferences_dir}/SPRelaunch.m" "${preferences_dir}/SPArchitecture.c"
		"${preferences_dir}/SPWindowController.m" "${preferences_dir}/SPGridView.m"
		"${preferences_dir}/SPPane.m" "${preferences_dir}/SPPaneCatalog.m" ${remote_sources})
	target_include_directories(systempreferences_remote PRIVATE "${preferences_dir}" "${remote_private}"
		"${CMAKE_SOURCE_DIR}/src/external/xnu/darling/include")
	target_link_libraries(systempreferences_remote AppKit Foundation CoreFoundation CoreGraphics PreferencePanes objc)

	foreach (arch IN ITEMS x86_64 i386 ppc)
		set(helper -)
		set(fixture -)
		if (arch STREQUAL "x86_64" AND TARGET preferences_remote_helper_test)
			add_dependencies(systempreferences_remote preferences_remote_helper_test)
			set(helper "/Volumes/SystemRoot$<TARGET_FILE:preferences_remote_helper_test>")
		elseif (TARGET PreferencePaneHelper)
			if ((arch STREQUAL "i386" AND "i386" IN_LIST DARLING_ARCHS) OR (arch STREQUAL "ppc" AND DARLING_PPC))
				add_dependencies(systempreferences_remote SystemPreferences)
				set(helper "/Volumes/SystemRoot$<TARGET_FILE:PreferencePaneHelper>")
			endif ()
		endif ()
		if (TARGET preferences_remote_pane_${arch})
			add_dependencies(systempreferences_remote preferences_remote_pane_${arch})
			if (arch STREQUAL "ppc")
				set(fixture "/Volumes/SystemRoot$<TARGET_PROPERTY:preferences_remote_pane_ppc,PPC_FILE>")
			else ()
				set(fixture "/Volumes/SystemRoot$<TARGET_FILE:preferences_remote_pane_${arch}>")
			endif ()
		endif ()
		add_test(NAME systempreferences_remote_${arch} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh"
			${DARLING_TEST_RUNNER} $<TARGET_FILE:systempreferences_remote> "${helper}" "${fixture}" "${arch}")
		set_tests_properties(systempreferences_remote_${arch} PROPERTIES TIMEOUT 150 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
	endforeach ()
endif ()

# System Preferences: panes taller than the screen. Build the host sources with manual ownership
# and keep ARC for the test itself.
if (TARGET PreferencePanes AND TARGET DarlingPane AND "x86_64" IN_LIST DARLING_ARCHS)
	set(preferences_dir ${CMAKE_SOURCE_DIR}/src/SystemPreferences)
	add_darling_executable(darling_prefpane_scroll_x86_64 ARCHS x86_64 SOURCES darling_prefpane_scroll.m
		${preferences_dir}/SPWindowController.m ${preferences_dir}/SPGridView.m ${preferences_dir}/SPPane.m
		${preferences_dir}/SPPaneCatalog.m ${preferences_dir}/SPArchitecture.c ${preferences_dir}/SPRelaunch.m
		${preferences_dir}/SPRemotePane.m ${preferences_dir}/SPRemoteProtocol.c ${preferences_dir}/SPRemoteConnection.m
		${preferences_dir}/SPRemoteView.m ${preferences_dir}/SPRemoteSurface.m ${preferences_dir}/SPRemoteMenu.m)
	set_property(SOURCE darling_prefpane_scroll.m APPEND PROPERTY COMPILE_OPTIONS -fobjc-arc)
	target_include_directories(darling_prefpane_scroll_x86_64 PRIVATE ${preferences_dir}
		"${CMAKE_SOURCE_DIR}/src/external/xnu/darling/include"
		"${CMAKE_SOURCE_DIR}/src/external/cocotron/AppKit/private-include")
	target_link_libraries(darling_prefpane_scroll_x86_64 system objc CoreFoundation CoreGraphics Foundation Cocoa PreferencePanes)
	add_dependencies(darling_prefpane_scroll_x86_64 DarlingPane)
	add_test(NAME darling_prefpane_scroll_x86_64 COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER}
		$<TARGET_FILE:darling_prefpane_scroll_x86_64>)
	# It writes a preference that the classic tests use, and puts it back.
	set_tests_properties(darling_prefpane_scroll_x86_64 PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endif()

# Darling.prefPane: what its controls write and remove
if (TARGET PreferencePanes AND TARGET DarlingPane AND "x86_64" IN_LIST DARLING_ARCHS)
	add_darling_executable(darling_prefpane_x86_64 ARCHS x86_64 SOURCES darling_prefpane.m)
	target_compile_options(darling_prefpane_x86_64 PRIVATE -fobjc-arc)
	target_link_libraries(darling_prefpane_x86_64 system objc Foundation Cocoa PreferencePanes)
	add_dependencies(darling_prefpane_x86_64 DarlingPane)
	add_test(NAME darling_prefpane_x86_64 COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER}
		$<TARGET_FILE:darling_prefpane_x86_64>)
	set_tests_properties(darling_prefpane_x86_64 PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endif()

# AppIntents: IntentPerson and its handles, the protocol that configures a widget, the types of mail intents, URLs,
# focus filters, updates
if (TARGET swiftAppIntents AND TARGET swiftFoundation AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	foreach (name IN ITEMS person widget_configuration mail urls focus updates)
		add_darling_swift_object(appintents_${name}_test
			SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appintents_${name}.swift"
			MODULES AppIntents Foundation
			FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
		add_darling_executable(appintents_${name}_x86_64 ARCHS x86_64 SOURCES ${appintents_${name}_test_OBJECT})
		set_target_properties(appintents_${name}_x86_64 PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET appintents_${name}_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(appintents_${name}_x86_64 swiftAppIntents swiftFoundation)
		target_link_libraries(appintents_${name}_x86_64 swiftAppIntents Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation)
		add_test(NAME appintents_${name}_x86_64 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:appintents_${name}_x86_64>)
		set_tests_properties(appintents_${name}_x86_64 PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# AppIntents: behavior intents, indexed, copyable and shareable entities, Duration properties
if (TARGET swiftAppIntents AND TARGET swiftFoundation)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(appintents_behaviors_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appintents_behaviors.swift"
		MODULES AppIntents Foundation
		FLAGS -D DARLING -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target appintents_behaviors_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${appintents_behaviors_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftAppIntents swiftFoundation)
		target_link_libraries(${target} swiftAppIntents CoreSpotlight Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# HarfBuzz: the copy built into Darling shapes its own test cases as upstream expects, on every slice
if (TARGET harfbuzz_darling)
	set(harfbuzz_data "${CMAKE_SOURCE_DIR}/src/external/harfbuzz/test/shape/data/in-house")
	file(GLOB harfbuzz_cases RELATIVE "${harfbuzz_data}/tests" "${harfbuzz_data}/tests/*.tests")
	# these need backends that are not built
	list(FILTER harfbuzz_cases EXCLUDE REGEX "^(coretext|directwrite|graphite2|harfbust|kbts|macos)")
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		add_darling_executable(harfbuzz_shape_${arch} ARCHS ${arch} SOURCES harfbuzz_shape.c)
		target_link_libraries(harfbuzz_shape_${arch} harfbuzz_darling)
		add_test(NAME harfbuzz_shape_${arch} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:harfbuzz_shape_${arch}>
			"/Volumes/SystemRoot${harfbuzz_data}" ${harfbuzz_cases})
		set_tests_properties(harfbuzz_shape_${arch} PROPERTIES TIMEOUT 600)
	endforeach()
	# CTLine shapes with these fonts
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS OR NOT TARGET CoreText_${arch})
			continue()
		endif()
		add_darling_executable(coretext_line_shaping_${arch} ARCHS ${arch} SOURCES coretext_line_shaping.m)
		target_link_libraries(coretext_line_shaping_${arch} system objc Foundation CoreFoundation CoreGraphics CoreText)
		add_test(NAME coretext_line_shaping_${arch} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:coretext_line_shaping_${arch}>
			"/Volumes/SystemRoot${harfbuzz_data}")
		set_tests_properties(coretext_line_shaping_${arch} PROPERTIES TIMEOUT 120)
	endforeach()
	if (TARGET harfbuzz_darling_ppc)
		darling_ppc_executable(harfbuzz_shape_ppc
			SOURCES harfbuzz_shape.c
			INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/src/external/harfbuzz/src"
			START_FILE crt1.10.5
			STATIC_LIBRARIES harfbuzz_darling
			LIBRARIES system cxx gcc_s_1)
		add_custom_target(harfbuzz_shape_ppc_build ALL)
		add_dependencies(harfbuzz_shape_ppc_build harfbuzz_shape_ppc_ppc)
		add_test(NAME harfbuzz_shape_ppc COMMAND ${DARLING_TEST_RUNNER}
			"$<TARGET_PROPERTY:harfbuzz_shape_ppc_ppc,PPC_FILE>"
			"/Volumes/SystemRoot${harfbuzz_data}" ${harfbuzz_cases})
		set_tests_properties(harfbuzz_shape_ppc PROPERTIES TIMEOUT 600)
	endif()
endif()

# The SwiftUI map, which shows its content in an MKMapView, and what happens when the mouse moves it.
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swift_MapKit_SwiftUI)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	foreach (test IN ITEMS mapkit_swiftui mapkit_swiftui_mouse)
		add_darling_swift_object(${test}_test PROGRAM
			SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/${test}.swift"
			MODULES _MapKit_SwiftUI MapKit CoreLocation SwiftUI AppKit Foundation Darwin
			FLAGS "@${CMAKE_BINARY_DIR}/src/external/swift/openswiftui-test-flags.rsp" -DDARLING)
		set(previous)
		foreach (arch IN ITEMS x86_64 arm64)
			if (NOT "${arch}" IN_LIST DARLING_ARCHS)
				continue()
			endif()
			set(target ${test}_${arch})
			add_darling_executable(${target} ARCHS ${arch} SOURCES ${${test}_test_OBJECT})
			set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
			if (previous)
				add_dependencies(${target} ${previous}) # they share the Swift object
			endif()
			set(previous ${target})
			set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
				" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${CMAKE_BINARY_DIR}/src/frameworks/_MapKit_SwiftUI\" \"-Wl,-L,${swift_dir}\"")
			add_dependencies(${target} swift_MapKit_SwiftUI)
			target_link_libraries(${target} swift_MapKit_SwiftUI swiftMapKit swiftSwiftUI MapKit CoreLocation AppKit Foundation objc
				"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation)
			add_test(NAME ${target}
				COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
			set_tests_properties(${target} PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
		endforeach()
	endforeach()
endif()

# libsystem_kernel: ptrace() of a child
darling_guest_test(ptrace_attach)
if (DARLING_PPC)
	darling_ppc_executable(ptrace_attach_ppc
		SOURCES ptrace_attach.c
		START_FILE crt1.10.5
		LIBRARIES system)
	add_custom_target(ptrace_attach_ppc_build ALL)
	add_dependencies(ptrace_attach_ppc_build ptrace_attach_ppc_ppc)
	add_test(NAME ptrace_attach_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:ptrace_attach_ppc_ppc,PPC_FILE>")
endif()

# libsystem_kernel: calls interrupted by ignored signals, and the UNIX 2003 names of select(), for ppc
if (DARLING_PPC)
	foreach (name IN ITEMS ignored-signal-calls select-unix2003)
		string(REPLACE "-" "_" test "xnu_${name}")
		darling_ppc_executable(${test}_ppc
			SOURCES "${CMAKE_SOURCE_DIR}/src/external/xnu/darling/tests/${name}.c"
			START_FILE crt1.10.5
			LIBRARIES system)
		add_custom_target(${test}_ppc_build ALL)
		add_dependencies(${test}_ppc_build ${test}_ppc_ppc)
		add_test(NAME ${test}_ppc COMMAND ${DARLING_TEST_RUNNER}
			"$<TARGET_PROPERTY:${test}_ppc_ppc,PPC_FILE>")
		set_tests_properties(${test}_ppc PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endforeach()
endif()

# libsystem_kernel: chroot(), sethostname() and the domain name reach the host
darling_guest_test(host_names)
if (DARLING_PPC)
	darling_ppc_executable(host_names_ppc
		SOURCES host_names.c
		START_FILE crt1.10.5
		LIBRARIES system)
	add_custom_target(host_names_ppc_build ALL)
	add_dependencies(host_names_ppc_build host_names_ppc_ppc)
	add_test(NAME host_names_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:host_names_ppc_ppc,PPC_FILE>")
endif()

# libsystem_kernel: anonymous shared memory across fork()
darling_guest_test(mmap_shared_anon)
if (DARLING_PPC)
	darling_ppc_executable(mmap_shared_anon_ppc
		SOURCES mmap_shared_anon.c
		START_FILE crt1.10.5
		LIBRARIES system)
	add_custom_target(mmap_shared_anon_ppc_build ALL)
	add_dependencies(mmap_shared_anon_ppc_build mmap_shared_anon_ppc_ppc)
	add_test(NAME mmap_shared_anon_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:mmap_shared_anon_ppc_ppc,PPC_FILE>")
endif()

# System V shared memory from a PowerPC program, whose Linux calls are translated (listed-tests.cmake has the other slices)
if (DARLING_PPC)
	darling_ppc_executable(sysv_shared_memory_ppc
		SOURCES sysv_shared_memory.c
		START_FILE crt1.10.5
		LIBRARIES system)
	add_custom_target(sysv_shared_memory_ppc_build ALL)
	add_dependencies(sysv_shared_memory_ppc_build sysv_shared_memory_ppc_ppc)
	add_test(NAME sysv_shared_memory_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:sysv_shared_memory_ppc_ppc,PPC_FILE>")
endif()

# AVFoundation: sample buffer video renderer, and the source format hint of an asset writer input
darling_guest_test(avfoundation_sample_buffer_video_renderer LIBRARIES AVFoundation CoreMedia CoreVideo QuartzCore)
darling_guest_test(avfoundation_display_layer_ycbcr LIBRARIES AVFoundation CoreMedia CoreVideo QuartzCore CoreGraphics)
darling_guest_test(avfoundation_asset_writer_input_hint LIBRARIES AVFoundation CoreMedia CoreVideo)
foreach (target IN ITEMS avfoundation_sample_buffer_video_renderer_x86_64 avfoundation_sample_buffer_video_renderer_i386
		avfoundation_display_layer_ycbcr_x86_64 avfoundation_display_layer_ycbcr_i386
		avfoundation_asset_writer_input_hint_x86_64 avfoundation_asset_writer_input_hint_i386)
	if (TARGET ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -Wl,-dylib_file,/System/Library/Frameworks/AVFAudio.framework/Versions/A/AVFAudio:${CMAKE_BINARY_DIR}/src/frameworks/AVFAudio/AVFAudio")
		add_dependencies(${target} AVFAudio)
	endif()
endforeach()

# UIFoundation: no container for an extra line fragment that is not there
darling_guest_test(uifoundation_layoutmanager_extra_line_fragment LIBRARIES AppKit)

# UIFoundation: kerning and tracking in the layout manager (the source is in tests/)
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target uifoundation_layoutmanager_kerning_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../uifoundation-layoutmanager-kerning.m)
	target_link_libraries(${target} system objc Foundation AppKit CoreText)
	add_test(NAME ${target} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
endforeach()

# EmailFoundation minimal stub (LP64-only)
if (TARGET EmailFoundation AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target emailfoundation_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/emailfoundation.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation EmailFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# EmailCore minimal stub (LP64-only)
if (TARGET EmailCore AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target emailcore_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/emailcore.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailCore/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation EmailFoundation EmailCore)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# MailCore minimal stub (LP64-only)
if (TARGET MailCore AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target mailcore_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mailcore.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/MailCore/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit EmailFoundation MailCore)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# Email minimal stub (LP64-only)
if (TARGET Email AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target email_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/email.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/Email/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/AppleAccount/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppleAccount EmailFoundation Email)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# IMCore names that Photos imports (LP64-only)
if (TARGET IMCore AND DARLING_ARCHS_64BIT)
	darling_guest_test(imcore_photos ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES IMCore)
endif()

# IMAP minimal stub (LP64-only)
if (TARGET IMAP AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target imap_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/imap.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/IMAP/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/MailCore/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation MailCore IMAP)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# MailService minimal stub (LP64-only)
if (TARGET MailService AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target mailservice_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mailservice.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/MailService/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation MailService)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# AccountsUISettings minimal stub (LP64-only)
if (TARGET AccountsUISettings AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target accountsuisettings_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/accountsuisettings.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/AccountsUISettings/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AccountsUISettings)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# MailSupport minimal stub (LP64-only)
if (TARGET MailSupport AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target mailsupport_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mailsupport.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/MailSupport/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation MailSupport)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()
if (TARGET MailSupport AND TARGET swiftFoundation AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(mailsupport_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/mailsupport_swift.swift"
		MODULES Foundation
		SUBDIR_MODULES MailSupport/MailSupport
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	add_darling_executable(mailsupport_swift_x86_64 ARCHS x86_64 SOURCES ${mailsupport_swift_test_OBJECT})
	set_target_properties(mailsupport_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET mailsupport_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(mailsupport_swift_x86_64 MailSupport swiftFoundation)
	target_link_libraries(mailsupport_swift_x86_64 MailSupport Foundation CoreFoundation objc
		"${swift_dir}/libswiftCore.dylib" swiftFoundation)
	add_test(NAME mailsupport_swift_x86_64 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:mailsupport_swift_x86_64>)
	set_tests_properties(mailsupport_swift_x86_64 PROPERTIES TIMEOUT 60)
endif()

# MailUI minimal stub (LP64-only)
if (TARGET MailUI AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target mailui_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mailui.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/MailUI/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/MailSupport/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/OnBoardingKit/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit MailSupport OnBoardingKit MailUI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# What MailUI adds to AppKit classes
if (TARGET MailUI AND DARLING_ARCHS_64BIT)
	darling_guest_test(mailui_appkit DISPLAY ARCHS arm64 x86_64 LIBRARIES AppKit Foundation)
endif()

# The messages that Mail sends our objects while it makes a compose window
if (TARGET MailUI AND TARGET MailKit AND TARGET Mail AND DARLING_ARCHS_64BIT)
	darling_guest_test(mail_compose_messages DISPLAY ARCHS arm64 x86_64 LIBRARIES AppKit Foundation Mail MailKit MailUI Email)
endif()

# The Swift API of MailUI
if (TARGET swiftSwiftUI AND TARGET swiftAppIntents AND TARGET swiftCoreLocation AND TARGET MailUI AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(mailui_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/mailui_swift.swift"
		MODULES SwiftUI AppIntents AppKit CoreLocation Foundation
		SUBDIR_MODULES MailUI/MailUI EmailDaemon/EmailDaemon
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/MailUI/swift/shims/module.modulemap"
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailDaemon/swift/shims/module.modulemap" ${swiftui_flags})
	add_darling_executable(mailui_swift_x86_64 ARCHS x86_64 SOURCES ${mailui_swift_test_OBJECT})
	set_target_properties(mailui_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET mailui_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(mailui_swift_x86_64 MailUI swiftAppIntents swiftSwiftUI swiftAppKit swiftFoundation)
	target_link_libraries(mailui_swift_x86_64 MailUI Email EmailDaemon EmailFoundation AppKit CoreGraphics CoreSpotlight Foundation CoreFoundation objc
		"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib"
		swiftFoundation swiftAppKit swiftSwiftUI swiftAppIntents)
	add_test(NAME mailui_swift_x86_64
		COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:mailui_swift_x86_64>)
	set_tests_properties(mailui_swift_x86_64 PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()

# EmailDaemon minimal stub (LP64-only)
if (TARGET EmailDaemon AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target emaildaemon_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/emaildaemon.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailDaemon/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/Email/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/AppleAccount/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation CoreData Email EmailDaemon)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()
if (TARGET EmailDaemon AND TARGET swiftFoundation AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(emaildaemon_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/emaildaemon_swift.swift"
		MODULES Foundation
		SUBDIR_MODULES EmailDaemon/EmailDaemon
		FLAGS -Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailDaemon/swift/shims/module.modulemap"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	add_darling_executable(emaildaemon_swift_x86_64 ARCHS x86_64 SOURCES ${emaildaemon_swift_test_OBJECT})
	set_target_properties(emaildaemon_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET emaildaemon_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(emaildaemon_swift_x86_64 EmailDaemon swiftFoundation)
	target_link_libraries(emaildaemon_swift_x86_64 EmailDaemon Foundation CoreFoundation objc
		"${swift_dir}/libswiftCore.dylib" swiftFoundation)
	add_test(NAME emaildaemon_swift_x86_64 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:emaildaemon_swift_x86_64>)
	set_tests_properties(emaildaemon_swift_x86_64 PROPERTIES TIMEOUT 60)
endif()

# Mail minimal stub (LP64-only)
if (TARGET Mail AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target mail_test_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mail.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/Mail/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/MailCore/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailDaemon/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/Email/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/AppleAccount/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation AppKit MailCore EmailDaemon Email Mail)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target mail_mailbox_library_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mail_mailbox_library.m)
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/Mail/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/MailCore/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailDaemon/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/Email/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include"
			"${CMAKE_SOURCE_DIR}/src/private-frameworks/AppleAccount/include")
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		target_link_libraries(${target} system objc Foundation MailCore EmailDaemon Email Mail)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()
# AppAnalytics: when events are sent and what is in them
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftAppAnalytics)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(appanalytics_events_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appanalytics_events.swift"
		MODULES AppAnalytics Foundation Dispatch Darwin
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target appanalytics_events_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${appanalytics_events_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${CMAKE_BINARY_DIR}/src/private-frameworks/AppAnalytics\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftAppAnalytics)
		target_link_libraries(${target} swiftAppAnalytics Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Small private Swift frameworks: AppSubscriptions, FaceTimeMacHelperCore, TelephonyUI, ScreenContinuityServices, SPShared
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftAppSubscriptions)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	set(helper_dir "${CMAKE_SOURCE_DIR}/src/private-frameworks/FaceTimeMacHelperCore/include")
	set(modules AppAnalytics AppSubscriptions FaceTimeMacHelperCore TelephonyUI ScreenContinuityServices SPShared)
	add_darling_swift_object(small_swift_frameworks_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/small_swift_frameworks.swift"
		MODULES ${modules} Combine Foundation CoreGraphics Dispatch Darwin
		FLAGS -Xcc -fmodule-map-file=${helper_dir}/module.modulemap
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target small_swift_frameworks_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${small_swift_frameworks_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set(link_flags " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${swift_dir}\"")
		string(APPEND link_flags " \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\"")
		foreach (module IN LISTS modules)
			string(APPEND link_flags " \"-Wl,-L,${CMAKE_BINARY_DIR}/src/private-frameworks/${module}\"")
			add_dependencies(${target} swift${module})
			target_link_libraries(${target} swift${module})
		endforeach()
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS "${link_flags}")
		target_link_libraries(${target} Foundation objc swiftCombine swiftFoundation
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# GameServices and ShimGameServices private Swift frameworks
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftGameServices AND TARGET swiftShimGameServices)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(gameservices_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/gameservices.swift"
		MODULES GameServices ShimGameServices Darwin
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target gameservices_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${gameservices_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${CMAKE_BINARY_DIR}/src/private-frameworks/GameServices\" \"-Wl,-L,${CMAKE_BINARY_DIR}/src/private-frameworks/ShimGameServices\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftGameServices swiftShimGameServices swiftDarwin)
		target_link_libraries(${target} swiftGameServices swiftShimGameServices swiftDarwin objc
			"${swift_dir}/libswiftCore.dylib")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# UniversalDrag private Swift framework
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftUniversalDrag)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(universaldrag_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/universaldrag.swift"
		MODULES UniversalDrag Foundation CoreGraphics Darwin
		FLAGS
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/UniversalDrag/shims/module.modulemap
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target universaldrag_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${universaldrag_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${CMAKE_BINARY_DIR}/src/private-frameworks/UniversalDrag\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftUniversalDrag swiftFoundation swiftCoreGraphics swiftDarwin)
		target_link_libraries(${target} swiftUniversalDrag swiftFoundation swiftCoreGraphics swiftDarwin Foundation CoreGraphics objc
			"${swift_dir}/libswiftCore.dylib")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# AppIntentsServices private Swift framework
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftAppIntentsServices)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(appintentsservices_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appintentsservices.swift"
		MODULES AppIntentsServices Foundation Darwin
		FLAGS
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/AppIntentsServices/shims/module.modulemap
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target appintentsservices_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${appintentsservices_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${CMAKE_BINARY_DIR}/src/private-frameworks/AppIntentsServices\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftAppIntentsServices swiftFoundation swiftDarwin LinkMetadata)
		target_link_libraries(${target} swiftAppIntentsServices swiftFoundation swiftDarwin Foundation LinkMetadata objc
			"${swift_dir}/libswiftCore.dylib")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# UIFoundation: a layout manager is given the range of a text storage edit
darling_guest_test(uifoundation_text_storage_edited_range DISPLAY ARCHS x86_64 i386 arm64 LIBRARIES AppKit)
if (COMPONENT_gui_stubs)
	darling_guest_test(apptrackingtransparency_denied ARCHS x86_64 i386 arm64 LIBRARIES Foundation AppTrackingTransparency)
endif()
darling_guest_test(uifoundation_line_separator_spacing DISPLAY ARCHS x86_64 i386 arm64 LIBRARIES AppKit)
darling_guest_test(uifoundation_text_table_list_integers ARCHS x86_64 i386 arm64 LIBRARIES AppKit)
# libAccessibility: the settings that applications read and change
darling_guest_test(libaccessibility_settings ARCHS x86_64 i386 arm64 LIBRARIES CoreFoundation)

# CGPDFStringCopyDate and unlocking, from the cocotron submodule; DARLING selects the rows that only Darling has
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target coregraphics_pdf_date_and_password_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/coregraphics-pdf-date-and-password.c")
	target_compile_definitions(${target} PRIVATE DARLING=1)
	target_link_libraries(${target} system objc CoreFoundation CoreGraphics)
	add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 120)
endforeach()

# Security: static code resources, and the validity of a running program whose file is replaced. Each takes an empty
# directory of its own on the root volume.
list(GET DARLING_TEST_RUNNER 0 darling_launcher)
foreach (name IN ITEMS static-code-resources code-validity-replaced-program)
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		string(REPLACE "-" "_" test "security_${name}_${arch}")
		add_darling_executable(${test} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/security/tests/${name}.c")
		target_link_libraries(${test} system Security CoreFoundation)
		add_test(NAME ${test} COMMAND ${darling_launcher} shell /bin/bash -c
			"d=$(mktemp -d /tmp/${test}.XXXXXX) && exec /Volumes/SystemRoot$<TARGET_FILE:${test}> \"$d\"")
		set_tests_properties(${test} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endforeach()
endforeach()

# IOKit HID access requests and accessibility values
darling_guest_test(iohid_request_access LIBRARIES IOKit CoreFoundation)
foreach (arch IN ITEMS x86_64 i386)
	if (TARGET iohid_request_access_${arch})
		target_compile_definitions(iohid_request_access_${arch} PRIVATE DARLING=1)
	endif()
endforeach()
darling_guest_test(accessibility_value LIBRARIES CoreFoundation ApplicationServices)
# HIServices: AXUIElement without requests, and the errors of requests that cannot be sent
darling_guest_test(accessibility_element LIBRARIES CoreFoundation ApplicationServices)
darling_guest_test(accessibility_client_errors LIBRARIES CoreFoundation ApplicationServices)

# vImage: the half-float vector names
darling_guest_test(vimage_vector_half LIBRARIES Accelerate)

# The Swift overlays of CoreMedia, CoreGraphics paths and CoreText line heights
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftCoreMedia AND TARGET swiftCoreText AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	foreach (entry IN ITEMS
			"coremedia_format_description|CoreAudio,CoreMedia,CoreVideo,Foundation"
			"coremedia_sample_buffer|CoreAudio,CoreMedia,CoreVideo,Foundation"
			"coregraphics_path_boolean|CoreGraphics"
			"coretext_line_height_distance|CoreText,Foundation"
			"bundle_localizations|Foundation")
		string(REPLACE "|" ";" entry "${entry}")
		list(GET entry 0 name)
		list(GET entry 1 modules)
		string(REPLACE "," ";" modules "${modules}")
		set(target ${name}_swift_x86_64)
		add_darling_swift_object(${name}_swift_test PROGRAM
			SOURCES "${swift_dir}/overlays/tests/${name}.swift"
			MODULES ${modules}
			FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
		add_darling_executable(${target} ARCHS x86_64 SOURCES ${${name}_swift_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		set(libraries Foundation objc "${swift_dir}/libswiftCore.dylib")
		foreach (module IN LISTS modules)
			list(APPEND libraries ${module})
			if (TARGET swift${module})
				list(APPEND libraries swift${module})
			endif()
		endforeach()
		list(REMOVE_DUPLICATES libraries)
		target_link_libraries(${target} ${libraries})
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Swift overlay members. An entry is name|modules; a test whose source the pin does not have yet is left out.
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftAVFoundation AND TARGET swiftNetwork AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	foreach (entry IN ITEMS
			"uttype_item_provider|UniformTypeIdentifiers,Foundation"
			"appkit_cursor_diffable|AppKit,Foundation"
			"coregraphics_clip_rects|CoreGraphics"
			"nw_listener_state|Network,Foundation"
			"localized_string_resource_codable|Foundation"
			"localized_string_resource_locale|Foundation"
			"avfoundation_variant_metadata|AVFoundation,CoreMedia,Foundation|-parse-as-library"
			"foundation_comparison_result_codable|Foundation")
		string(REPLACE "|" ";" entry "${entry};")
		list(GET entry 0 name)
		list(GET entry 1 modules)
		list(GET entry 2 extra_flags)
		string(REPLACE "," ";" modules "${modules}")
		set(source "${swift_dir}/overlays/tests/${name}.swift")
		if (NOT EXISTS "${source}")
			continue()
		endif()
		set(target ${name}_swift_x86_64)
		add_darling_swift_object(${name}_swift_test PROGRAM
			SOURCES "${source}"
			MODULES ${modules}
			FLAGS ${extra_flags} -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
		add_darling_executable(${target} ARCHS x86_64 SOURCES ${${name}_swift_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		set(libraries objc "${swift_dir}/libswiftCore.dylib")
		foreach (module IN LISTS modules)
			list(APPEND libraries ${module})
			if (TARGET swift${module})
				list(APPEND libraries swift${module})
			endif()
		endforeach()
		list(REMOVE_DUPLICATES libraries)
		target_link_libraries(${target} ${libraries})
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Further Swift overlays. An entry is name|modules|module map.
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftCloudKit AND TARGET swiftGroupActivities AND TARGET swiftTeaDB AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	foreach (entry IN ITEMS
			"cloudkit|CloudKit,Foundation|"
			"group_activities|GroupActivities,Combine,Foundation|"
			"appstate|AppState|"
			"teadb|TeaDB|"
			"coredata_store_type|CoreData,Foundation|"
			"extensionfoundation|ExtensionFoundation,Foundation|"
			"foundation_undo_messages|Foundation|"
			"uttype_passes|UniformTypeIdentifiers,Foundation|"
			"appkit_text_formatting|AppKit,Foundation|"
			"mlmodelspecification|MLModelSpecification,Foundation|"
			"naturallanguage_embedding|NaturalLanguage,Foundation|"
			"universalhid|UniversalHID,Foundation|UniversalHID/shims/module.modulemap"
			"feedback|Feedback,FeedbackService,Foundation|"
			"modelcatalog|ModelCatalog,Foundation|")
		string(REPLACE "|" ";" entry "${entry};")
		list(GET entry 0 name)
		list(GET entry 1 modules)
		list(GET entry 2 modulemap)
		string(REPLACE "," ";" modules "${modules}")
		set(flags -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
		if (modulemap)
			list(APPEND flags -Xcc -fmodule-map-file=${swift_dir}/overlays/${modulemap})
		endif()
		set(target ${name}_swift_x86_64)
		add_darling_swift_object(${name}_swift_test PROGRAM
			SOURCES "${swift_dir}/overlays/tests/${name}.swift"
			MODULES ${modules}
			FLAGS ${flags})
		add_darling_executable(${target} ARCHS x86_64 SOURCES ${${name}_swift_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		set(libraries Foundation objc "${swift_dir}/libswiftCore.dylib")
		foreach (module IN LISTS modules)
			# An overlay without a C framework of its own has only the swift target.
			if (TARGET ${module} OR NOT TARGET swift${module})
				list(APPEND libraries ${module})
			endif()
			if (TARGET swift${module})
				list(APPEND libraries swift${module})
			endif()
		endforeach()
		list(REMOVE_DUPLICATES libraries)
		target_link_libraries(${target} ${libraries})
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
	# These two print their result and always exit with 0.
	set_tests_properties(appstate_swift_x86_64 teadb_swift_x86_64 PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL" PASS_REGULAR_EXPRESSION "PASS")
endif()

# CoreMedia H.264 parameter sets, VideoToolbox compression sizes
darling_guest_test(coremedia_h264_parameter_sets LIBRARIES CoreMedia CoreFoundation)
darling_guest_test(videotoolbox_compression_sizes LIBRARIES VideoToolbox CoreMedia CoreVideo CoreFoundation)
darling_guest_test(videotoolbox_requested_sizes LIBRARIES VideoToolbox CoreMedia CoreVideo CoreFoundation)
darling_guest_test(videotoolbox_encode_after_complete LIBRARIES VideoToolbox CoreMedia CoreVideo CoreFoundation)

# UIFoundation: the width of a wrapped line (the source is in tests/)
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target uifoundation_wrapped_line_width_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../uifoundation-wrapped-line-width.m)
	target_link_libraries(${target} system objc Foundation AppKit)
	add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 120)
endforeach()


# NotesSupport (Swift and Objective-C, LP64-only)
if (TARGET swiftNotesSupport)
	darling_guest_test(notessupport ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES swiftNotesSupport system)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		target_include_directories(notessupport_${arch} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/NotesSupport/include")
	endforeach()
endif()

# NotesAnalytics (LP64-only)
if (TARGET NotesAnalytics AND DARLING_ARCHS_64BIT)
	darling_guest_test(notesanalytics ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES NotesAnalytics system)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		target_include_directories(notesanalytics_${arch} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/NotesAnalytics/include")
	endforeach()
endif()

# NotesHTML (LP64-only)
if (TARGET NotesHTML AND DARLING_ARCHS_64BIT)
	darling_guest_test(noteshtml ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES NotesHTML CoreData system)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		target_include_directories(noteshtml_${arch} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/NotesHTML/include")
	endforeach()
endif()

# A Swift test of a private framework. HEADERS: the frameworks whose Objective-C headers it needs, SWIFTUI: it sees SwiftUI.
function(darling_swift_framework_test name framework)
	cmake_parse_arguments(TEST "SWIFTUI" "" "HEADERS;LIBRARIES" ${ARGN})
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	set(flags -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	foreach (dep IN LISTS TEST_HEADERS)
		set(include_dir "${CMAKE_SOURCE_DIR}/src/private-frameworks/${dep}/include")
		list(APPEND flags -Xcc "-I${include_dir}")
		if (EXISTS "${include_dir}/module.modulemap")
			list(APPEND flags -Xcc "-fmodule-map-file=${include_dir}/module.modulemap")
		endif()
	endforeach()
	if (TEST_SWIFTUI)
		get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
		list(APPEND flags ${swiftui_flags})
	endif()
	add_darling_swift_object(${name}_test SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/${name}.swift" FLAGS ${flags})
	set(link_flags " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET}")
	foreach (dir IN ITEMS "${CMAKE_BINARY_DIR}/src/external/swift" "${swift_dir}"
			"${CMAKE_BINARY_DIR}/src/private-frameworks/${framework}" "${CMAKE_BINARY_DIR}/src/private-frameworks/NotesShared")
		string(APPEND link_flags " \"-Wl,-L,${dir}\"")
	endforeach()
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_darling_executable(${name}_${arch} ARCHS ${arch} SOURCES ${${name}_test_OBJECT})
		set_target_properties(${name}_${arch} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${name}_${arch} APPEND_STRING PROPERTY LINK_FLAGS "${link_flags}")
		add_dependencies(${name}_${arch} swift${framework} swiftFoundation)
		target_link_libraries(${name}_${arch} swift${framework} ${TEST_LIBRARIES} Foundation objc
			"${swift_dir}/libswiftCore.dylib" swiftFoundation)
		add_test(NAME ${name}_${arch} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${name}_${arch}>)
		set_tests_properties(${name}_${arch} PROPERTIES TIMEOUT 120)
	endforeach()
endfunction()

# NotesShared (Swift and Objective-C, LP64-only)
if (TARGET swiftNotesShared)
	darling_guest_test(notesshared ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES swiftNotesShared CoreData system)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		target_include_directories(notesshared_${arch} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/NotesShared/include")
	endforeach()
endif()

if (TARGET swiftNotesShared)
	darling_swift_framework_test(notesshared_swift NotesShared
		HEADERS NotesShared
		LIBRARIES CoreData)
endif()

# NotesUI (LP64-only)
if (TARGET swiftNotesUI AND DARLING_ARCHS_64BIT)
	darling_guest_test(notesui DISPLAY ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES swiftNotesUI AppKit system)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		target_include_directories(notesui_${arch} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/NotesUI/include")
	endforeach()
endif()

if (TARGET swiftNotesUI)
	darling_swift_framework_test(notesui_swift NotesUI SWIFTUI
		HEADERS NotesUI NotesShared NotesHTML
		LIBRARIES swiftNotesShared AppKit)
endif()

# NotesEditor (LP64-only)
if (TARGET swiftNotesEditor AND DARLING_ARCHS_64BIT)
	darling_guest_test(noteseditor DISPLAY ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES swiftNotesEditor AppKit system)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		target_include_directories(noteseditor_${arch} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/NotesEditor/include")
	endforeach()
endif()

if (TARGET swiftNotesEditor)
	darling_swift_framework_test(noteseditor_swift NotesEditor
		HEADERS NotesEditor NotesShared
		LIBRARIES swiftNotesShared AppKit)
endif()

# NotesSiriUI (LP64-only)
if (TARGET swiftNotesSiriUI AND DARLING_ARCHS_64BIT)
	darling_guest_test(notessiriui ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES system)
endif()

if (TARGET swiftNotesSiriUI)
	darling_swift_framework_test(notessiriui_swift NotesSiriUI SWIFTUI)
endif()

# GameKit: authentication of a player who cannot sign in
darling_guest_test(gamekit_authenticate LIBRARIES GameKit)

# VideoToolbox: the frames that a compression session holds back
darling_guest_test(videotoolbox_encoder_delay LIBRARIES VideoToolbox CoreMedia CoreVideo CoreFoundation)

# The FFmpeg wrappers of /usr/lib/native: log functions, and callbacks in the fields of FFmpeg's objects
darling_guest_test(ffmpeg_log_bridge ARCHS x86_64 arm64 LIBRARIES avutil avformat)
darling_guest_test(ffmpeg_object_callbacks ARCHS x86_64 arm64 LIBRARIES avcodec avformat avutil)
find_package(FFmpeg)
foreach (arch x86_64 arm64)
	if (TARGET ffmpeg_object_callbacks_${arch})
		target_include_directories(ffmpeg_object_callbacks_${arch} PRIVATE ${FFMPEG_INCLUDE_DIR})
	endif()
endforeach()

# LaunchServices: the initial event of a launched application (the source is in tests/)
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target launchservices_initial_event_${arch})
	add_darling_executable(${target} ARCHS ${arch} SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../launchservices-initial-event.m)
	target_link_libraries(${target} system objc Foundation AppKit CoreServices)
	add_test(NAME ${target} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER}
		$<TARGET_FILE:${target}>)
	# Both slices register applications with the same bundle identifiers.
	set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endforeach()

# AppKit: a window that ignores mouse events before it is shown, under a window manager. The driver clicks with XTest.
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	set(target appkit_window_ignores_mouse_before_shown_${arch})
	set(source_dir ${CMAKE_SOURCE_DIR}/src/external/cocotron/tests)
	add_darling_executable(${target} ARCHS ${arch} SOURCES ${source_dir}/appkit-window-ignores-mouse-before-shown.m)
	target_link_libraries(${target} system objc Foundation AppKit)
	add_test(NAME ${target} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-x11.sh
		bash ${source_dir}/appkit-window-ignores-mouse-before-shown-x11.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
	set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endforeach()

# The names of FileProvider
if (TARGET FileProvider AND DARLING_ARCHS_64BIT)
	darling_guest_test(fileprovider ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(fileprovider_${arch} FileProvider)
	endforeach()
endif()

# What Darling decided for TeaTemplate
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftTeaTemplate)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(teatemplate_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/teatemplate_swift.swift"
		MODULES Foundation TeaTemplate
		FLAGS -D DARLING)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target teatemplate_swift_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${teatemplate_swift_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftTeaTemplate swiftFoundation)
		target_link_libraries(${target} swiftTeaTemplate Foundation objc
			"${swift_dir}/libswiftCore.dylib" swiftFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# What Darling decided for MapsIntelligence
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftMapsIntelligence)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(mapsintelligence_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/mapsintelligence_swift.swift"
		MODULES Foundation MapsIntelligence
		FLAGS -D DARLING
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/MapsIntelligence/shim/module.modulemap)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target mapsintelligence_swift_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${mapsintelligence_swift_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftMapsIntelligence swiftFoundation)
		target_link_libraries(${target} swiftMapsIntelligence Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# QuickTime: the graphics importers as components, by file type and file name extension
darling_guest_test(quicktime_graphics_importer_registry ARCHS i386 LIBRARIES QuickTime CoreServices)

# CoreMedia: format descriptions of HEVC parameter sets
darling_guest_test(coremedia_hevc_parameter_sets LIBRARIES CoreMedia CoreFoundation)

# The raw values of StoreKit 2's offer and renewal types
if (SWIFT_TOOLCHAIN_FOUND AND TARGET StoreKit AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(storekit_offer_values_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/storekit_offer_values.swift"
		MODULES Foundation StoreKit
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target storekit_offer_values_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${storekit_offer_values_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} StoreKit swiftFoundation)
		target_link_libraries(${target} StoreKit Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# WebKit's deprecated C API
if (ENABLE_TESTS AND TARGET WebKit)
	darling_guest_test(webkit_restricted_http_response ARCHS arm64 x86_64 i386 LIBRARIES WebKit)
endif()

# AppleMediaServices has no 32-bit slice
if (ENABLE_TESTS AND TARGET AppleMediaServices)
	darling_guest_test(applemediaservices_store_classes ARCHS arm64 x86_64 LIBRARIES AppleMediaServices)
endif()

# QuickDraw: the glyphs of a line of text stay between the ascent and descent of the font
darling_guest_test(qd_text_glyph_height DISPLAY ARCHS i386 LIBRARIES Carbon)

# What Darling decided for TeaSettings
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftTeaSettings AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(teasettings_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/teasettings.swift"
		MODULES Foundation FeatureFlags TeaSettings
		FLAGS -Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/FeatureFlags/shim/module.modulemap)
	add_darling_executable(teasettings_swift_x86_64 ARCHS x86_64 SOURCES ${teasettings_swift_test_OBJECT})
	set_target_properties(teasettings_swift_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET teasettings_swift_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(teasettings_swift_x86_64 swiftTeaSettings swiftFeatureFlags swiftFoundation)
	target_link_libraries(teasettings_swift_x86_64 swiftTeaSettings swiftFeatureFlags Foundation objc
		"${swift_dir}/libswiftCore.dylib" swiftFoundation)
	add_test(NAME teasettings_swift_x86_64
		COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:teasettings_swift_x86_64>)
	set_tests_properties(teasettings_swift_x86_64 PROPERTIES TIMEOUT 120)
endif()

# CorePDF's layout and selection functions, loaded by name: the framework is private
darling_guest_test(corepdf_layout ARCHS arm64 x86_64 i386 LIBRARIES CoreGraphics)
darling_guest_test(coregraphics_display_list ARCHS arm64 x86_64 i386 LIBRARIES CoreGraphics)
darling_guest_test(mediaaccessibility_caption_metadata ARCHS arm64 x86_64 i386 LIBRARIES CoreFoundation ImageIO MediaAccessibility)

# Cinematic: spatial audio information, also loaded by its Mac Catalyst path
if (SWIFT_TOOLCHAIN_FOUND AND TARGET Cinematic)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(cinematic_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/cinematic_swift.swift"
		MODULES Cinematic AVFoundation CoreMedia Foundation
		FLAGS -D DARLING -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target cinematic_swift_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${cinematic_swift_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		target_link_libraries(${target} Cinematic AVFoundation CoreMedia Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib"
			swiftFoundation swiftAVFoundation swiftCoreMedia)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Names that applications import: constants and classes without behaviour of their own
if (ENABLE_TESTS)
	darling_guest_test(avfoundation_constants LIBRARIES Foundation AVFoundation AVFAudio)
darling_guest_test(avfaudio_record_permission LIBRARIES Foundation AVFoundation AVFAudio)
	darling_guest_test(vision_barcode_symbologies ARCHS arm64 x86_64 LIBRARIES Foundation Vision)
	darling_guest_test(foundation_nil_directory_path ARCHS arm64 x86_64 i386 LIBRARIES Foundation)
	if (TARGET AdSupport)
		darling_guest_test(adsupport_identifier ARCHS arm64 x86_64 LIBRARIES Foundation AdSupport)
	endif()
	if (TARGET CoreSpotlight)
		darling_guest_test(test_corespotlight_suggestion ARCHS arm64 x86_64 LIBRARIES CoreSpotlight Foundation)
		foreach (arch IN ITEMS arm64 x86_64)
			if (TARGET test_corespotlight_suggestion_${arch})
				target_compile_definitions(test_corespotlight_suggestion_${arch} PRIVATE DARLING=1)
			endif()
		endforeach()
	endif()
endif()

# UIFoundation: hit testing of tabs and attachments, and the height and baseline of lines
if (COMPONENT_gui)
	darling_guest_test(uifoundation_hit_test_tabs DISPLAY LIBRARIES AppKit)
	darling_guest_test(uifoundation_line_heights DISPLAY LIBRARIES AppKit)
endif()

# HealthKit without health data, from Objective-C
if (TARGET HealthKit)
	darling_guest_test(healthkit ARC ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES HealthKit)
endif()

# darling_guest_swift_test(<name> [PROGRAM] MODULES <overlay>... [FLAGS <flag>...] [LIBRARIES <target>...]) builds tests/src/<name>.swift for x86_64 against the named
# Swift overlays (target swift<overlay>, which links the framework of that name) and registers it. PROGRAM: statements at top level.
function(darling_guest_swift_test name)
	cmake_parse_arguments(T "PROGRAM" "" "MODULES;FLAGS;LIBRARIES" ${ARGN})
	if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT "x86_64" IN_LIST DARLING_ARCHS)
		return()
	endif()
	set(overlays swiftFoundation)
	set(frameworks Foundation objc)
	foreach (module IN LISTS T_MODULES)
		# Some frameworks carry their Swift API themselves and have no target swift<module>
		if (TARGET swift${module})
			list(APPEND overlays swift${module})
		elseif (NOT TARGET ${module})
			return()
		endif()
		if (TARGET ${module})
			list(APPEND frameworks ${module})
		endif()
	endforeach()
	set(program)
	if (T_PROGRAM)
		set(program PROGRAM)
	endif()
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(${name}_swift_test ${program}
		SOURCES "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/${name}.swift"
		MODULES Foundation ${T_MODULES}
		FLAGS ${T_FLAGS})
	add_darling_executable(${name}_x86_64 ARCHS x86_64 SOURCES ${${name}_swift_test_OBJECT})
	set_target_properties(${name}_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET ${name}_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(${name}_x86_64 ${overlays})
	target_link_libraries(${name}_x86_64 ${overlays} ${T_LIBRARIES} ${frameworks} "${swift_dir}/libswiftCore.dylib")
	add_test(NAME ${name}_x86_64 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${name}_x86_64>)
	set_tests_properties(${name}_x86_64 PROPERTIES TIMEOUT 120)
endfunction()

darling_guest_swift_test(healthkit_swift PROGRAM MODULES HealthKit)
darling_guest_swift_test(musickit_authorization PROGRAM MODULES MusicKit)
# GeoToolbox place descriptors as intent values
darling_guest_swift_test(appintents_system_intent_value MODULES AppIntents)
if (TARGET swift_GeoToolbox_AppIntents)
	darling_guest_swift_test(geotoolbox_appintents MODULES AppIntents CoreLocation GeoToolbox
		FLAGS -enable-cross-import-overlays LIBRARIES swift_GeoToolbox_AppIntents)
endif()

# The volume sizes a program of the classic launch kind sees, and that a native program's are unchanged.
darling_guest_test(file_manager_classic_volume_sizes LIBRARIES CoreServices)

# libsystem_kernel: classic ptrace() tracing (PT_ATTACH, PT_TRACE_ME)
darling_guest_test(ptrace_classic)
if (DARLING_PPC)
	darling_ppc_executable(ptrace_classic_ppc
		SOURCES ptrace_classic.c
		START_FILE crt1.10.5
		LIBRARIES system)
	add_custom_target(ptrace_classic_ppc_build ALL)
	add_dependencies(ptrace_classic_ppc_build ptrace_classic_ppc_ppc)
	add_test(NAME ptrace_classic_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:ptrace_classic_ppc_ppc,PPC_FILE>")
endif()

# r12 holds the target of an indirect branch (32-bit PowerPC ABI): makecontext() and dyld
if (DARLING_PPC)
	darling_ppc_executable(ppc_r12_ucontext
		SOURCES ppc_r12_ucontext.c
		START_FILE crt1.10.5
		LIBRARIES system)
	darling_ppc_library(ppc_r12_dylib
		SOURCES ppc_r12_dylib.c
		INSTALL_NAME "@executable_path/libppc_r12_dylib.dylib"
		LIBRARIES system)
	darling_ppc_executable(ppc_r12_dyld
		SOURCES ppc_r12_dyld.c
		START_FILE crt1.10.5
		LINK_OPTIONS -e _entry
		LIBRARIES ppc_r12_dylib system)
	add_custom_target(ppc_r12_build ALL)
	add_dependencies(ppc_r12_build ppc_r12_ucontext_ppc ppc_r12_dyld_ppc)
	foreach (test ppc_r12_ucontext ppc_r12_dyld)
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER}
			"$<TARGET_PROPERTY:${test}_ppc,PPC_FILE>")
	endforeach ()
endif()

# AppKit: the sort indicator images that the table classes answer
darling_guest_test(appkit_table_sort_images LIBRARIES AppKit)

# CoreAudio: the deprecated AudioStream property functions
darling_guest_test(coreaudio_stream_legacy_properties LIBRARIES CoreAudio)
if (DARLING_PPC AND TARGET CoreAudio_ppc)
	darling_ppc_executable(coreaudio_stream_legacy_properties_ppc
		SOURCES coreaudio_stream_legacy_properties.c
		START_FILE crt1.10.5
		LIBRARIES CoreAudio system)
	add_custom_target(coreaudio_stream_legacy_properties_ppc_build ALL)
	add_dependencies(coreaudio_stream_legacy_properties_ppc_build coreaudio_stream_legacy_properties_ppc_ppc)
	add_test(NAME coreaudio_stream_legacy_properties_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:coreaudio_stream_legacy_properties_ppc_ppc,PPC_FILE>")
	set_tests_properties(coreaudio_stream_legacy_properties_ppc PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
endif()

# libiconv: the names with the prefix "lib" that programs built with the 10.4 SDK import
darling_guest_test(libiconv_gnu_names LIBRARIES iconv)
if (DARLING_PPC)
	darling_ppc_executable(libiconv_gnu_names_ppc
		SOURCES libiconv_gnu_names.c
		START_FILE crt1.10.5
		LIBRARIES iconv system)
	add_custom_target(libiconv_gnu_names_ppc_build ALL)
	add_dependencies(libiconv_gnu_names_ppc_build libiconv_gnu_names_ppc_ppc)
	add_test(NAME libiconv_gnu_names_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:libiconv_gnu_names_ppc_ppc,PPC_FILE>")
endif()

# OpenGL: GL_APPLE_ycbcr_422 textures
darling_guest_test(opengl_apple_ycbcr_422 DISPLAY ARCHS x86_64 i386 LIBRARIES CoreFoundation IOSurface OpenGL)
if (DARLING_PPC AND TARGET OpenGL_ppc)
	darling_ppc_executable(opengl_apple_ycbcr_422_ppc
		SOURCES opengl_apple_ycbcr_422.c
		START_FILE crt1.10.5
		LIBRARIES OpenGL system)
	add_custom_target(opengl_apple_ycbcr_422_ppc_build ALL)
	add_dependencies(opengl_apple_ycbcr_422_ppc_build opengl_apple_ycbcr_422_ppc_ppc)
	add_test(NAME opengl_apple_ycbcr_422_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:opengl_apple_ycbcr_422_ppc_ppc,PPC_FILE>")
endif()
if (DARLING_PPC AND TARGET OpenGL_ppc)
	darling_ppc_executable(opengl_apple_rgb_422_ppc
		SOURCES opengl_apple_rgb_422.c
		START_FILE crt1.10.5
		LIBRARIES OpenGL system)
	add_custom_target(opengl_apple_rgb_422_ppc_build ALL)
	add_dependencies(opengl_apple_rgb_422_ppc_build opengl_apple_rgb_422_ppc_ppc)
	add_test(NAME opengl_apple_rgb_422_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:opengl_apple_rgb_422_ppc_ppc,PPC_FILE>")
endif()
if (DARLING_PPC AND TARGET OpenGL_ppc)
	darling_ppc_executable(opengl_apple_element_array_ppc
		SOURCES opengl_apple_element_array.c
		START_FILE crt1.10.5
		LIBRARIES OpenGL system)
	add_custom_target(opengl_apple_element_array_ppc_build ALL)
	add_dependencies(opengl_apple_element_array_ppc_build opengl_apple_element_array_ppc_ppc)
	add_test(NAME opengl_apple_element_array_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:opengl_apple_element_array_ppc_ppc,PPC_FILE>")
endif()
if (DARLING_PPC AND TARGET OpenGL_ppc)
	darling_ppc_executable(opengl_ati_3dc_ppc
		SOURCES opengl_ati_3dc.c
		START_FILE crt1.10.5
		LIBRARIES OpenGL system)
	add_custom_target(opengl_ati_3dc_ppc_build ALL)
	add_dependencies(opengl_ati_3dc_ppc_build opengl_ati_3dc_ppc_ppc)
	add_test(NAME opengl_ati_3dc_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:opengl_ati_3dc_ppc_ppc,PPC_FILE>")
endif()

# QuickDraw cursors: the image made for the window system, in both byte orders (QuickDraw cursors are 32-bit only)
if ("i386" IN_LIST DARLING_ARCHS)
	add_darling_executable(qd_cursor_image_i386 ARCHS i386 SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/qd_cursor_image.c)
	target_link_libraries(qd_cursor_image_i386 system objc ApplicationServices CoreServices)
	add_test(NAME qd_cursor_image_i386 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:qd_cursor_image_i386>)
endif()
if (DARLING_PPC AND TARGET ApplicationServices_ppc)
	darling_ppc_executable(qd_cursor_image_ppc
		SOURCES qd_cursor_image.c
		START_FILE crt1.10.5
		LIBRARIES ApplicationServices CoreServices objc system)
	add_custom_target(qd_cursor_image_ppc_build ALL)
	add_dependencies(qd_cursor_image_ppc_build qd_cursor_image_ppc_ppc)
	add_test(NAME qd_cursor_image_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:qd_cursor_image_ppc_ppc,PPC_FILE>")
endif()

# Decoded PNG, TIFF and JPEG samples in a big-endian program, whose calls to the image libraries mldr/emu bridges
if (DARLING_PPC AND TARGET ImageIO_ppc)
	darling_ppc_executable(cocotron_coregraphics_image_source_depths
		SOURCES ${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/coregraphics-image-source-depths.c
		INCLUDE_DIRECTORIES ${CMAKE_SOURCE_DIR}/src/external/cocotron/tests
		COMPILE_OPTIONS -std=gnu99
		START_FILE crt1.10.5
		LIBRARIES ImageIO CoreGraphics CoreFoundation system)
	add_custom_target(cocotron_coregraphics_image_source_depths_ppc_build ALL)
	add_dependencies(cocotron_coregraphics_image_source_depths_ppc_build cocotron_coregraphics_image_source_depths_ppc)
	add_test(NAME cocotron_coregraphics_image_source_depths_ppc COMMAND ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:cocotron_coregraphics_image_source_depths_ppc,PPC_FILE>")
	set_tests_properties(cocotron_coregraphics_image_source_depths_ppc PROPERTIES TIMEOUT 240)
endif()

# OpenGL: single-buffered contexts on windows
darling_guest_test(opengl_single_buffer DISPLAY LIBRARIES Carbon AGL OpenGL)
darling_guest_test(opengl_single_buffer_view DISPLAY LIBRARIES AppKit OpenGL CoreFoundation)
# GL_ATI_texture_env_combine3, from the host driver or from the framework (texture_combine3.c)
darling_guest_test(opengl_texture_env_combine3 LIBRARIES OpenGL)
# A context that cannot be made current leaves the current one working
darling_guest_test(opengl_context_switch_refused LIBRARIES OpenGL)
darling_guest_test(opengl_context_handover DISPLAY LIBRARIES Carbon AGL OpenGL)
darling_guest_test(opengl_subwindow_follows_window DISPLAY LIBRARIES AppKit OpenGL)
if (DARLING_PPC AND TARGET AGL_ppc)
	darling_ppc_executable(opengl_single_buffer_ppc
		SOURCES opengl_single_buffer.c
		START_FILE crt1.10.5
		LIBRARIES Carbon AGL OpenGL system)
	add_custom_target(opengl_single_buffer_ppc_build ALL)
	add_dependencies(opengl_single_buffer_ppc_build opengl_single_buffer_ppc_ppc)
	add_test(NAME opengl_single_buffer_ppc COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:opengl_single_buffer_ppc_ppc,PPC_FILE>")
	darling_ppc_executable(opengl_context_handover_ppc
		SOURCES opengl_context_handover.c
		START_FILE crt1.10.5
		LIBRARIES Carbon AGL OpenGL system)
	add_custom_target(opengl_context_handover_ppc_build ALL)
	add_dependencies(opengl_context_handover_ppc_build opengl_context_handover_ppc_ppc)
	add_test(NAME opengl_context_handover_ppc COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER}
		"$<TARGET_PROPERTY:opengl_context_handover_ppc_ppc,PPC_FILE>")
endif()
# they read the window from the display, which another test must not cover meanwhile
foreach (arch IN ITEMS x86_64 i386 ppc)
	foreach (name IN ITEMS opengl_single_buffer opengl_single_buffer_view opengl_subwindow_follows_window)
		if (TEST ${name}_${arch})
			set_tests_properties(${name}_${arch} PROPERTIES RUN_SERIAL TRUE)
		endif()
	endforeach()
endforeach()

# Core Text: the features of a font, with the fonts of cocotron's test fixtures
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS OR NOT TARGET CoreText_${arch})
		continue()
	endif()
	add_darling_executable(coretext_font_features_${arch} ARCHS ${arch}
		SOURCES ${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/coretext-font-features.m)
	target_link_libraries(coretext_font_features_${arch} system objc Foundation CoreFoundation CoreText)
	add_test(NAME coretext_font_features_${arch} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:coretext_font_features_${arch}>
		"/Volumes/SystemRoot${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/font-features")
	set_tests_properties(coretext_font_features_${arch} PROPERTIES TIMEOUT 120)
	add_darling_executable(coretext_font_feature_settings_${arch} ARCHS ${arch}
		SOURCES ${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/coretext-font-feature-settings.m)
	target_link_libraries(coretext_font_feature_settings_${arch} system objc Foundation CoreFoundation CoreText)
	add_test(NAME coretext_font_feature_settings_${arch} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:coretext_font_feature_settings_${arch}>
		"/Volumes/SystemRoot${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/font-features")
	set_tests_properties(coretext_font_feature_settings_${arch} PROPERTIES TIMEOUT 120)
	add_darling_executable(coretext_default_features_${arch} ARCHS ${arch}
		SOURCES ${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/coretext-default-features.m)
	target_link_libraries(coretext_default_features_${arch} system objc Foundation CoreFoundation CoreText)
	add_test(NAME coretext_default_features_${arch} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:coretext_default_features_${arch}>
		"/Volumes/SystemRoot${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/font-features")
	set_tests_properties(coretext_default_features_${arch} PROPERTIES TIMEOUT 120)
endforeach()

# The Swift API of _IconServices_SwiftUI (private)
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swift_IconServices_SwiftUI AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(iconservices_swiftui_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/iconservices_swiftui.swift"
		MODULES _IconServices_SwiftUI SwiftUI CoreGraphics Foundation Darwin
		PROGRAM
		FLAGS -parse-as-library -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols ${swiftui_flags}
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/_IconServices_SwiftUI/src/module.modulemap
			-Xcc -I${CMAKE_SOURCE_DIR}/src/private-frameworks/IconServices/include)
	add_darling_executable(iconservices_swiftui_x86_64 ARCHS x86_64 SOURCES ${iconservices_swiftui_test_OBJECT})
	set_target_properties(iconservices_swiftui_x86_64 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET iconservices_swiftui_x86_64 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	add_dependencies(iconservices_swiftui_x86_64 swift_IconServices_SwiftUI swiftSwiftUI swiftFoundation)
	target_link_libraries(iconservices_swiftui_x86_64 swift_IconServices_SwiftUI IconServices CoreGraphics Foundation objc
		"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftSwiftUI)
	add_test(NAME iconservices_swiftui_x86_64 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:iconservices_swiftui_x86_64>)
	set_tests_properties(iconservices_swiftui_x86_64 PROPERTIES TIMEOUT 120)
endif()

# The Swift API of Settings (private)
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftSettings)
	darling_guest_test(settings_names ARCHS ${DARLING_ARCHS_64BIT})
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(settings_behaviour_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/settings_behaviour.swift"
		MODULES Settings SwiftUI AppKit Foundation
		PROGRAM
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols ${swiftui_flags}
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/Settings/shims/module.modulemap
			-Xcc -I${CMAKE_SOURCE_DIR}/src/private-frameworks/IconServices/include)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		add_dependencies(settings_names_${arch} swiftSettings)
		set(target settings_behaviour_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${settings_behaviour_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous}) # they share the Swift object
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftSettings swiftSwiftUI swiftAppKit swiftFoundation)
		target_link_libraries(${target} swiftSettings AppKit CoreServices Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftAppKit swiftSwiftUI)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

if (TARGET CoreUtils)
	darling_guest_test(coreutils_strnlen ARCHS ${DARLING_ARCHS})
	foreach (arch IN LISTS DARLING_ARCHS)
		add_dependencies(coreutils_strnlen_${arch} CoreUtils)
	endforeach()
endif()

if (TARGET WebKit_iOSSupport AND TARGET AuthenticationServices AND TARGET PDFKit
	AND TARGET SceneKit AND TARGET AuthKitUI AND TARGET RecapPerformanceTesting)
	darling_guest_test(iossupport_alias_paths DISPLAY ARCHS x86_64 arm64)
endif()

# The UIKit-backed WebKit twin uses the same navigation state as the macOS stub.
if (TARGET WebKit_iOSSupport)
	foreach (name IN ITEMS wkwebview_catalyst wkwebview_members wkwebview_values wkwebview_unavailable wkwebview_catalyst_runner
		wkwebview_scheme_handler_catalyst wkbrowsingcontext_catalyst)
		darling_guest_test(${name} DISPLAY ARC ARCHS x86_64 arm64 LIBRARIES WebKit_iOSSupport UIKitCore CoreGraphics)
		foreach (arch IN ITEMS x86_64 arm64)
			if (TARGET ${name}_${arch})
				target_compile_definitions(${name}_${arch} PRIVATE DARLING_WEBKIT_UIKIT=1)
				target_include_directories(${name}_${arch} BEFORE PRIVATE
					"${CMAKE_SOURCE_DIR}/src/frameworks/WebKit/include"
					"${CMAKE_SOURCE_DIR}/src/frameworks/WebKit/RunnerProtocol"
					"${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include")
			endif()
		endforeach()
	endforeach()
endif()

if (TARGET WebKit AND NOT COMPONENT_webkit)
	foreach (name IN ITEMS wkwebview_members wkwebview_values wkwebview_unavailable)
		foreach (arch IN LISTS DARLING_ARCHS_64BIT)
			set(target ${name}_macos_${arch})
			add_darling_executable(${target} ARCHS ${arch} SOURCES ${name}.m)
			target_compile_options(${target} PRIVATE -fobjc-arc)
			target_include_directories(${target} BEFORE PRIVATE "${CMAKE_SOURCE_DIR}/src/frameworks/WebKit/include")
			target_link_libraries(${target} WebKit Foundation AppKit CoreGraphics objc)
			add_test(NAME ${target} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh
				${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
			set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
		endforeach()
	endforeach()
endif()

# NSView.appEntityIdentifier, from the AppKit cross-import overlay of AppIntents
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swift_AppIntents_AppKit)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(appintents_appkit_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appintents_appkit.swift"
		MODULES AppIntents _AppIntents_AppKit AppKit Foundation ObjectiveC Darwin
		FLAGS -Xfrontend -enable-cross-import-overlays -Xfrontend -disable-all-autolinking
			-Xfrontend -disable-force-load-symbols -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target appintents_appkit_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${appintents_appkit_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swift_AppIntents_AppKit swiftAppIntents swiftAppKit swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} swift_AppIntents_AppKit swiftAppIntents AppKit Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftAppKit swiftFoundation swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# AppIntents visual state and _AppIntents_AppKit annotations and symbol image initializer
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swift_AppIntents_AppKit)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(appintents_visual_state_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appintents_visual_state.swift"
		MODULES AppIntents _AppIntents_AppKit AppKit Foundation ObjectiveC Darwin
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target appintents_visual_state_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${appintents_visual_state_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swift_AppIntents_AppKit swiftAppIntents swiftAppKit swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} swift_AppIntents_AppKit swiftAppIntents AppKit Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftAppKit swiftFoundation swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# A document printed to a PDF file through a printing session
darling_guest_test(carbon_print_document ARCHS i386 x86_64 LIBRARIES Carbon)

# Legacy graphics interfaces and their callback ABI.
darling_guest_test(graphics_carbon_callbacks ARCHS i386 LIBRARIES Carbon ApplicationServices)
darling_guest_test(graphics_carbon_state ARCHS i386 LIBRARIES Carbon ApplicationServices)
darling_guest_test(graphics_carbon_legacy ARCHS i386 LIBRARIES Carbon ApplicationServices)
darling_guest_test(graphics_carbon_font_tables ARCHS i386 x86_64 LIBRARIES ApplicationServices)

if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftDeclaredAgeRange)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(declared_age_range_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/declared_age_range.swift"
		MODULES DeclaredAgeRange AppKit Foundation ObjectiveC Darwin
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target declared_age_range_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${declared_age_range_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftDeclaredAgeRange swiftAppKit swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} swiftDeclaredAgeRange AppKit Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib"
			swiftAppKit swiftFoundation swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Swift APIs of FindMyLocate
if (SWIFT_TOOLCHAIN_FOUND AND TARGET FindMyLocate AND TARGET swiftDarwin AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(findmylocate_swift_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/findmylocate_swift.swift"
		MODULES Darwin
		SUBDIR_MODULES FindMyLocate/FindMyLocate
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test findmylocate_swift_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${findmylocate_swift_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} FindMyLocate swiftDarwin)
		target_link_libraries(${test} FindMyLocate objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

if (SWIFT_TOOLCHAIN_FOUND AND TARGET swift_PhotosUI_SwiftUI AND TARGET PhotosUI_macOS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(photosui_swiftui_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/photosui_swiftui.swift"
		MODULES _PhotosUI_SwiftUI PhotosUI SwiftUI CoreTransferable UniformTypeIdentifiers AppKit Foundation Dispatch Darwin
		FLAGS ${swiftui_flags} -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target photosui_swiftui_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${photosui_swiftui_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swift_PhotosUI_SwiftUI PhotosUI_macOS swiftSwiftUI swiftCoreTransferable swiftUniformTypeIdentifiers swiftAppKit swiftFoundation swiftDispatch swiftDarwin)
		target_link_libraries(${target} swift_PhotosUI_SwiftUI PhotosUI_macOS AppKit Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib"
			swiftSwiftUI swiftCoreTransferable swiftUniformTypeIdentifiers swiftAppKit swiftFoundation swiftDispatch swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# macOS ExtensionKit framework (_EXHostViewController, EXHostViewController, _Role, Configuration)
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET ExtensionKit_macOS AND TARGET swiftExtensionFoundation AND TARGET swiftAppKit AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(extensionkit_macos_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/extensionkit_macos.swift"
		MODULES ExtensionKit ExtensionFoundation AppKit Foundation ObjectiveC Darwin
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target extensionkit_macos_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${extensionkit_macos_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} ExtensionKit_macOS swiftExtensionFoundation swiftAppKit swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} ExtensionKit_macOS swiftExtensionFoundation AppKit Foundation objc
			"${swift_dir}/libswiftCore.dylib" swiftAppKit swiftFoundation swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Mac Catalyst (iOSSupport) PhotosUI Swift API (Update, updatePicker, _preferredContentsRect)
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET PhotosUI AND TARGET UIKitCore AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(photosui_iossupport_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/photosui_iossupport.swift"
		MODULES Foundation CoreGraphics ObjectiveC Darwin
		SUBDIR_MODULES iOSSupport/PhotosUI iOSSupport/UIKit
		FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target photosui_iossupport_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${photosui_iossupport_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} PhotosUI UIKitCore swiftFoundation swiftCoreGraphics swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} PhotosUI UIKitCore Foundation CoreGraphics objc
			"${swift_dir}/libswiftCore.dylib" swiftFoundation swiftCoreGraphics swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# VideoSubscriberAccount framework (64-bit only, like the framework)
if (TARGET VideoSubscriberAccount AND DARLING_ARCHS_64BIT)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target videosubscriberaccount_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/videosubscriberaccount.m")
		target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/frameworks/VideoSubscriberAccount/include")
		target_compile_options(${target} PRIVATE -fobjc-arc)
		target_link_libraries(${target} system objc Foundation VideoSubscriberAccount)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# AppIntents ResolverSpecificationBuilder, _IntentValueRepresentable, and IntentParameter overloads
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftAppIntents AND TARGET swiftFoundation AND TARGET swiftUniformTypeIdentifiers AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(appintents_resolvers_params_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appintents_resolvers_params.swift"
		MODULES AppIntents Foundation UniformTypeIdentifiers ObjectiveC Darwin
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target appintents_resolvers_params_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${appintents_resolvers_params_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftAppIntents swiftFoundation swiftUniformTypeIdentifiers swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} swiftAppIntents Foundation UniformTypeIdentifiers objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftUniformTypeIdentifiers swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# AppIntents IntentDonationManager and EntityURLRepresentation.StringInterpolation
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftAppIntents AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(appintents_donations_url_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appintents_donations_url.swift"
		MODULES AppIntents Foundation ObjectiveC Darwin
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target appintents_donations_url_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${appintents_donations_url_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftAppIntents swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} swiftAppIntents Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# AVFoundation capture names, CoreVideo extended pixels and the person segmentation request
darling_guest_test(avfoundation_capture_missing LIBRARIES AVFoundation)
darling_guest_test(avfoundation_audio_capture ARCHS x86_64 i386 LIBRARIES AVFoundation CoreMedia CoreAudio CoreFoundation)
darling_guest_test(avfoundation_capture_capabilities ARCHS x86_64 i386 LIBRARIES AVFAudio AVFoundation CoreMedia CoreGraphics)
darling_guest_test(avfaudio_session_capabilities ARCHS x86_64 i386 LIBRARIES AVFAudio)
foreach (arch IN ITEMS x86_64 i386)
	if (TARGET avfoundation_audio_capture_${arch})
		set_property(TARGET avfoundation_audio_capture_${arch} APPEND_STRING PROPERTY LINK_FLAGS
			" -Wl,-dylib_file,/System/Library/Frameworks/AVFAudio.framework/Versions/A/AVFAudio:${CMAKE_BINARY_DIR}/src/frameworks/AVFAudio/AVFAudio")
		add_dependencies(avfoundation_audio_capture_${arch} AVFAudio)
		set_tests_properties(avfoundation_audio_capture_${arch} PROPERTIES TIMEOUT 15)
	endif()
endforeach()
# AVFoundation re-exports AVFAudio, which the linker has to find in the build tree
foreach (arch IN ITEMS x86_64 i386)
	if (TARGET avfoundation_capture_missing_${arch})
		set_property(TARGET avfoundation_capture_missing_${arch} APPEND_STRING PROPERTY LINK_FLAGS
			" -Wl,-dylib_file,/System/Library/Frameworks/AVFAudio.framework/Versions/A/AVFAudio:${CMAKE_BINARY_DIR}/src/frameworks/AVFAudio/AVFAudio")
		add_dependencies(avfoundation_capture_missing_${arch} AVFAudio)
	endif()
endforeach()
darling_guest_test(corevideo_extended_pixels LIBRARIES CoreVideo CoreFoundation)
darling_guest_test(vision_person_segmentation LIBRARIES Vision CoreGraphics CoreVideo CoreMedia)

# The Swift overlay members over those frameworks
if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftAVFoundation AND TARGET swiftCoreMedia AND TARGET swiftCloudKit
		AND TARGET swiftMetal AND "x86_64" IN_LIST DARLING_ARCHS)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	foreach (entry IN ITEMS
			"avfoundation_capture_values|AVFoundation,CoreMedia,Foundation"
			"coremedia_sync|CoreMedia,Foundation"
			"cloudkit_zone_results|CloudKit,Foundation"
			"metal_counter_range|Metal,Foundation")
		string(REPLACE "|" ";" entry "${entry}")
		list(GET entry 0 name)
		list(GET entry 1 modules)
		string(REPLACE "," ";" modules "${modules}")
		set(target ${name}_swift_x86_64)
		set(sources "${swift_dir}/overlays/tests/${name}.swift")
		if (name STREQUAL cloudkit_zone_results)
			# The async calls of CKDatabase are in the CloudKit framework's Swift object, which has no module
			# to import: the test compiles their source. Its top level code then has to be in main.swift.
			configure_file("${sources}" "${CMAKE_CURRENT_BINARY_DIR}/${name}/main.swift" COPYONLY)
			set(sources "${CMAKE_CURRENT_BINARY_DIR}/${name}/main.swift")
			list(APPEND sources "${CMAKE_SOURCE_DIR}/src/frameworks/CloudKit/src/CKDatabaseAsync.swift")
		endif()
		add_darling_swift_object(${name}_swift_test PROGRAM
			SOURCES ${sources}
			MODULES ${modules}
			FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
		add_darling_executable(${target} ARCHS x86_64 SOURCES ${${name}_swift_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		set(libraries objc "${swift_dir}/libswiftCore.dylib")
		foreach (module IN LISTS modules)
			list(APPEND libraries ${module})
			if (TARGET swift${module})
				list(APPEND libraries swift${module})
			endif()
		endforeach()
		list(REMOVE_DUPLICATES libraries)
		target_link_libraries(${target} ${libraries})
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# DDActionsManager: one shared object under concurrent first use
if (TARGET DataDetectors)
	darling_guest_test(datadetectors_shared_manager ARCHS x86_64 i386 LIBRARIES DataDetectors)
	foreach (arch IN ITEMS x86_64 i386)
		if (TARGET datadetectors_shared_manager_${arch})
			target_include_directories(datadetectors_shared_manager_${arch} PRIVATE
				"${CMAKE_SOURCE_DIR}/src/private-frameworks/DataDetectors/include")
			target_compile_options(datadetectors_shared_manager_${arch} PRIVATE -fno-objc-arc)
		endif()
	endforeach()
endif()

# Private frameworks of App Store, Books, Find My and Podcasts
if (TARGET AppStoreDaemon AND TARGET AppStoreFoundation AND TARGET BookKit AND TARGET FMCore
		AND TARGET PodcastServices AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_services ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_services_${arch} AppStoreDaemon AppStoreFoundation BookKit FMCore
			PodcastServices)
	endforeach()
endif()

# It builds a helper from KWin's fake input protocol: cocotron's copy of it, or the one of plasma-wayland-protocols.
find_file(KWIN_FAKE_INPUT_XML NAMES kwin-fake-input.xml plasma-wayland-protocols/fake-input.xml
	HINTS ${CMAKE_SOURCE_DIR}/src/external/cocotron/tests PATHS /usr/share /usr/local/share)

# AppKit: which window gets a press on Wayland, with the pointer of a compositor of its own: where a window draws nothing
# (KWin), and after a window is shown under a pointer that rests (sway).
foreach (arch IN ITEMS x86_64 i386)
	if (NOT "${arch}" IN_LIST DARLING_ARCHS)
		continue()
	endif()
	foreach (test IN ITEMS "kwin appkit-window-transparent-part-mouse" "sway appkit-wayland-window-under-pointer")
		string(REPLACE " " ";" test "${test}")
		list(GET test 0 compositor)
		list(GET test 1 name)
		string(REPLACE "-" "_" target "${name}_${arch}")
		add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/${name}.m")
		target_link_libraries(${target} system objc Foundation AppKit CoreGraphics QuartzCore)
		add_test(NAME ${target} COMMAND python3 ${CMAKE_SOURCE_DIR}/tests/window-pointer-compositor.py ${compositor}
			$<TARGET_FILE:${target}> ${DARLING_TEST_RUNNER})
		set_tests_properties(${target} PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE
			ENVIRONMENT "KWIN_FAKE_INPUT_XML=${KWIN_FAKE_INPUT_XML}")
	endforeach()
	# A layer's commit of the window's surface stays out of a frame that another thread presents.
	set(target appkit_wayland_layer_commit_thread_${arch})
	add_darling_executable(${target} ARCHS ${arch}
		SOURCES "${CMAKE_SOURCE_DIR}/src/external/cocotron/tests/appkit-wayland-layer-commit-thread.m")
	target_link_libraries(${target} system objc Foundation AppKit CoreGraphics QuartzCore)
	foreach (compositor IN ITEMS kwin sway)
		set(test appkit_wayland_layer_commit_thread_${compositor}_${arch})
		add_test(NAME ${test} COMMAND python3 ${CMAKE_SOURCE_DIR}/tests/window-pointer-compositor.py ${compositor}-trace
			$<TARGET_FILE:${target}> ${DARLING_TEST_RUNNER})
		set_tests_properties(${test} PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
	endforeach()
endforeach()

# NAScheduler of NetAppsUtilities
if (TARGET NetAppsUtilities)
	darling_guest_test(netapps_scheduler ARCHS x86_64 i386 arm64)
endif()

# Classes of small libraries that Home and Journal import
if (TARGET HomeUICommon AND TARGET PhotosUICore_iOSSupport AND DARLING_ARCHS_64BIT)
	darling_guest_test(catalyst_small_classes ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(catalyst_small_classes_${arch} HomeUICommon PhotosUICore_iOSSupport)
	endforeach()
endif()

darling_guest_test(colorsync_bt1886_key ARCHS ${DARLING_ARCHS} LIBRARIES CoreFoundation)
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET colorsync_bt1886_key_${arch} AND TARGET ColorSync)
		add_dependencies(colorsync_bt1886_key_${arch} ColorSync)
	endif()
endforeach()

if (TARGET IOSurfaceAccelerator AND DARLING_ARCHS_64BIT)
	darling_guest_test(iosurfaceaccelerator_fail_loud ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES CoreFoundation)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		if (TARGET iosurfaceaccelerator_fail_loud_${arch})
			add_dependencies(iosurfaceaccelerator_fail_loud_${arch} IOSurfaceAccelerator)
		endif()
	endforeach()
endif()

if (TARGET CoreOCModules AND DARLING_ARCHS_64BIT)
	darling_guest_test(coreocmodules_fail_loud ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		if (TARGET coreocmodules_fail_loud_${arch})
			add_dependencies(coreocmodules_fail_loud_${arch} CoreOCModules)
		endif()
	endforeach()
endif()

if (TARGET AudioStatistics AND DARLING_ARCHS_64BIT)
	darling_guest_test(libaudiostatistics_fail_loud ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		if (TARGET libaudiostatistics_fail_loud_${arch})
			add_dependencies(libaudiostatistics_fail_loud_${arch} AudioStatistics)
		endif()
	endforeach()
endif()

if (TARGET ParallelCompression AND DARLING_ARCHS_64BIT)
	darling_guest_test(libparallelcompression_fail_loud ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		if (TARGET libparallelcompression_fail_loud_${arch})
			add_dependencies(libparallelcompression_fail_loud_${arch} ParallelCompression)
		endif()
	endforeach()
endif()

# AudioSession re-exports AVAudioSession and AVAudioSessionInterruptionNotification from AVFAudio
if (TARGET AudioSession)
	darling_guest_test(audiosession_reexport ARCHS ${DARLING_ARCHS})
	foreach (arch IN LISTS DARLING_ARCHS)
		if (TARGET audiosession_reexport_${arch})
			add_dependencies(audiosession_reexport_${arch} AudioSession)
		endif()
	endforeach()
endif()

# The placeholders for libraries that applications import
if (TARGET tailspin AND DARLING_ARCHS_64BIT)
	darling_guest_test(libtailspin_placeholder ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES CoreFoundation)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(libtailspin_placeholder_${arch} tailspin)
	endforeach()
endif()
foreach (name IN ITEMS ktrace PhysicsKit)
	if (TARGET ${name} AND DARLING_ARCHS_64BIT)
		string(TOLOWER ${name} test)
		set(test ${test}_placeholder)
		darling_guest_test(${test} ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES ${name})
		foreach (arch IN LISTS DARLING_ARCHS_64BIT)
			target_include_directories(${test}_${arch} PRIVATE ${CMAKE_SOURCE_DIR}/src/private-frameworks/${name}/include)
		endforeach()
	endif()
endforeach()

# VideoToolbox: VTPixelTransferSession
darling_guest_test(videotoolbox_pixel_transfer LIBRARIES VideoToolbox CoreMedia CoreVideo CoreFoundation)

darling_guest_test(coremedia_fig_tags ARCHS ${DARLING_ARCHS} LIBRARIES CoreFoundation CoreMedia)
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET coremedia_fig_tags_${arch} AND TARGET CoreMedia)
		add_dependencies(coremedia_fig_tags_${arch} CoreMedia)
	endif()
endforeach()

darling_guest_test(iosurface_private_names ARCHS ${DARLING_ARCHS} LIBRARIES CoreFoundation)
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET iosurface_private_names_${arch} AND TARGET IOSurface)
		add_dependencies(iosurface_private_names_${arch} IOSurface)
	endif()
endforeach()

darling_guest_test(corevideo_private_names ARCHS ${DARLING_ARCHS} LIBRARIES CoreFoundation)
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET corevideo_private_names_${arch} AND TARGET CoreVideo)
		add_dependencies(corevideo_private_names_${arch} CoreVideo)
	endif()
endforeach()

darling_guest_test(mediatoolbox_fig_video_receiver ARCHS ${DARLING_ARCHS} LIBRARIES CoreFoundation)
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET mediatoolbox_fig_video_receiver_${arch} AND TARGET MediaToolbox)
		add_dependencies(mediatoolbox_fig_video_receiver_${arch} MediaToolbox)
	endif()
endforeach()

# FaceTimeMessageStore, CallsAppServices and CallsAppUI
if (SWIFT_TOOLCHAIN_FOUND AND TARGET CommunicationsUI AND TARGET swiftFaceTimeMessageStore
		AND TARGET CallsAppServices AND TARGET CallsAppUI AND TARGET swiftTelephonyUtilities AND TARGET UIKitCore
		AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(calls_app_frameworks_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/calls_app_frameworks.swift"
		MODULES Foundation CoreGraphics Contacts FaceTimeMessageStore
		SUBDIR_MODULES iOSSupport/UIKit iOSSupport/CommunicationsUI iOSSupport/CallsAppServices iOSSupport/CallsAppUI CallHistory/CallHistory
		FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CommunicationsUI/swift/shims/module.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CallsAppServices/swift/shims/module.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CallHistory/swift/shims/module.modulemap
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	set(previous "")
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target calls_app_frameworks_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${calls_app_frameworks_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		target_link_libraries(${target} CommunicationsUI swiftFaceTimeMessageStore CallsAppServices CallsAppUI
			UIKitCore Foundation CoreGraphics objc "${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib" swiftDarwin swiftObjectiveC swiftFoundation swiftCoreGraphics)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

darling_guest_test(avfoundation_private_names ARCHS ${DARLING_ARCHS} LIBRARIES CoreFoundation QuartzCore)
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET avfoundation_private_names_${arch} AND TARGET AVFoundation)
		add_dependencies(avfoundation_private_names_${arch} AVFoundation)
	endif()
endforeach()

darling_guest_test(libioreport_copy_channels_for_drivers ARCHS ${DARLING_ARCHS} LIBRARIES CoreFoundation)
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET libioreport_copy_channels_for_drivers_${arch} AND TARGET IOReport)
		add_dependencies(libioreport_copy_channels_for_drivers_${arch} IOReport)
	endif()
endforeach()

darling_guest_test(coresymbolication_aot_and_cache ARCHS ${DARLING_ARCHS} LIBRARIES CoreFoundation)
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET coresymbolication_aot_and_cache_${arch} AND TARGET CoreSymbolication)
		add_dependencies(coresymbolication_aot_and_cache_${arch} CoreSymbolication)
	endif()
endforeach()

darling_guest_test(osanalytics_system_configuration ARCHS ${DARLING_ARCHS} LIBRARIES CoreFoundation)
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET osanalytics_system_configuration_${arch} AND TARGET OSAnalytics)
		add_dependencies(osanalytics_system_configuration_${arch} OSAnalytics)
	endif()
endforeach()

darling_guest_test(timesync_gptp_placeholders ARCHS ${DARLING_ARCHS})
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET timesync_gptp_placeholders_${arch} AND TARGET TimeSync)
		add_dependencies(timesync_gptp_placeholders_${arch} TimeSync)
	endif()
endforeach()

darling_guest_test(lapack_dsyev_newlapack ARCHS ${DARLING_ARCHS})
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET lapack_dsyev_newlapack_${arch} AND TARGET LAPACK)
		add_dependencies(lapack_dsyev_newlapack_${arch} LAPACK)
	endif()
endforeach()

# Private framework of Screen Sharing
if (TARGET ScreenSharing AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_screensharing ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_screensharing_${arch} ScreenSharing)
	endforeach()
endif()

# Private frameworks of Books
if (TARGET BookCoverUtility AND TARGET BookLibraryCore AND TARGET BookUtility AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_books ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES CoreGraphics)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_books_${arch} BookCoverUtility BookLibraryCore BookUtility)
	endforeach()
endif()

# Private framework of Messages
if (TARGET IMSharedUtilities AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_messages ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_messages_${arch} IMSharedUtilities)
	endforeach()
endif()

# Private frameworks of Photos, Find My, Passwords and TV
if (TARGET MediaConversionService AND TARGET SafariCore AND TARGET ShareServicesCore AND TARGET SocialUI
		AND TARGET SPOwner AND TARGET TVLibrary AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_media ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_media_${arch} MediaConversionService SafariCore ShareServicesCore SocialUI
			SPOwner TVLibrary)
	endforeach()
endif()

# ConversationKit, FaceTimeMacHelperCore and FaceTimeMac (plus CommunicationsUI when present)
if (SWIFT_TOOLCHAIN_FOUND AND TARGET ConversationKit AND TARGET FaceTimeMac
		AND TARGET swiftFaceTimeMacHelperCore AND TARGET UIKitCore
		AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	set(ftm_subdir_modules iOSSupport/UIKit iOSSupport/ConversationKit iOSSupport/FaceTimeMac FaceTimeMac/FaceTimeSettingsUI CallHistory/CallHistory)
	set(ftm_extra_flags "")
	set(ftm_extra_libs "")
	if (TARGET CommunicationsUI)
		list(APPEND ftm_subdir_modules iOSSupport/CommunicationsUI)
		list(APPEND ftm_extra_flags -Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CommunicationsUI/swift/shims/module.modulemap")
		list(APPEND ftm_extra_libs CommunicationsUI)
	endif()
	add_darling_swift_object(facetime_mac_frameworks_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/facetime_mac_frameworks.swift"
		MODULES Foundation CoreGraphics ObjectiveC Contacts SwiftUI FaceTimeMessageStore FaceTimeMacHelperCore
		SUBDIR_MODULES ${ftm_subdir_modules}
		FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/FaceTimeMac/swift/shims/module.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/ConversationKit/swift/shims/module.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/FaceTimeMacHelperCore/include/module.modulemap
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CallHistory/swift/shims/module.modulemap"
			${swiftui_flags}
			${ftm_extra_flags}
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	set(previous "")
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target facetime_mac_frameworks_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${facetime_mac_frameworks_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		target_link_libraries(${target} ${ftm_extra_libs} ConversationKit FaceTimeMac swiftFaceTimeMacHelperCore
			UIKitCore Foundation CoreGraphics objc "${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib" swiftDarwin swiftObjectiveC swiftFoundation swiftCoreGraphics)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# UIKit Swift additions (UIImageReader, UITextItem, UIPointerAccessory, UISymbolContentTransition, Resources, etc.)
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET UIKitCore AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftQuartzCore AND TARGET swiftSymbols AND TARGET swiftDeveloperToolsSupport AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(uikit_swift_additions_test PROGRAM
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/uikit_swift_additions.swift"
		MODULES Foundation CoreGraphics QuartzCore Symbols DeveloperToolsSupport ObjectiveC Darwin
		SUBDIR_MODULES iOSSupport/UIKit
		FLAGS -parse-as-library -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(reexports)
	foreach (reexport IN ITEMS UIKitCore PrintKitUI ShareSheet DocumentManager)
		string(APPEND reexports " -Wl,-dylib_file,/System/iOSSupport/System/Library/PrivateFrameworks/${reexport}.framework/Versions/A/${reexport}:${CMAKE_BINARY_DIR}/src/private-frameworks/${reexport}/${reexport}")
	endforeach()
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target uikit_swift_additions_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${uikit_swift_additions_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"${reexports}")
		add_dependencies(${target} UIKit UIKitCore swiftFoundation swiftCoreGraphics swiftQuartzCore swiftSymbols swiftDeveloperToolsSupport swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} UIKit UIKitCore Foundation CoreGraphics QuartzCore objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftCoreGraphics swiftQuartzCore swiftSymbols swiftDeveloperToolsSupport swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endforeach()
endif()

# AppIntents Spotlight association, AppIntent.donate(), URLRepresentableIntent, EnumerableEntityQuery, Set, MediaItem, SystemIntents, PredictableIntent
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftAppIntents AND TARGET CoreSpotlight AND TARGET swiftFoundation AND TARGET swiftUniformTypeIdentifiers AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(appintents_spotlight_system_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appintents_spotlight_system.swift"
		MODULES AppIntents CoreSpotlight Foundation UniformTypeIdentifiers ObjectiveC Darwin
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target appintents_spotlight_system_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${appintents_spotlight_system_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftAppIntents CoreSpotlight swiftFoundation swiftUniformTypeIdentifiers swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} swiftAppIntents CoreSpotlight UniformTypeIdentifiers Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftUniformTypeIdentifiers swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# CoreMotion CLClientGetDistanceCoordinates
if (TARGET CoreMotion AND TARGET CoreLocation)
	darling_guest_test(coremotion_distance ARC ARCHS x86_64 arm64 LIBRARIES CoreMotion CoreLocation)
endif()

# CarPlay (Mac Catalyst /System/iOSSupport)
if (TARGET CarPlay AND DARLING_ARCHS_64BIT)
	darling_guest_test(carplay_load ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(carplay_load_${arch} CarPlay)
	endforeach()
endif()

# Geometry for editing photos
if (TARGET Geode AND TARGET PhotosImagingFoundation AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_photosimaging ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES CoreGraphics)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_photosimaging_${arch} Geode PhotosImagingFoundation)
	endforeach()
endif()

# AppIntents CLPlacemark, ParameterSummaryCaseBuilder 3-case, _AssistantIntent overloads, _IntentTarget
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftAppIntents AND TARGET swiftCoreLocation AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(appintents_placemark_assistant_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appintents_placemark_assistant.swift"
		MODULES AppIntents CoreLocation Foundation ObjectiveC Darwin
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target appintents_placemark_assistant_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${appintents_placemark_assistant_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftAppIntents swiftCoreLocation swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} swiftAppIntents CoreLocation Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftCoreLocation swiftFoundation swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# CloudKit NSItemProvider.registerCKShare (sync + async preparationHandler)
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET CloudKit AND TARGET swiftCloudKit AND TARGET CloudKitFrameworkAPI_object AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	# CloudKitFrameworkAPI emits CloudKitFrameworkAPI.swiftmodule (with -module-name CloudKit),
	# whereas swiftCloudKit emits CloudKit.swiftmodule without framework-API declarations.
	# Stage a CloudKit.swiftmodule copy under a private subdir so `import CloudKit` resolves them.
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(ck_api_mod_dir "${DARLING_SWIFT_MODULE_DIR}/CloudKitFrameworkAPI/${arch}")
		file(MAKE_DIRECTORY "${ck_api_mod_dir}")
		add_custom_command(
			OUTPUT "${ck_api_mod_dir}/CloudKit.swiftmodule"
			COMMAND "${CMAKE_COMMAND}" -E copy_if_different
				"${DARLING_SWIFT_MODULE_DIR}/${arch}/CloudKitFrameworkAPI.swiftmodule"
				"${ck_api_mod_dir}/CloudKit.swiftmodule"
			DEPENDS CloudKitFrameworkAPI_object "${DARLING_SWIFT_MODULE_DIR}/${arch}/CloudKitFrameworkAPI.swiftmodule"
			COMMENT "Staging CloudKitFrameworkAPI.swiftmodule as CloudKit.swiftmodule for ${arch}")
	endforeach()
	set(ck_test_modules Foundation ObjectiveC Darwin)
	if (TARGET swiftCoreLocation)
		list(APPEND ck_test_modules CoreLocation)
	endif()
	add_darling_swift_object(cloudkit_itemprovider_share_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/cloudkit_itemprovider_share.swift"
		MODULES ${ck_test_modules}
		SUBDIR_MODULES CloudKitFrameworkAPI/CloudKit
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target cloudkit_itemprovider_share_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${cloudkit_itemprovider_share_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} CloudKit swiftCloudKit swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} CloudKit swiftCloudKit Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftObjectiveC swiftDarwin)
		if (TARGET swiftCoreLocation)
			add_dependencies(${target} swiftCoreLocation)
			target_link_libraries(${target} CoreLocation swiftCoreLocation)
		endif()
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Geometry, collections, texts and queues of PhotosUIFoundation
if (TARGET PhotosUIFoundation AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_photosuifoundation ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES AppKit)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_photosuifoundation_${arch} PhotosUIFoundation)
	endforeach()
endif()

# CloudKit CKShareTransferRepresentation and CKRecordZone.Reference/parent
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET CloudKit AND TARGET swiftCloudKit AND TARGET CloudKitFrameworkAPI_object AND TARGET swiftCoreTransferable AND TARGET swiftUniformTypeIdentifiers AND TARGET UniformTypeIdentifiers AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(ck_transfer_mod_dir "${DARLING_SWIFT_MODULE_DIR}/CloudKitFrameworkAPI_transfer/${arch}")
		file(MAKE_DIRECTORY "${ck_transfer_mod_dir}")
		add_custom_command(
			OUTPUT "${ck_transfer_mod_dir}/CloudKit.swiftmodule"
			COMMAND "${CMAKE_COMMAND}" -E copy_if_different
				"${DARLING_SWIFT_MODULE_DIR}/${arch}/CloudKitFrameworkAPI.swiftmodule"
				"${ck_transfer_mod_dir}/CloudKit.swiftmodule"
			DEPENDS CloudKitFrameworkAPI_object "${DARLING_SWIFT_MODULE_DIR}/${arch}/CloudKitFrameworkAPI.swiftmodule"
			COMMENT "Staging CloudKitFrameworkAPI.swiftmodule for cloudkit_transfer_zone (${arch})")
	endforeach()
	set(ck_transfer_modules CoreTransferable UniformTypeIdentifiers Foundation ObjectiveC Darwin)
	if (TARGET swiftCoreLocation)
		list(APPEND ck_transfer_modules CoreLocation)
	endif()
	add_darling_swift_object(cloudkit_transfer_zone_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/cloudkit_transfer_zone.swift"
		MODULES ${ck_transfer_modules}
		SUBDIR_MODULES CloudKitFrameworkAPI_transfer/CloudKit
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target cloudkit_transfer_zone_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${cloudkit_transfer_zone_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} CloudKit swiftCloudKit swiftCoreTransferable swiftUniformTypeIdentifiers swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} CloudKit swiftCloudKit swiftCoreTransferable swiftUniformTypeIdentifiers UniformTypeIdentifiers Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftObjectiveC swiftDarwin)
		if (TARGET swiftCoreLocation)
			add_dependencies(${target} swiftCoreLocation)
			target_link_libraries(${target} CoreLocation swiftCoreLocation)
		endif()
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# HomeKit without homes
if (TARGET HomeKit AND DARLING_ARCHS_64BIT)
	darling_guest_test(homekit ARCHS ${DARLING_ARCHS_64BIT})
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(homekit_${arch} HomeKit)
	endforeach()
endif()

# The types of HomeDataModel that Home imports
if (SWIFT_TOOLCHAIN_FOUND AND TARGET HomeDataModel AND TARGET HomeKit AND TARGET swiftFeatureFlags AND TARGET swiftos AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(homedatamodel_types_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/homedatamodel_types.swift"
		MODULES Foundation FeatureFlags os
		SUBDIR_MODULES iOSSupport/HomeDataModel
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/HomeDataModel/swift/shims/module.modulemap
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	set(previous "")
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target homedatamodel_types_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${homedatamodel_types_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		target_link_libraries(${target} HomeDataModel HomeKit swiftFeatureFlags swiftos Foundation objc "${swift_dir}/libswiftCore.dylib" swiftFoundation)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# Private frameworks of Photos
if (TARGET PhotoFoundationLegacy AND TARGET PhotoLibraryServicesCore AND TARGET UXKit AND DARLING_ARCHS_64BIT)
	darling_guest_test(private_stub_photos ARCHS ${DARLING_ARCHS_64BIT} LIBRARIES CoreMedia)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		add_dependencies(private_stub_photos_${arch} PhotoFoundationLegacy PhotoLibraryServicesCore UXKit)
	endforeach()
endif()

# AppleMediaServicesUIKitInternal SwiftUI APIs
if (TARGET AppleMediaServicesUIKitInternal AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftSwiftUI AND TARGET swiftFoundation AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(amsuikitinternal_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/amsuikitinternal_api.swift"
		MODULES SwiftUI Foundation Darwin
		SUBDIR_MODULES AppleMediaServicesUIKitInternal/AppleMediaServicesUIKitInternal
		FLAGS ${swiftui_flags} -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test amsuikitinternal_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${amsuikitinternal_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} AppleMediaServicesUIKitInternal swiftSwiftUI swiftFoundation swiftDarwin)
		target_link_libraries(${test} AppleMediaServicesUIKitInternal Foundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			swiftSwiftUI
			swiftFoundation
			swiftDarwin)
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# FindMyCore Swift APIs
if (TARGET FindMyCore AND TARGET FindMyBase AND TARGET swiftos AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFeatureFlags AND TARGET swiftFoundation AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(findmycore_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/findmycore_api.swift"
		MODULES FeatureFlags Foundation Darwin
		SUBDIR_MODULES FindMyBase/FindMyBase FindMyCore/FindMyCore
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test findmycore_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${findmycore_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} FindMyCore FindMyBase swiftFeatureFlags swiftFoundation swiftDarwin)
		target_link_libraries(${test} FindMyCore FindMyBase Foundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFeatureFlags>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# CoreMIDI within one process, and the C AudioSession interface
darling_guest_test(coremidi_virtual LIBRARIES CoreMIDI CoreFoundation)
darling_guest_test(audiosession LIBRARIES AudioToolbox CoreFoundation)
# GLKView under Mac Catalyst
if (TARGET GLKit_iOSSupport)
	darling_guest_test(glkview_catalyst DISPLAY ARC ARCHS x86_64 LIBRARIES GLKit_iOSSupport UIKitCore OpenGLES CoreGraphics)
	if (TARGET glkview_catalyst_x86_64)
		target_include_directories(glkview_catalyst_x86_64 BEFORE PRIVATE
			"${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include"
			"${CMAKE_SOURCE_DIR}/src/frameworks/OpenGLES/include")
	endif()
endif()

# Coherence Swift APIs
if (TARGET Coherence AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(coherence_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/coherence_api.swift"
		MODULES Foundation Darwin
		SUBDIR_MODULES Coherence/Coherence
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test coherence_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${coherence_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} Coherence swiftFoundation swiftDarwin)
		target_link_libraries(${test} Coherence Foundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# FMFCore Swift APIs
if (TARGET FMFCore AND TARGET FindMyLocate AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	set(fmfcore_test_modules Foundation ObjectiveC Darwin)
	set(fmfcore_test_overlays swiftFoundation swiftObjectiveC swiftDarwin)
	foreach (overlay IN ITEMS CoreLocation Contacts)
		if (TARGET swift${overlay})
			list(APPEND fmfcore_test_modules ${overlay})
			list(APPEND fmfcore_test_overlays swift${overlay})
		endif()
	endforeach()

	add_darling_swift_object(fmfcore_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/fmfcore_api.swift"
		MODULES ${fmfcore_test_modules}
		SUBDIR_MODULES FindMyLocate/FindMyLocate FMFCore/FMFCore
		FLAGS
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/FMFCore/swift/Shims/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test fmfcore_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${fmfcore_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} FMFCore FindMyLocate FMCore FMF ${fmfcore_test_overlays})
		target_link_libraries(${test} FMFCore FindMyLocate FMCore FMF Contacts CoreLocation Foundation CoreFoundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib")
		foreach (overlay_target IN LISTS fmfcore_test_overlays)
			target_link_libraries(${test} "$<TARGET_FILE:${overlay_target}>")
		endforeach()
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# WorkflowEditor Swift APIs
if (TARGET WorkflowEditor AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftAppKit AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(workfloweditor_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/workfloweditor_api.swift"
		MODULES Foundation CoreGraphics AppKit ObjectiveC Darwin
		SUBDIR_MODULES WorkflowEditor/WorkflowEditor
		FLAGS
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/WorkflowEditor/swift/Shims/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test workfloweditor_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${workfloweditor_api_test_OBJECT} "${CMAKE_CURRENT_SOURCE_DIR}/workfloweditor_api_mocks.m")
		target_include_directories(${test} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/WorkflowEditor/swift/Shims")
		target_compile_options(${test} PRIVATE -fobjc-arc)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} WorkflowEditor swiftFoundation swiftCoreGraphics swiftAppKit swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} WorkflowEditor AppKit Foundation CoreFoundation CoreGraphics objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreGraphics>"
			"$<TARGET_FILE:swiftAppKit>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# FMIPCore Swift APIs
if (TARGET FMIPCore AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	set(fmipcore_test_modules Foundation CoreGraphics ObjectiveC Darwin)
	set(fmipcore_test_overlays swiftFoundation swiftCoreGraphics swiftObjectiveC swiftDarwin)
	if (TARGET swiftCoreLocation)
		list(APPEND fmipcore_test_modules CoreLocation)
		list(APPEND fmipcore_test_overlays swiftCoreLocation)
	endif()

	add_darling_swift_object(fmipcore_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/fmipcore_api.swift"
		MODULES ${fmipcore_test_modules}
		SUBDIR_MODULES FMIPCore/FMIPCore
		FLAGS
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/FMIPCore/swift/Shims/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test fmipcore_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${fmipcore_api_test_OBJECT} "${CMAKE_CURRENT_SOURCE_DIR}/fmipcore_api_mocks.m")
		target_include_directories(${test} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/FMIPCore/swift/Shims")
		target_compile_options(${test} PRIVATE -fobjc-arc)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} FMIPCore CoreLocation ${fmipcore_test_overlays})
		target_link_libraries(${test} FMIPCore CoreLocation Foundation CoreFoundation CoreGraphics objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib")
		foreach (overlay_target IN LISTS fmipcore_test_overlays)
			target_link_libraries(${test} "$<TARGET_FILE:${overlay_target}>")
		endforeach()
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# NAFuture of NetAppsUtilities
if (TARGET NetAppsUtilities)
	darling_guest_test(netapps_future ARCHS x86_64 i386 arm64)
	foreach (arch IN ITEMS x86_64 i386 arm64)
		if ("${arch}" IN_LIST DARLING_ARCHS)
			add_dependencies(netapps_future_${arch} NetAppsUtilities)
		endif()
	endforeach()
endif()


# PromotedContentUI SwiftUI EnvironmentValues.pinnedHeaderHeight
if (TARGET PromotedContentUI AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftSwiftUI AND TARGET swiftCoreGraphics AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(promotedcontentui_swiftui_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/promotedcontentui_swiftui_api.swift"
		MODULES SwiftUI CoreGraphics Darwin
		SUBDIR_MODULES iOSSupport/PromotedContentUI PromotedContentUI/PromotedContent iOSSupport/UIKit
		FLAGS ${swiftui_flags} -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test promotedcontentui_swiftui_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${promotedcontentui_swiftui_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} PromotedContentUI swiftSwiftUI swiftCoreGraphics swiftDarwin)
		target_link_libraries(${test} PromotedContentUI CoreGraphics objc system
			"${swift_dir}/libswiftCore.dylib"
			"$<TARGET_FILE:swiftSwiftUI>"
			"$<TARGET_FILE:swiftCoreGraphics>"
			"$<TARGET_FILE:swiftDarwin>")
		target_link_options(${test} PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# MediaCoreUI Swift APIs (Mac Catalyst)
if (TARGET MediaCoreUI AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftSwiftUI AND TARGET swiftCombine AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftAppIntents AND TARGET swiftDarwin AND TARGET UIKitCore)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(mediacoreui_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/mediacoreui_api.swift"
		MODULES SwiftUI Combine Foundation CoreGraphics AppIntents Darwin
		SUBDIR_MODULES iOSSupport/UIKit iOSSupport/MediaCoreUI
		FLAGS ${swiftui_flags}
			-F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/MediaCoreUI/swift/Shims/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test mediacoreui_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${mediacoreui_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} MediaCoreUI UIKitCore swiftSwiftUI swiftCombine swiftFoundation swiftCoreGraphics swiftAppIntents swiftDarwin)
		target_link_libraries(${test} MediaCoreUI UIKitCore Foundation CoreFoundation CoreGraphics objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftSwiftUI>"
			"$<TARGET_FILE:swiftCombine>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreGraphics>"
			"$<TARGET_FILE:swiftAppIntents>"
			"$<TARGET_FILE:swiftDarwin>")
		target_link_options(${test} PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# AccessibilitySettingsUI SwiftUI APIs
if (TARGET AccessibilitySettingsUI AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftSwiftUI AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(accessibilitysettingsui_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/accessibilitysettingsui_api.swift"
		MODULES SwiftUI Foundation ObjectiveC Darwin
		SUBDIR_MODULES AccessibilitySettingsUI/AccessibilitySettingsUI
		FLAGS ${swiftui_flags}
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/AccessibilitySettingsUI/swift/Shims/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test accessibilitysettingsui_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${accessibilitysettingsui_api_test_OBJECT} "${CMAKE_CURRENT_SOURCE_DIR}/accessibilitysettingsui_api_mocks.m")
		target_include_directories(${test} PRIVATE "${CMAKE_SOURCE_DIR}/src/private-frameworks/AccessibilitySettingsUI/swift/Shims")
		target_compile_options(${test} PRIVATE -fobjc-arc)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} AccessibilitySettingsUI swiftSwiftUI swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} AccessibilitySettingsUI Foundation CoreFoundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftSwiftUI>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		target_link_options(${test} PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

darling_guest_test(videotoolbox_throttle_key ARCHS ${DARLING_ARCHS} LIBRARIES CoreFoundation)
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET videotoolbox_throttle_key_${arch} AND TARGET VideoToolbox)
		add_dependencies(videotoolbox_throttle_key_${arch} VideoToolbox)
	endif()
endforeach()

darling_guest_test(imageio_private_keys ARCHS ${DARLING_ARCHS} LIBRARIES CoreFoundation)
foreach (arch IN LISTS DARLING_ARCHS)
	if (TARGET imageio_private_keys_${arch} AND TARGET ImageIO)
		add_dependencies(imageio_private_keys_${arch} ImageIO)
	endif()
endforeach()

# QuickDraw: Color2Index, Index2Color and the entries of color tables on the current device
darling_guest_test(qd_device_colors ARCHS i386 LIBRARIES Carbon)
# Lines with thick pens in the modes that show how often a pixel is drawn
darling_guest_test(qd_line_pen_modes ARCHS i386 LIBRARIES Carbon)

# ScrollRect inside the clip region
darling_guest_test(qd_scroll_clip ARCHS i386 LIBRARIES Carbon)
# Styles of a bitmap font that has only a plain strike
darling_guest_test(qd_bitmap_font_styles ARCHS i386 LIBRARIES Carbon)

if (SWIFT_TOOLCHAIN_FOUND AND TARGET swiftFaceTimeMessageStore AND TARGET CallHistory
		AND TARGET swiftFoundation AND TARGET swiftContacts AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(facetimemessagestore_history_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/facetimemessagestore_history.swift"
		MODULES Foundation Contacts FaceTimeMessageStore
		SUBDIR_MODULES CallHistory/CallHistory
		FLAGS -Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CallHistory/swift/shims/module.modulemap"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target facetimemessagestore_history_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${facetimemessagestore_history_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftFaceTimeMessageStore CallHistory swiftFoundation swiftContacts)
		target_link_libraries(${target} swiftFaceTimeMessageStore CallHistory Contacts Foundation CoreFoundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFoundation>")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

if (SWIFT_TOOLCHAIN_FOUND AND TARGET ConversationKit AND TARGET swiftFaceTimeMessageStore
		AND TARGET CallHistory AND TARGET Contacts AND TARGET swiftTelephonyUtilities AND TARGET UIKitCore
		AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftObjectiveC
		AND TARGET swiftContacts AND TARGET swiftSwiftUI AND DARLING_ARCHS_64BIT)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(conversationkit_recents_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/conversationkit_recents.swift"
		MODULES Foundation CoreGraphics ObjectiveC Contacts SwiftUI FaceTimeMessageStore
		SUBDIR_MODULES iOSSupport/UIKit iOSSupport/ConversationKit CallHistory/CallHistory
		FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/ConversationKit/swift/shims/module.modulemap
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CallHistory/swift/shims/module.modulemap"
			${swiftui_flags}
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	set(previous "")
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target conversationkit_recents_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${conversationkit_recents_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		add_dependencies(${target} swiftFaceTimeMessageStore swiftTelephonyUtilities
			swiftFoundation swiftCoreGraphics swiftObjectiveC swiftContacts swiftSwiftUI)
		target_link_libraries(${target} ConversationKit CallHistory Contacts
			UIKitCore Foundation CoreFoundation CoreGraphics objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFaceTimeMessageStore>" "$<TARGET_FILE:swiftTelephonyUtilities>"
			"$<TARGET_FILE:swiftFoundation>" "$<TARGET_FILE:swiftCoreGraphics>"
			"$<TARGET_FILE:swiftObjectiveC>" "$<TARGET_FILE:swiftSwiftUI>")
		target_link_options(${target} PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 60)
	endforeach()
endif()

# MapsDesign Swift APIs (Mac Catalyst)
if (TARGET MapsDesign AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftSwiftUI AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftObjectiveC AND TARGET swiftDarwin AND TARGET UIKitCore)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(mapsdesign_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/mapsdesign_api.swift"
		MODULES SwiftUI Foundation CoreGraphics ObjectiveC Darwin
		SUBDIR_MODULES iOSSupport/UIKit iOSSupport/MapsDesign
		FLAGS ${swiftui_flags}
			-F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test mapsdesign_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${mapsdesign_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} MapsDesign UIKitCore swiftSwiftUI swiftFoundation swiftCoreGraphics swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} MapsDesign UIKitCore Foundation CoreFoundation CoreGraphics objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftSwiftUI>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreGraphics>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		target_link_options(${test} PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# AppIntents AppIntentsPackage, TransientAppEntity, DeprecatedAppIntent, and AppIntentError
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftAppIntents AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(appintents_lifecycle_errors_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appintents_lifecycle_errors.swift"
		MODULES AppIntents Foundation ObjectiveC Darwin
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target appintents_lifecycle_errors_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${appintents_lifecycle_errors_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftAppIntents swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} swiftAppIntents Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# RealityFoundation Swift API (BoundingBox, Entity, AnchorEntity, PerspectiveCamera, Scene, Animation, IBL, Engine SPI)
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftRealityFoundation AND TARGET swiftCombine AND TARGET swiftMetal AND TARGET swiftsimd AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(realityfoundation_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/realityfoundation_api.swift"
		MODULES RealityFoundation Combine Metal simd Foundation ObjectiveC Darwin
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN ITEMS x86_64 arm64)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target realityfoundation_api_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${realityfoundation_api_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftRealityFoundation swiftCombine swiftMetal swiftsimd swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} swiftRealityFoundation swiftCombine Metal swiftMetal swiftsimd Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# MapsSync Swift APIs
if (TARGET MapsSync AND TARGET GeoServices AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(mapssync_swift_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/mapssync_swift.swift"
		MODULES Foundation ObjectiveC Darwin
		SUBDIR_MODULES MapsSync/MapsSync
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/MapsSync/shim/module.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test mapssync_swift_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${mapssync_swift_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} MapsSync GeoServices swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} MapsSync GeoServices Foundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# FindMyMessaging Swift APIs
if (TARGET FindMyMessaging AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(findmymessaging_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/findmymessaging_api.swift"
		MODULES Foundation Darwin
		SUBDIR_MODULES FindMyMessaging/FindMyMessaging
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test findmymessaging_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${findmymessaging_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} FindMyMessaging swiftFoundation swiftDarwin)
		target_link_libraries(${test} FindMyMessaging Foundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# ComputationalGraph Swift APIs
if (TARGET ComputationalGraph AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(computationalgraph_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/computationalgraph_api.swift"
		MODULES Foundation Darwin
		SUBDIR_MODULES ComputationalGraph/ComputationalGraph
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test computationalgraph_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${computationalgraph_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} ComputationalGraph swiftFoundation swiftDarwin)
		target_link_libraries(${test} ComputationalGraph Foundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# AppRemoteAssets Swift APIs
if (TARGET AppRemoteAssets AND TARGET UniformTypeIdentifiers AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftUniformTypeIdentifiers AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(appremoteassets_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appremoteassets_api.swift"
		MODULES Foundation CoreGraphics UniformTypeIdentifiers Darwin
		SUBDIR_MODULES AppRemoteAssets/AppRemoteAssets
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test appremoteassets_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${appremoteassets_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} AppRemoteAssets swiftFoundation swiftCoreGraphics swiftUniformTypeIdentifiers swiftDarwin)
		target_link_libraries(${test} AppRemoteAssets Foundation CoreGraphics objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreGraphics>"
			"$<TARGET_FILE:swiftUniformTypeIdentifiers>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# VFX Swift APIs (Mac Catalyst)
if (TARGET VFX AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(vfx_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/vfx_api.swift"
		MODULES Darwin
		SUBDIR_MODULES iOSSupport/VFX
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test vfx_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${vfx_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} VFX swiftDarwin)
		target_link_libraries(${test} VFX objc system
			"${swift_dir}/libswiftCore.dylib"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# MusicSequenceFileLoad(Data) and FileCreate(Data): Standard MIDI Files
darling_guest_test(audiotoolbox_music_sequence_file LIBRARIES AudioToolbox CoreFoundation)

# vDSP_zvmags: squared magnitudes of a split complex vector
darling_guest_test(vdsp_zvmags LIBRARIES Accelerate)

# CoreAudio: the deprecated AudioDevice property listeners hear their own channel and section only
darling_guest_test(coreaudio_legacy_device_listener LIBRARIES CoreAudio)

# CoreAudio: the deprecated AudioHardwareSetProperty
darling_guest_test(coreaudio_hardware_set_property ARCHS x86_64 i386 arm64 LIBRARIES CoreAudio)

# GKRandomDistribution: bounds, nextUniform and Gaussian limits as observed on macOS
darling_guest_test(gameplaykit_distribution LIBRARIES Foundation GameplayKit)

# AVFAudio: the AVAudioUnit subclasses are audio nodes; instantiation fails through its handler
darling_guest_test(avfaudio_unit_nodes LIBRARIES Foundation AVFAudio CoreAudio)

# LaunchServices: the single-file applications of the classic system and their documents
darling_guest_test(launchservices_classic_documents ARC ARCHS x86_64 LIBRARIES CoreServices)
# and those of the Apple IIgs
darling_guest_test(launchservices_iigs_applications ARC ARCHS x86_64 LIBRARIES CoreServices)

# the CPU counts in the commpage are those of the sysctls
darling_guest_test(commpage_cpu_count ARCHS x86_64 i386 arm64)

# CloudKitCode CKMergeable and CloudKit CKMergeableRecordValue
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET CloudKit AND TARGET swiftCloudKit AND TARGET swiftCloudKitCode AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	set(ckc_mergeable_modules CloudKit CloudKitCode Foundation ObjectiveC Darwin)
	if (TARGET swiftCoreLocation)
		list(APPEND ckc_mergeable_modules CoreLocation)
	endif()
	add_darling_swift_object(cloudkitcode_mergeable_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/cloudkitcode_mergeable.swift"
		MODULES ${ckc_mergeable_modules}
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test cloudkitcode_mergeable_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${cloudkitcode_mergeable_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/private-frameworks/CloudKitCode\" \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} swiftCloudKitCode CloudKit swiftCloudKit swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} swiftCloudKitCode CloudKit swiftCloudKit Foundation objc system
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib"
			swiftFoundation swiftObjectiveC swiftDarwin)
		if (TARGET swiftCoreLocation)
			add_dependencies(${test} swiftCoreLocation)
			target_link_libraries(${test} CoreLocation swiftCoreLocation)
		endif()
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# FindMyUICore Swift APIs (Mac Catalyst)
if (TARGET FindMyUICore AND TARGET FindMyCore AND TARGET FindMyBase AND TARGET swiftFeatureFlags AND TARGET swiftos AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftSwiftUI AND TARGET swiftFoundation AND TARGET swiftContacts AND TARGET swiftCoreGraphics AND TARGET swiftObjectiveC AND TARGET swiftDarwin AND TARGET UIKitCore)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(findmyuicore_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/findmyuicore_api.swift"
		MODULES SwiftUI Foundation Contacts CoreGraphics ObjectiveC Darwin
		SUBDIR_MODULES iOSSupport/UIKit iOSSupport/FindMyUICore FindMyCore/FindMyCore FindMyBase/FindMyBase
		FLAGS ${swiftui_flags}
			-F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test findmyuicore_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${findmyuicore_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} FindMyUICore FindMyCore FindMyBase UIKitCore swiftSwiftUI swiftFoundation swiftContacts swiftCoreGraphics swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} FindMyUICore FindMyCore FindMyBase UIKitCore Contacts Foundation CoreFoundation CoreGraphics objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftSwiftUI>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftContacts>"
			"$<TARGET_FILE:swiftCoreGraphics>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		target_link_options(${test} PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
		add_test(NAME ${test} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/with-display.sh ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
	endforeach()
endif()

# AppIntents _UniqueEntity and _UniqueEntityQuery
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftAppIntents AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(appintents_unique_entity_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/appintents_unique_entity.swift"
		MODULES AppIntents Foundation ObjectiveC Darwin
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(target appintents_unique_entity_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES ${appintents_unique_entity_test_OBJECT})
		set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${target} ${previous})
		endif()
		set(previous ${target})
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${target} swiftAppIntents swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${target} swiftAppIntents Foundation objc
			"${swift_dir}/libswiftCore.dylib" "${swift_dir}/libswift_Concurrency.dylib" swiftFoundation swiftObjectiveC swiftDarwin)
		add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# JournalShared Wave 1A core Swift APIs
if (TARGET JournalShared AND TARGET CoreLocation AND TARGET CoreData AND TARGET CloudKit AND TARGET AVFoundation AND TARGET AVFAudio AND TARGET CoreMedia AND TARGET CoreSpotlight AND TARGET UniformTypeIdentifiers AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFeatureFlags AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftCoreLocation AND TARGET swiftCoreData AND TARGET swiftCloudKit AND TARGET swiftAVFoundation AND TARGET swiftUniformTypeIdentifiers AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(journalshared_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/journalshared_api.swift"
		MODULES FeatureFlags Foundation CoreGraphics CoreLocation CoreData CloudKit AVFoundation UniformTypeIdentifiers ObjectiveC Darwin
		SUBDIR_MODULES JournalShared/JournalShared
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test journalshared_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${journalshared_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} JournalShared AVFAudio CoreMedia CoreLocation CoreSpotlight swiftFeatureFlags swiftFoundation swiftCoreGraphics swiftCoreLocation swiftCoreData swiftCloudKit swiftAVFoundation swiftUniformTypeIdentifiers swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} JournalShared Foundation CoreFoundation CoreGraphics CoreLocation CoreData CloudKit AVFoundation AVFAudio CoreMedia CoreSpotlight UniformTypeIdentifiers objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFeatureFlags>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreGraphics>"
			"$<TARGET_FILE:swiftCoreLocation>"
			"$<TARGET_FILE:swiftCoreData>"
			"$<TARGET_FILE:swiftCloudKit>"
			"$<TARGET_FILE:swiftAVFoundation>"
			"$<TARGET_FILE:swiftUniformTypeIdentifiers>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# BookFoundation C/ObjC/Swift APIs
if (TARGET BookFoundation AND TARGET Accounts AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFeatureFlags AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftDispatch AND TARGET swiftos AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(bookfoundation_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/bookfoundation_api.swift"
		MODULES FeatureFlags Foundation CoreGraphics Dispatch os ObjectiveC Darwin
		SUBDIR_MODULES BookFoundation/BookFoundation
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-I${CMAKE_SOURCE_DIR}/src/private-frameworks/BookFoundation/include"
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/BookFoundation/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test bookfoundation_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${bookfoundation_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} BookFoundation Accounts swiftFeatureFlags swiftFoundation swiftCoreGraphics swiftDispatch swiftos swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} BookFoundation Accounts Foundation CoreFoundation CoreGraphics objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFeatureFlags>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreGraphics>"
			"$<TARGET_FILE:swiftDispatch>"
			"$<TARGET_FILE:swiftos>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# ScreenSharingKit Swift APIs
if (TARGET ScreenSharingKit AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFeatureFlags AND TARGET swiftCombine AND TARGET swiftNetwork AND TARGET swiftUniversalHID AND TARGET swiftScreenContinuityServices AND TARGET swiftAppKit AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftQuartzCore AND TARGET swiftUniformTypeIdentifiers AND TARGET swiftDispatch AND TARGET swiftos AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(screensharingkit_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/screensharingkit_api.swift"
		MODULES FeatureFlags Combine Network UniversalHID ScreenContinuityServices AppKit Foundation CoreGraphics QuartzCore UniformTypeIdentifiers Dispatch os ObjectiveC Darwin
		SUBDIR_MODULES ScreenSharingKit/ScreenSharingKit
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-I${CMAKE_SOURCE_DIR}/src/private-frameworks/ScreenSharingKit/include"
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/ScreenSharingKit/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/UniversalHID/shims/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test screensharingkit_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${screensharingkit_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} ScreenSharingKit swiftFeatureFlags swiftCombine swiftNetwork swiftUniversalHID swiftScreenContinuityServices swiftAppKit swiftFoundation swiftCoreGraphics swiftQuartzCore swiftUniformTypeIdentifiers swiftDispatch swiftos swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} ScreenSharingKit AppKit Foundation CoreFoundation CoreGraphics QuartzCore LocalAuthentication UniformTypeIdentifiers objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFeatureFlags>"
			"$<TARGET_FILE:swiftCombine>"
			"$<TARGET_FILE:swiftNetwork>"
			"$<TARGET_FILE:swiftUniversalHID>"
			"$<TARGET_FILE:swiftScreenContinuityServices>"
			"$<TARGET_FILE:swiftAppKit>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreGraphics>"
			"$<TARGET_FILE:swiftQuartzCore>"
			"$<TARGET_FILE:swiftUniformTypeIdentifiers>"
			"$<TARGET_FILE:swiftDispatch>"
			"$<TARGET_FILE:swiftos>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# WeatherAnalytics Wave 1 Swift APIs
if (TARGET WeatherAnalytics AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftAppAnalytics AND TARGET swiftTeaSettings AND TARGET swiftTeaFoundation AND TARGET swiftFoundation AND TARGET swiftCoreLocation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(weatheranalytics_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/weatheranalytics_api.swift"
		MODULES AppAnalytics TeaSettings TeaFoundation Foundation CoreLocation ObjectiveC Darwin
		SUBDIR_MODULES WeatherAnalytics/WeatherAnalytics
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TeaFoundation/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test weatheranalytics_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${weatheranalytics_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} WeatherAnalytics swiftAppAnalytics swiftTeaSettings swiftTeaFoundation swiftFoundation swiftCoreLocation swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} WeatherAnalytics Foundation CoreFoundation CoreLocation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftAppAnalytics>"
			"$<TARGET_FILE:swiftTeaSettings>"
			"$<TARGET_FILE:swiftTeaFoundation>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreLocation>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# WeatherDaemon Wave 1 C/ObjC and Swift APIs
if (TARGET WeatherDaemon AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftTeaSettings AND TARGET swiftTeaFoundation AND TARGET swiftFoundation AND TARGET swiftCoreLocation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(weatherdaemon_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/weatherdaemon_api.swift"
		MODULES TeaSettings TeaFoundation Foundation CoreLocation ObjectiveC Darwin
		SUBDIR_MODULES WeatherDaemon/WeatherDaemon
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TeaFoundation/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test weatherdaemon_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${weatherdaemon_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} WeatherDaemon swiftTeaSettings swiftTeaFoundation swiftFoundation swiftCoreLocation swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} WeatherDaemon Foundation CoreFoundation CoreLocation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftTeaSettings>"
			"$<TARGET_FILE:swiftTeaFoundation>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreLocation>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# UIFoundation: the range of the glyphs a full container leaves over
darling_guest_test(uifoundation_layoutmanager_unlaid_glyphs LIBRARIES AppKit)
darling_guest_test(uifoundation_text_container_line_limits DISPLAY LIBRARIES AppKit CoreGraphics)

# It needs to be the active application: another test's window on the same display would take that
foreach (arch IN ITEMS x86_64 i386 ppc)
	if (TEST appkit_carbon_menu_bar_visibility_${arch})
		set_tests_properties(appkit_carbon_menu_bar_visibility_${arch} PROPERTIES RUN_SERIAL TRUE)
	endif()
endforeach()

# _Coherence_CloudKit_Private Swift APIs
if (TARGET _Coherence_CloudKit_Private AND TARGET Coherence AND TARGET CloudKit AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftCloudKitCode AND TARGET swiftCloudKit AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	set(cckp_test_modules CloudKitCode CloudKit Foundation ObjectiveC Darwin)
	if (TARGET swiftCoreLocation)
		list(APPEND cckp_test_modules CoreLocation)
	endif()
	add_darling_swift_object(coherence_cloudkit_private_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/coherence_cloudkit_private_api.swift"
		MODULES ${cckp_test_modules}
		SUBDIR_MODULES Coherence/Coherence _Coherence_CloudKit_Private/_Coherence_CloudKit_Private
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test coherence_cloudkit_private_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${coherence_cloudkit_private_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/private-frameworks/CloudKitCode\" \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} _Coherence_CloudKit_Private Coherence swiftCloudKitCode CloudKit swiftCloudKit swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} _Coherence_CloudKit_Private Coherence CloudKit Foundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftCloudKitCode>"
			"$<TARGET_FILE:swiftCloudKit>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		if (TARGET swiftCoreLocation)
			add_dependencies(${test} swiftCoreLocation)
			target_link_libraries(${test} CoreLocation "$<TARGET_FILE:swiftCoreLocation>")
		endif()
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# JournalShared Wave 1B asset metadata and audio reader Swift APIs
if (TARGET JournalShared AND TARGET CoreLocation AND TARGET CoreData AND TARGET CloudKit AND TARGET AVFoundation AND TARGET AVFAudio AND TARGET CoreMedia AND TARGET CoreSpotlight AND TARGET UniformTypeIdentifiers AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFeatureFlags AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftCoreLocation AND TARGET swiftCoreData AND TARGET swiftCloudKit AND TARGET swiftAVFoundation AND TARGET swiftUniformTypeIdentifiers AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(journalshared_wave1b_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/journalshared_wave1b_api.swift"
		MODULES FeatureFlags Foundation CoreGraphics CoreLocation CoreData CloudKit AVFoundation UniformTypeIdentifiers ObjectiveC Darwin
		SUBDIR_MODULES JournalShared/JournalShared
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test journalshared_wave1b_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${journalshared_wave1b_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} JournalShared AVFAudio CoreMedia CoreLocation CoreSpotlight swiftFeatureFlags swiftFoundation swiftCoreGraphics swiftCoreLocation swiftCoreData swiftCloudKit swiftAVFoundation swiftUniformTypeIdentifiers swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} JournalShared Foundation CoreFoundation CoreGraphics CoreLocation CoreData CloudKit AVFoundation AVFAudio CoreMedia CoreSpotlight UniformTypeIdentifiers objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFeatureFlags>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreGraphics>"
			"$<TARGET_FILE:swiftCoreLocation>"
			"$<TARGET_FILE:swiftCoreData>"
			"$<TARGET_FILE:swiftCloudKit>"
			"$<TARGET_FILE:swiftAVFoundation>"
			"$<TARGET_FILE:swiftUniformTypeIdentifiers>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# WeatherCore Wave 1A Swift APIs
if (TARGET WeatherCore AND TARGET CoreLocation AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftTeaSettings AND TARGET swiftTeaFoundation AND TARGET swiftFoundation AND TARGET swiftCoreLocation AND TARGET swiftDispatch AND TARGET swiftos AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(weathercore_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/weathercore_api.swift"
		MODULES TeaSettings TeaFoundation Foundation CoreLocation Dispatch os ObjectiveC Darwin
		SUBDIR_MODULES WeatherCore/WeatherCore
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TeaFoundation/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test weathercore_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${weathercore_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} WeatherCore CoreLocation swiftTeaSettings swiftTeaFoundation swiftFoundation swiftCoreLocation swiftDispatch swiftos swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} WeatherCore Foundation CoreFoundation CoreLocation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftTeaSettings>"
			"$<TARGET_FILE:swiftTeaFoundation>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreLocation>"
			"$<TARGET_FILE:swiftDispatch>"
			"$<TARGET_FILE:swiftos>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

# BookDataStore Wave 1 C/ObjC and Swift APIs
if (TARGET BookDataStore AND TARGET Coherence AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftInternalSwiftProtobuf AND TARGET swiftFoundation AND TARGET swiftos AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(bookdatastore_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/bookdatastore_api.swift"
		MODULES InternalSwiftProtobuf Foundation os ObjectiveC Darwin
		SUBDIR_MODULES Coherence/Coherence BookDataStore/BookDataStore
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-I${CMAKE_SOURCE_DIR}/src/private-frameworks/BookDataStore/include"
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/BookDataStore/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test bookdatastore_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${bookdatastore_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} BookDataStore Coherence swiftInternalSwiftProtobuf swiftFoundation swiftos swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} BookDataStore Coherence Foundation CoreFoundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftInternalSwiftProtobuf>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftos>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()


# TVAppServices Swift APIs
if (TARGET TVAppServices AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(tvappservices_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tvappservices_api.swift"
		MODULES Foundation ObjectiveC Darwin
		SUBDIR_MODULES TVAppServices/TVAppServices
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test tvappservices_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${tvappservices_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} TVAppServices swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} TVAppServices Foundation CoreFoundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()


# ReminderKitInternal Wave 1A C and Swift APIs
if (TARGET ReminderKitInternal AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
		AND TARGET ReminderKit AND TARGET Accounts AND TARGET Contacts
		AND TARGET CoreLocation AND TARGET UserNotifications
		AND TARGET swiftCombine AND TARGET swiftContacts AND TARGET swiftFoundation
		AND TARGET swiftCoreLocation AND TARGET swiftDispatch AND TARGET swiftObjectiveC
		AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	set(_rki_test_extra_flags)
	set(_rki_test_deps_map "${CMAKE_CURRENT_BINARY_DIR}/rki-test-deps.modulemap")
	set(_rki_test_deps_content "")
	if (NOT EXISTS "${DARLING_SWIFT_SDK}/System/Library/PrivateFrameworks/ReminderKit.framework/Modules/module.modulemap")
		string(APPEND _rki_test_deps_content
			"module ReminderKit [system] {\n"
			"    umbrella header \"${CMAKE_SOURCE_DIR}/src/private-frameworks/ReminderKit/include/ReminderKit/ReminderKit.h\"\n"
			"    export *\n"
			"}\n")
		list(APPEND _rki_test_extra_flags -I "${CMAKE_SOURCE_DIR}/src/private-frameworks/ReminderKit/include")
	endif()
	if (NOT EXISTS "${DARLING_SWIFT_SDK}/System/Library/Frameworks/Accounts.framework/Modules/module.modulemap")
		string(APPEND _rki_test_deps_content
			"module Accounts [system] {\n"
			"    umbrella header \"${CMAKE_SOURCE_DIR}/src/frameworks/Accounts/include/Accounts/Accounts.h\"\n"
			"    export *\n"
			"}\n")
		list(APPEND _rki_test_extra_flags -I "${CMAKE_SOURCE_DIR}/src/frameworks/Accounts/include")
	endif()
	if (NOT EXISTS "${DARLING_SWIFT_SDK}/System/Library/Frameworks/UserNotifications.framework/Modules/module.modulemap")
		string(APPEND _rki_test_deps_content
			"module UserNotifications [system] {\n"
			"    umbrella header \"${CMAKE_SOURCE_DIR}/src/frameworks/UserNotifications/include/UserNotifications/UserNotifications.h\"\n"
			"    export *\n"
			"}\n")
		list(APPEND _rki_test_extra_flags -I "${CMAKE_SOURCE_DIR}/src/frameworks/UserNotifications/include")
	endif()
	if (_rki_test_deps_content)
		_darling_swift_write_if_different("${_rki_test_deps_map}" "${_rki_test_deps_content}")
		list(APPEND _rki_test_extra_flags -Xcc "-fmodule-map-file=${_rki_test_deps_map}")
	endif()
	add_darling_swift_object(reminderkitinternal_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/reminderkitinternal_api.swift"
		MODULES Combine Contacts Foundation CoreLocation Dispatch ObjectiveC Darwin
		SUBDIR_MODULES ReminderKitInternal/ReminderKitInternal
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-F "${DARLING_SWIFT_SDK}/System/Library/PrivateFrameworks"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap"
			${_rki_test_extra_flags})
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test reminderkitinternal_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${reminderkitinternal_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} ReminderKitInternal ReminderKit Accounts Contacts CoreLocation UserNotifications
			swiftCombine swiftContacts swiftFoundation swiftCoreLocation swiftDispatch swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} ReminderKitInternal ReminderKit Accounts Contacts CoreLocation UserNotifications
			Foundation CoreFoundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftCombine>"
			"$<TARGET_FILE:swiftContacts>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreLocation>"
			"$<TARGET_FILE:swiftDispatch>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()


# WorkflowKit C, ObjC, and Swift APIs
if (TARGET WorkflowKit AND TARGET ToolKit AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
		AND TARGET swiftCombine AND TARGET swiftFoundation
		AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(workflowkit_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/workflowkit_api.swift"
		MODULES Combine Foundation ObjectiveC Darwin
		SUBDIR_MODULES ToolKit/ToolKit WorkflowKit/WorkflowKit
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-I${CMAKE_SOURCE_DIR}/src/private-frameworks/WorkflowKit/include"
			-Xcc "-I${CMAKE_SOURCE_DIR}/src/private-frameworks/WorkflowKit/shim"
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/WorkflowKit/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test workflowkit_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${workflowkit_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} WorkflowKit ToolKit swiftCombine swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} WorkflowKit ToolKit Foundation CoreFoundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftCombine>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()


# PodcastsFoundation Wave 1A C/ObjC and Swift APIs
if (TARGET PodcastsFoundation AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftCoreFoundation AND TARGET swiftos AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(podcastsfoundation_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/podcastsfoundation_api.swift"
		MODULES Foundation CoreFoundation os ObjectiveC Darwin
		SUBDIR_MODULES PodcastsFoundation/PodcastsFoundation
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test podcastsfoundation_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${podcastsfoundation_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} PodcastsFoundation swiftFoundation swiftCoreFoundation swiftos swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} PodcastsFoundation Foundation CoreFoundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreFoundation>"
			"$<TARGET_FILE:swiftos>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()


# PhotosSwiftUICore and PhotosUIFoundation Swift APIs
if (TARGET PhotosSwiftUICore AND TARGET PhotosUIFoundation AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftSwiftUI AND TARGET swiftFoundation AND TARGET swiftCoreFoundation AND TARGET swiftCoreGraphics AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${swift_dir}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(photosswiftuicore_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/photosswiftuicore_api.swift"
		MODULES SwiftUI Foundation CoreFoundation CoreGraphics ObjectiveC Darwin
		SUBDIR_MODULES PhotosUIFoundation/PhotosUIFoundation PhotosSwiftUICore/PhotosSwiftUICore
		FLAGS ${swiftui_flags} -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/PhotosUIFoundation/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/PhotosSwiftUICore/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test photosswiftuicore_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${photosswiftuicore_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} PhotosSwiftUICore PhotosUIFoundation swiftSwiftUI swiftFoundation swiftCoreFoundation swiftCoreGraphics swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} PhotosSwiftUICore PhotosUIFoundation Foundation CoreFoundation CoreGraphics objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftSwiftUI>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftCoreFoundation>"
			"$<TARGET_FILE:swiftCoreGraphics>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		target_link_options(${test} PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()


# AccessibilityUtilities Wave 1 C/ObjC and Swift APIs
if (TARGET AccessibilityUtilities AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(accessibilityutilities_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/accessibilityutilities_api.swift"
		MODULES Foundation ObjectiveC Darwin
		SUBDIR_MODULES AccessibilityUtilities/AccessibilityUtilities
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/AccessibilityUtilities/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test accessibilityutilities_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${accessibilityutilities_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
		add_dependencies(${test} AccessibilityUtilities swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} AccessibilityUtilities Foundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()


# RealityKit Swift APIs (ARView, Environment, Background, snapshot, and RealityFoundation re-export)
if (TARGET swiftRealityKit AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftAppKit AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(swift_dir "${CMAKE_SOURCE_DIR}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")
	add_darling_swift_object(realitykit_api_test
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/realitykit_api.swift"
		MODULES RealityKit AppKit Foundation ObjectiveC Darwin
		FLAGS -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap")
	set(previous)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		set(test realitykit_api_${arch})
		add_darling_executable(${test} ARCHS ${arch} SOURCES ${realitykit_api_test_OBJECT})
		set_target_properties(${test} PROPERTIES LINKER_LANGUAGE C)
		if (previous)
			add_dependencies(${test} ${previous}) # they share the Swift object
		endif()
		set(previous ${test})
		set_property(TARGET ${test} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\" \"-Wl,-F,${CMAKE_BINARY_DIR}/src/frameworks/RealityFoundation\"")
		add_dependencies(${test} swiftRealityKit swiftRealityFoundation swiftAppKit swiftFoundation swiftObjectiveC swiftDarwin)
		target_link_libraries(${test} swiftRealityKit AppKit Foundation objc system
			"${swift_dir}/libswiftCore.dylib"
			"${swift_dir}/libswift_Concurrency.dylib"
			"$<TARGET_FILE:swiftAppKit>"
			"$<TARGET_FILE:swiftFoundation>"
			"$<TARGET_FILE:swiftObjectiveC>"
			"$<TARGET_FILE:swiftDarwin>")
		add_test(NAME ${test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${test}>)
		set_tests_properties(${test} PROPERTIES TIMEOUT 120)
	endforeach()
endif()


# Guest tests that no list above has
include(${CMAKE_CURRENT_LIST_DIR}/listed-tests.cmake)
# What another test plays at the same time is no echo to this one.
foreach (arch IN ITEMS x86_64 i386)
	if (TEST voice_processing_echo_${arch})
		set_tests_properties(voice_processing_echo_${arch} PROPERTIES RUN_SERIAL TRUE)
	endif ()
endforeach ()
include(${CMAKE_CURRENT_LIST_DIR}/listed-submodule-tests.cmake)

# Tests that passed once their defect or their own mistake was fixed, or once built with their frameworks
darling_listed_test(cocotron_appkit_application_activation src/external/cocotron/tests/appkit-application-activation.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_application_modal_during_launch_activation src/external/cocotron/tests/appkit-application-modal-during-launch-activation.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_application_stays_active_after_last_window src/external/cocotron/tests/appkit-application-stays-active-after-last-window.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_attributed_title_truncation src/external/cocotron/tests/appkit-attributed-title-truncation.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_font_collection src/external/cocotron/tests/appkit-font-collection.m DISPLAY ARC ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_font_find_font_like src/external/cocotron/tests/appkit-font-find-font-like.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreFoundation CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_layer_text_orientation src/external/cocotron/tests/appkit-layer-text-orientation.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_layout_wakeup src/external/cocotron/tests/appkit-layout-wakeup.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_menu_notification_order src/external/cocotron/tests/appkit-menu-notification-order.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_menu_popup_new_window src/external/cocotron/tests/appkit-menu-popup-new-window.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_document_files src/external/cocotron/tests/appkit-document-files.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit)
darling_listed_test(cocotron_appkit_document_menu_selectors src/external/cocotron/tests/appkit-document-menu-selectors.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit)
darling_listed_test(cocotron_appkit_document_save_order src/external/cocotron/tests/appkit-document-save-order.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit)
darling_listed_test(cocotron_appkit_document_work_queue src/external/cocotron/tests/appkit-document-work-queue.c ARCHS x86_64 i386)
darling_listed_test(cocotron_appkit_menu_selection_and_palettes src/external/cocotron/tests/appkit-menu-selection-and-palettes.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit)
darling_listed_test(cocotron_appkit_panel_and_print_settings src/external/cocotron/tests/appkit-panel-and-print-settings.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit UniformTypeIdentifiers)
darling_listed_test(cocotron_appkit_menu_submenu_arrow src/external/cocotron/tests/appkit-menu-submenu-arrow.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_menu_will_highlight_item src/external/cocotron/tests/appkit-menu-will-highlight-item.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_modal_key_equivalent src/external/cocotron/tests/appkit-modal-key-equivalent.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit Cocoa CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_nib_application_subclass src/external/cocotron/tests/appkit-nib-application-subclass.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_open_panel_first_responder src/external/cocotron/tests/appkit-open-panel-first-responder.m DISPLAY ARC ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_file_panels_released src/external/cocotron/tests/appkit-file-panels-released.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit)
darling_listed_test(cocotron_appkit_pan_gesture_recognizer src/external/cocotron/tests/appkit-pan-gesture-recognizer.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_private_fail_loud_batch3 src/external/cocotron/tests/appkit-private-fail-loud-batch3.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_private_fail_loud_batch4 src/external/cocotron/tests/appkit-private-fail-loud-batch4.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_private_fail_loud src/external/cocotron/tests/appkit-private-fail-loud.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_reexports_swift_overlay src/external/cocotron/tests/appkit-reexports-swift-overlay.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_save_panel_allowed_type_extension src/external/cocotron/tests/appkit-save-panel-allowed-type-extension.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_save_panel_dark_sidebar src/external/cocotron/tests/appkit-save-panel-dark-sidebar.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_save_panel_replace_confirmation src/external/cocotron/tests/appkit-save-panel-replace-confirmation.m DISPLAY ARC ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_save_panel_slash_names src/external/cocotron/tests/appkit-save-panel-slash-names.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_scroll_view_separator_tracking src/external/cocotron/tests/appkit-scroll-view-separator-tracking.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit Cocoa CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_search_field_cancel src/external/cocotron/tests/appkit-search-field-cancel.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_splitviewcontroller_holding_priority src/external/cocotron/tests/appkit-splitviewcontroller-holding-priority.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_tablet_cgevents src/external/cocotron/tests/appkit-tablet-cgevents.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_text_finder_client src/external/cocotron/tests/appkit-text-finder-client.m DISPLAY ARC ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_text_finder_panel src/external/cocotron/tests/appkit-text-finder-panel.m DISPLAY ARC ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_text_finder src/external/cocotron/tests/appkit-text-finder.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_tracking_area_in_visible_rect src/external/cocotron/tests/appkit-tracking-area-in-visible-rect.m WARPS ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_tracking_area_mouse_moved_inside src/external/cocotron/tests/appkit-tracking-area-mouse-moved-inside.m WARPS ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_tracking_area_without_accepts_mouse_moved src/external/cocotron/tests/appkit-tracking-area-without-accepts-mouse-moved.m WARPS ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_viewcontroller_update_view_constraints src/external/cocotron/tests/appkit-viewcontroller-update-view-constraints.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_windows_need_update src/external/cocotron/tests/appkit-windows-need-update.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit Cocoa CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_x11_cursor_hidden_until_moves src/external/cocotron/tests/appkit-x11-cursor-hidden-until-moves.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit ApplicationServices CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_x11_occlusion_requests src/external/cocotron/tests/appkit-x11-occlusion-requests.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_x11_pinch_gesture_dispatch src/external/cocotron/tests/appkit-x11-pinch-gesture-dispatch.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_appkit_x11_window_uncovered src/external/cocotron/tests/appkit-x11-window-uncovered.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_cgevent_source_key_state_polling src/external/cocotron/tests/cgevent-source-key-state-polling.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit ApplicationServices Carbon CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coredata_context_queues src/external/cocotron/tests/coredata-context-queues.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coredata_merge_resolution src/external/cocotron/tests/coredata-merge-resolution.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreData CoreGraphics CoreText QuartzCore sqlite3)
darling_listed_test(cocotron_coredata_store_description src/external/cocotron/tests/coredata-store-description.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coregraphics_bitmap_context_create_with_alpha_fail_loud src/external/cocotron/tests/coregraphics-bitmap-context-create-with-alpha-fail-loud.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coregraphics_cgs_add_windows_to_spaces src/external/cocotron/tests/coregraphics-cgs-add-windows-to-spaces.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreFoundation CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coregraphics_cgs_display_cursor src/external/cocotron/tests/coregraphics-cgs-display-cursor.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coregraphics_logical_size src/external/cocotron/tests/coregraphics-logical-size.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreFoundation CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coregraphics_pdf_color_constants src/external/cocotron/tests/coregraphics-pdf-color-constants.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreFoundation CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coregraphics_reexports_swift_overlay src/external/cocotron/tests/coregraphics-reexports-swift-overlay.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coregraphics_screen_window src/external/cocotron/tests/coregraphics-screen-window.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreFoundation CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coregraphics_sweep_fail_loud src/external/cocotron/tests/coregraphics-sweep-fail-loud.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coretext_font_collection_names src/external/cocotron/tests/coretext-font-collection-names.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreFoundation CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coretext_font_descriptor_languages src/external/cocotron/tests/coretext-font-descriptor-languages.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreFoundation CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coretext_reexports_swift_overlay src/external/cocotron/tests/coretext-reexports-swift-overlay.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coretext_run_draw_decorations src/external/cocotron/tests/coretext-run-draw-decorations.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreFoundation CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_coretext_system_ui_font_grade_fail_loud src/external/cocotron/tests/coretext-system-ui-font-grade-fail-loud.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_quartzcore_display_class src/external/cocotron/tests/quartzcore-display-class.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_quartzcore_display_link_refresh_rate src/external/cocotron/tests/quartzcore-display-link-refresh-rate.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_quartzcore_package_class src/external/cocotron/tests/quartzcore-package-class.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_quartzcore_private_fail_loud src/external/cocotron/tests/quartzcore-private-fail-loud.c DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_quartzcore_state_classes src/external/cocotron/tests/quartzcore-state-classes.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText QuartzCore)
darling_listed_test(cocotron_quartzcore_text_layer_render src/external/cocotron/tests/quartzcore-text-layer-render.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit CoreGraphics CoreText OpenGL QuartzCore)
darling_listed_test(foundation_nsuseractivity src/external/foundation/tests/nsuseractivity.m ARCHS x86_64 i386)
darling_listed_test(foundation_xml_document_callbacks src/external/foundation/tests/xml-document-callbacks.m ARCHS x86_64 i386)
darling_listed_test(foundation_xml_node_weak_load src/external/foundation/tests/xml-node-weak-load.m ARC ARCHS x86_64)
darling_listed_test(accessibility_platform_translation tests/src/accessibility_platform_translation.m DISPLAY ARC ARCHS x86_64 LIBRARIES AppKit)
darling_listed_test(asl_match_newest tests/src/asl_match_newest.c ARCHS x86_64 i386)
darling_listed_test(carbon_menu_strip_appkit tests/src/carbon_menu_strip_appkit.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit Carbon)
darling_listed_test(carbon_menu_strip_click tests/src/carbon_menu_strip_click.c DISPLAY ARCHS x86_64 i386 LIBRARIES Carbon)
darling_listed_test(carbon_nav_sidebar tests/src/carbon_nav_sidebar.m DISPLAY ARCHS x86_64 LIBRARIES Carbon Cocoa)
darling_listed_test(carbon_navigation_create_dialogs tests/src/carbon_navigation_create_dialogs.c DISPLAY ARCHS x86_64 LIBRARIES Carbon)
darling_listed_test(carbon_navigation_custom_area tests/src/carbon_navigation_custom_area.c DISPLAY ARCHS x86_64 LIBRARIES Carbon)
darling_listed_test(carbon_navigation_get_file tests/src/carbon_navigation_get_file.c DISPLAY ARCHS x86_64 LIBRARIES Carbon)
darling_listed_test(carbon_navigation_put_file tests/src/carbon_navigation_put_file.c DISPLAY ARCHS x86_64 LIBRARIES Carbon)
darling_listed_test(carbon_print_dialogs tests/src/carbon_print_dialogs.c DISPLAY ARCHS x86_64 LIBRARIES Carbon)
darling_listed_test(classic_dialog_events tests/src/classic_dialog_events.c DISPLAY ARCHS x86_64 i386 LIBRARIES Carbon)
darling_listed_test(emu_signal_stack_growth tests/src/emu-signal-stack-growth.c ARCHS x86_64)
darling_listed_test(folder_type_constants tests/src/folder_type_constants.c ARCHS x86_64 i386 LIBRARIES CoreServices)
darling_listed_test(hitoolbox_dialog_modal_keys tests/src/hitoolbox_dialog_modal_keys.c DISPLAY ARCHS x86_64 LIBRARIES Carbon)
darling_listed_test(iohid_builtin_devices tests/src/iohid_builtin_devices.c ARCHS x86_64 i386 LIBRARIES CoreFoundation IOKit)
darling_listed_test(iosurface_cross_process_gpu tests/src/iosurface_cross_process_gpu.m DISPLAY ARCHS x86_64 LIBRARIES AppKit CoreFoundation IOSurface OpenGL)
darling_listed_test(libsystem_kernel_host_calls tests/src/libsystem_kernel_host_calls.c ARCHS x86_64 i386)
darling_listed_test(libsystem_kernel_sendfile tests/src/libsystem_kernel_sendfile.c ARCHS x86_64 i386)
darling_listed_test(mach_msg_ool_receive_signal tests/src/mach_msg_ool_receive_signal.c ARCHS x86_64 i386)
darling_listed_test(mach_rpc_inspect_signal tests/src/mach_rpc_inspect_signal.c ARCHS x86_64 i386)
darling_listed_test(mach_vm_other_task tests/src/mach_vm_other_task.c ARCHS x86_64 i386)
darling_listed_test(mobilegestalt_unique_device_id tests/src/mobilegestalt_unique_device_id.m ARCHS x86_64 i386)
darling_listed_test(mouse_button_tracking tests/src/mouse-button-tracking.m DISPLAY ARCHS x86_64 i386 LIBRARIES Cocoa)
darling_listed_test(proc_info_kdebug tests/src/proc-info-kdebug.c ARCHS x86_64 i386)
darling_listed_test(psynch_mutex_contention tests/src/psynch_mutex_contention.c ARCHS x86_64 i386)
darling_listed_test(qd_font_families tests/src/qd_font_families.c DISPLAY ARCHS x86_64 LIBRARIES Carbon)
darling_listed_test(qd_picture_version1 tests/src/qd_picture_version1.c ARCHS x86_64 LIBRARIES ApplicationServices Carbon)
darling_listed_test(qd_text tests/src/qd_text.c ARCHS x86_64 LIBRARIES ApplicationServices Carbon)
darling_listed_test(qd_window_screen_rewrite tests/src/qd_window_screen_rewrite.c DISPLAY ARCHS x86_64 i386 LIBRARIES Carbon)
darling_listed_test(quicklookthumbnailing_placeholder tests/src/quicklookthumbnailing_placeholder.m ARCHS x86_64 i386 LIBRARIES QuickLookThumbnailing UniformTypeIdentifiers)
darling_listed_test(signal_handler_cost tests/src/signal-handler-cost.c ARCHS x86_64 i386)
darling_listed_test(standard_prefpane_general tests/src/standard_prefpane_general.m ARCHS x86_64 LIBRARIES AppKit CoreGraphics CoreServices PreferencePanes)
darling_listed_test(statfs_macos_fstype tests/src/statfs_macos_fstype.c ARCHS x86_64 i386)
darling_listed_test(steam_network tests/src/steam_network.c ARCHS x86_64 i386)
darling_listed_test(thread_fd_usage tests/src/thread_fd_usage.c ARCHS x86_64 i386)
darling_listed_test(usernotifications_bundle_identifier tests/src/usernotifications_bundle_identifier.m ARC ARCHS x86_64 i386 LIBRARIES UserNotifications)
darling_listed_test(usernotifications_remove_pending tests/src/usernotifications_remove_pending.m ARC ARCHS x86_64 i386 LIBRARIES UserNotifications)
darling_listed_test(usernotifications_will_present tests/src/usernotifications_will_present.m DISPLAY ARCHS x86_64 i386 LIBRARIES AppKit UserNotifications)
if (TARGET qd_window_screen_rewrite_x86_64)
	set_property(TARGET qd_window_screen_rewrite_x86_64 APPEND_STRING PROPERTY LINK_FLAGS " -Wl,-sdk_version,10.5")
endif()
if (TARGET qd_window_screen_rewrite_i386)
	set_property(TARGET qd_window_screen_rewrite_i386 APPEND_STRING PROPERTY LINK_FLAGS " -Wl,-sdk_version,10.5")
endif()

# A camera that cannot be started; the test needs neither a camera nor the desktop's services
darling_guest_test(avfoundation_camera_start_failure ARCHS x86_64 i386 arm64 LIBRARIES AVFoundation AVFAudio CoreMedia CoreVideo)

# These tests empty and fill the general pasteboard, which all programs of a session share, so they run one at a time. This is last, after
# all tests of this directory.
get_property(clipboard_tests DIRECTORY PROPERTY TESTS)
foreach (test IN LISTS clipboard_tests)
	if (test MATCHES "^(iigs_scrap|iigs_documents|iigs_launcher|classic_scrap[0-9a-z_]*|classic_foreign_scrap|classic_text_edit|carbon_load_scrap|carbonlib_legacy_calls|pasteboard_interop|pasteboard_nspasteboard_interop|pboard_nodisplay|pdfkit_view_selection|finder_commands|finder_context_menu|uikit_input_text)(_.*)?$")
		set_property(TEST ${test} APPEND PROPERTY RESOURCE_LOCK clipboard)
	endif()
endforeach()
