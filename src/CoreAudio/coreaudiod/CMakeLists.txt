project(coreaudiod)

# The audio service that the CoreAudio of simulator runtimes looks up on the host; see PROTOCOL.md
add_darling_executable(coreaudiod
	main.c
	objects.c
	engine.c
)
target_link_libraries(coreaudiod CoreAudio CoreFoundation)

install(TARGETS coreaudiod DESTINATION libexec/darling/usr/sbin)
install(FILES com.apple.audio.coreaudiod.plist DESTINATION libexec/darling/System/Library/LaunchDaemons)
