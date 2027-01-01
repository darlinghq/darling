# Copyright (C) 2027 Lubos Dolezel

project(Symbols)

remove_sdk_framework(Symbols)
generate_sdk_framework(Symbols VERSION A HEADER "include/Symbols")

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_framework(Symbols
    FAT
    CURRENT_VERSION
    VERSION A
    SOURCES
        src/NSSymbolEffect.m
    DEPENDENCIES
        system
        objc
        Foundation
)

target_include_directories(Symbols PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
