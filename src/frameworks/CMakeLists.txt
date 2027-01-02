project(frameworks)

if (COMPONENT_core)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "core")

	darling_add_unit(fw-System System)
endif()

if (COMPONENT_system)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "system")

	# DirectoryService.framework (used by memberd) is built on CFOpenDirectory,
	# which OpenDirectory.framework re-exports
	darling_add_unit(fw-OpenDirectory-CFOpenDirectory OpenDirectory/CFOpenDirectory)
	darling_add_unit(fw-DirectoryServices DirectoryServices)
endif()

# this is mainly for frameworks that are required for Security,
# since Security is built for both CLI and GUI
if (COMPONENT_cli OR COMPONENT_dev_gui_common)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_gui_common")

	darling_add_unit(fw-CoreServices CoreServices)
	add_subdirectory(LightweightCodeRequirements)

	# secd (part of Security, which is built for CLI as well) links CoreData.
	# When Cocotron's CoreData is not being built, use the stub instead.
	if (NOT COMPONENT_gui)
		darling_add_unit(fw-dev-stubs-CoreData dev-stubs/CoreData)
	endif()

	# these are also stubs, but they're needed for Security
	darling_add_unit(fw-Accounts Accounts)
	# CloudKit links CoreLocation, so it must be part of the same component.
	darling_add_unit(fw-CoreLocation CoreLocation)
	darling_add_unit(fw-CloudKit CloudKit)
	darling_add_unit(fw-CryptoTokenKit CryptoTokenKit)
	darling_add_unit(fw-LocalAuthentication LocalAuthentication)
	darling_add_unit(fw-NetFS NetFS)
	darling_add_unit(security Network)
	darling_add_unit(fw-OpenDirectory OpenDirectory)
	darling_add_unit(fw-SecurityFoundation SecurityFoundation)
	darling_add_unit(fw-vmnet vmnet)
	darling_add_unit(fw-CoreDisplay CoreDisplay)

	# this is for Java (obviously)
	darling_add_unit(fw-JavaVM JavaVM)
	darling_add_unit(fw-JavaRuntimeSupport JavaRuntimeSupport)
endif()

if (COMPONENT_iokitd OR COMPONENT_dev_gui_common)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "iosurface")

	# this is for iokitd (and Xcode)
	darling_add_unit(fw-IOSurface IOSurface)
endif()

# this is mainly for anything that Xcode requires to run on the CLI
if (COMPONENT_dev_gui_common)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_dev_gui_common")

	darling_add_unit(gui-cluster ApplicationServices)
	darling_add_unit(fw-ColorSync ColorSync)
	darling_add_unit(fw-OSLog OSLog)
	darling_add_unit(gui-cluster Carbon)
	# the private scanner library of Carbon's ImageCapture and of ImageCaptureCore
	darling_add_unit(gui-cluster ScannerSupport)

	# stubs, but required for QuartzCore (in Cocotron)
	darling_add_unit(gui-cluster CoreImage)
	darling_add_unit(gui-cluster CoreVideo)
endif()

# same here, except this is for stubs that Xcode needs
if (COMPONENT_dev_gui_stubs_common)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_dev_gui_stubs_common")

	darling_add_unit(fw-Accelerate Accelerate)
	# AVFAudio and AVRouting have to come first: AVFoundation re-exports them only if the targets already exist.
	darling_add_unit(fw-AVFAudio AVFAudio)
	darling_add_unit(fw-AVRouting AVRouting)
	darling_add_unit(fw-AVFoundation AVFoundation)
	darling_add_unit(fw-BackgroundAssets BackgroundAssets)
	darling_add_unit(fw-Contacts Contacts)
	darling_add_unit(fw-CoreMedia CoreMedia)
	darling_add_unit(fw-DiskArbitration DiskArbitration)
	darling_add_unit(fw-GLKit GLKit)
	darling_add_unit(fw-LinkPresentation LinkPresentation)
	darling_add_unit(fw-NaturalLanguage NaturalLanguage)
	darling_add_unit(fw-PubSub PubSub)
	darling_add_unit(fw-ScriptingBridge ScriptingBridge)
	darling_add_unit(fw-SecurityInterface SecurityInterface)
	darling_add_unit(fw-ServiceManagement ServiceManagement)
	darling_add_unit(fw-Quartz Quartz)
	darling_add_unit(fw-QuickLook QuickLook)
	darling_add_unit(fw-QuickLookThumbnailing QuickLookThumbnailing)
	darling_add_unit(fw-SafariServices SafariServices)
	darling_add_unit(fw-SceneKit SceneKit)
	darling_add_unit(fw-SpriteKit SpriteKit)
	darling_add_unit(fw-UniformTypeIdentifiers UniformTypeIdentifiers)
	darling_add_unit(fw-UserNotifications UserNotifications)
	darling_add_unit(fw-VideoToolbox VideoToolbox)
endif()

# this is for core GUI frameworks with actual implementations
if (COMPONENT_gui)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "gui")

	# AudioToolbox (MusicPlayer) links it
	darling_add_unit(fw-CoreMIDI CoreMIDI)

	darling_add_unit(fw-OpenGL OpenGL)
	# QuickDraw 3D RAVE (PowerPC programs of the classic Mac OS), on OpenGL
	darling_add_unit(fw-RAVE RAVE)
	# Quesa: the QuickDraw 3D API for the PowerPC guest (nothing is built without DARLING_PPC)
	if (DARLING_PPC)
		darling_add_unit(fw-Quesa Quesa)
	endif ()
	# InputSprocket, the input abstraction of classic Mac OS games (PowerPC programs only)
	darling_add_unit(fw-InputSprocket InputSprocket)
	darling_add_unit(gui-cluster ImageIO)
	darling_add_unit(fw-UIKit UIKit)
	# iOS's OpenGL ES is the host's (EGL and GLES), reached through mldr.
	darling_add_unit(fw-OpenGLES OpenGLES)
	# OpenCL uses the host's ICD loader, reached through mldr.
	darling_add_unit(fw-OpenCL OpenCL)
endif()

# this is for all the other stubbed frameworks
if (COMPONENT_gui_stubs)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "gui_stubs")

	darling_add_unit(fw-Accessibility Accessibility)
	darling_add_unit(fw-AddressBook AddressBook)
	darling_add_unit(fw-ActivityKit ActivityKit)
	darling_add_unit(fw-AGL AGL)
	darling_add_unit(fw-AuthenticationServices AuthenticationServices)
	darling_add_unit(fw-AudioVideoBridging AudioVideoBridging)
	darling_add_unit(fw-Automator Automator)
	darling_add_unit(fw-AVKit AVKit)
	darling_add_unit(fw-CalendarStore CalendarStore)
	darling_add_unit(fw-Collaboration Collaboration)
	darling_add_unit(fw-ContactsUI ContactsUI)
	darling_add_unit(fw-CoreAudioKit CoreAudioKit)
	darling_add_unit(fw-CoreBluetooth CoreBluetooth)
	darling_add_unit(fw-CoreHaptics CoreHaptics)
	darling_add_unit(fw-CoreML CoreML)
	darling_add_unit(fw-CoreMediaIO CoreMediaIO)
	add_subdirectory(CoreSpotlight)
	darling_add_unit(fw-CoreTelephony CoreTelephony)
	darling_add_unit(fw-CoreWLAN CoreWLAN)
	darling_add_unit(fw-DeclaredAgeRange DeclaredAgeRange)
	darling_add_unit(fw-DiscRecordingUI DiscRecordingUI)
	darling_add_unit(fw-DiscRecording DiscRecording)
	darling_add_unit(fw-DrawSprocket DrawSprocket)
	darling_add_unit(fw-EventKit EventKit)
	darling_add_unit(fw-ExceptionHandling ExceptionHandling)
	add_subdirectory(ExecutionPolicy)
	darling_add_unit(fw-FileProvider FileProvider)
	darling_add_unit(fw-FinderSync FinderSync)
	darling_add_unit(fw-ForceFeedback ForceFeedback)
	darling_add_unit(fw-FoundationModels FoundationModels)
	darling_add_unit(fw-GameController GameController)
    darling_add_unit(fw-GLUT GLUT)
	darling_add_unit(fw-DeviceCheck DeviceCheck)
	darling_add_unit(fw-ICADevices ICADevices)
	darling_add_unit(fw-TWAIN TWAIN)
	darling_add_unit(fw-GameKit GameKit)
	darling_add_unit(fw-GameplayKit GameplayKit)
	darling_add_unit(fw-HealthKit HealthKit)
	darling_add_unit(fw-ImageCaptureCore ImageCaptureCore)
	darling_add_unit(fw-InputMethodKit InputMethodKit)
	darling_add_unit(fw-InstantMessage InstantMessage)
	darling_add_unit(fw-IOBluetooth IOBluetooth)
	darling_add_unit(fw-IOBluetoothUI IOBluetoothUI)
	darling_add_unit(fw-iTunesLibrary iTunesLibrary)
	darling_add_unit(fw-LocalAuthenticationEmbeddedUI LocalAuthenticationEmbeddedUI)
	darling_add_unit(fw-MailKit MailKit)
	darling_add_unit(fw-MapKit MapKit)
	darling_add_unit(fw-MediaAccessibility MediaAccessibility)
	darling_add_unit(fw-MediaLibrary MediaLibrary)
	darling_add_unit(fw-MediaPlayer MediaPlayer)
	darling_add_unit(fw-MediaToolbox MediaToolbox)
  darling_add_unit(fw-Message Message)
	darling_add_unit(fw-MetalPerformanceShadersGraph MetalPerformanceShadersGraph)
	darling_add_unit(fw-ModelIO ModelIO)
	darling_add_unit(fw-MultipeerConnectivity MultipeerConnectivity)
	darling_add_unit(fw-MusicKit MusicKit)
	darling_add_unit(fw-NotificationCenter NotificationCenter)
	darling_add_unit(fw-OpenAL OpenAL)
	darling_add_unit(fw-Photos Photos)
	darling_add_unit(fw-PreferencePanes PreferencePanes)
	darling_add_unit(fw-PDFKit PDFKit)
	darling_add_unit(fw-PencilKit PencilKit)
	darling_add_unit(fw-PaperKit-iOSSupport PaperKit/iOSSupport) # after PencilKit and UIKit
	darling_add_unit(fw-OSAKit OSAKit)
	darling_add_unit(fw-QTKit QTKit)
	darling_add_unit(fw-QuickTime QuickTime)
	darling_add_unit(fw-ScreenSaver ScreenSaver)
	darling_add_unit(fw-ScreenCaptureKit ScreenCaptureKit)
	darling_add_unit(fw-SharedWithYou SharedWithYou)
	darling_add_unit(fw-ShazamKit ShazamKit)
	darling_add_unit(fw-Speech Speech)
	darling_add_unit(fw-Translation Translation)
	darling_add_unit(fw-StoreKit StoreKit)
	darling_add_unit(fw-SyncServices SyncServices)
	darling_add_unit(fw-UserNotificationsUI UserNotificationsUI)
	darling_add_unit(fw-VideoDecodeAcceleration VideoDecodeAcceleration)
	darling_add_unit(fw-VideoSubscriberAccount VideoSubscriberAccount)
	darling_add_unit(fw-Vision Vision)
	darling_add_unit(fw-VisionKit VisionKit)
	add_subdirectory(MapKit/swift)
	add_subdirectory(ImmersiveMediaSupport)
	add_subdirectory(LiveCommunicationKit)
	add_subdirectory(PaperKit)
	add_subdirectory(ImagePlayground) # after PencilKit
	# WidgetKit links AppIntents, whose target has to exist first.
	add_subdirectory(RealityFoundation)
	add_subdirectory(RealityKit)
	add_subdirectory(AppIntents)
	add_subdirectory(_AppIntents_SwiftUI)
	add_subdirectory(WidgetKit)
	add_subdirectory(_MapKit_SwiftUI)
	add_subdirectory(AppTrackingTransparency)
	add_subdirectory(AdSupport)
	# after external/swift: it takes the AVFoundation overlay
	add_subdirectory(Cinematic)
	add_subdirectory(_AppIntents_AppKit)
	add_subdirectory(_AppIntents_UIKit)
	add_subdirectory(_GeoToolbox_AppIntents)
	darling_add_unit(fw-AdServices AdServices)
	darling_add_unit(fw-BackgroundTasks BackgroundTasks)
	darling_add_unit(fw-CallKit CallKit)
	darling_add_unit(fw-ClassKit ClassKit)
	darling_add_unit(fw-CoreMotion CoreMotion)
	darling_add_unit(fw-DataDetection DataDetection)
	darling_add_unit(fw-Intents Intents)
	darling_add_unit(fw-MetricKit MetricKit)
	darling_add_unit(fw-NetworkExtension NetworkExtension)
	darling_add_unit(fw-PushKit PushKit)
	# Mac Catalyst frameworks of /System/iOSSupport, on UIKit
	darling_add_unit(fw-ARKit ARKit)
	darling_add_unit(fw-CarPlay CarPlay)
	darling_add_unit(fw-EventKitUI EventKitUI)
	darling_add_unit(fw-ExtensionKit ExtensionKit)
	darling_add_unit(fw-HomeKit HomeKit)
	darling_add_unit(fw-IntentsUI IntentsUI)
	darling_add_unit(fw-MessageUI MessageUI)
	darling_add_unit(fw-MobileCoreServices MobileCoreServices)
	darling_add_unit(fw-PassKit PassKit)
	darling_add_unit(fw-PhotosUI PhotosUI)
	add_subdirectory(_PhotosUI_SwiftUI)
	darling_add_unit(fw-ReplayKit ReplayKit)
	darling_add_unit(fw-Social Social)
	darling_add_unit(fw-WatchConnectivity WatchConnectivity)
	darling_add_unit(fw-WeatherKit WeatherKit)
endif()

# Xcode also needs WebKit, even on the CLI! it may be a weak dependency (i didn't check that),
# but what we do is we build our stub if the `webkit` component isn't enabled. With it,
# the real WebKit is built (see src/external/WebKit/darling).
if (COMPONENT_dev_gui_common AND NOT COMPONENT_webkit)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_dev_gui_common")

	# stub
	darling_add_unit(fw-WebKit WebKit)
endif()

# 32-bit applications need an i386 WebKit.framework too, and the real WebKit does not build for
# i386. With the webkit component, the stub is built for the i386 slice alone, and the real
# build joins it to the framework binary (see src/external/WebKit/darling).
# With UIKit, the directory also builds the 64-bit Catalyst twin.
if (COMPONENT_webkit AND ("i386" IN_LIST DARLING_ARCHS OR (COMPONENT_gui AND DARLING_ARCHS_64BIT)))
	darling_add_unit(fw-WebKit WebKit)
endif()

# we build these stubs if we're building `cli_dev` and *not* building Cocotron OR if we explicitly want them (`cli_dev_gui_stubs`).
# we explicitly want to build them when building the `all` component because this component is intended to be used for building
# Darling packages; we need to build a package that has these stubs available to be able to install Darling for CLI development
# without GUI dependencies like X11.
if ((COMPONENT_cli_dev AND NOT COMPONENT_gui) OR COMPONENT_cli_dev_gui_stubs)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_dev")

	# if we're building the GUI components (i.e. Cocotron), don't install these stubs
	if (COMPONENT_gui)
		set(NO_INSTALL_ARG NO_INSTALL)
		set(STUB_SUFFIX "_stub")
	else()
		set(NO_INSTALL_ARG "")
		set(STUB_SUFFIX "")
	endif()

	darling_add_unit(fw-dev-stubs-AppKit dev-stubs/AppKit)
	darling_add_unit(fw-dev-stubs-AudioToolbox dev-stubs/AudioToolbox)
	darling_add_unit(fw-dev-stubs-Cocoa dev-stubs/Cocoa)
	# without the GUI components, the CoreData stub is built for secd in cli_gui_common instead
	if (COMPONENT_gui)
		darling_add_unit(fw-dev-stubs-CoreData dev-stubs/CoreData)
	endif()
	darling_add_unit(fw-dev-stubs-CoreGraphics dev-stubs/CoreGraphics)
	darling_add_unit(fw-dev-stubs-CoreText dev-stubs/CoreText)
	darling_add_unit(fw-dev-stubs-ImageIO dev-stubs/ImageIO)
	darling_add_unit(fw-dev-stubs-OpenGL dev-stubs/OpenGL)
	darling_add_unit(fw-dev-stubs-QuartzCore dev-stubs/QuartzCore)
endif()
