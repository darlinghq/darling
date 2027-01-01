/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static const char symbols[] =
	"TrackMouseRegion\0IsEventInMask\0GetLastUserEventTime\0"
	"CopyServicesMenuCommandKeys\0AXUIElementCreateWithHIObjectAndIdentifier\0AXUIElementGetHIObject\0"
	"AXUIElementGetIdentifier\0AXNotificationHIObjectNotify\0HICopyAccessibilityRoleDescription\0"
	"HICopyAccessibilityActionDescription\0CreateMouseTrackingRegion\0RetainMouseTrackingRegion\0"
	"ReleaseMouseTrackingRegion\0ChangeMouseTrackingRegion\0ClipMouseTrackingRegion\0"
	"GetMouseTrackingRegionID\0GetMouseTrackingRegionRefCon\0MoveMouseTrackingRegion\0"
	"SetMouseTrackingRegionEnabled\0ClipWindowMouseTrackingRegions\0MoveWindowMouseTrackingRegions\0"
	"SetWindowMouseTrackingRegionsEnabled\0ReleaseWindowMouseTrackingRegions\0MacCreateEvent\0"
	"CopyEventAs\0InvokeEventComparatorUPP\0NewEventLoopIdleTimerUPP\0"
	"DisposeEventLoopIdleTimerUPP\0InvokeEventLoopTimerUPP\0InvokeEventLoopIdleTimerUPP\0"
	"InstallEventLoopIdleTimer\0InstallStandardEventHandler\0HIArchiveGetTypeID\0"
	"HIArchiveCreateForEncoding\0HIArchiveEncodeBoolean\0HIArchiveEncodeNumber\0"
	"HIArchiveEncodeCFType\0HIArchiveCopyEncodedData\0HIArchiveCreateForDecoding\0"
	"HIArchiveDecodeBoolean\0HIArchiveDecodeNumber\0HIArchiveCopyDecodedCFType\0"
	"HIGetScaleFactor\0HIPointConvert\0HIRectConvert\0"
	"HISizeConvert\0HIObjectRegisterSubclass\0HIObjectUnregisterClass\0"
	"HIObjectCreate\0HIObjectGetEventTarget\0HIObjectPrintDebugInfo\0"
	"HIObjectCopyClassID\0HIObjectIsOfClass\0HIObjectDynamicCast\0"
	"HIObjectCreateFromBundle\0HIObjectIsAccessibilityIgnored\0HIObjectSetAccessibilityIgnored\0"
	"HIObjectSetAuxiliaryAccessibilityAttribute\0HIObjectOverrideAccessibilityContainment\0HIObjectIsArchivingIgnored\0"
	"HIObjectSetArchivingIgnored\0HIObjectCopyCustomArchiveData\0HIObjectSetCustomArchiveData\0"
	"HIShapeSetQDClip\0GetTextAndEncodingFromCFString\0HIToolbarCreate\0"
	"HIToolbarGetAttributes\0HIToolbarChangeAttributes\0HIToolbarGetDisplayMode\0"
	"HIToolbarSetDisplayMode\0HIToolbarGetDisplaySize\0HIToolbarSetDisplaySize\0"
	"HIToolbarCopyIdentifier\0HIToolbarSetItemsWithIdentifiers\0HIToolbarCopyItems\0"
	"HIToolbarCreateItemWithIdentifier\0HIToolbarInsertItemAtIndex\0HIToolbarAppendItem\0"
	"HIToolbarRemoveItemAtIndex\0HIToolbarSetDelegate\0HIToolbarGetDelegate\0"
	"HIToolbarItemCreate\0HIToolbarItemCopyIdentifier\0HIToolbarItemGetAttributes\0"
	"HIToolbarItemChangeAttributes\0HIToolbarItemGetAttributesInWindow\0HIToolbarItemChangeAttributesInWindow\0"
	"HIToolbarGetSelectedItemInWindow\0HIToolbarItemSetLabel\0HIToolbarItemCopyLabel\0"
	"HIToolbarItemSetHelpText\0HIToolbarItemCopyHelpText\0HIToolbarItemSetCommandID\0"
	"HIToolbarItemGetCommandID\0HIToolbarItemSetIconRef\0HIToolbarItemSetImage\0"
	"HIToolbarItemCopyImage\0HIToolbarItemSetMenu\0HIToolbarItemCopyMenu\0"
	"HIToolbarItemGetToolbar\0HIToolbarItemIsEnabled\0HIToolbarItemSetEnabled\0"
	"HIToolbarItemConfigDataChanged\0HIViewCountSubviews\0HIViewGetIndexedSubview\0"
	"HIViewIsLatentlyVisible\0HIViewIsCompositingEnabled\0HIViewSetText\0"
	"HIViewCopyText\0HIViewGetViewSize\0HIViewSetViewSize\0"
	"HIViewIsValid\0HIViewSetID\0HIViewGetID\0"
	"HIViewGetKind\0HIViewPlaceInSuperviewAt\0HIViewReshapeStructure\0"
	"HIViewRegionChanged\0HIViewCopyShape\0HIViewGetOptimalBounds\0"
	"HIViewGetPartHit\0HIViewNewTrackingArea\0HIViewChangeTrackingArea\0"
	"HIViewGetTrackingAreaID\0HIViewDisposeTrackingArea\0HIViewGetNeedsDisplay\0"
	"HIViewSetNeedsDisplayInShape\0HIViewSetNeedsDisplayInRegion\0HIViewFlashDirtyArea\0"
	"HIViewGetSizeConstraints\0HIViewConvertRegion\0HIViewScrollRect\0"
	"HIViewAdvanceFocus\0HIViewGetFocusPart\0HIViewSubtreeContainsFocus\0"
	"HIViewSetNextFocus\0HIViewSetFirstSubViewFocus\0HIViewGetLayoutInfo\0"
	"HIViewSetLayoutInfo\0HIViewSuspendLayout\0HIViewResumeLayout\0"
	"HIViewIsLayoutActive\0HIViewIsLayoutLatentlyActive\0HIViewApplyLayout\0"
	"HIViewGetAttributes\0HIViewChangeAttributes\0HIViewCreateOffscreenImage\0"
	"HIViewDrawCGImage\0HIViewGetFeatures\0HIViewChangeFeatures\0"
	"HICreateTransformedCGImage\0HIViewGetEventTarget\0HIGrowBoxViewSetTransparent\0"
	"HIGrowBoxViewIsTransparent\0HIScrollViewCreate\0HIScrollViewSetScrollBarAutoHide\0"
	"HIScrollViewGetScrollBarAutoHide\0HIScrollViewNavigate\0HIScrollViewCanNavigate\0"
	"HIImageViewCreate\0HIImageViewSetOpaque\0HIImageViewIsOpaque\0"
	"HIImageViewSetAlpha\0HIImageViewGetAlpha\0HIImageViewSetScaleToFit\0"
	"HIImageViewGetScaleToFit\0HIImageViewSetImage\0HIImageViewCopyImage\0"
	"HIComboBoxCreate\0HIComboBoxGetItemCount\0HIComboBoxInsertTextItemAtIndex\0"
	"HIComboBoxAppendTextItem\0HIComboBoxCopyTextItemAtIndex\0HIComboBoxRemoveItemAtIndex\0"
	"HIComboBoxChangeAttributes\0HIComboBoxGetAttributes\0HIComboBoxIsListVisible\0"
	"HIComboBoxSetListVisible\0HISearchFieldCreate\0HISearchFieldSetSearchMenu\0"
	"HISearchFieldGetSearchMenu\0HISearchFieldChangeAttributes\0HISearchFieldGetAttributes\0"
	"HISearchFieldSetDescriptiveText\0HISearchFieldCopyDescriptiveText\0HIMenuViewGetMenu\0"
	"HISegmentedViewCreate\0HISegmentedViewSetSegmentCount\0HISegmentedViewGetSegmentCount\0"
	"HISegmentedViewSetSegmentBehavior\0HISegmentedViewGetSegmentBehavior\0HISegmentedViewChangeSegmentAttributes\0"
	"HISegmentedViewGetSegmentAttributes\0HISegmentedViewSetSegmentValue\0HISegmentedViewGetSegmentValue\0"
	"HISegmentedViewSetSegmentEnabled\0HISegmentedViewIsSegmentEnabled\0HISegmentedViewSetSegmentCommand\0"
	"HISegmentedViewGetSegmentCommand\0HISegmentedViewSetSegmentLabel\0HISegmentedViewCopySegmentLabel\0"
	"HISegmentedViewSetSegmentContentWidth\0HISegmentedViewGetSegmentContentWidth\0HISegmentedViewSetSegmentImage\0"
	"HISegmentedViewGetSegmentImageContentType\0HISegmentedViewCopySegmentImage\0HIApplicationGetCurrent\0"
	"SetApplicationDockTileImage\0OverlayApplicationDockTileImage\0RestoreApplicationDockTileImage\0"
	"BeginCGContextForApplicationDockTile\0EndCGContextForApplicationDockTile\0BeginQDContextForApplicationDockTile\0"
	"EndQDContextForApplicationDockTile\0CreateCGImageFromPixMaps\0GetApplicationScript\0"
	"HIAboutBox\0HISearchWindowShow\0NewTXNFindUPP\0"
	"NewTXNActionNameMapperUPP\0NewTXNContextualMenuSetupUPP\0NewTXNScrollInfoUPP\0"
	"DisposeTXNFindUPP\0DisposeTXNActionNameMapperUPP\0DisposeTXNContextualMenuSetupUPP\0"
	"DisposeTXNScrollInfoUPP\0InvokeTXNFindUPP\0InvokeTXNActionNameMapperUPP\0"
	"InvokeTXNContextualMenuSetupUPP\0InvokeTXNScrollInfoUPP\0TXNDrawObject\0"
	"TXNBeginActionGroup\0TXNEndActionGroup\0TXNCanUndoAction\0"
	"TXNCanRedoAction\0TXNSetActionNameMapper\0TXNCountRunsInRange\0"
	"TXNGetIndexedRunInfoFromRange\0TXNWriteRangeToCFURL\0TXNReadFromCFURL\0"
	"TXNCopyTypeIdentifiersForRange\0TXNFlattenObjectToCFDataRef\0TXNPageSetup\0"
	"TXNPrint\0TXNSetFontDefaults\0TXNGetFontDefaults\0"
	"TXNNewFontMenuObject\0TXNGetFontMenuHandle\0TXNDisposeFontMenuObject\0"
	"TXNDoFontMenuSelection\0TXNPrepareFontMenu\0TXNDrawUnicodeTextBox\0"
	"TXNGetCountForActionType\0TXNClearCountForActionType\0TXNSetHIRectBounds\0"
	"TXNGetHIRect\0TXNRecalcTextLayout\0TXNScroll\0"
	"TXNRegisterScrollInfoProc\0TXNSetScrollbarState\0TXNHIPointToOffset\0"
	"TXNOffsetToHIPoint\0TXNDragTracker\0TXNDragReceiver\0"
	"TXNSetCommandEventSupport\0TXNGetCommandEventSupport\0TXNSetSpellCheckAsYouType\0"
	"TXNGetSpellCheckAsYouType\0TXNSetEventTarget\0TXNGetEventTarget\0"
	"TXNSetContextualMenuSetup\0TXNGetAccessibilityHIObject\0HITextViewCreate\0"
	"HITextViewGetTXNObject\0HITextViewSetBackgroundColor\0HITextViewCopyBackgroundColor\0"
	"NewTXNActionKeyMapperUPP\0DisposeTXNActionKeyMapperUPP\0InvokeTXNActionKeyMapperUPP\0"
	"TXNIsObjectAttachedToSpecificWindow\0TXNGetRectBounds\0TXNGetActionChangeCount\0"
	"TXNClearActionChangeCount\0TXNSetDataFromCFURLRef\0NewWindowDefUPP\0"
	"NewWindowPaintUPP\0DisposeWindowDefUPP\0DisposeWindowPaintUPP\0"
	"InvokeWindowDefUPP\0InvokeWindowPaintUPP\0CreateWindowFromResource\0"
	"StoreWindowIntoCollection\0CreateWindowFromCollection\0GetWindowOwnerCount\0"
	"CloneWindow\0GetWindowRetainCount\0RetainWindow\0"
	"ReshapeCustomWindow\0RegisterWindowDefinition\0GetWindowWidgetHilite\0"
	"IsValidWindowClass\0GetAvailableWindowAttributes\0HIWindowChangeClass\0"
	"SetWindowModality\0GetWindowModality\0HIWindowIsDocumentModalTarget\0"
	"GetWindowGroupRetainCount\0SetWindowGroupName\0CopyWindowGroupName\0"
	"GetWindowGroupAttributes\0ChangeWindowGroupAttributes\0SetWindowGroupLevelOfType\0"
	"GetWindowGroupLevelOfType\0SendWindowGroupBehind\0IsWindowContainedInGroup\0"
	"GetWindowGroupSibling\0GetWindowGroupOwner\0SetWindowGroupOwner\0"
	"CountWindowGroupContents\0GetWindowGroupContents\0GetIndexedWindow\0"
	"GetWindowIndex\0GetWindowActivationScope\0SetWindowActivationScope\0"
	"DebugPrintWindowGroup\0DebugPrintAllWindowGroups\0SetThemeTextColorForWindow\0"
	"GetWindowContentPattern\0SetWindowContentPattern\0InstallWindowContentPaintProc\0"
	"ScrollWindowRect\0ScrollWindowRegion\0MacFindWindow\0"
	"FindWindowOfClass\0SetWindowAlternateTitle\0CopyWindowAlternateTitle\0"
	"GetWindowFeatures\0GetWindowStructureWidths\0HIWindowChangeFeatures\0"
	"BeginWindowProxyDrag\0EndWindowProxyDrag\0TrackWindowProxyFromExistingDrag\0"
	"IsWindowPathSelectEvent\0HiliteWindowFrameForDrag\0TransitionWindowAndParent\0"
	"MacMoveWindow\0IsWindowCollapsable\0CreateQDContextForCollapsedWindowDockTile\0"
	"ReleaseQDContextForCollapsedWindowDockTile\0UpdateCollapsedWindowDockTile\0SetWindowDockTileMenu\0"
	"GetWindowDockTileMenu\0SetWindowResizeLimits\0GetWindowResizeLimits\0"
	"ResizeWindow\0GetWindowIdealUserState\0SetWindowIdealUserState\0"
	"GetAvailableWindowPositioningRegion\0MacShowWindow\0MacIsWindowVisible\0"
	"IsWindowLatentVisible\0HIWindowGetAvailability\0HIWindowChangeAvailability\0"
	"GetDrawerOffsets\0SetWindowToolbar\0GetWindowToolbar\0"
	"ShowHideWindowToolbar\0IsWindowToolbarVisible\0HIWindowSetToolbarView\0"
	"HIWindowInvalidateShadow\0HIWindowGetScaleMode\0GetWindowPropertyAttributes\0"
	"ChangeWindowPropertyAttributes\0DragTheRgn\0GetWindowStructurePort\0"
	"MacGetNextWindow\0GetPreviousWindow\0"
	;

int main(void)
{
	const char* frameworks[] = {
		"/System/Library/Frameworks/Carbon.framework/Frameworks/HIToolbox.framework/HIToolbox",
		"/System/Library/Frameworks/Carbon.framework/Carbon",
	};
	unsigned missing = 0;
	for (unsigned i = 0; i < sizeof(frameworks) / sizeof(*frameworks); i++)
	{
		void* framework = dlopen(frameworks[i], RTLD_LAZY | RTLD_LOCAL);
		if (!framework)
		{
			fprintf(stderr, "%s\n", dlerror());
			return 1;
		}
		for (const char* name = symbols; *name; name += strlen(name) + 1)
		{
			if (!dlsym(framework, name))
			{
				fprintf(stderr, "%s: %s\n", frameworks[i], name);
				missing++;
			}
		}
		dlclose(framework);
	}
	return missing != 0;
}
