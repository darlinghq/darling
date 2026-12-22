#include <CoreFoundation/CoreFoundation.h>
#include <stdint.h>

// Private Metadata exports that cached Apple images import. Darling has no Spotlight store, so:
// - the attribute-name constants below get the kMDItem convention value (value == symbol name; the
//   underscore-prefixed ones keep the underscore). This is an inference except for _kMDItemUserTags,
//   which matches the com.apple.metadata:_kMDItemUserTags extended attribute name;
// - the query/item SPI functions are no-ops that return 0/NULL/false. Signatures are unknown, so they
//   take no arguments and only return a zero register, which is valid for void, Boolean and pointer
//   returns alike on arm64 and x86_64.

const CFStringRef _kMDItemAdamID = CFSTR("_kMDItemAdamID");
const CFStringRef kMDItemAlternateNames = CFSTR("kMDItemAlternateNames");
const CFStringRef _kMDItemContentChangeDate = CFSTR("_kMDItemContentChangeDate");
const CFStringRef _kMDItemCreationDate = CFSTR("_kMDItemCreationDate");
const CFStringRef _kMDItemCreatorCode = CFSTR("_kMDItemCreatorCode");
const CFStringRef kMDItemDisplayNameInitials = CFSTR("kMDItemDisplayNameInitials");
const CFStringRef kMDItemDocumentIdentifier = CFSTR("kMDItemDocumentIdentifier");
const CFStringRef _kMDItemFileName = CFSTR("_kMDItemFileName");
const CFStringRef _kMDItemFinderFlags = CFSTR("_kMDItemFinderFlags");
const CFStringRef _kMDItemFinderLabel = CFSTR("_kMDItemFinderLabel");
const CFStringRef kMDItemFinderOpenDate = CFSTR("kMDItemFinderOpenDate");
const CFStringRef _kMDItemFSContentType = CFSTR("_kMDItemFSContentType");
const CFStringRef _kMDItemFSContentTypeTree = CFSTR("_kMDItemFSContentTypeTree");
const CFStringRef kMDItemFSCreatorCode = CFSTR("kMDItemFSCreatorCode");
const CFStringRef kMDItemFSFinderFlags = CFSTR("kMDItemFSFinderFlags");
const CFStringRef kMDItemFSTypeCode = CFSTR("kMDItemFSTypeCode");
const CFStringRef _kMDItemHasCustomIcon = CFSTR("_kMDItemHasCustomIcon");
const CFStringRef _kMDItemIsExtensionHidden = CFSTR("_kMDItemIsExtensionHidden");
const CFStringRef _kMDItemIsShared = CFSTR("_kMDItemIsShared");
const CFStringRef _kMDItemIsStationery = CFSTR("_kMDItemIsStationery");
const CFStringRef kMDItemLogicalSize = CFSTR("kMDItemLogicalSize");
const CFStringRef _kMDItemNodeCount = CFSTR("_kMDItemNodeCount");
const CFStringRef _kMDItemOwnerGroupID = CFSTR("_kMDItemOwnerGroupID");
const CFStringRef _kMDItemOwnerName = CFSTR("_kMDItemOwnerName");
const CFStringRef _kMDItemOwnerUserID = CFSTR("_kMDItemOwnerUserID");
const CFStringRef kMDItemPhysicalSize = CFSTR("kMDItemPhysicalSize");
const CFStringRef _kMDItemSharedItemCurrentUserRole = CFSTR("_kMDItemSharedItemCurrentUserRole");
const CFStringRef _kMDItemStaticInterestScore = CFSTR("_kMDItemStaticInterestScore");
const CFStringRef _kMDItemTypeCode = CFSTR("_kMDItemTypeCode");
const CFStringRef _kMDItemURLCanBeHiddenBySystem = CFSTR("_kMDItemURLCanBeHiddenBySystem");
const CFStringRef kMDItemUserCreatedDate = CFSTR("kMDItemUserCreatedDate");
const CFStringRef kMDItemUserModifiedDate = CFSTR("kMDItemUserModifiedDate");
const CFStringRef kMDItemUserSharedReceivedRecipient = CFSTR("kMDItemUserSharedReceivedRecipient");
const CFStringRef kMDItemUserSharedReceivedSender = CFSTR("kMDItemUserSharedReceivedSender");
const CFStringRef kMDItemUserSharedReceivedSenderHandle = CFSTR("kMDItemUserSharedReceivedSenderHandle");
const CFStringRef kMDItemUserSharedSentRecipient = CFSTR("kMDItemUserSharedSentRecipient");
const CFStringRef kMDItemUserSharedSentSender = CFSTR("kMDItemUserSharedSentSender");
const CFStringRef _kMDItemUserTags = CFSTR("_kMDItemUserTags");
const CFStringRef kMDItemUserTags = CFSTR("kMDItemUserTags");
const CFStringRef kMDAttributePreviewValues = CFSTR("kMDAttributePreviewValues");
const CFStringRef kMDQueryResultMatchedFields = CFSTR("kMDQueryResultMatchedFields");
const CFStringRef kMDQueryResultMenuRelevance = CFSTR("kMDQueryResultMenuRelevance");
const CFStringRef kMDQueryResultNewMatchedExtraQueriesField = CFSTR("kMDQueryResultNewMatchedExtraQueriesField");
const CFStringRef kMDQueryScopeMyFiles = CFSTR("kMDQueryScopeMyFiles");

// Observed on macOS 26.1 (X23): CFStrings whose text equals the symbol name, except where noted.
const CFStringRef kMDQueryHasUpdateNotification = CFSTR("kMDQueryHasUpdateNotification");
const CFStringRef kMDQueryOptionContextIdentifier = CFSTR("kMDQueryOptionContextIdentifier");
const CFStringRef kMDConfigCurrentSearchLevel = CFSTR("kMDConfigCurrentSearchLevel");
const CFStringRef kMDConfigSearchLevelReadWrite = CFSTR("kMDConfigSearchLevelReadWrite");
const CFStringRef _kMDQueryItemInScopeForRankingOnly = CFSTR("_kMDQueryItemInScopeForRankingOnly");
const CFStringRef _kMDQueryScope = CFSTR("_kMDQueryScope");
const CFStringRef kMDIndexingNotificationCurrentlyIndexing = CFSTR("CurrentlyIndexing");
const CFStringRef kMDServerPortName = CFSTR("com.apple.metadata.mds.legacy");
const CFStringRef kMDSPreferencesName = CFSTR("com.apple.SpotlightServer");
// An integer, not an object (unit not observed).
const int64_t kMDSTimeoutLong = 10000;
// Exported but NULL on macOS.
const CFStringRef kMDQueryStringMatchAllMetadataOrContent = NULL;

// NSString constant exported from Metadata; sibling of NSMetadataQueryLocalComputerScope (kMDQueryScopeComputer), inferred.
const CFStringRef NSMetadataQueryIndexedNetworkScope = CFSTR("kMDQueryScopeNetworkIndexed");

#define MD_ZERO_STUB(name) uintptr_t name(void) { return 0; }

MD_ZERO_STUB(_MDQuerySetAttributedUserQuery)
MD_ZERO_STUB(_MDQuerySetClientBundleID)
MD_ZERO_STUB(_MDQuerySetCompletionOptions)
MD_ZERO_STUB(_MDQuerySetCompletionQuery)
MD_ZERO_STUB(_MDQuerySetCompletionQueryWithWeights)
MD_ZERO_STUB(_MDQuerySetCompletionResultCount)
MD_ZERO_STUB(_MDQuerySetDateSortedL1)
MD_ZERO_STUB(_MDQuerySetHasUpdateNotification)
MD_ZERO_STUB(_MDQuerySetMatchesOnlyFinderFiles)
MD_ZERO_STUB(_MDQuerySetMaxCountPerGroup)
MD_ZERO_STUB(_MDQuerySetMDFilterQueries)
MD_ZERO_STUB(_MDQuerySetNoProgress)
MD_ZERO_STUB(_MDQuerySetPommesRanking)
MD_ZERO_STUB(_MDQuerySetQueryUnderstanding)
MD_ZERO_STUB(_MDQuerySetRankingTerms)
MD_ZERO_STUB(_MDQuerySetSearchScopes)
MD_ZERO_STUB(_MDQuerySetSortFlagsForAttribute)
MD_ZERO_STUB(_MDQuerySetTokenRewrites)
MD_ZERO_STUB(MDQuerySetMatchesSupportFiles)
MD_ZERO_STUB(_MDQueryDontEnforceTopN)
MD_ZERO_STUB(_MDQuerySortDatesDescending)
MD_ZERO_STUB(_MDQueryProcessUpdates)
MD_ZERO_STUB(_MDQueryGetAttributeValueOfResultAtIndexForGroup)
MD_ZERO_STUB(_MDQueryGetAttributeValuesOfResultAtIndex)
MD_ZERO_STUB(_MDItemMarkAsCreated)
MD_ZERO_STUB(_MDItemMarkAsModified)
MD_ZERO_STUB(_MDItemMarkAsPrinted)
MD_ZERO_STUB(_MDItemMarkAsReceived)
MD_ZERO_STUB(_MDItemMarkAsSent)
MD_ZERO_STUB(_MDItemMarkAsUsed)
MD_ZERO_STUB(_MDItemMarkAsUsedWithURL)
MD_ZERO_STUB(_MDItemMarkAsUsedWithURLAndAbsoluteTime)
MD_ZERO_STUB(_MDItemRemoveAttributesWithURL)
MD_ZERO_STUB(_MDItemSetAttributesWithURL)
MD_ZERO_STUB(MDItemRemoveAttribute)
MD_ZERO_STUB(MDItemSetAttributes)
MD_ZERO_STUB(MDItemsSetAttributes)
MD_ZERO_STUB(MDItemsSetAttributesNoExAttr)
