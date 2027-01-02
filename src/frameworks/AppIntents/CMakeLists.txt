project(AppIntents)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")
	set(appintents_modules UniformTypeIdentifiers CoreGraphics Foundation ObjectiveC Darwin)
	if (TARGET swiftCoreLocation)
		list(APPEND appintents_modules CoreLocation)
	endif()

	add_darling_swift_library(AppIntents
		FRAMEWORK
		SOURCES
			src/AppIntents.swift
			src/ShortcutParameters.swift
			src/TypeDisplayRepresentation.swift
			src/DisplayRepresentation.swift
			src/DisplayProtocols.swift
			src/EntityIdentifierConvertible.swift
			src/IntentValue.swift
			src/ResolverSpecificationBuilder.swift
			src/SystemIntentValue.swift
			src/EntityIdentifier.swift
			src/AppEntity.swift
			src/EntityQuery.swift
			src/AppEnum.swift
			src/StandardIntentValues.swift
			src/FileEntity.swift
			src/IntentFile.swift
			src/IntentPerson.swift
			src/IntentDialog.swift
			src/ParameterOptions.swift
			src/SearchIntents.swift
			src/Confirmation.swift
			src/AppIntentError.swift
			src/IntentParameter.swift
			src/EntityProperty.swift
			src/ParameterSummaries.swift
			src/EntityQueryComparators.swift
			src/EntityQueryProperties.swift
			src/EntityPropertyQuery.swift
			src/IntentResults.swift
			src/IntentDonation.swift
			src/SystemIntents.swift
			src/BehaviorIntents.swift
			src/IndexedEntity.swift
			src/CopyableEntity.swift
			src/DurationValue.swift
			src/MailIntents.swift
			src/URLRepresentations.swift
			src/FocusFilters.swift
			src/AppEntityUIElement.swift
			src/AppEntityVisualState.swift
			src/UpdatingIntents.swift
			src/SceneIntents.swift
			src/WidgetConfigurationIntent.swift
			src/AssistantProtocols.swift
			src/AssistantPhrases.swift
			src/AssistantBuilders.swift
			src/AppDependency.swift
			src/MediaItemEntity.swift
			src/IntentPrediction.swift
			src/PlacemarkIntentValue.swift
			src/IntentTargets.swift
			src/PackageAndLifecycle.swift
			src/UniqueEntity.swift
		MODULES
			CoreSpotlight
			${appintents_modules}
		FLAGS
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
		LINK_FLAGS
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
		LIBRARIES
			Foundation
			CoreLocation
			UniformTypeIdentifiers
			CoreSpotlight
	)

	install(FILES Info.plist
		DESTINATION libexec/darling/System/Library/Frameworks/AppIntents.framework/Versions/A/Resources
	)
	InstallSymlink("Versions/Current/Resources"
		"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/AppIntents.framework/Resources"
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping AppIntents.framework: no Swift toolchain")
endif()
