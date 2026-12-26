project(iCloudQuotaUI)

remove_sdk_framework(iCloudQuotaUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(iCloudQuotaUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/iCloudQuotaUI"
	PRIVATE
)

add_framework(iCloudQuotaUI
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/iCloudQuotaUI.c

	DEPENDENCIES
		system
)
