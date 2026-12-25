project(LinkPresentationStyleSheetParsing)

remove_sdk_framework(LinkPresentationStyleSheetParsing
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "296.12.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(LinkPresentationStyleSheetParsing
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/LinkPresentationStyleSheetParsing"
	PRIVATE
)

add_framework(LinkPresentationStyleSheetParsing
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/LinkPresentationStyleSheetParsing.c

	DEPENDENCIES
		system
)
