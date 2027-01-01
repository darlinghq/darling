project(GLKit_iOSSupport)

# The iOS / Mac Catalyst GLKit, with GLKView and GLKViewController built on UIKit + OpenGLES.
darling_iossupport_twin(GLKit
    SOURCES
        GLKView.m
    DEPENDENCIES
        system
        objc
        Foundation
        QuartzCore
        OpenGLES
        AppKit
)
target_include_directories(GLKit_iOSSupport PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/OpenGLES/include
)
