# Copyright (C) 2026 Lubos Dolezel
#
# Quesa, the open-source implementation of the QuickDraw 3D API (src/external/Quesa), as the PowerPC library that
# programs for the classic Mac OS and Mac OS X import QuickDraw 3D from. Only the ppc slice exists: QuickDraw 3D was
# a PowerPC library, and Quesa's own Mac OS X builds (Carbon draw contexts on AGL and OpenGL) are what it is built
# as. The sources are listed, not globbed; nothing is downloaded.
project(Quesa)

if (NOT DARLING_PPC)
	return()
endif ()

set(QUESA_DIR "${CMAKE_SOURCE_DIR}/src/external/Quesa")
set(QUESA_SRC "${QUESA_DIR}/Development/Source")

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.8.0")

# The core, the 3DMF file formats, the renderers on OpenGL (the interactive renderer of QuickDraw 3D, the generic,
# wireframe, hidden-line and cartoon renderers) and the Mac OS platform layer (Carbon draw contexts on AGL)
set(quesa_sources
	# Core/Geometry
	Core/Geometry/E3Geometry.cpp Core/Geometry/E3GeometryBox.cpp Core/Geometry/E3GeometryCone.cpp
	Core/Geometry/E3GeometryCylinder.cpp Core/Geometry/E3GeometryDisk.cpp Core/Geometry/E3GeometryEllipse.cpp
	Core/Geometry/E3GeometryEllipsoid.cpp Core/Geometry/E3GeometryGeneralPolygon.cpp Core/Geometry/E3GeometryLine.cpp
	Core/Geometry/E3GeometryMarker.cpp Core/Geometry/E3GeometryMesh.cpp Core/Geometry/E3GeometryNURBCurve.cpp
	Core/Geometry/E3GeometryNURBPatch.cpp Core/Geometry/E3GeometryPixmapMarker.cpp Core/Geometry/E3GeometryPoint.cpp
	Core/Geometry/E3GeometryPolygon.cpp Core/Geometry/E3GeometryPolyhedron.cpp Core/Geometry/E3GeometryPolyLine.cpp
	Core/Geometry/E3GeometryTorus.cpp Core/Geometry/E3GeometryTriangle.cpp Core/Geometry/E3GeometryTriGrid.cpp
	Core/Geometry/E3GeometryTriMesh.cpp Core/Geometry/E3GeometryTriMeshOptimize.cpp
	# Core/Glue: the QuickDraw 3D entry points
	Core/Glue/QD3DCamera.cpp Core/Glue/QD3DCustomElements.cpp Core/Glue/QD3DDrawContext.cpp Core/Glue/QD3DErrors.cpp
	Core/Glue/QD3DExtension.cpp Core/Glue/QD3DGeometry.cpp Core/Glue/QD3DGroup.cpp Core/Glue/QD3DIO.cpp
	Core/Glue/QD3DLight.cpp Core/Glue/QD3DMain.cpp Core/Glue/QD3DMath.cpp Core/Glue/QD3DMemory.cpp Core/Glue/QD3DPick.cpp
	Core/Glue/QD3DRenderer.cpp Core/Glue/QD3DSet.cpp Core/Glue/QD3DShader.cpp Core/Glue/QD3DStorage.cpp
	Core/Glue/QD3DString.cpp Core/Glue/QD3DStyle.cpp Core/Glue/QD3DTransform.cpp Core/Glue/QD3DView.cpp
	# Core/Support
	Core/Support/E3ArrayOrList.cpp Core/Support/E3ClassTree.cpp Core/Support/E3Compatibility.cpp
	Core/Support/E3ErrorManager.cpp Core/Support/E3Globals.cpp Core/Support/E3HashTable.cpp Core/Support/E3Pool.cpp
	Core/Support/E3System.cpp Core/Support/E3Tessellate.cpp Core/Support/E3Utils.cpp
	# Core/System
	Core/System/E3Camera.cpp Core/System/E3CustomElements.cpp Core/System/E3DrawContext.cpp Core/System/E3Errors.cpp
	Core/System/E3Extension.cpp Core/System/E3Group.cpp Core/System/E3IO.cpp Core/System/E3IOData.cpp
	Core/System/E3Light.cpp Core/System/E3Main.cpp Core/System/E3Math.cpp Core/System/E3Math_Intersect.cpp
	Core/System/E3Memory.cpp Core/System/E3Pick.cpp Core/System/E3Renderer.cpp Core/System/E3Set.cpp
	Core/System/E3Shader.cpp Core/System/E3Storage.cpp Core/System/E3String.cpp Core/System/E3Style.cpp
	Core/System/E3Texture.cpp Core/System/E3Transform.cpp Core/System/E3View.cpp
	# FileFormats
	FileFormats/E3IOFileFormat.cpp FileFormats/Readers/3DMF/E3FFR_3DMF.cpp FileFormats/Readers/3DMF/E3FFR_3DMF_Bin.cpp
	FileFormats/Readers/3DMF/E3FFR_3DMF_Geometry.cpp FileFormats/Readers/3DMF/E3FFR_3DMF_Text.cpp
	FileFormats/Writers/3DMF/E3FFW_3DMFBin_Geometry.cpp FileFormats/Writers/3DMF/E3FFW_3DMFBin_Register.cpp
	FileFormats/Writers/3DMF/E3FFW_3DMFBin_Writer.cpp
	# Platform: Mac OS (Carbon draw contexts on AGL); the stack crawl is the one of the Mach-O build
	Platform/Mac/E3MacDebug.cpp Platform/Mac/E3MacDrawContext.cpp Platform/Mac/E3MacErrors.cpp
	Platform/Mac/E3MacSystem.cpp Platform/Cocoa/E3CocoaStackCrawl.cpp
	# Renderers/Common
	Renderers/Common/GLCamera.cpp Renderers/Common/GLDisplayListManager.cpp Renderers/Common/GLDrawContext.cpp
	Renderers/Common/GLGPUSharing.cpp Renderers/Common/GLShadowVolumeManager.cpp Renderers/Common/GLTextureLoader.cpp
	Renderers/Common/GLTextureManager.cpp Renderers/Common/GLUtils.cpp Renderers/Common/GLVBOManager.cpp
	Renderers/Common/OptimizedTriMeshElement.cpp
	# Renderers/Generic, Interactive, MakeStrip
	Renderers/Generic/GNGeometry.cpp Renderers/Generic/GNRegister.cpp Renderers/Generic/GNRenderer.cpp
	Renderers/Interactive/IRGeometry.cpp Renderers/Interactive/IRGeometryTriMesh.cpp Renderers/Interactive/IRLights.cpp
	Renderers/Interactive/IRRegister.cpp Renderers/Interactive/IRRenderer.cpp Renderers/Interactive/IRTexture.cpp
	Renderers/Interactive/IRTransparent.cpp Renderers/Interactive/IRTriBuffer.cpp Renderers/Interactive/IRUpdate.cpp
	Renderers/MakeStrip/MakeStrip.cpp Renderers/MakeStrip/StripMaker_FindAdjacencies.cpp
	Renderers/MakeStrip/StripMaker_FreeFaceSet.cpp Renderers/MakeStrip/StripMaker_InitFaces.cpp
	Renderers/MakeStrip/StripMaker_JoinStrips.cpp Renderers/MakeStrip/StripMaker_MakeSimpleStrip.cpp
	# Renderers/OpenGL (the OpenGL shading language renderer)
	Renderers/OpenGL/QOCalcTriMeshEdges.cpp Renderers/OpenGL/QOClientStates.cpp Renderers/OpenGL/QOGLShadingLanguage.cpp
	Renderers/OpenGL/QOGeometry.cpp Renderers/OpenGL/QOLights.cpp Renderers/OpenGL/QOMatrix.cpp
	Renderers/OpenGL/QOOpaqueTriBuffer.cpp Renderers/OpenGL/QORegister.cpp Renderers/OpenGL/QORenderer.cpp
	Renderers/OpenGL/QOShaderProgramCache.cpp Renderers/OpenGL/QOShadowMarker.cpp Renderers/OpenGL/QOStartAndEnd.cpp
	Renderers/OpenGL/QOStatics.cpp Renderers/OpenGL/QOTexture.cpp Renderers/OpenGL/QOTransBuffer.cpp
	Renderers/OpenGL/QOUpdate.cpp
	# Renderers/Wireframe, HiddenLine, Cartoon
	Renderers/Wireframe/WFRenderer.cpp Renderers/HiddenLine/HiddenLine.cpp Renderers/Cartoon/CartoonRenderer.cpp)

set(quesa_abs_sources "")
foreach (source IN LISTS quesa_sources)
	list(APPEND quesa_abs_sources "${QUESA_SRC}/${source}")
endforeach ()

# The log of the Mac OS X build writes through Foundation, which the ppc slice has no build of; Darling's own
# replacement writes to the standard error stream.
list(APPEND quesa_abs_sources "${CMAKE_CURRENT_SOURCE_DIR}/QuesaLog.cpp")

set(quesa_includes
	"${QUESA_DIR}/SDK/Includes/Quesa"
	"${QUESA_SRC}/Core/Support" "${QUESA_SRC}/Core/System" "${QUESA_SRC}/Core/Geometry" "${QUESA_SRC}/Core/Glue"
	"${QUESA_SRC}/Platform/Mac" "${QUESA_SRC}/Platform/Cocoa"
	"${QUESA_SRC}/FileFormats" "${QUESA_SRC}/FileFormats/Readers/3DMF" "${QUESA_SRC}/FileFormats/Writers/3DMF"
	"${QUESA_SRC}/Renderers/Common" "${QUESA_SRC}/Renderers/Generic" "${QUESA_SRC}/Renderers/Interactive"
	"${QUESA_SRC}/Renderers/MakeStrip" "${QUESA_SRC}/Renderers/OpenGL" "${QUESA_SRC}/Renderers/Wireframe"
	"${QUESA_SRC}/Renderers/HiddenLine" "${QUESA_SRC}/Renderers/Cartoon")

set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
# What the Carbon build of Quesa is configured with (its prefix header): the Carbon platform layer, exported API
# symbols only. The QuickTime import of pictures is left out, as for the 64-bit builds.
darling_ppc_library(Quesa
	SOURCES ${quesa_abs_sources}
	DEFINITIONS -DQUESA_OS_MACINTOSH=1 -DQ3_EXPORT_SYMBOLS=1 -DQ3_DEBUG=0 -DQ3_PROFILE=0 -DTARGET_API_MAC_CARBON=1
		-DQUESA_SUPPORT_QUICKTIME=0
	COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
	INCLUDE_DIRECTORIES ${quesa_includes} "${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
	# the GLU tessellation callbacks are cast to GLU's callback type, which C++ accepts only with this
	COMPILE_OPTIONS -fpermissive -fvisibility=hidden
	OUTPUT_NAME Quesa
	INSTALL_NAME /System/Library/Frameworks/Quesa.framework/Versions/A/Quesa
	COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
	CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
	# libgcc_s.1: the unwinder of C++ code for Mac OS X 10.5 (_Unwind_Resume)
	LIBRARIES system cxx CoreFoundation Carbon OpenGL AGL gcc_s_1
	STATIC_LIBGCC)
add_dependencies(Quesa_ppc cf_ppc_mirror)

# darling_ppc_library() makes targets that are not part of all
add_custom_target(Quesa_build ALL)
add_dependencies(Quesa_build Quesa_ppc)

set(quesa_framework libexec/darling/System/Library/Frameworks/Quesa.framework)
install(PROGRAMS "$<TARGET_PROPERTY:Quesa_ppc,PPC_FILE>" DESTINATION ${quesa_framework}/Versions/A)
InstallSymlink(A "${CMAKE_INSTALL_PREFIX}/${quesa_framework}/Versions/Current")
InstallSymlink(Versions/Current/Quesa "${CMAKE_INSTALL_PREFIX}/${quesa_framework}/Quesa")
