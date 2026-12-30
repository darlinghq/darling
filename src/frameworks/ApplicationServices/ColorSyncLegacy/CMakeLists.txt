project(ColorSyncLegacy)

remove_sdk_framework(ColorSyncLegacy)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ColorSyncLegacy
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/ColorSyncLegacy"
)

add_framework(ColorSyncLegacy
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}
    PARENT ApplicationServices

    SOURCES
        include/ColorSyncLegacy/CMTypes.h
        include/ColorSyncLegacy/CMApplication.h
        include/ColorSyncLegacy/CMDeviceIntegration.h
        include/ColorSyncLegacy/CMMComponent.h
        include/ColorSyncLegacy/CMScriptingPlugin.h
        ../../ColorSync/include/ColorSync/CMTypes.h
        ../../ColorSync/include/ColorSync/CMApplication.h
        ../../ColorSync/include/ColorSync/CMDeviceIntegration.h
        ../../ColorSync/include/ColorSync/CMMComponent.h
        ../../ColorSync/include/ColorSync/CMScriptingPlugin.h
        src/CMLegacyPrivate.h
        src/CMColorConversions.c
        src/CMProfiles.c
        src/CMWorld.c
        src/CMMComponent.c
        src/CMDeviceProfiles.c
        src/CMImageProfiles.c
        src/CMCallbacks.c
        src/CMConvertXYZ.c
        src/ColorSyncLegacy.c

    DEPENDENCIES
        system
        CoreFoundation
        CoreServices
        ColorSync
        CoreGraphics
        ImageIO
        z
)

if (DARLING_PPC)
	darling_ppc_framework(ColorSyncLegacy PARENT ApplicationServices SOURCES src/ColorSyncLegacy.c src/CMCallbacks.c src/CMConvertXYZ.c src/CMColorConversions.c src/CMProfiles.c src/CMWorld.c src/CMMComponent.c src/CMDeviceProfiles.c src/CMImageProfiles.c LIBRARIES CoreFoundation CoreServices ColorSync CoreGraphics ImageIO z)
endif ()
