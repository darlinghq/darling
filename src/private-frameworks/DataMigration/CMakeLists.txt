project(DataMigration)

remove_sdk_framework(DataMigration
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(DataMigration
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/DataMigration"
	PRIVATE
)

add_framework(DataMigration
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/DataMigration.m

	DEPENDENCIES
		system
		objc
		Foundation
)
