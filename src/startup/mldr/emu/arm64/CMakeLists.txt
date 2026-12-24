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
add_subdirectory("${DYNARMIC_SOURCE_DIR}" dynarmic EXCLUDE_FROM_ALL)
# The top-level CMakeLists.txt drops -DNDEBUG to keep assertions. Dynarmic's assertions do not depend on it; what
# NDEBUG turns off there is an IR verification pass that runs on every block it translates.
target_compile_definitions(dynarmic PRIVATE NDEBUG)

add_library(darling-dynarmic SHARED darling_dynarmic.cpp)
target_compile_features(darling-dynarmic PRIVATE cxx_std_20)
target_link_libraries(darling-dynarmic PRIVATE dynarmic)
set(backend_exports "${CMAKE_CURRENT_SOURCE_DIR}/darling_dynarmic.map")
target_link_options(darling-dynarmic PRIVATE "LINKER:--version-script=${backend_exports}" "LINKER:--no-undefined")
set_property(TARGET darling-dynarmic APPEND PROPERTY LINK_DEPENDS "${backend_exports}")
install(TARGETS darling-dynarmic DESTINATION libexec/darling/lib)

add_executable(mldr_dynarmic_test "${CMAKE_SOURCE_DIR}/tests/mldr/dynarmic.c")
target_include_directories(mldr_dynarmic_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(mldr_dynarmic_test PRIVATE -pthread)
target_link_options(mldr_dynarmic_test PRIVATE -pthread)
target_link_libraries(mldr_dynarmic_test PRIVATE darling-dynarmic)
add_test(NAME mldr_dynarmic COMMAND mldr_dynarmic_test)
set_tests_properties(mldr_dynarmic PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-dynarmic>")

add_executable(mldr_arm64_vm_test "${CMAKE_SOURCE_DIR}/tests/mldr/arm64_vm.c" emu_arm64_vm.c)
target_include_directories(mldr_arm64_vm_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(mldr_arm64_vm_test PRIVATE -pthread)
target_link_options(mldr_arm64_vm_test PRIVATE -pthread)
target_link_libraries(mldr_arm64_vm_test PRIVATE atomic)
add_test(NAME mldr_arm64_vm COMMAND mldr_arm64_vm_test)

add_library(mldr_arm64_hostlib_fixture SHARED "${CMAKE_SOURCE_DIR}/tests/mldr/arm64_hostlib_fixture.c")
set_target_properties(mldr_arm64_hostlib_fixture PROPERTIES OUTPUT_NAME darling-arm64-hostlib-test SOVERSION 1)
add_executable(mldr_arm64_hostlib_test "${CMAKE_SOURCE_DIR}/tests/mldr/arm64_hostlib.c"
	emu_arm64_hostlib.c emu_arm64_hostcall.c emu_arm64_vm.c emu_arm64_sysv.S ../emu_sysv64_invoke.S)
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
