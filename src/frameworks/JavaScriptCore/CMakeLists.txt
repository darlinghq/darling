project(JavaScriptCore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "603.3.8")
set(FRAMEWORK_VERSION "A")

remove_sdk_framework(JavaScriptCore
)

generate_sdk_framework(JavaScriptCore
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/JavaScriptCore"
)

add_framework(JavaScriptCore
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/JavaScriptCore.m
        src/JSJavaScriptCoreFinder.m
        src/JSContext.m
        src/JSManagedValue.m
        src/JSValue.m
        src/JSVMWrapperCache.m
        src/JSVirtualMachine.m
        src/JSObjCClassInfo.m
        src/JSWrapperMap.m
        src/WTFLanguageChangeObserver.m

    DEPENDENCIES
        system
        objc
        Foundation
)
