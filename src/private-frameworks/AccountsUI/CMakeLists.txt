project(AccountsUI)

remove_sdk_framework(AccountsUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AccountsUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AccountsUI"
	PRIVATE
)

add_framework(AccountsUI
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AccountsUI.c

	DEPENDENCIES
		system
)
