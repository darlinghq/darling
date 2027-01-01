project(ApplicationServices)

remove_sdk_framework(ApplicationServices)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "48.0.0")

add_subdirectory(HIServices)
add_subdirectory(ATS)
add_subdirectory(QD)
add_subdirectory(ColorSyncLegacy)
add_subdirectory(LangAnalysis)
add_subdirectory(PrintCore)
add_subdirectory(SpeechSynthesis)

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ApplicationServices
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/ApplicationServices"
)

get_path_preframework(applicationservices_sdk_path)
append_path_sdk_subframework(${applicationservices_sdk_path} applicationservices_sdk_path ApplicationServices
	VERSION ${FRAMEWORK_VERSION}
)
add_subdirectory(FindByContent)

add_framework(ApplicationServices
	FAT 
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		ApplicationServices.c
	
	DEPENDENCIES
		system
		CoreServices
		CoreFoundation
)

if (COMPONENT_gui)
	set(CoreGraphics_BUILD ${CMAKE_BINARY_DIR}/src/external/cocotron/CoreGraphics/CoreGraphics)
	set(CoreText_BUILD ${CMAKE_BINARY_DIR}/src/external/cocotron/CoreText/CoreText)
	set(ImageIO_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/ImageIO/ImageIO)
else()
	set(CoreGraphics_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/dev-stubs/CoreGraphics/CoreGraphics)
	set(CoreText_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/dev-stubs/CoreText/CoreText)
	set(ImageIO_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/dev-stubs/ImageIO/ImageIO)
endif()

set(CoreServices_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/CoreServices/CoreServices)
set(ColorSync_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/ColorSync/ColorSync)
set(ATS_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/ApplicationServices/ATS/ATS)
set(ColorSyncLegacy_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/ApplicationServices/ColorSyncLegacy/ColorSyncLegacy)
set(HIServices_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/ApplicationServices/HIServices/HIServices)
set(LangAnalysis_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/ApplicationServices/LangAnalysis/LangAnalysis)
set(PrintCore_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/ApplicationServices/PrintCore/PrintCore)
set(QD_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/ApplicationServices/QD/QD)
set(SpeechSynthesis_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/ApplicationServices/SpeechSynthesis/SpeechSynthesis)

reexport(ApplicationServices FindByContent ${CMAKE_CURRENT_BINARY_DIR}/FindByContent/FindByContent)
reexport(ApplicationServices CoreGraphics ${CoreGraphics_BUILD})
reexport(ApplicationServices CoreText ${CoreText_BUILD})
reexport(ApplicationServices ImageIO ${ImageIO_BUILD})
reexport(ApplicationServices ColorSync ${ColorSync_BUILD})
reexport(ApplicationServices ATS ${ATS_BUILD})
reexport(ApplicationServices ColorSyncLegacy ${ColorSyncLegacy_BUILD})
reexport(ApplicationServices CoreServices ${CoreServices_BUILD})
reexport(ApplicationServices HIServices ${HIServices_BUILD})
reexport(ApplicationServices LangAnalysis ${LangAnalysis_BUILD})
reexport(ApplicationServices PrintCore ${PrintCore_BUILD})
reexport(ApplicationServices QD ${QD_BUILD})
reexport(ApplicationServices SpeechSynthesis ${SpeechSynthesis_BUILD})

# The umbrella's ppc slice re-exports the frameworks under it that have a ppc slice
if (DARLING_PPC)
	darling_ppc_library(ApplicationServices
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/ApplicationServices.c"
		OUTPUT_NAME ApplicationServices
		INSTALL_NAME /System/Library/Frameworks/ApplicationServices.framework/Versions/A/ApplicationServices
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		REEXPORT CoreServices FindByContent CoreGraphics CoreText ImageIO ColorSync HIServices QD ATS ColorSyncLegacy LangAnalysis
			SpeechSynthesis PrintCore
		LIBRARIES system)
	darling_ppc_merge(ApplicationServices ApplicationServices)
endif ()

InstallSymlink(../../../../ColorSync.framework
	${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/ColorSync.framework)

InstallSymlink(../../../../CoreGraphics.framework
	${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/CoreGraphics.framework)

InstallSymlink(../../../../CoreText.framework
	${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/CoreText.framework)

InstallSymlink(../../../../ImageIO.framework
	${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/ImageIO.framework)
