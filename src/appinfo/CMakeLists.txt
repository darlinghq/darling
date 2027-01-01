project(darling-appinfo)

# Host-side bundle introspection: what an .app bundle says about itself (identity, executable, icon
# and the architectures the executable carries), so that a launcher does not have to parse a property
# list and a Mach-O header itself. It reads only, needs no prefix and no container, and runs on
# Linux, not in the guest.
install(PROGRAMS darling-appinfo DESTINATION ${CMAKE_INSTALL_BINDIR})

find_package(Python3 QUIET COMPONENTS Interpreter)
if (Python3_Interpreter_FOUND)
	add_test(NAME darling_appinfo
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/darling-appinfo.py
			${CMAKE_CURRENT_SOURCE_DIR}/darling-appinfo)
endif()
