#ifndef _CS_MDLABEL_H_
#define _CS_MDLABEL_H_

#include <CoreFoundation/CoreFoundation.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct __MDLabel * MDLabelRef;

extern const CFStringRef kMDLabelBundleURL;
extern const CFStringRef kMDLabelContentChangeDate;
extern const CFStringRef kMDLabelDisplayName;
extern const CFStringRef kMDLabelIconData;
extern const CFStringRef kMDLabelIconUUID;
extern const CFStringRef kMDLabelIsMutuallyExclusiveSetMember;
extern const CFStringRef kMDLabelKind;
extern const CFStringRef kMDLabelSetsFinderColor;
extern const CFStringRef kMDLabelUUID;
extern const CFStringRef kMDLabelVisibility;
extern const CFStringRef kMDLabelKindIsMutuallyExclusiveSetKey;
extern const CFStringRef kMDLabelKindVisibilityKey;
extern const CFStringRef kMDPrivateVisibility;
extern const CFStringRef kMDPublicVisibility;

CFTypeRef MDLabelCopyAttribute(MDLabelRef label, CFStringRef name);
CFStringRef MDLabelCopyAttributeName(MDLabelRef label);
CFArrayRef MDCopyLabelsMatchingExpression(CFStringRef simpleQueryString);
MDLabelRef MDCopyLabelWithUUID(CFUUIDRef labelUUID);

#ifdef __cplusplus
}
#endif

#endif
