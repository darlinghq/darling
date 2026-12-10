project(vmutils)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "110.0.0")
set(FRAMEWORK_VERSION "A")

remove_sdk_framework(vmutils
    PRIVATE
)

generate_sdk_framework(vmutils
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/vmutils"
    PRIVATE
)

add_framework(vmutils
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/vmutils.m
        src/MemoryCache.m
        src/TaskMemoryCache.m
        src/MappedMemoryCache.m
        src/RangeArray.m
        src/NonOverlappingRangeArray.m
        src/NSNonOverlappingRangeValueTable.m
        src/NSMachOImage.m
        src/NSMachOTaskImage.m
        src/NSMachOFileImage.m
        src/_NSSourceInfo.m
        src/_NSDWARFAttribute.m
        src/_NSDWARFAbbrevDecl.m
        src/PrivateRangeValueContainer.m
        src/NSMachOSymbolTable.m
        src/NSBinaryHeader.m
        src/NSMachOHeader.m
        src/NSMachODyldSecrets.m
        src/ImageSymbols.m
        src/NSProcInfo.m
        src/NSFunctionNameDemangler.m
        src/NSStackBacktrace.m
        src/NSProcList.m
        src/NSSampler.m
        src/CallNode.m
        src/NSArchiveParser.m

    DEPENDENCIES
        system
        objc
        Foundation
)
