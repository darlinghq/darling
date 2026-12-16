#ifndef _MDQUERY_H
#define _MDQUERY_H
#include <CoreFoundation/CoreFoundation.h>
#include <dispatch/dispatch.h>
#include <CoreServices/MDItem.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct __MDQuery * MDQueryRef;

typedef enum {
	kMDQuerySynchronous = 1,
	kMDQueryWantsUpdates = 4,
	kMDQueryAllowFSTranslation = 8
} MDQueryOptionFlags;

typedef struct {
	size_t first_max_num;
	size_t first_max_ms;
	size_t progress_max_num;
	size_t progress_max_ms;
	size_t update_max_num;
	size_t update_max_ms;
} MDQueryBatchingParams;

typedef const void *(*MDQueryCreateResultFunction)(MDQueryRef query, MDItemRef item, void *context);
typedef const void *(*MDQueryCreateValueFunction)(MDQueryRef query, CFStringRef attrName, CFTypeRef attrValue, void *context);
typedef CFComparisonResult (*MDQuerySortComparatorFunction)(const CFTypeRef attrs1[], const CFTypeRef attrs2[], void *context);

extern const CFStringRef kMDQueryProgressNotification;
extern const CFStringRef kMDQueryDidFinishNotification;
extern const CFStringRef kMDQueryDidUpdateNotification;
extern const CFStringRef kMDQueryUpdateAddedItems;
extern const CFStringRef kMDQueryUpdateChangedItems;
extern const CFStringRef kMDQueryUpdateRemovedItems;
extern const CFStringRef kMDQueryResultContentRelevance;

extern const CFStringRef kMDQueryScopeHome;
extern const CFStringRef kMDQueryScopeComputer;
extern const CFStringRef kMDQueryScopeNetwork;
extern const CFStringRef kMDQueryScopeAllIndexed;
extern const CFStringRef kMDQueryScopeComputerIndexed;
extern const CFStringRef kMDQueryScopeNetworkIndexed;

CFTypeID MDQueryGetTypeID(void);

MDQueryRef MDQueryCreate(CFAllocatorRef allocator, CFStringRef queryString, CFArrayRef valueListAttrs, CFArrayRef sortingAttrs);
MDQueryRef MDQueryCreateSubset(CFAllocatorRef allocator, MDQueryRef query, CFStringRef queryString, CFArrayRef valueListAttrs, CFArrayRef sortingAttrs);
MDQueryRef MDQueryCreateForItems(CFAllocatorRef allocator, CFStringRef queryString, CFArrayRef valueListAttrs, CFArrayRef sortingAttrs, CFArrayRef items);

CFStringRef MDQueryCopyQueryString(MDQueryRef query);
CFArrayRef MDQueryCopyValueListAttributes(MDQueryRef query);
CFArrayRef MDQueryCopySortingAttributes(MDQueryRef query);

MDQueryBatchingParams MDQueryGetBatchingParameters(MDQueryRef query);
void MDQuerySetBatchingParameters(MDQueryRef query, MDQueryBatchingParams params);
void MDQuerySetCreateResultFunction(MDQueryRef query, MDQueryCreateResultFunction func, void *context, const CFArrayCallBacks *cb);
void MDQuerySetCreateValueFunction(MDQueryRef query, MDQueryCreateValueFunction func, void *context, const CFArrayCallBacks *cb);
void MDQuerySetDispatchQueue(MDQueryRef query, dispatch_queue_t queue);
void MDQuerySetSearchScope(MDQueryRef query, CFArrayRef scopeDirectories, OptionBits scopeOptions);
void MDQuerySetMaxCount(MDQueryRef query, CFIndex size);

Boolean MDQueryExecute(MDQueryRef query, CFOptionFlags optionFlags);
void MDQueryStop(MDQueryRef query);
void MDQueryDisableUpdates(MDQueryRef query);
void MDQueryEnableUpdates(MDQueryRef query);
Boolean MDQueryIsGatheringComplete(MDQueryRef query);

CFIndex MDQueryGetResultCount(MDQueryRef query);
const void * MDQueryGetResultAtIndex(MDQueryRef query, CFIndex idx);
CFIndex MDQueryGetIndexOfResult(MDQueryRef query, const void *result);
void * MDQueryGetAttributeValueOfResultAtIndex(MDQueryRef query, CFStringRef name, CFIndex idx);
CFArrayRef MDQueryCopyValuesOfAttribute(MDQueryRef query, CFStringRef name);
CFIndex MDQueryGetCountOfResultsWithAttributeValue(MDQueryRef query, CFStringRef name, CFTypeRef value);

Boolean MDQuerySetSortOrder(MDQueryRef query, CFArrayRef sortingAttrs);
Boolean MDQuerySetSortOptionFlagsForAttribute(MDQueryRef query, CFStringRef fieldName, uint32_t flags);
uint32_t MDQueryGetSortOptionFlagsForAttribute(MDQueryRef query, CFStringRef fieldName);
void MDQuerySetSortComparator(MDQueryRef query, MDQuerySortComparatorFunction comparator, void *context);
#if __BLOCKS__
void MDQuerySetSortComparatorBlock(MDQueryRef query, CFComparisonResult (^comparator)(const CFTypeRef attrs1[], const CFTypeRef attrs2[]));
#endif

#ifdef __cplusplus
}
#endif

#endif
