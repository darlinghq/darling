#include <HIToolbox/CarbonEvents.h>
#include <CoreFoundation/CFArray.h>
#include <assert.h>

int main(void)
{
    CFArrayRef hotKeys = NULL;
    assert(CopySymbolicHotKeys(&hotKeys) == noErr);
    assert(hotKeys != NULL);
    assert(CFGetTypeID(hotKeys) == CFArrayGetTypeID());
    assert(CFArrayGetCount(hotKeys) == 0);
    CFRelease(hotKeys);

    assert(GetSymbolicHotKeyMode() == kHIHotKeyModeAllEnabled);
    void *outer = PushSymbolicHotKeyMode(kHIHotKeyModeAllDisabled);
    assert(outer != NULL);
    assert(GetSymbolicHotKeyMode() == kHIHotKeyModeAllDisabled);

    void *inner = PushSymbolicHotKeyMode(kHIHotKeyModeAllDisabledExceptUniversalAccess);
    assert(inner != NULL && inner != outer);
    assert(GetSymbolicHotKeyMode() == kHIHotKeyModeAllDisabledExceptUniversalAccess);

    PopSymbolicHotKeyMode(outer);
    assert(GetSymbolicHotKeyMode() == kHIHotKeyModeAllDisabledExceptUniversalAccess);
    PopSymbolicHotKeyMode(inner);
    assert(GetSymbolicHotKeyMode() == kHIHotKeyModeAllEnabled);

    void *enabled = PushSymbolicHotKeyMode(kHIHotKeyModeAllEnabled);
    assert(enabled != NULL);
    assert(GetSymbolicHotKeyMode() == kHIHotKeyModeAllEnabled);
    PopSymbolicHotKeyMode(enabled);
    assert(GetSymbolicHotKeyMode() == kHIHotKeyModeAllEnabled);
    return 0;
}
