project(HostBrowser)

# Host Browser.app is the application that opens http and https URLs: it hands them to the host's desktop
# through LaunchServices, so that a program that opens web pages with the default browser application gets
# the host's browser. It needs AppKit, so it is built with the GUI.
if (NOT COMPONENT_gui)
	return()
endif()

add_compile_options(-nostdinc)

add_darling_executable(HostBrowser main.m)
set_source_files_properties(main.m PROPERTIES COMPILE_FLAGS -fobjc-arc)
target_link_libraries(HostBrowser AppKit Foundation objc)
set_target_properties(HostBrowser PROPERTIES OUTPUT_NAME "Host Browser")

set(HostBrowser_contents "libexec/darling/System/Library/CoreServices/Host Browser.app/Contents")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/PkgInfo "APPL????")

install(TARGETS HostBrowser DESTINATION ${HostBrowser_contents}/MacOS COMPONENT gui)
install(FILES Info.plist ${CMAKE_CURRENT_BINARY_DIR}/PkgInfo DESTINATION ${HostBrowser_contents} COMPONENT gui)
