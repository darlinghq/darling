#ifndef _MDQUERY_H
#define _MDQUERY_H
#include <CoreFoundation/CFBase.h>
#include <CoreFoundation/CFString.h>
#include <CoreFoundation/CFArray.h>
#include <dispatch/dispatch.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef CFTypeRef MDQueryRef;

extern CFStringRef kMDQueryDidFinishNotification;
extern CFStringRef kMDQueryDidUpdateNotification;
extern CFStringRef kMDQueryUpdateAddedItems;
extern CFStringRef kMDQueryUpdateChangedItems;
extern CFStringRef kMDQueryUpdateRemovedItems;

MDQueryRef MDQueryCreate(CFAllocatorRef allocator, CFStringRef queryString, CFArrayRef valueListAttrs, CFArrayRef sortingAttrs);

void MDQueryDisableUpdates(MDQueryRef query);

void MDQueryEnableUpdates(MDQueryRef query);

Boolean MDQueryExecute(MDQueryRef query, CFOptionFlags optionFlags);

void * MDQueryGetAttributeValueOfResultAtIndex(MDQueryRef query, CFStringRef name, CFIndex idx);

const void * MDQueryGetResultAtIndex(MDQueryRef query, CFIndex idx);

CFIndex MDQueryGetResultCount(MDQueryRef query);

void MDQuerySetSearchScope(MDQueryRef query, CFArrayRef scopeDirectories, OptionBits scopeOptions);

void MDQueryStop(MDQueryRef query);

// Sets the dispatch queue on which MDQueryExecute delivers results. MDQuery is not implemented (MDQueryCreate returns
// NULL), so no query exists to deliver results and the call has nothing to set.
void MDQuerySetDispatchQueue(MDQueryRef query, dispatch_queue_t queue);



#ifdef __cplusplus
}
#endif

#endif

