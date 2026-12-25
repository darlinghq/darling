project(darling-appleid)

include(darling_exe)

# Darling's own program; macOS has no counterpart. It shares the client for the anisette server with the framework by
# compiling the same source file, and does not link the framework.
add_darling_executable(darling-appleid
	main.m
	DAIAppleServices.m
	DAICommand.m
	DAIError.m
	DAIIdentityStore.m
	DAIProvisioner.m
	DAITerminal.m
	DAITransport.m
	../src/DarlingAnisetteClient.m
)

target_include_directories(darling-appleid PRIVATE ../src)
target_link_libraries(darling-appleid system objc Foundation CFNetwork curl)

install(TARGETS darling-appleid DESTINATION libexec/darling/usr/bin COMPONENT cli)
