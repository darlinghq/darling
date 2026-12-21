// Copyright (C) 2026 Lubos Dolezel
//
// A program that imports these names must be able to load: /System/Library/PrivateFrameworks/AXRuntime.framework/Versions/A/AXRuntime exports the functions and data below,
// defines the classes, and the string constants have the values observed on macOS 26.7.3.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static const char *const functions[] = {
    "AXAttributeForXCAttribute",
    NULL
};
static const char *const classes[] = { NULL };
static const char *const strings[][2] = {
    {"kAXXCAttributeAbsoluteValue", "kAXXCAttributeAbsoluteValue"},
    {"kAXXCAttributeActiveKeyboard", "kAXXCAttributeActiveKeyboard"},
    {"kAXXCAttributeApplication", "kAXXCAttributeApplication"},
    {"kAXXCAttributeApplicationOrientation", "kAXXCAttributeApplicationOrientation"},
    {"kAXXCAttributeAutomationType", "kAXXCAttributeAutomationType"},
    {"kAXXCAttributeAvailableKeyplanes", "kAXXCAttributeAvailableKeyplanes"},
    {"kAXXCAttributeBannerIsStickyAttribute", "kAXXCAttributeBannerIsStickyAttribute"},
    {"kAXXCAttributeCallState", "kAXXCAttributeCallState"},
    {"kAXXCAttributeCenterPoint", "kAXXCAttributeCenterPoint"},
    {"kAXXCAttributeChildren", "kAXXCAttributeChildren"},
    {"kAXXCAttributeChildrenCount", "kAXXCAttributeChildrenCount"},
    {"kAXXCAttributeCustomActions", "kAXXCAttributeCustomActions"},
    {"kAXXCAttributeDatePickerComponentType", "kAXXCAttributeDatePickerComponentType"},
    {"kAXXCAttributeDatePickerPossibleValues", "kAXXCAttributeDatePickerPossibleValues"},
    {"kAXXCAttributeElementBaseType", "kAXXCAttributeElementBaseType"},
    {"kAXXCAttributeElementType", "kAXXCAttributeElementType"},
    {"kAXXCAttributeFauxCollectionViewCellsDisabled", "kAXXCAttributeFauxCollectionViewCellsDisabled"},
    {"kAXXCAttributeFocusedApplications", "kAXXCAttributeFocusedApplications"},
    {"kAXXCAttributeFrame", "kAXXCAttributeFrame"},
    {"kAXXCAttributeHasNativeFocus", "kAXXCAttributeHasNativeFocus"},
    {"kAXXCAttributeHasVariantKeys", "kAXXCAttributeHasVariantKeys"},
    {"kAXXCAttributeHeaderElements", "kAXXCAttributeHeaderElements"},
    {"kAXXCAttributeHorizontalSizeClass", "kAXXCAttributeHorizontalSizeClass"},
    {"kAXXCAttributeIdentifier", "kAXXCAttributeIdentifier"},
    {"kAXXCAttributeInputIdentifier", "kAXXCAttributeInputIdentifier"},
    {"kAXXCAttributeIsAppSwitcherVisible", "kAXXCAttributeIsAppSwitcherVisible"},
    {"kAXXCAttributeIsComboBox", "kAXXCAttributeIsComboBox"},
    {"kAXXCAttributeIsElement", "kAXXCAttributeIsElement"},
    {"kAXXCAttributeIsOpaqueElementProvider", "kAXXCAttributeIsOpaqueElementProvider"},
    {"kAXXCAttributeIsRemoteElement", "kAXXCAttributeIsRemoteElement"},
    {"kAXXCAttributeIsStarkElement", "kAXXCAttributeIsStarkElement"},
    {"kAXXCAttributeIsUserInteractionEnabled", "kAXXCAttributeIsUserInteractionEnabled"},
    {"kAXXCAttributeIsValid", "kAXXCAttributeIsValid"},
    {"kAXXCAttributeIsVisible", "kAXXCAttributeIsVisible"},
    {"kAXXCAttributeKeyboardKeyRepresentedString", "kAXXCAttributeKeyboardKeyRepresentedString"},
    {"kAXXCAttributeLabel", "kAXXCAttributeLabel"},
    {"kAXXCAttributeLanguage", "kAXXCAttributeLanguage"},
    {"kAXXCAttributeLocalizationBundleID", "kAXXCAttributeLocalizationBundleID"},
    {"kAXXCAttributeLocalizationBundlePath", "kAXXCAttributeLocalizationBundlePath"},
    {"kAXXCAttributeLocalizedStringKey", "kAXXCAttributeLocalizedStringKey"},
    {"kAXXCAttributeLocalizedStringTableName", "kAXXCAttributeLocalizedStringTableName"},
    {"kAXXCAttributeMainWindow", "kAXXCAttributeMainWindow"},
    {"kAXXCAttributeMaxScrubberPosition", "kAXXCAttributeMaxScrubberPosition"},
    {"kAXXCAttributeMaxValue", "kAXXCAttributeMaxValue"},
    {"kAXXCAttributeMinScrubberPosition", "kAXXCAttributeMinScrubberPosition"},
    {"kAXXCAttributeMinValue", "kAXXCAttributeMinValue"},
    {"kAXXCAttributeOpaqueElementParent", "kAXXCAttributeOpaqueElementParent"},
    {"kAXXCAttributeParent", "kAXXCAttributeParent"},
    {"kAXXCAttributePassiveEventListenMode", "kAXXCAttributePassiveEventListenMode"},
    {"kAXXCAttributePassiveEventListenModeEventDelay", "kAXXCAttributePassiveEventListenModeEventDelay"},
    {"kAXXCAttributePath", "kAXXCAttributePath"},
    {"kAXXCAttributePickerType", "kAXXCAttributePickerType"},
    {"kAXXCAttributePictureInPictureWindow", "kAXXCAttributePictureInPictureWindow"},
    {"kAXXCAttributePlaceholderValue", "kAXXCAttributePlaceholderValue"},
    {"kAXXCAttributeResponderElement", "kAXXCAttributeResponderElement"},
    {"kAXXCAttributeRunningApplications", "kAXXCAttributeRunningApplications"},
    {"kAXXCAttributeScrollStatus", "kAXXCAttributeScrollStatus"},
    {"kAXXCAttributeSelectedTextRange", "kAXXCAttributeSelectedTextRange"},
    {"kAXXCAttributeSideAppDivider", "kAXXCAttributeSideAppDivider"},
    {"kAXXCAttributeSystemAppApplication", "kAXXCAttributeSystemAppApplication"},
    {"kAXXCAttributeSystemAutomationProperties", "kAXXCAttributeSystemAutomationProperties"},
    {"kAXXCAttributeTraits", "kAXXCAttributeTraits"},
    {"kAXXCAttributeTruncatedValue", "kAXXCAttributeTruncatedValue"},
    {"kAXXCAttributeURL", "kAXXCAttributeURL"},
    {"kAXXCAttributeUserTestingActions", "kAXXCAttributeUserTestingActions"},
    {"kAXXCAttributeUserTestingElements", "kAXXCAttributeUserTestingElements"},
    {"kAXXCAttributeUserTestingSnapshot", "kAXXCAttributeUserTestingSnapshot"},
    {"kAXXCAttributeValidBackingElement", "kAXXCAttributeValidBackingElement"},
    {"kAXXCAttributeValue", "kAXXCAttributeValue"},
    {"kAXXCAttributeVariantKeys", "kAXXCAttributeVariantKeys"},
    {"kAXXCAttributeVerticalSizeClass", "kAXXCAttributeVerticalSizeClass"},
    {"kAXXCAttributeViewControllerClassName", "kAXXCAttributeViewControllerClassName"},
    {"kAXXCAttributeViewControllerTitle", "kAXXCAttributeViewControllerTitle"},
    {"kAXXCAttributeVisibleCells", "kAXXCAttributeVisibleCells"},
    {"kAXXCAttributeVisibleFrame", "kAXXCAttributeVisibleFrame"},
    {"kAXXCAttributeVisibleHorizontalScrollArea", "kAXXCAttributeVisibleHorizontalScrollArea"},
    {"kAXXCAttributeVisiblePoint", "kAXXCAttributeVisiblePoint"},
    {"kAXXCAttributeVisibleSections", "kAXXCAttributeVisibleSections"},
    {"kAXXCAttributeVisibleVerticalScrollArea", "kAXXCAttributeVisibleVerticalScrollArea"},
    {"kAXXCAttributeWindowContextId", "kAXXCAttributeWindowContextId"},
    {"kAXXCAttributeWindowDisplayId", "kAXXCAttributeWindowDisplayId"},
    {"kAXXCParameterizedAttributeApplicationForPosition", "kAXXCParameterizedAttributeApplicationForPosition"},
    {"kAXXCParameterizedAttributeApplicationState", "kAXXCParameterizedAttributeApplicationState"},
    {"kAXXCParameterizedAttributeChildrenWithRange", "kAXXCParameterizedAttributeChildrenWithRange"},
    {"kAXXCParameterizedAttributeContextIdForPoint", "kAXXCParameterizedAttributeContextIdForPoint"},
    {"kAXXCParameterizedAttributeContextIdForPointWithDisplayId", "kAXXCParameterizedAttributeContextIdForPointWithDisplayId"},
    {"kAXXCParameterizedAttributeConvertHostedViewFrame", "kAXXCParameterizedAttributeConvertHostedViewFrame"},
    {"kAXXCParameterizedAttributeConvertHostedViewPosition", "kAXXCParameterizedAttributeConvertHostedViewPosition"},
    {"kAXXCParameterizedAttributeConvertHostedViewPositionFromContext", "kAXXCParameterizedAttributeConvertHostedViewPositionFromContext"},
    {"kAXXCParameterizedAttributeConvertPositionToContext", "kAXXCParameterizedAttributeConvertPositionToContext"},
    {"kAXXCParameterizedAttributeKeyboardKeyForString", "kAXXCParameterizedAttributeKeyboardKeyForString"},
    {"kAXXCParameterizedAttributeUserTestingSnapshotParameterized", "kAXXCParameterizedAttributeUserTestingSnapshotParameterized"},
    {NULL, NULL}
};

int main(void)
{
    void *library = dlopen("/System/Library/PrivateFrameworks/AXRuntime.framework/Versions/A/AXRuntime", RTLD_NOW);
    int failures = 0;

    if (!library) {
        fprintf(stderr, "FAIL: %s\n", dlerror());
        return 1;
    }
    for (size_t i = 0; i < sizeof functions / sizeof *functions; i++) {
        if (functions[i] && !dlsym(library, functions[i])) {
            fprintf(stderr, "FAIL: %s is not exported\n", functions[i]);
            failures++;
        }
    }
    for (size_t i = 0; i < sizeof classes / sizeof *classes; i++) {
        if (classes[i] && !objc_getClass(classes[i])) {
            fprintf(stderr, "FAIL: class %s is not defined\n", classes[i]);
            failures++;
        }
    }
    for (size_t i = 0; i < sizeof strings / sizeof *strings; i++) {
        CFStringRef *symbol = strings[i][0] ? dlsym(library, strings[i][0]) : NULL;
        char buffer[256] = "";

        if (!strings[i][0]) {
            continue;
        }
        if (!symbol || !*symbol || !CFStringGetCString(*symbol, buffer, sizeof buffer, kCFStringEncodingUTF8) || strcmp(buffer, strings[i][1]) != 0) {
            fprintf(stderr, "FAIL: %s is missing or has the wrong value (%s)\n", strings[i][0], buffer);
            failures++;
        }
    }
    if (failures == 0) {
        puts("PASS");
    }
    return failures ? 1 : 0;
}
