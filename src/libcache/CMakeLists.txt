project(cache)

set(DYLIB_INSTALL_NAME "/usr/lib/system/libcache.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "83.0.0")

include_directories(include)

add_circular(libcache FAT
	SOURCES
		src/cache.c
	SIBLINGS
		system_c
		system_dyld
		system_malloc
		platform
		system_kernel
)
set_target_properties(libcache PROPERTIES OUTPUT_NAME "cache")
install(TARGETS libcache DESTINATION libexec/darling/usr/lib/system)

# Guest regression test, run by ctest in a prefix: ctest -R libcache
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(libcache_test "${CMAKE_SOURCE_DIR}/tests/src/libcache.c")
	target_include_directories(libcache_test PRIVATE include)
	add_test(NAME libcache COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:libcache_test>)
	set_tests_properties(libcache PROPERTIES TIMEOUT 60)
endif()
