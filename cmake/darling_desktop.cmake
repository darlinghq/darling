# Copyright (C) 2026 Lubos Dolezel

function(darling_install_gui_desktop_entry desktop_id)
	set(launcher "${CMAKE_INSTALL_FULL_BINDIR}/darling")
	if (launcher MATCHES "[^ -~]|=")
		message(FATAL_ERROR "The installed Darling launcher path cannot be represented in a desktop entry")
	endif()

	# Exec quoting is applied after desktop-entry string unescaping.
	string(REPLACE "\\" "\\\\" exec_launcher "${launcher}")
	foreach(character "\"" "`" "$")
		string(REPLACE "${character}" "\\${character}" exec_launcher "${exec_launcher}")
	endforeach()
	string(REPLACE "\\" "\\\\" exec_launcher "${exec_launcher}")
	string(REPLACE "%" "%%" exec_launcher "${exec_launcher}")
	set(DARLING_DESKTOP_EXEC "env -u DPREFIX -u DARLING_PROFILE \"${exec_launcher}\"")

	configure_file(linux/${desktop_id}.desktop.in ${desktop_id}.desktop @ONLY)
	install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${desktop_id}.desktop" DESTINATION share/applications COMPONENT gui)

	if (ARGC GREATER 1)
		set(iconset "${ARGV1}")
		foreach(size 16 32 128 256 512)
			install(FILES "${iconset}/icon_${size}x${size}.png"
				DESTINATION share/icons/hicolor/${size}x${size}/apps RENAME "${desktop_id}.png" COMPONENT gui)
		endforeach()
	endif()
endfunction()
