project(KeyboardSetupAssistant)

# KeyboardSetupAssistant.app is where macOS asks the user to identify a keyboard. In Darling the keyboard
# belongs to the host, so the application only says so. Programs find it by its bundle identifier, and
# programs made with Qt stop at start when there is no such application. It needs AppKit, so it is built
# with the GUI.
if (NOT COMPONENT_gui)
	return()
endif()

add_compile_options(-nostdinc)

add_darling_executable(KeyboardSetupAssistant main.m)
target_link_libraries(KeyboardSetupAssistant AppKit Foundation objc)

set(KeyboardSetupAssistant_contents "libexec/darling/System/Library/CoreServices/KeyboardSetupAssistant.app/Contents")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/PkgInfo "APPL????")

install(TARGETS KeyboardSetupAssistant DESTINATION ${KeyboardSetupAssistant_contents}/MacOS COMPONENT gui)
install(FILES Info.plist ${CMAKE_CURRENT_BINARY_DIR}/PkgInfo DESTINATION ${KeyboardSetupAssistant_contents} COMPONENT gui)
