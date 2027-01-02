# The Mach-O headers of cctools-port for code that runs on Linux. Its foreign directory has the Apple
# headers they include, but also a stdio.h and others, so it is searched after the system's.
# The paths are relative to this file because a cross build also uses it from a generated project.
get_filename_component(cctools_dir "${CMAKE_CURRENT_LIST_DIR}/../external/cctools-port/cctools" ABSOLUTE)

add_library(cctools_host_headers INTERFACE)
target_include_directories(cctools_host_headers INTERFACE ${cctools_dir}/include)
target_compile_options(cctools_host_headers INTERFACE "SHELL:-idirafter ${cctools_dir}/include/foreign")
if (CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
	target_compile_definitions(cctools_host_headers INTERFACE __arm64__)
endif()
