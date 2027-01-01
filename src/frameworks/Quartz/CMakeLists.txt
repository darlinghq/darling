project(Quartz)

set(FRAMEWORK_VERSION "A")

remove_sdk_framework(Quartz)

get_path_preframework(quartz_sdk_path)
append_path_sdk_subframework(${quartz_sdk_path} quartz_sdk_path Quartz
	VERSION ${FRAMEWORK_VERSION}
)

add_subdirectory(ImageKit)
add_subdirectory(QuickLookUI)
add_subdirectory(QuartzComposer)
add_subdirectory(QuartzFilters)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(Quartz
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/Quartz"
)

add_framework(Quartz
	FAT
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/Quartz.c

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		QuickLook
		QuickLookUI
		ImageKit
)

set(QuickLookUI_BUILD ${CMAKE_CURRENT_BINARY_DIR}/QuickLookUI/QuickLookUI)
set(QuickLook_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/QuickLook/QuickLook)
set(SceneKit_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/SceneKit/SceneKit)
set(ImageKit_BUILD ${CMAKE_CURRENT_BINARY_DIR}/ImageKit/ImageKit)
set(QuartzComposer_BUILD ${CMAKE_CURRENT_BINARY_DIR}/QuartzComposer/QuartzComposer)
set(QuartzFilters_BUILD ${CMAKE_CURRENT_BINARY_DIR}/QuartzFilters/QuartzFilters)
set(PDFKit_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/PDFKit/PDFKit)
if (COMPONENT_gui)
	set(QuartzCore_BUILD ${CMAKE_BINARY_DIR}/src/external/cocotron/QuartzCore/QuartzCore)
else()
	set(QuartzCore_BUILD ${CMAKE_BINARY_DIR}/src/frameworks/dev-stubs/QuartzCore/QuartzCore)
endif()

reexport(Quartz QuickLook ${QuickLook_BUILD})
reexport(Quartz QuickLookUI ${QuickLookUI_BUILD})
reexport(Quartz ImageKit ${ImageKit_BUILD})
# Preview imports a SceneKit constant (kC3DIOSceneSourceTriggerOptionsForRealtimeViewer) from Quartz.
reexport(Quartz SceneKit ${SceneKit_BUILD})
reexport(Quartz QuartzComposer ${QuartzComposer_BUILD})
reexport(Quartz QuartzFilters ${QuartzFilters_BUILD})
# PDFKit is built with the other stubbed frameworks (gui_stubs), which is not part of every
# component set that builds Quartz (cli_dev, for one).
if (COMPONENT_gui_stubs)
	reexport(Quartz PDFKit ${PDFKit_BUILD})
endif()
reexport(Quartz QuartzCore ${QuartzCore_BUILD})
