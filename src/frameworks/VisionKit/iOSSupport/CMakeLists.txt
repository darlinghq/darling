project(VisionKit_iOSSupport)

# The Mac Catalyst VisionKit, with the classes that exist there on UIKit.
darling_iossupport_twin(VisionKit
    SOURCES
        VNDocumentCameraViewController.m
    DEPENDENCIES
        system
        objc
        Foundation
)
