project(HIToolbox)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "994.6.0")

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(HIToolbox
	BASE_PATH ${carbon_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "include/HIToolbox"
)

add_framework(HIToolbox
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "Carbon"

	SOURCES
		src/Keyboards.cpp
		src/HIShortcuts.c
		src/Events.cpp
		src/ClassicEvents.c
		src/HelpManager.c
		src/BalloonHelpResources.c
		src/CursorDevices.c
		src/ListManager.c
		src/ScrapManager.c
		src/CarbonEventsCore.c
		src/CarbonEventQueue.c
		src/CarbonEventLoop.c
		src/CarbonEventStream.c
		src/CarbonEvents.c
		src/CarbonAccessibility.c
		src/CarbonEventTargets.c
		src/CarbonApplicationEvents.c
		src/ToolboxObjectClass.c
		src/HIObject.c
		src/HIShapeQD.c
		src/HIImageView.c
		src/HISegmentedView.c
		src/HITextFields.c
		src/HIScrollView.c
		src/HIViewTracking.c
		src/HIViewPrivate.h
		src/HIToolbarInternal.h
		src/HIViewLayout.c
		src/HIArchive.c
		src/HIToolbar.c
		include/HIToolbox/HIToolbar.h
		src/HIGeometry.c
		src/HITextUtils.c
		include/HIToolbox/HITextUtils.h
		include/HIToolbox/HIArchive.h
		include/HIToolbox/HIShape.h
		src/HIObjectInternal.h
		src/MacApplication.cpp
		src/MacApplicationClassic.c
		src/MacWindows.c
		src/MacWindowExtras.inc
		src/MacTextEditorExtras.inc
		src/MLTESpelling.m
		src/ClassicScreen.c
		src/ClassicText.c
		src/TextInputSources.c
		src/TextServices.c
		src/TextServiceComponents.c
		src/IBCarbonRuntime.c
		src/IBCarbonNib.c
		src/IBCarbonWindows.c
		src/Controls.c
		src/ControlsUPP.c
		src/ControlHierarchy.c
		src/ControlDefinitions.c
		src/DataBrowser.c
		src/DataBrowserUPP.c
		src/Dialogs.c
		src/TextEdit.c
		src/TextEditUPP.c
		src/TSMTE.c
		src/Translation.c
		src/TypeSelect.c
		src/MacTextEditor.c
		src/Menus.c
		src/ContextualMenuPlugin.c
		src/MenusClassic.c
		src/MenusAliases.c
		src/MenusFonts.c
		src/MenuTracking.m
		src/MouseTracking.c
		src/MouseTrackingRegions.c
		src/NotificationManager.c
		src/LowMemToolbox.c
		src/WindowsLowLevel.c
		src/DragManager.c
		src/HITheme.c
		src/AppearanceClassic.c
		src/AppearanceUPP.c
		src/constants.c

	DEPENDENCIES
		CoreFoundation
		Foundation
		CoreGraphics
		CoreText
		ATS
		HIServices
		PrintCore
		Print
		CoreServices
		QD
		OpenGL
		system
		cxx

	RESOURCES
		Info.plist Info.plist
)

# LeafCompare.h, for quoted includes only, so that it adds nothing to the search for framework headers
set(hit_leaf_include "-iquote${CMAKE_CURRENT_SOURCE_DIR}/../../CoreServices/src/CarbonCore")
target_compile_options(HIToolbox PRIVATE ${hit_leaf_include})

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): the same sources, from a copy without the annotations GCC does
# not know (the Objective-C ones)
if (DARLING_PPC)
	set(hit_ppc_mirror "${CMAKE_CURRENT_BINARY_DIR}/ppc-mirror/src")
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	set(cg_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/CoreGraphics/ppc-mirror/coregraphics")
	set(o2_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/Onyx2D/ppc-mirror/onyx2d")
	set(hit_ppc_sources "")
	foreach (source IN ITEMS HIShortcuts.c ClassicEvents.c HelpManager.c BalloonHelpResources.c CursorDevices.c ListManager.c ScrapManager.c
			CarbonEventsCore.c CarbonEventQueue.c CarbonEventLoop.c CarbonEventStream.c CarbonEvents.c CarbonAccessibility.c CarbonEventTargets.c
			CarbonApplicationEvents.c ToolboxObjectClass.c HIObject.c HIShapeQD.c HIImageView.c HISegmentedView.c HITextFields.c HIScrollView.c HIViewTracking.c
			HIViewLayout.c HIArchive.c HIToolbar.c HIGeometry.c HITextUtils.c MacApplicationClassic.c MacWindows.c ClassicScreen.c ClassicText.c
			TextInputSources.c TextServices.c TextServiceComponents.c IBCarbonRuntime.c IBCarbonNib.c IBCarbonWindows.c Controls.c ControlsUPP.c
			ControlHierarchy.c ControlDefinitions.c DataBrowser.c DataBrowserUPP.c Dialogs.c TextEdit.c TextEditUPP.c TSMTE.c MacTextEditor.c MLTESpelling.m
			Menus.c ContextualMenuPlugin.c MenusClassic.c MenusAliases.c MenusFonts.c MenuTracking.m MouseTracking.c MouseTrackingRegions.c
			NotificationManager.c LowMemToolbox.c WindowsLowLevel.c DragManager.c HITheme.c AppearanceClassic.c AppearanceUPP.c Translation.c TypeSelect.c
			constants.c)
		list(APPEND hit_ppc_sources "${hit_ppc_mirror}/${source}")
	endforeach ()
	darling_ppc_mirror(hitoolbox_ppc_mirror_target "${CMAKE_CURRENT_SOURCE_DIR}/src" "${hit_ppc_mirror}"
		BYPRODUCTS ${hit_ppc_sources})
	# (the C++ sources are not Objective-C and are compiled as they are)
	foreach (source IN ITEMS Keyboards.cpp Events.cpp MacApplication.cpp)
		list(APPEND hit_ppc_sources src/${source})
		set_source_files_properties(src/${source} PROPERTIES PPC_COMPILE_FLAGS "-std=gnu++17")
	endforeach ()
	darling_ppc_library(HIToolbox
		SOURCES ${hit_ppc_sources}
		COMPILE_DEPENDS "${hit_ppc_mirror}.stamp" "${cf_ppc_mirror_dir}/corefoundation.stamp" "${fnd_ppc_mirror}.stamp"
			"${cg_ppc_mirror}.stamp" "${o2_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES "${hit_ppc_mirror}"
			"${cg_ppc_mirror}/include" "${o2_ppc_mirror}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
		COMPILE_OPTIONS -fconstant-cfstrings ${hit_leaf_include}
		OUTPUT_NAME HIToolbox
		INSTALL_NAME /System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/HIToolbox.framework/Versions/A/HIToolbox
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc cxx CoreFoundation Foundation CoreGraphics CoreText HIServices CarbonCore LaunchServices AE
			ATS QD OpenGL PrintCore Print
		STATIC_LIBGCC)
	add_dependencies(HIToolbox_ppc hitoolbox_ppc_mirror_target cf_ppc_mirror foundation_ppc_mirror_target
		coregraphics_ppc_mirror_target onyx2d_ppc_mirror_target)
	darling_ppc_merge(HIToolbox HIToolbox)
endif ()
