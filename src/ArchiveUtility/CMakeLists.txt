project(ArchiveUtility)

# Archive Utility.app compresses the items the Finder hands it (with ditto) and expands the archives LaunchServices hands it (it declares their types in its Info.plist): a
# double-click on an archive in a file manager opens it here, as on macOS. It uses XADMaster, the library behind unar,
# and needs AppKit, so it is built with the GUI.
if (NOT COMPONENT_gui)
	return()
endif()

add_compile_options(-nostdinc)

set(ArchiveUtility_sources
	main.m
	AUAppDelegate.m
	AUCompressor.m
	AUExpander.m
	AUProgressWindowController.m
)
add_darling_executable(ArchiveUtility ${ArchiveUtility_sources})
set_source_files_properties(${ArchiveUtility_sources} PROPERTIES COMPILE_FLAGS -fobjc-arc)
target_include_directories(ArchiveUtility PRIVATE ${CMAKE_SOURCE_DIR}/src/external/unar/XADMaster)
target_link_libraries(ArchiveUtility XADMaster AppKit Foundation objc)

set(ArchiveUtility_contents "libexec/darling/System/Library/CoreServices/Archive Utility.app/Contents")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/PkgInfo "APPL????")

# The icon: the .iconset becomes an .icns, as iconutil does in Xcode builds
set(ArchiveUtility_icns ${CMAKE_CURRENT_BINARY_DIR}/ArchiveUtility.icns)
file(GLOB ArchiveUtility_icon_images ${CMAKE_CURRENT_SOURCE_DIR}/ArchiveUtility.iconset/*.png)
add_custom_command(OUTPUT ${ArchiveUtility_icns}
	COMMAND $<TARGET_FILE:iconset2icns> ${CMAKE_CURRENT_SOURCE_DIR}/ArchiveUtility.iconset ${ArchiveUtility_icns}
	DEPENDS ${ArchiveUtility_icon_images}
	COMMENT "Creating ArchiveUtility.icns")
add_custom_target(ArchiveUtility_icons ALL DEPENDS ${ArchiveUtility_icns})
add_dependencies(ArchiveUtility_icons iconset2icns)
add_dependencies(ArchiveUtility ArchiveUtility_icons)

install(TARGETS ArchiveUtility DESTINATION "${ArchiveUtility_contents}/MacOS" COMPONENT gui)
install(FILES Info.plist ${CMAKE_CURRENT_BINARY_DIR}/PkgInfo DESTINATION "${ArchiveUtility_contents}" COMPONENT gui)
install(FILES ${ArchiveUtility_icns} DESTINATION "${ArchiveUtility_contents}/Resources" COMPONENT gui)
