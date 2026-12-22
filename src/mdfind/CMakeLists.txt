project(mdfind)

add_darling_executable(mdfind
	mdfind.c
	platform.c
)

target_link_libraries(mdfind CoreFoundation)

install(TARGETS mdfind DESTINATION libexec/darling/usr/bin)
