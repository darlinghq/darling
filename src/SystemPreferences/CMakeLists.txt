project(SystemPreferences)

# System Preferences.app hosts the .prefPane bundles of /System/Library/PreferencePanes,
# /Library/PreferencePanes and ~/Library/PreferencePanes (through PreferencePanes.framework),
# opens .prefPane documents and handles x-apple.systempreferences: URLs.
if (NOT COMPONENT_gui)
	return()
endif()

add_compile_options(-nostdinc)

set(preferences_sources
	main.m
	SPAppDelegate.m
	SPArchitecture.c
	SPGridView.m
	SPPane.m
	SPPaneCatalog.m
	SPRelaunch.m
	SPWindowController.m
)
if ("i386" IN_LIST DARLING_ARCHS)
	# ARCHS also records the 32-bit executable in fat-executables.txt for CI staging.
	# i386 uses the same SDK setting as the 64-bit slices for AppKit's appearance.
	add_darling_executable(SystemPreferences ARCHS ${DARLING_ARCHS} SOURCES ${preferences_sources})
	_darling_fat_header_dependencies(SystemPreferences)
else ()
	add_darling_executable(SystemPreferences ${preferences_sources})
endif ()
target_include_directories(SystemPreferences PRIVATE "${CMAKE_SOURCE_DIR}/src/external/xnu/darling/include")
target_link_libraries(SystemPreferences AppKit Foundation PreferencePanes objc)
set_target_properties(SystemPreferences PROPERTIES OUTPUT_NAME "System Preferences")

if (DARLING_PPC)
	include("${CMAKE_CURRENT_SOURCE_DIR}/PPC.cmake")
	set(sp_ppc_mirror "${CMAKE_CURRENT_BINARY_DIR}/ppc-mirror")
	set(sp_ppc_sources ${preferences_sources})
	list(TRANSFORM sp_ppc_sources PREPEND "${sp_ppc_mirror}/")
	darling_ppc_mirror(system_preferences_ppc_mirror "${CMAKE_CURRENT_SOURCE_DIR}" "${sp_ppc_mirror}"
		BYPRODUCTS ${sp_ppc_sources})
	target_compile_definitions(SystemPreferences PRIVATE SP_PPC_SLICE=1)
	# Keep the ppc deployment target and startup object, but record the same
	# SDK as the other slices so AppKit uses the same appearance and sizing.
	sp_ppc_image(SystemPreferences SOURCES ${sp_ppc_sources}
		COMPILE_DEPENDS "${sp_ppc_mirror}.stamp"
		START_FILE crt1.10.5 LINK_OPTIONS -sdk_version ${CMAKE_OSX_DEPLOYMENT_TARGET})
	add_dependencies(SystemPreferences_ppc system_preferences_ppc_mirror)
	darling_ppc_merge(SystemPreferences SystemPreferences)
endif ()

set(SystemPreferences_contents "libexec/darling/Applications/System Preferences.app/Contents")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/PkgInfo "APPL????")

# The icon: the .iconset becomes an .icns, as iconutil does in Xcode builds
set(SystemPreferences_icns ${CMAKE_CURRENT_BINARY_DIR}/PrefApp.icns)
file(GLOB SystemPreferences_icon_images ${CMAKE_CURRENT_SOURCE_DIR}/PrefApp.iconset/*.png)
add_custom_command(OUTPUT ${SystemPreferences_icns}
	COMMAND $<TARGET_FILE:iconset2icns> ${CMAKE_CURRENT_SOURCE_DIR}/PrefApp.iconset ${SystemPreferences_icns}
	DEPENDS ${SystemPreferences_icon_images}
	COMMENT "Creating PrefApp.icns")
add_custom_target(SystemPreferences_icons ALL DEPENDS ${SystemPreferences_icns})
add_dependencies(SystemPreferences_icons iconset2icns)
add_dependencies(SystemPreferences SystemPreferences_icons)

install(TARGETS SystemPreferences DESTINATION ${SystemPreferences_contents}/MacOS COMPONENT gui)
install(FILES Info.plist ${CMAKE_CURRENT_BINARY_DIR}/PkgInfo DESTINATION ${SystemPreferences_contents} COMPONENT gui)
install(FILES ${SystemPreferences_icns} NSPrefPaneGroups.plist DESTINATION ${SystemPreferences_contents}/Resources COMPONENT gui)

darling_install_gui_desktop_entry(org.darlinghq.Darling.SystemPreferences)
