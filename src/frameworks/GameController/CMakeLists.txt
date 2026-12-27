project(GameController)

remove_sdk_framework(GameController)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(GameController
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/GameController"
)

add_framework(GameController
    IOSSUPPORT_ALIAS
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/GameController.m
        src/GCHaptics.m
        src/_GCCControllerHIDServiceInfo.m
        src/_GCControllerManager.m
        src/GCControllerElement.m
        src/GCControllerButtonInput.m
        src/_GCControllerButtonInput.m
        src/GCControllerAxisInput.m
        src/_GCControllerAxisInput.m
        src/_GCControllerAxisButtonInput.m
        src/GCControllerNotifications.m
        src/GCControllerDirectionPad.m
        src/_GCControllerDirectionPad.m
        src/GCGamepad.m
        src/GCMicroGamepad.m
        src/_GCMicroGamepad.m
        src/_GCGamepad.m
        src/GCExtendedGamepad.m
        src/_GCExtendedGamepad.m
        src/GCXboxGamepad.m
        src/GCDualShockGamepad.m
        src/GCDualSenseGamepad.m
        src/GCKeyboard.m
        src/GCKeys.m
        src/GCInputNames.m
        src/GCElementSpecs.m
        src/GCTypes.m
        src/GCDeviceCursor.m
        src/GCControllerTouchpad.m
        src/GCDualSenseAdaptiveTrigger.m
        src/GCDirectionalGamepad.m
        src/GCDeviceLight.m
        src/GCDeviceBattery.m
        src/GCProductCategories.m
        src/GCControllerSFDelegate.m
        src/GCControllerMBDelegate.m
        src/GCControllerCBDelegate.m
        src/GCController.m
        src/GCWirelessDiscovery.m
        src/GCColor.m
        src/GCMouse.m
        src/GCPhysicalInputProfile.m
        src/GCEventViewController.m
        src/_GCController.m
        src/GCGamepadSnapshot.m
        src/_GCGamepadSnapshot.m
        src/GCMicroGamepadSnapshot.m
        src/_GCMicroGamepadSnapshot.m
        src/GCExtendedGamepadSnapshot.m
        src/_GCExtendedGamepadSnapshot.m
        src/GCMotion.m
        src/_GCACHomeButton.m
        src/_GCMFiGamepadControllerProfile.m
        src/_GCMFiExtendedGamepadControllerProfile.m
        src/_GCAppleTVRemoteControllerProfile.m

    DEPENDENCIES
        system
        objc
        Foundation
        IOKit
        AppKit
)
