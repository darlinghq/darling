project(_LocationEssentials)

# macOS 26 moved CLLocation, CLFloor, CLLocationSourceInformation and the coordinate functions and
# accuracy constants out of CoreLocation into this framework, which CoreLocation re-exports (the SDK's
# _LocationEssentials.tbd lists them, with $ld$previous entries naming CoreLocation). Images linked
# against _LocationEssentials directly bind these names here. The headers stay CoreLocation's.
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_framework(_LocationEssentials
    FAT
    CURRENT_VERSION
    VERSION "A"

    SOURCES
        src/CLLocation.m

    DEPENDENCIES
        system
        objc
        Foundation
)
target_include_directories(_LocationEssentials PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../include)

# Guest regression test, run by ctest in a prefix: ctest -R _LocationEssentials
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(_LocationEssentials_test "${CMAKE_SOURCE_DIR}/tests/src/locationessentials.m")
	target_include_directories(_LocationEssentials_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../include)
	# CoreLocation only: CLLocation must resolve through its re-export of _LocationEssentials.
	target_link_libraries(_LocationEssentials_test system objc Foundation CoreLocation)
	add_test(NAME _LocationEssentials COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:_LocationEssentials_test>)
	set_tests_properties(_LocationEssentials PROPERTIES TIMEOUT 60)
endif()
