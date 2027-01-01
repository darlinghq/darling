project(Carbon)

set(FRAMEWORK_VERSION "A")

remove_sdk_framework(Carbon)

get_path_preframework(carbon_sdk_path)
append_path_sdk_subframework(${carbon_sdk_path} carbon_sdk_path Carbon
    VERSION ${FRAMEWORK_VERSION}
)

add_subdirectory(CarbonSound)
add_subdirectory(CommonPanels)
add_subdirectory(Help)
add_subdirectory(HIToolbox)
add_subdirectory(HTMLRendering)
add_subdirectory(ImageCapture)
add_subdirectory(NavigationServices)
add_subdirectory(Ink)
add_subdirectory(OpenScripting)
# AppleScript.component, the AppleScript scripting component that OpenScripting's calls reach through the Component Manager
add_subdirectory(${CMAKE_SOURCE_DIR}/src/external/darling-ascript/darling ${CMAKE_CURRENT_BINARY_DIR}/AppleScriptComponent)
add_subdirectory(Print)
add_subdirectory(SecurityHI)
add_subdirectory(SpeechRecognition)

set(DYLIB_COMPAT_VERSION "2.0.0")
set(DYLIB_CURRENT_VERSION "158.0.0")

generate_sdk_framework(Carbon
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/Carbon"
)

add_framework(Carbon
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/Carbon.c

    DEPENDENCIES
        CarbonSound
        CommonPanels
        Help
        HIToolbox
        HTMLRendering
        ImageCapture
        Ink
        NavigationServices
        OpenScripting
        Print
        SecurityHI
        SpeechRecognition
    	CoreFoundation
        Foundation
        system

    RESOURCES
        Info.plist Info.plist
)

set(CarbonSound_BUILD ${CMAKE_CURRENT_BINARY_DIR}/CarbonSound/CarbonSound)
set(CommonPanels_BUILD ${CMAKE_CURRENT_BINARY_DIR}/CommonPanels/CommonPanels)
set(Help_BUILD ${CMAKE_CURRENT_BINARY_DIR}/Help/Help)
set(HTMLRendering_BUILD ${CMAKE_CURRENT_BINARY_DIR}/HTMLRendering/HTMLRendering)
set(HIToolbox_BUILD ${CMAKE_CURRENT_BINARY_DIR}/HIToolbox/HIToolbox)
set(ImageCapture_BUILD ${CMAKE_CURRENT_BINARY_DIR}/ImageCapture/ImageCapture)
set(Ink_BUILD ${CMAKE_CURRENT_BINARY_DIR}/Ink/Ink)
set(NavigationServices_BUILD ${CMAKE_CURRENT_BINARY_DIR}/NavigationServices/NavigationServices)
set(OpenScripting_BUILD ${CMAKE_CURRENT_BINARY_DIR}/OpenScripting/OpenScripting)
set(Print_BUILD ${CMAKE_CURRENT_BINARY_DIR}/Print/Print)
set(SecurityHI_BUILD ${CMAKE_CURRENT_BINARY_DIR}/SecurityHI/SecurityHI)
set(SpeechRecognition_BUILD ${CMAKE_CURRENT_BINARY_DIR}/SpeechRecognition/SpeechRecognition)

reexport(Carbon CarbonSound ${CarbonSound_BUILD})
reexport(Carbon CommonPanels ${CommonPanels_BUILD})
reexport(Carbon Help ${Help_BUILD})
reexport(Carbon HIToolbox ${HIToolbox_BUILD})
reexport(Carbon HTMLRendering ${HTMLRendering_BUILD})
reexport(Carbon ImageCapture ${ImageCapture_BUILD})
reexport(Carbon Ink ${Ink_BUILD})
reexport(Carbon NavigationServices ${NavigationServices_BUILD})
reexport(Carbon OpenScripting ${OpenScripting_BUILD})
reexport(Carbon Print ${Print_BUILD})
reexport(Carbon SecurityHI ${SecurityHI_BUILD})
reexport(Carbon SpeechRecognition ${SpeechRecognition_BUILD})

set(ApplicationServices_BUILD ${CMAKE_CURRENT_BINARY_DIR}/../ApplicationServices/ApplicationServices)

reexport(Carbon ApplicationServices ${ApplicationServices_BUILD})

# The umbrella's ppc slice re-exports the frameworks under it that have a ppc slice
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	darling_ppc_library(Carbon
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/Carbon.c"
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES "${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
		OUTPUT_NAME Carbon
		INSTALL_NAME /System/Library/Frameworks/Carbon.framework/Versions/A/Carbon
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		REEXPORT CarbonSound CommonPanels HIToolbox HTMLRendering Help ImageCapture Ink NavigationServices SecurityHI SpeechRecognition OpenScripting Print ApplicationServices
		LIBRARIES system)
	add_dependencies(Carbon_ppc cf_ppc_mirror)
	darling_ppc_merge(Carbon Carbon)
	add_subdirectory(LaunchCFMApp)
endif ()
add_subdirectory(LaunchIIgsApp)
# The launchers of classic Mac OS and of Apple IIgs programs open it.
if (DARLING_PPC OR TARGET LaunchIIgsApp)
	add_subdirectory(Classic/resources)
endif ()
