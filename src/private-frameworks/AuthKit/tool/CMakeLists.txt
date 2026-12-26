project(darling-appleid)

include(darling_exe)

# Darling's own program; macOS has no counterpart. It shares the client for the anisette server with the framework by
# compiling the same source file, and does not link the framework.
add_darling_executable(darling-appleid
	main.m
	DAIAppleServices.m
	DAICommand.m
	DAICrypto.m
	DAIError.m
	DAIIdentityStore.m
	DAIProvisioner.m
	DAISignIn.m
	DAISRPClient.m
	DAITerminal.m
	DAITransport.m
	DAIXcodeAccount.m
	../src/DarlingAnisetteClient.m
)

# The headers of the LibreSSL that is linked below (crypto46), and not those in the SDK
target_include_directories(darling-appleid BEFORE PRIVATE
	../src
	${CMAKE_SOURCE_DIR}/src/external/libressl-3.3.6/include
)
# Security and CoreFoundation for the keychain items and the preferences that make the account visible to the developer tools.
target_link_libraries(darling-appleid system objc Foundation CoreFoundation CFNetwork Security curl crypto46)

install(TARGETS darling-appleid DESTINATION libexec/darling/usr/bin COMPONENT cli)
