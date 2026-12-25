project(LocalAuthenticationCredentialServices)

remove_sdk_framework(LocalAuthenticationCredentialServices
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "2005.160.7")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(LocalAuthenticationCredentialServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/LocalAuthenticationCredentialServices"
	PRIVATE
)

add_framework(LocalAuthenticationCredentialServices
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/LocalAuthenticationCredentialServices.c

	DEPENDENCIES
		system
)
