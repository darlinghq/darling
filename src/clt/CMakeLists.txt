project(clt)

set(CLT_ROOT libexec/darling/Library/Developer/DarlingCLT)

install(DIRECTORY DESTINATION ${CLT_ROOT})

add_definitions(-DDEBUG)

add_darling_executable(xcrun_clt xcrun.c)
set_target_properties(xcrun_clt PROPERTIES OUTPUT_NAME xcrun)
install(TARGETS xcrun_clt DESTINATION ${CLT_ROOT}/usr/bin)

# SourceKit where a Mac's toolchain has it (usr/lib of the developer dir): forwards to the host's Linux
# libsourcekitdInProc.so (sourcekitd/sourcekitd.c). The framework is x86_64 only, because sourcekitd.c forwards
# on x86_64 only (the host's library has one calling convention; Xcode's own framework is arm64 only, and a
# build for an arm64 host runs arm64 slices). DARLING_LIB_ARCHS keeps the other slices from being built, so
# the `#error` in the file is not reached; on a build without an x86_64 slice there is no framework at all
# (nothing to install, rather than a skipped target).
if ("x86_64" IN_LIST DARLING_ARCHS)
	set(DARLING_LIB_ARCHS x86_64)
	add_framework(sourcekitdInProc
		CURRENT_VERSION
		VERSION "A"
		PARENT_DIR "/Library/Developer/DarlingCLT/usr/lib"
		SOURCES sourcekitd/sourcekitd.c
		DEPENDENCIES system
	)
	target_include_directories(sourcekitdInProc PRIVATE ${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls)
endif()
