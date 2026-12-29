/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesSupport/NotesSupport.h>

NSString *ICKeyPathFromSelector(SEL selector)
{
	return NSStringFromSelector(selector);
}

void *ICKeyPathFromSelectors(void)
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		NSLog(@"NotesSupport: ICKeyPathFromSelectors is not implemented");
	});
	return NULL;
}

void dispatchMainAfterDelay(NSTimeInterval delay, dispatch_block_t block)
{
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(delay * NSEC_PER_SEC)), dispatch_get_main_queue(), block);
}

void performBlockOnMainThread(dispatch_block_t block)
{
	if ([NSThread isMainThread])
		block();
	else
		dispatch_async(dispatch_get_main_queue(), block);
}

void performBlockOnMainThreadAndWait(dispatch_block_t block)
{
	if ([NSThread isMainThread])
		block();
	else
		dispatch_sync(dispatch_get_main_queue(), block);
}

BOOL ICDebugModeEnabled(void) { return NO; }
BOOL ICUseCoreDataCoreSpotlightIntegration(void) { return NO; }
BOOL ICInternalSettingsIsAlexandriaDemoModeEnabled(void) { return NO; }
BOOL ICInternalSettingsIsAlexandriaEnabled(void) { return NO; }
BOOL ICInternalSettingsIsAppleAccountBrandingEnabled(void) { return NO; }
BOOL ICInternalSettingsIsAudioTranscriptionEnabled(void) { return NO; }
BOOL ICInternalSettingsIsCallRecordingEnabled(void) { return NO; }
BOOL ICInternalSettingsIsCollapsibleSectionsEnabled(void) { return NO; }
BOOL ICInternalSettingsIsEmphasisEnabled(void) { return NO; }
BOOL ICInternalSettingsIsGreyParrotEnabled(void) { return NO; }
BOOL ICInternalSettingsIsLockedNotesV1NeoEnabled(void) { return NO; }
BOOL ICInternalSettingsIsMathEnabled(void) { return NO; }
BOOL ICInternalSettingsIsMentionNotificationsDisabled(void) { return NO; }
BOOL ICInternalSettingsIsPDFsInNotesEnabled(void) { return NO; }
BOOL ICInternalSettingsIsSelectionStateTrackingEnabled(void) { return NO; }
BOOL ICInternalSettingsIsTextKit2Enabled(void) { return YES; }
BOOL ICInternalSettingsShouldPreserveImportedCallRecordingData(void) { return YES; }
