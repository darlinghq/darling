project(mdfind)

add_darling_executable(mdfind
	mdfind.c
	platform.c
)

target_link_libraries(mdfind CoreFoundation)

install(TARGETS mdfind DESTINATION libexec/darling/usr/bin)

# the walking and argument handling, built for the host with a stand-in for CoreFoundation
add_test(NAME mdfind_host COMMAND sh ${CMAKE_SOURCE_DIR}/tests/mdfind-host.sh)
