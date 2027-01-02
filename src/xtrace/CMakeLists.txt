project(xtrace)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fno-exceptions -fno-rtti -std=c++11")

add_definitions(-nostdinc -fvisibility=hidden)

include_directories(
	${CMAKE_CURRENT_SOURCE_DIR}/include
)

set(xtrace_sources
	xtracelib.cpp
	trampoline.S
	mach_trace.cpp
	bsd_trace.cpp
	mig_trace.cpp
	tls.cpp
	memory.cpp
	lock.cpp
	posix_spawn_args.cpp
	string.cpp
)

# The hooks are implemented for the Intel architectures, and for PPC (below).
darling_archs(xtrace_archs FAMILY x86)
if (xtrace_archs)
	set(DYLIB_INSTALL_NAME "/usr/lib/darling/libxtrace.dylib")
	set(DARLING_LIB_ARCHS ${xtrace_archs})
	add_darling_library(xtracelib SHARED ${xtrace_sources})
	unset(DARLING_LIB_ARCHS)
	set_target_properties(xtracelib PROPERTIES OUTPUT_NAME "xtrace")
	target_link_libraries(xtracelib system)

	install(TARGETS xtracelib DESTINATION libexec/darling/usr/lib/darling)
	install(FILES xtrace DESTINATION libexec/darling/usr/bin
	    PERMISSIONS
	    OWNER_READ OWNER_WRITE OWNER_EXECUTE
	    GROUP_READ GROUP_EXECUTE
	    WORLD_READ WORLD_EXECUTE
	)
endif (xtrace_archs)

# The PPC slice, for the programs that run on the PowerPC interpreter: the classic Mac OS launcher (LaunchCFMApp) among them.
if (DARLING_PPC)
	# GCC compiles this slice, and needs the gaps of the tables filled (expand-designators.py)
	set(xtrace_ppc_sources ${xtrace_sources})
	foreach (table bsd_trace mach_trace)
		set(expanded "${CMAKE_CURRENT_BINARY_DIR}/ppc-src/${table}.cpp")
		add_custom_command(OUTPUT "${expanded}"
			COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/ppc-src"
			COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/expand-designators.py"
				"${CMAKE_CURRENT_SOURCE_DIR}/${table}.cpp" "${expanded}"
			DEPENDS expand-designators.py ${table}.cpp
			VERBATIM)
		list(REMOVE_ITEM xtrace_ppc_sources ${table}.cpp)
		list(APPEND xtrace_ppc_sources "${expanded}")
	endforeach ()

	darling_ppc_library(xtrace
		SOURCES ${xtrace_ppc_sources}
		# quoted includes only (the generated sources are elsewhere): <string.h> must stay the system's
		COMPILE_OPTIONS -iquote "${CMAKE_CURRENT_SOURCE_DIR}" -fvisibility=hidden -fno-exceptions -fno-rtti -std=gnu++11
		OUTPUT_NAME libxtrace.dylib
		INSTALL_NAME /usr/lib/darling/libxtrace.dylib
		LIBRARIES system
		STATIC_LIBGCC)

	if (xtrace_archs)
		darling_ppc_merge(xtracelib xtrace)
	else ()
		# no Intel slices to add it to
		install(PROGRAMS "$<TARGET_PROPERTY:xtrace_ppc,PPC_FILE>" DESTINATION libexec/darling/usr/lib/darling)
		install(PROGRAMS xtrace DESTINATION libexec/darling/usr/bin)
	endif ()
endif ()
