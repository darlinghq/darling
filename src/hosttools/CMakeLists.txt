project(hosttools)

option(DARLING_COREDUMP_SANITIZE "Enable/disable ASAN and UBSAN in darling-coredump" OFF)

add_executable(darling-coredump
	src/coredump/main.cpp
)

target_compile_options(darling-coredump PRIVATE
	-std=c++17
)

target_include_directories(darling-coredump PRIVATE
	include

	# TEMPORARY
	# this set of includes should probably be moved out because we probably want to be able to use Mach-O headers
	# in non-Darling compilation environments more often. by non-Darling, i mean when compiling directly for Linux
	# as we do in mldr and now here.
	../startup/mldr/include
)

install(TARGETS darling-coredump DESTINATION ${CMAKE_INSTALL_BINDIR})

find_package(PkgConfig REQUIRED)
pkg_check_modules(DBUS1 REQUIRED dbus-1)

add_executable(corebluetooth_wire_test
	tests/corebluetooth_wire.cpp
	../frameworks/CoreBluetooth/src/bluez_wire.cpp
	../libdarlingdbus/darling_dbus.c
)

set_target_properties(corebluetooth_wire_test PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)

target_include_directories(corebluetooth_wire_test PRIVATE
	../frameworks/CoreBluetooth/src
	../libdarlingdbus/include
	${DBUS1_INCLUDE_DIRS}
)

target_link_directories(corebluetooth_wire_test PRIVATE ${DBUS1_LIBRARY_DIRS})
target_link_libraries(corebluetooth_wire_test PRIVATE ${DBUS1_LIBRARIES} ${CMAKE_DL_LIBS})

add_test(NAME corebluetooth_wire COMMAND corebluetooth_wire_test)

if (DARLING_COREDUMP_SANITIZE)
	target_compile_options(darling-coredump PRIVATE
		-fsanitize=address,undefined
		-fsanitize-recover=all
		-fno-omit-frame-pointer
		-g
		-Og
	)
	target_link_options(darling-coredump PRIVATE
		-fsanitize=address,undefined
		-fsanitize-recover=all
	)
endif()

add_executable(localauthentication_request_test
	${CMAKE_SOURCE_DIR}/tests/src/localauthentication_request.c
	../localauthentication-agent/LARequest.c)
target_include_directories(localauthentication_request_test PRIVATE
	../localauthentication-agent
	../frameworks/LocalAuthentication/include)
add_test(NAME localauthentication_request COMMAND localauthentication_request_test)
