project(CoreThemeDefinition)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "346.26.0")

add_framework(CoreThemeDefinition
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION A

	SOURCES
		src/CoreThemeDefinition.m
		src/TDVectorGlyphReader.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreGraphics
		CoreSVG
)
target_include_directories(CoreThemeDefinition PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../CoreSVG/include")
target_compile_options(CoreThemeDefinition PRIVATE -fobjc-arc)
