project(QD)

remove_sdk_framework(QD)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(QD
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/QD"
)

add_framework(QD
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}
    PARENT ApplicationServices

    SOURCES
    	src/QD.c
    	src/QDRects.c
    	src/QDRegions.c
    	src/QDLines.c
    	src/QDPorts.c
    	src/QDPortState.c
    	src/QDRgnDef.c
    	src/QDPolygons.c
    	src/QDDevices.c
    	src/QDColor.c
    	src/QDCursor.c
    	src/QDProcs.c
    	src/QDPictures.c
    	src/QDShapes.c
    	src/QDDrawing.c
    	src/QDBridge.c
    	src/QDText.c
    	src/QDFonts.c
    	src/QDUtils.c
    	src/QDPixPat.c

    DEPENDENCIES
	CarbonCore
	CoreFoundation
	CoreGraphics
	CoreText
	ImageIO
        system
)
