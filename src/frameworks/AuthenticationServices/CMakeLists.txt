project(AuthenticationServices)

remove_sdk_framework(AuthenticationServices)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "614.3.7")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AuthenticationServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AuthenticationServices"
)


# Separate slices: the Swift object exists for the 64-bit ones only.
add_separated_framework(AuthenticationServices
	IOSSUPPORT_ALIAS
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AKAuthorizationCredential+AuthenticationServicesExtras.m
		src/ASAuthorization.m
		src/ASAuthorizationAppleIDButton.m
		src/ASAuthorizationAppleIDCredential.m
		src/ASAuthorizationAppleIDProvider.m
		src/ASAuthorizationAppleIDRequest.m
		src/ASAuthorizationController.m
		src/ASAuthorizationOpenIDRequest.m
		src/ASAuthorizationPasswordProvider.m
		src/ASAuthorizationPasswordRequest.m
		src/ASAuthorizationPlatformPublicKeyCredentialAssertion.m
		src/ASAuthorizationPlatformPublicKeyCredentialAssertionRequest.m
		src/ASAuthorizationPlatformPublicKeyCredentialDescriptor.m
		src/ASAuthorizationPlatformPublicKeyCredentialProvider.m
		src/ASAuthorizationPlatformPublicKeyCredentialRegistration.m
		src/ASAuthorizationPlatformPublicKeyCredentialRegistrationRequest.m
		src/ASAuthorizationProviderExtensionAuthorizationRequest.m
		src/ASAuthorizationProviderExtensionAuthorizationResult.m
		src/ASAuthorizationProviderExtensionKerberosMapping.m
		src/ASAuthorizationProviderExtensionLoginConfiguration.m
		src/ASAuthorizationProviderExtensionLoginManager.m
		src/ASAuthorizationPublicKeyCredentialExtensions.m
		src/ASAuthorizationPublicKeyCredentialParameters.m
		src/ASAuthorizationRequest.m
		src/ASAuthorizationSecurityKeyPublicKeyCredentialAssertion.m
		src/ASAuthorizationSecurityKeyPublicKeyCredentialAssertionRequest.m
		src/ASAuthorizationSecurityKeyPublicKeyCredentialDescriptor.m
		src/ASAuthorizationSecurityKeyPublicKeyCredentialProvider.m
		src/ASAuthorizationSecurityKeyPublicKeyCredentialRegistration.m
		src/ASAuthorizationSecurityKeyPublicKeyCredentialRegistrationRequest.m
		src/ASAuthorizationServiceViewController.m
		src/ASAuthorizationSingleSignOnCredential.m
		src/ASAuthorizationSingleSignOnProvider.m
		src/ASAuthorizationSingleSignOnRequest.m
		src/ASAuthorizationViewController.m
		src/ASBarButtonItem.m
		src/ASCredentialIdentityStore.m
		src/ASCredentialIdentityStoreState.m
		src/ASCredentialPickerPaneViewController.m
		src/ASCredentialProviderExtensionContext.m
		src/ASCredentialProviderViewController.m
		src/ASCredentialRequestBasicPaneViewController.m
		src/ASCredentialRequestButton.m
		src/ASCredentialRequestButtonContinue.m
		src/ASCredentialRequestCABLEClientViewController.m
		src/ASCredentialRequestCABLEConnectingViewController.m
		src/ASCredentialRequestConfirmButtonSubPane.m
		src/ASCredentialRequestContainerViewController.m
		src/ASCredentialRequestEnableBluetoothViewController.m
		src/ASCredentialRequestIconGenerator.m
		src/ASCredentialRequestImageSubPane.m
		src/ASCredentialRequestInfoLabelSubPane.m
		src/ASCredentialRequestLoginChoiceCell.m
		src/ASCredentialRequestPaneContext.m
		src/ASCredentialRequestPaneViewController.m
		src/ASCredentialRequestSecondaryButton.m
		src/ASCredentialRequestSecurityKeyStringUtilities.m
		src/ASCredentialRequestSubPane.m
		src/ASCredentialServiceIdentifier.m
		src/ASExtensionRemoteViewController.m
		src/ASExtensionServiceViewController.m
		src/ASNavigationController.m
		src/ASNavigationItem.m
		src/ASPasswordAuthenticationPaneViewController.m
		src/ASPasswordCredential.m
		src/ASPasswordCredentialIdentity.m
		src/ASPublicKeyCredentialBase.m
		src/ASPublicKeyCredentialManager.m
		src/ASPublicKeyCredentialOperation.m
		src/ASViewServiceInterfaceUtilities.m
		src/ASWebAuthenticationSession.m
		src/ASWebAuthenticationSessionController.m
		src/ASWebAuthenticationSessionLaunchAgentProxy.m
		src/ASWebAuthenticationSessionRequest.m
		src/ASWebAuthenticationSessionRequestClient.m
		src/ASWebAuthenticationSessionWebBrowserSessionManager.m
		src/LAUIAuthenticationViewController+AuthenticationServicesExtras.m
		src/NSBundle+ASNSBundleExtras.m
		src/NSImage+ASImageExtras.m
		src/NSLayoutConstraint+ASNSLayoutConstraintExtras.m
		src/NSPasteboard+AuthenticationServicesExtras.m
		src/NSStackView+ASCredentialPickerPaneViewController.m
		src/NSViewController+AuthenticationServicesExtras.m
		src/NSXPCInterface+AuthenticationServicesExtras.m
		src/WBSSavedAccountStore+PasskeyExtras.m
		src/_ASCABLEQRCodeBadgePlatterView.m
		src/_ASCABLEQRCodeBadgeView.m
		src/_ASCABLEQRCodeImageView.m
		src/_ASCABLEQRCodeView.m
		src/_ASCredentialListViewController.m
		src/_ASCredentialProviderExtensionConfigurationViewController.m
		src/_ASCredentialProviderExtensionHostContext.m
		src/_ASExtensionViewController.m
		src/_ASIncomingCallObserver.m
		src/_ASPasskeysLearnMoreContent.m
		src/_ASPasswordCredentialAuthenticationViewController.m
		src/_ASPasswordManagerDeleteAlertConfiguration.m
		src/_ASPasswordManagerIconController.m
		src/_ASPasswordManagerMacFrameworksTrampoline.m
		src/_ASStackSpacerView.m
		src/_ASWebAuthenticationSessionRequestServer.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
)

# These two sources use ARC for the weak `delegate` and the retained `sessionHandler`; the rest of the
# framework is not built with it.
set_source_files_properties(
	src/ASWebAuthenticationSessionRequest.m
	src/ASWebAuthenticationSessionWebBrowserSessionManager.m
	PROPERTIES COMPILE_FLAGS "-fobjc-arc"
)

# The Swift API. The Swift runtime and overlays exist for 64-bit slices only.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	if (NOT TARGET swiftFoundation OR NOT TARGET swiftCryptoKit)
		message(FATAL_ERROR "AuthenticationServices requires swiftFoundation and swiftCryptoKit")
	endif()
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(AuthenticationServices
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/swift/AuthenticationServices.swift"
		# AppKit: the SDK's headers import it, and its overlay is taken only if it is built by then.
		MODULES Foundation CryptoKit AppKit
		FLAGS -Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
			-enable-library-evolution -module-link-name AuthenticationServices -import-underlying-module
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/module.modulemap"
			-Xcc "-I${CMAKE_CURRENT_SOURCE_DIR}/include")
	list(GET DARLING_ARCHS_64BIT 0 first_arch)
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		target_sources(AuthenticationServices_${arch} PRIVATE ${AuthenticationServices_OBJECT})
		# The slices share the object, and with Makefiles both would compile it at the same time.
		if (NOT arch STREQUAL first_arch)
			add_dependencies(AuthenticationServices_${arch} AuthenticationServices_${first_arch})
		endif()
		if (TARGET swiftAppKit)
			add_dependencies(AuthenticationServices_${arch} swiftAppKit)
		endif()
		set_property(TARGET AuthenticationServices_${arch} APPEND_STRING PROPERTY LINK_FLAGS
			" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
		target_link_libraries(AuthenticationServices_${arch} PRIVATE
			"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" swiftFoundation swiftCryptoKit)
	endforeach()
endif()
