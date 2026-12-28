# Dynarmic builds with its own compiler settings and needs C++20. Keep its
# dependencies out of the loader, which loads the resulting backend on demand.
set(DYNARMIC_FRONTENDS A64)
set(DYNARMIC_TESTS OFF)
set(DYNARMIC_WARNINGS_AS_ERRORS OFF)
# Dynarmic's no-execute support re-protects the whole reserved code cache twice
# for every block it compiles; translated programs then spend most of their time
# in mprotect (a Qt program reached its first window about 4x slower with it).
set(DYNARMIC_ENABLE_NO_EXECUTE_SUPPORT OFF)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(BUILD_SHARED_LIBS OFF)
# Darling also builds the Mach-O fmt(1) executable. Supply the host fmt
# package so Dynarmic never adds its bundled library under that target name.
find_package(fmt CONFIG REQUIRED)
# Keep imported include directories in their native compiler search order.
set(CMAKE_NO_SYSTEM_FROM_IMPORTED ON)
# The top-level CMakeLists.txt removes -DNDEBUG from the optimised build types to keep the
# assertions of Darling's own code. Dynarmic's debug checks are not such assertions: they verify
# every translated block again (VerificationPass, the argument checks of each IR instruction) and
# take a noticeable share of the time spent translating. Optimised builds of the recompiler and of
# the backend that includes its headers leave them out again.
foreach (lang C CXX)
	foreach (config RELEASE RELWITHDEBINFO MINSIZEREL)
		set(_dynarmic_saved_${lang}_${config} "${CMAKE_${lang}_FLAGS_${config}}")
		string(APPEND CMAKE_${lang}_FLAGS_${config} " -DNDEBUG")
	endforeach()
endforeach()
add_subdirectory("${DYNARMIC_SOURCE_DIR}" dynarmic EXCLUDE_FROM_ALL)
foreach (lang C CXX)
	foreach (config RELEASE RELWITHDEBINFO MINSIZEREL)
		set(CMAKE_${lang}_FLAGS_${config} "${_dynarmic_saved_${lang}_${config}}")
	endforeach()
endforeach()

add_library(darling-dynarmic SHARED darling_dynarmic.cpp)
target_compile_features(darling-dynarmic PRIVATE cxx_std_20)
target_compile_definitions(darling-dynarmic PRIVATE $<$<NOT:$<CONFIG:Debug>>:NDEBUG>)
target_link_libraries(darling-dynarmic PRIVATE dynarmic)
set(backend_exports "${CMAKE_CURRENT_SOURCE_DIR}/darling_dynarmic.map")
# The persistent translation cache only reads files written by the same build: it compares the GNU build ID.
target_link_options(darling-dynarmic PRIVATE "LINKER:--version-script=${backend_exports}" "LINKER:--no-undefined"
	"LINKER:--build-id=sha1")
set_property(TARGET darling-dynarmic APPEND PROPERTY LINK_DEPENDS "${backend_exports}")
install(TARGETS darling-dynarmic DESTINATION libexec/darling/lib)

# Ahead-of-time translations of the arm64 libraries (darling_aot.cpp), made when Darling is installed.
add_executable(darling-aot darling_aot.cpp)
target_compile_features(darling-aot PRIVATE cxx_std_20)
target_include_directories(darling-aot PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/src/external/dyld/src")
target_link_libraries(darling-aot PRIVATE darling-dynarmic)
# The project skips CMake's rpaths: the tool finds the backend next to it.
target_link_options(darling-aot PRIVATE "-Wl,-rpath,\$ORIGIN")
install(TARGETS darling-aot DESTINATION libexec/darling/lib)

add_executable(mldr_dynarmic_test "${CMAKE_SOURCE_DIR}/tests/mldr/dynarmic.c")
target_include_directories(mldr_dynarmic_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(mldr_dynarmic_test PRIVATE -pthread)
target_link_options(mldr_dynarmic_test PRIVATE -pthread)
target_link_libraries(mldr_dynarmic_test PRIVATE darling-dynarmic)
add_test(NAME mldr_dynarmic COMMAND mldr_dynarmic_test)
set_tests_properties(mldr_dynarmic PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-dynarmic>")
add_test(NAME mldr_aot_update COMMAND /bin/bash "${CMAKE_SOURCE_DIR}/tests/mldr/aot_update.sh" $<TARGET_FILE:darling-aot>
	"${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(mldr_aot_update PROPERTIES TIMEOUT 300)
add_test(NAME mldr_aot_store COMMAND /bin/bash "${CMAKE_SOURCE_DIR}/tests/mldr/aot_store.sh" $<TARGET_FILE:darling-aot>
	"${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(mldr_aot_store PROPERTIES TIMEOUT 120)

add_executable(mldr_arm64_vm_test "${CMAKE_SOURCE_DIR}/tests/mldr/arm64_vm.c" emu_arm64_vm.c emu_arm64_blocking.c)
target_include_directories(mldr_arm64_vm_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(mldr_arm64_vm_test PRIVATE -pthread)
target_link_options(mldr_arm64_vm_test PRIVATE -pthread)
target_link_libraries(mldr_arm64_vm_test PRIVATE atomic)
add_test(NAME mldr_arm64_vm COMMAND mldr_arm64_vm_test)

add_library(mldr_arm64_hostlib_fixture SHARED "${CMAKE_SOURCE_DIR}/tests/mldr/arm64_hostlib_fixture.c")
set_target_properties(mldr_arm64_hostlib_fixture PROPERTIES OUTPUT_NAME darling-arm64-hostlib-test SOVERSION 1)
add_executable(mldr_arm64_hostlib_test "${CMAKE_SOURCE_DIR}/tests/mldr/arm64_hostlib.c"
	emu_arm64_hostlib.c emu_arm64_hostcall.c emu_arm64_vm.c emu_arm64_blocking.c emu_arm64_sysv.S ../emu_sysv64_invoke.S)
target_include_directories(mldr_arm64_hostlib_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/.." ${FFMPEG_INCLUDE_DIR})
target_compile_options(mldr_arm64_hostlib_test PRIVATE -pthread)
target_link_options(mldr_arm64_hostlib_test PRIVATE -pthread)
target_link_libraries(mldr_arm64_hostlib_test PRIVATE dl atomic)
add_dependencies(mldr_arm64_hostlib_test mldr_arm64_hostlib_fixture)
add_test(NAME mldr_arm64_hostlib COMMAND mldr_arm64_hostlib_test)
set_tests_properties(mldr_arm64_hostlib PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:mldr_arm64_hostlib_fixture>")

# Every Linux AArch64 system call is handled by emu_arm64.c or described in linux-syscalls.txt, and the generated
# table is current.
find_package(Python3 COMPONENTS Interpreter)
if (Python3_FOUND)
	add_test(NAME mldr_arm64_syscall_table
		COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/linux-syscalls.py" --check --cc "${CMAKE_C_COMPILER}")
endif()
