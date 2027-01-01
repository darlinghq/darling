set(CarbonCore_SRCS
	Aliases.cpp
	AVLTree.cpp
	CoreEndian.cpp
	Multiprocessing.cpp
	Threads.cpp
	TextUtils.cpp
	PLStringFuncs.c
	StringCompare.cpp
	MacMemory.cpp
	MacRecordHeap.c
	InterruptLevel.c
	Collections.cpp
	LegacyText.cpp
	MixedModeCallable.c
	MacLocales.cpp
	UnicodeUtilities.cpp
	Script.cpp
	ScriptTokenize.cpp
	UnicodeConverter.cpp
	Gestalt.cpp
	CodeFragments.cpp
	FileManager.cpp
	FileManagerHFS.cpp
	FileManagerParameterBlocks.cpp
	FileManagerSecurity.cpp
	FileManagerVolumes.cpp
	FileManagerVolumeOperations.cpp
	FileManagerFileOperations.cpp
	FileManagerWork.cpp
	Folders.cpp
	DateTimeUtils.cpp
	DateTimeStrings.cpp
	NumberFormat.cpp
	FixMath.cpp
	MathLib.cpp
	ToolUtils.cpp
	OSUtils.cpp
	Math64.cpp
	DriverSynchronization.cpp
	DriverServices.cpp
	Components.cpp
	Timer.cpp
	TextCommon.cpp
	TextEncodingConverter.cpp
	TextEncodingSniffer.cpp
	ComponentManager.cpp
	Files.cpp
	Resources.cpp
	ResourcesImpl.cpp
	MacErrors.cpp
	UserBreak.cpp
	Debugging.cpp
	CoreServicesPriv.cpp
	BackupCore.c
	Seed.c
	MachineExceptions.c
	LowMem.c
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "945.0.0")

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(CarbonCore
	BASE_PATH ${coreservices_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "../../include/CarbonCore"
)

add_framework(CarbonCore
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "CoreServices"

	SOURCES 
		${CarbonCore_SRCS}
	RESOURCES
		Info.plist Info.plist
	
	DEPENDENCIES
		CoreFoundation
		Foundation
		system
		cxx
		icucore
		iconv
)
# the attributes of a mounted floppy image (floppy_tracks.h)
target_include_directories(CarbonCore PRIVATE ${CMAKE_SOURCE_DIR}/src/external/darling-dmg/include)

if (ENABLE_TESTS AND "i386" IN_LIST DARLING_ARCHS)
	add_darling_executable(carboncore_classic_alias_test ARCHS i386 SOURCES
		${CMAKE_SOURCE_DIR}/tests/src/carboncore_classic_alias.c)
	target_link_libraries(carboncore_classic_alias_test CarbonCore)
	add_darling_executable(carboncore_text_date_test ARCHS i386 SOURCES
		${CMAKE_SOURCE_DIR}/tests/src/carboncore_text_date.c)
	target_link_libraries(carboncore_text_date_test CarbonCore)
endif()

# The parameter block of component requests, calls from several threads and calls during exit(), on every Intel slice that is built
if (ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif ()
		foreach (test IN ITEMS carboncore_component_parameters carboncore_component_parallel_calls carboncore_component_exit)
			set(component_test ${test}_${arch})
			add_darling_executable(${component_test} ARCHS ${arch} SOURCES
				${CMAKE_SOURCE_DIR}/tests/src/${test}.c)
			target_link_libraries(${component_test} CarbonCore)
			add_test(NAME ${component_test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${component_test}>)
			set_tests_properties(${component_test} PROPERTIES TIMEOUT 90)
		endforeach ()
		# The Resource, File and Memory Managers, through CoreServices as programs use them
		foreach (test IN ITEMS carboncore_named_resource_case.c carboncore_get_res_info.c carboncore_create_resource_file.c resource_manager_lookup_errors.c resource_manager_written_on_close.c script_manager_64bit.c resource_manager_null_name.c file_manager_finder_info.c macmemory_operator_new.cpp)
			get_filename_component(manager_test ${test} NAME_WE)
			set(manager_test ${manager_test}_${arch})
			add_darling_executable(${manager_test} ARCHS ${arch} SOURCES ${CMAKE_SOURCE_DIR}/tests/src/${test})
			target_link_libraries(${manager_test} CoreServices)
			add_test(NAME ${manager_test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${manager_test}>)
			set_tests_properties(${manager_test} PROPERTIES TIMEOUT 90)
		endforeach ()
		target_link_libraries(macmemory_operator_new_${arch} cxx)
	endforeach ()
endif ()

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): the same sources, built with the GCC cross toolchain
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	darling_ppc_library(CarbonCore
		# CFMLoaderHook.c: the registration hook of GetSharedLibrary and FindSymbol, in this slice only
		SOURCES ${CarbonCore_SRCS} CFMLoaderHook.c
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES "${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			${CMAKE_SOURCE_DIR}/src/external/darling-dmg/include
		DEFINITIONS -DU_SHOW_CPLUSPLUS_API=1
		# as the other slices: C++ exceptions (the resource file parser) and run-time type information
		COMPILE_OPTIONS -std=gnu++17 -fexceptions -frtti
		OUTPUT_NAME CarbonCore
		INSTALL_NAME /System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/Versions/A/CarbonCore
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system launch system_notify system_asl system_dnssd system_kernel system_c system_malloc
			system_pthread platform system_dyld compiler_rt macho keymgr unwind system_m system_blocks system_info
			system_coreservices CoreFoundation cxx icucore iconv
			# the unwinder of Mac OS X 10.5's link (_Unwind_Resume)
			gcc_s_1
		STATIC_LIBGCC)
	add_dependencies(CarbonCore_ppc cf_ppc_mirror)
	darling_ppc_merge(CarbonCore CarbonCore)
endif ()
