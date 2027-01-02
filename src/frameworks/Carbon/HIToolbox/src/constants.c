#include <CoreFoundation/CoreFoundation.h>
#include <HIToolbox/TextInputSources.h>

/* HIToolbox.framework */
const CFStringRef kTISNotifySelectedKeyboardInputSourceChanged = CFSTR("com.apple.Carbon.TISNotifySelectedKeyboardInputSourceChanged");
const CFStringRef kTISNotifyEnabledKeyboardInputSourcesChanged = CFSTR("com.apple.Carbon.TISNotifyEnabledKeyboardInputSourcesChanged");

// The values are not documented; they are what macOS 10.14.4 and 26.7.3 give (read through the public
// symbols). Test: tests/src/tis_property_keys.c.
const CFStringRef kTISPropertyInputSourceCategory = CFSTR("TISPropertyInputSourceCategory");
const CFStringRef kTISPropertyInputSourceType = CFSTR("TISPropertyInputSourceType");
const CFStringRef kTISPropertyInputSourceIsASCIICapable = CFSTR("TISPropertyInputSourceIsASCIICapable");
const CFStringRef kTISPropertyInputSourceIsEnableCapable = CFSTR("TISPropertyInputSourceIsEnableCapable");
const CFStringRef kTISPropertyInputSourceIsSelectCapable = CFSTR("TISPropertyInputSourceIsSelectCapable");
const CFStringRef kTISPropertyInputSourceIsSelectable = CFSTR("TISPropertyInputSourceIsSelectable");
const CFStringRef kTISPropertyInputSourceIsEnabled = CFSTR("TSMInputSourcePropertyIsEnabled");
const CFStringRef kTISPropertyInputSourceIsSelected = CFSTR("TSMInputSourcePropertyIsSelected");
const CFStringRef kTISPropertyInputSourceIsFromSystem = CFSTR("TISPropertyInputSourceIsFromSystem");
const CFStringRef kTISPropertyInputSourceID = CFSTR("TISPropertyInputSourceID");
const CFStringRef kTISPropertyBundleID = CFSTR("TSMInputSourcePropertyBundleID");
// The value is what macOS 10.14.4 and 26.7.3 give (read through the public symbol); it is not documented.
// Darling has no input modes, so no source has this property. Test: tests/src/tis_input_mode_id.c.
const CFStringRef kTISPropertyInputModeID = CFSTR("TSMInputSourcePropertyInputMode");
// Private; no source has this property either. Test: tests/src/app_string_constants_6.m.
const CFStringRef kTISPropertyIntendedLanguage = CFSTR("TISPropertyIntendedLanguage");
const CFStringRef kTISPropertyVersion = CFSTR("TISPropertyVersion");
const CFStringRef kTISPropertyLocalizedName = CFSTR("TSMInputSourcePropertyLocalizedName");
const CFStringRef kTISPropertyInputSourceLanguages = CFSTR("TISPropertyInputSourceLanguages");
const CFStringRef kTISPropertyUnicodeKeyLayoutData = CFSTR("TISPropertyUnicodeKeyLayoutData");
const CFStringRef kTISPropertyIconRef = CFSTR("TISPropertyIconRef");
const CFStringRef kTISPropertyIconImageURL = CFSTR("TISPropertyIconImageURL");

const CFStringRef kTISCategoryKeyboardInputSource = CFSTR("TISCategoryKeyboardInputSource");
const CFStringRef kTISCategoryPaletteInputSource = CFSTR("TISCategoryPaletteInputSource");
const CFStringRef kTISCategoryInkInputSource = CFSTR("TISCategoryInkInputSource");

const CFStringRef kTISTypeKeyboardLayout = CFSTR("TISTypeKeyboardLayout");
const CFStringRef kTISTypeKeyboardInputMode = CFSTR("TISTypeKeyboardInputMode");
const CFStringRef kTISTypeKeyboardInputMethodModeEnabled = CFSTR("TISTypeKeyboardInputMethodModeEnabled");
const CFStringRef kTISTypeKeyboardInputMethodWithoutModes = CFSTR("TISTypeKeyboardInputMethodWithoutModes");
const CFStringRef kTISTypeCharacterPalette = CFSTR("TISTypeCharacterPalette");
const CFStringRef kTISTypeKeyboardViewer = CFSTR("TISTypeKeyboardViewer");
const CFStringRef kTISTypeInk = CFSTR("TISTypeInk");

const float kHIToolboxVersionNumber = 1163.0;

// The string was read from the exported constant on macOS 26.7.3 (black-box observation).
const CFStringRef kTISPropertyInputSourceIsInvisible = CFSTR("TSMInputSourcePropertyIsInvisible");
