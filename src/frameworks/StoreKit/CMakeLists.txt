project(StoreKit)

remove_sdk_framework(StoreKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "379.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(StoreKit
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/StoreKit"
)

add_separated_framework(StoreKit
    IOSSUPPORT_ALIAS
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/StoreKit.m
        src/SKCloudServiceController.m
        src/SKServiceProxy.m
        src/SKPaymentQueueClient.m
        src/SKProductSubscriptionPeriodInternal.m
        src/SKProductSubscriptionPeriod.m
        src/SKProduct.m
        src/SKProductInternal.m
        src/SKXPCConnection.m
        src/SKStoreReviewController.m
        src/SKProductsRequest.m
        src/SKProductsResponse.m
        src/SKProductsRequestInternal.m
        src/SKProductsResponseInternal.m
        src/SKPayment.m
        src/SKMutablePayment.m
        src/SKPaymentInternal.m
        src/SKDownloadInternal.m
        src/SKDownload.m
        src/SKDownloadChangeset.m
        src/SKPaymentTransaction.m
        src/SKPaymentTransactionInternal.m
        src/SKPaymentQueue.m
        src/SKPaymentQueueInternal.m
        src/SKRequest.m
        src/SKRequestInternal.m
        src/SKProductDiscountInternal.m
        src/SKProductDiscount.m
        src/SKReceiptRefreshRequest.m
        src/SKHandleInvalidReceiptRequest.m
        src/SKServiceClient.m
        src/SKPaymentDiscountInternal.m
        src/SKPaymentDiscount.m
        src/SKAdNetwork.m

    DEPENDENCIES
        system
        objc
        Foundation
)

# StoreKit 2 is Swift API; the Swift runtime and overlays exist for 64-bit slices only.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
    if (NOT TARGET swiftFoundation)
        message(FATAL_ERROR "StoreKit requires swiftFoundation")
    endif ()
    _darling_swift_resource_dir(swift_resource_dir)
    file(MAKE_DIRECTORY "${DARLING_SWIFT_MODULE_CACHE}")
    set(swift_src "${CMAKE_CURRENT_SOURCE_DIR}/src/StoreKitSwift.swift")

    foreach (arch IN LISTS DARLING_ARCHS_64BIT)
        set(module_dir "${DARLING_SWIFT_MODULE_DIR}/${arch}")
        file(MAKE_DIRECTORY "${module_dir}")
        set(swift_arch_flags)
        if (arch STREQUAL "arm64")
            if (NOT DARLING_ARM64_CPU)
                message(FATAL_ERROR "DARLING_ARM64_CPU must name the common ARM64 CPU baseline")
            endif ()
            list(APPEND swift_arch_flags -target-cpu "${DARLING_ARM64_CPU}")
        endif ()

        _darling_swift_compile("StoreKit.${arch}" swift_objects_${arch}
            OBJECT "${CMAKE_CURRENT_BINARY_DIR}/StoreKitSwift.${arch}.swift.o"
            MODULE "${module_dir}/StoreKit.swiftmodule"
            SOURCES "${swift_src}"
            DEPENDS swiftFoundation "${module_dir}/Foundation.swiftmodule"
            COMMON
                -target "${arch}-apple-macosx${DARLING_SWIFT_DEPLOYMENT_TARGET}"
                -sdk "${DARLING_SWIFT_SDK}"
                -resource-dir "${swift_resource_dir}"
                -I "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules"
                -I "${module_dir}"
                -module-cache-path "${DARLING_SWIFT_MODULE_CACHE}"
                -swift-version 5
                -module-name StoreKit
                -enable-library-evolution
                -parse-as-library
                -O
                -define-availability "SwiftStdlib 5.7:macOS 13.0"
                ${DARLING_SWIFT_SDK_SUBFRAMEWORKS}
                ${swift_arch_flags}
            COMMENT "Compiling StoreKitSwift.swift for ${arch}")
        set_source_files_properties(${swift_objects_${arch}} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
        target_sources(StoreKit_${arch} PRIVATE ${swift_objects_${arch}})
        set_property(TARGET StoreKit_${arch} APPEND_STRING PROPERTY LINK_FLAGS
            " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\" \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\"")
        target_link_libraries(StoreKit_${arch} PRIVATE
            "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
            swiftFoundation)
    endforeach ()
endif ()
