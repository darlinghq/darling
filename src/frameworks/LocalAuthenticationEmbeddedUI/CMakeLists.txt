project(LocalAuthenticationEmbeddedUI)

remove_sdk_framework(LocalAuthenticationEmbeddedUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(LocalAuthenticationEmbeddedUI
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/LocalAuthenticationEmbeddedUI"
)

# New in macOS 12, which has no 32-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(LocalAuthenticationEmbeddedUI
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/LAAuthenticationView.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		LocalAuthentication
)
