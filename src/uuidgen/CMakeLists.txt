project(uuidgen)

add_darling_executable(uuidgen
	uuidgen.c
)

install(TARGETS uuidgen DESTINATION libexec/darling/usr/bin)
