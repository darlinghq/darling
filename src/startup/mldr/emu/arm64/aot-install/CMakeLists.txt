# Copyright (C) 2026 Lubos Dolezel
#
# Installation step: darling-aot translates the arm64 libraries just installed, so that programs start without
# translating them (see tests/mldr/dynarmic.md, "Ahead-of-time translations"). This directory is added last, so that
# the step runs after every library is in place. -DDARLING_ARM64_AOT_INSTALL=OFF skips it; darling-aot can be run by
# hand later.

option(DARLING_ARM64_AOT_INSTALL "Translate the arm64 libraries ahead of time when installing" ON)

if (DARLING_ARM64_AOT_INSTALL)
	install(CODE "
		set(_darling_root \"\$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/libexec/darling\")
		message(STATUS \"Translating the arm64 libraries ahead of time\")
		execute_process(COMMAND \"\${_darling_root}/lib/darling-aot\" \"\${_darling_root}\"
			RESULT_VARIABLE _darling_aot_result OUTPUT_VARIABLE _darling_aot_output ERROR_VARIABLE _darling_aot_output)
		if (NOT _darling_aot_result STREQUAL \"0\")
			message(WARNING \"darling-aot failed (\${_darling_aot_result}); arm64 programs translate as they run:\\n\${_darling_aot_output}\")
		else()
			message(STATUS \"\${_darling_aot_output}\")
		endif()
	")
endif()
