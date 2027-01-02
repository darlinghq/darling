project(tools)

if (COMPONENT_cli)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli")

	add_darling_executable(sw_vers sw_vers.c)
	add_darling_executable(system_profiler system_profiler.c)
	add_darling_executable(sudo sudo.c)
	# the signature layout is written by the host tool's source: compiled in as a library with CommonCrypto for SHA-256
	add_darling_executable(codesign
		codesign/codesign.c
		codesign/signature.c
		codesign/bundle.c
		codesign/certificate.c
		codesign/rules.c
		../buildtools/adhoc-sign.c
		entitlements/entitlements-der.c
		entitlements/entitlements-plist.c)
	target_compile_definitions(codesign PRIVATE ADHOC_SIGN_LIBRARY)
	add_darling_executable(dsmemberutil dsmemberutil.c)
	add_darling_executable(softwareupdate softwareupdate.c)
	add_darling_executable(spctl spctl.c)
	add_darling_executable(darpath darpath.c darpath-map.c)
	add_darling_executable(derq derq.c entitlements/entitlements-der.c entitlements/entitlements-plist.c)

	install(TARGETS sw_vers sudo codesign dsmemberutil darpath derq DESTINATION libexec/darling/usr/bin)
	install(TARGETS softwareupdate spctl system_profiler DESTINATION libexec/darling/usr/sbin)

	target_link_libraries(sw_vers CoreFoundation)
	target_link_libraries(system_profiler CoreFoundation IOKit)
	target_link_libraries(derq CoreFoundation)
	target_link_libraries(codesign CoreFoundation Security)
endif()

if (COMPONENT_gui)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "gui")

	add_darling_executable(open open.m)
	# darling/commpage_caps.h, for LSUnsupportedReason.h
	target_include_directories(open PRIVATE ${CMAKE_SOURCE_DIR}/src/external/xnu/darling/include)
	target_link_libraries(open CoreServices Foundation AppKit)
	install(TARGETS open DESTINATION libexec/darling/usr/bin)

	# libdarlinguidebug and darling-uidebug: an inspector for AppKit applications, for developers
	if (DARLING_BUILD_UIDEBUG)
		add_subdirectory(darling-uidebug)
	endif()
endif()
