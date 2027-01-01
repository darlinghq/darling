project(CorePDF)

remove_sdk_framework(CorePDF
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CorePDF
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CorePDF"
	PRIVATE
)

add_framework(CorePDF
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CGPDFLayout.m
		src/CGPDFSelection.m
		src/PDFPageText.m
		src/PDFTextCMap.m
		src/PDFTextEncoding.m
		src/PDFTextFont.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreGraphics
		Onyx2D
)

target_include_directories(CorePDF PRIVATE include)
