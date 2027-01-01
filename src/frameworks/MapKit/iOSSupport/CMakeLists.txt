project(MapKit_iOSSupport)

# The Mac Catalyst MapKit: the same framework with its views on UIKit, and the names that exist only there.
darling_iossupport_twin(MapKit
    SOURCES
        MapKitUIKit.m
    DEPENDENCIES
        system
        objc
        Foundation
        AppKit
        CoreFoundation
        CoreLocation
)
target_compile_definitions(MapKit_iOSSupport PRIVATE MAPKIT_UIKIT=1)
