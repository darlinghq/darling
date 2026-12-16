#include <CoreServices/MDLabel.h>

// Darling has no Spotlight label store: no label exists, so lookups find nothing. The key
// values follow the kMDItem convention (value == symbol name); only "Public" and "Private" are
// documented in MDLabel.h, the rest are inferred.

const CFStringRef kMDLabelBundleURL = CFSTR("kMDLabelBundleURL");
const CFStringRef kMDLabelContentChangeDate = CFSTR("kMDLabelContentChangeDate");
const CFStringRef kMDLabelDisplayName = CFSTR("kMDLabelDisplayName");
const CFStringRef kMDLabelIconData = CFSTR("kMDLabelIconData");
const CFStringRef kMDLabelIconUUID = CFSTR("kMDLabelIconUUID");
const CFStringRef kMDLabelIsMutuallyExclusiveSetMember = CFSTR("kMDLabelIsMutuallyExclusiveSetMember");
const CFStringRef kMDLabelKind = CFSTR("kMDLabelKind");
const CFStringRef kMDLabelSetsFinderColor = CFSTR("kMDLabelSetsFinderColor");
const CFStringRef kMDLabelUUID = CFSTR("kMDLabelUUID");
const CFStringRef kMDLabelVisibility = CFSTR("kMDLabelVisibility");
const CFStringRef kMDLabelKindIsMutuallyExclusiveSetKey = CFSTR("kMDLabelKindIsMutuallyExclusiveSetKey");
const CFStringRef kMDLabelKindVisibilityKey = CFSTR("kMDLabelKindVisibilityKey");
const CFStringRef kMDPrivateVisibility = CFSTR("Private");
const CFStringRef kMDPublicVisibility = CFSTR("Public");

CFTypeRef MDLabelCopyAttribute(MDLabelRef label, CFStringRef name) {
	return NULL;
}

CFStringRef MDLabelCopyAttributeName(MDLabelRef label) {
	return NULL;
}

CFArrayRef MDCopyLabelsMatchingExpression(CFStringRef simpleQueryString) {
	return CFArrayCreate(kCFAllocatorSystemDefault, NULL, 0, &kCFTypeArrayCallBacks);
}

MDLabelRef MDCopyLabelWithUUID(CFUUIDRef labelUUID) {
	return NULL;
}
