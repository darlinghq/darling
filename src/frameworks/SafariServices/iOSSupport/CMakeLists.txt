project(SafariServices_iOSSupport)

# The Mac Catalyst SafariServices, with the classes that exist there on UIKit.
darling_iossupport_twin(SafariServices
    SOURCES
        SafariServicesUIKit.m
    DEPENDENCIES
        system
        objc
        Foundation
)
