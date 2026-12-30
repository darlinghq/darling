/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _HITOOLBOX_HIVIEW_H_
#define _HITOOLBOX_HIVIEW_H_

// HIView: the view hierarchy of a window's content. The Control Manager's controls are views.

#include <HIToolbox/Controls.h>
#include <HIToolbox/HIGeometry.h>
#include <HIToolbox/HIShape.h>
#include <HIServices/Icons.h>

#ifdef __cplusplus
extern "C" {
#endif

#define kHIViewClassID CFSTR("com.apple.hiview")

typedef ControlID HIViewID;
typedef ControlPartCode HIViewPartCode;
typedef UInt32 HIViewZOrderOp;

enum {
	kHIViewNoPart = 0,
	kHIViewEntireView = 0,
	kHIViewIndicatorPart = 129,
	kHIViewDisabledPart = 254,
	kHIViewInactivePart = 255,
	kHIViewZOrderAbove = 1,
	kHIViewZOrderBelow = 2,
	kHIViewFeatureAllowsSubviews = 2,
	kHIViewFeatureGetsFocusOnClick = 256,
	kHIViewFeatureIsOpaque = 33554432,
	kHIViewFeatureDoesNotDraw = 134217728,
	kHIViewFeatureDoesNotUseSpecialParts = 268435456,
	kHIViewFeatureIdlesWithTimer = 8388608,
	kHIViewFeatureSupportsGhosting = 1,
	kHIViewFeatureAutoToggles = 16384,
};

#if !__LP64__
typedef UInt64 HIViewFeatures;

typedef struct HIViewKind {
	OSType signature;
	OSType kind;
} HIViewKind;

enum {
	kHIViewKindSignatureApple = 'appl',
	kHIViewStructureMetaPart = -1,
	kHIViewContentMetaPart = -2,
	kHIViewOpaqueMetaPart = -3,
	kHIViewClickableMetaPart = -4,
	kHIViewFeatureIgnoresClicks = 1 << 29,
};

#pragma pack(push, 2)
typedef UInt16 HIBindingKind;
enum {
	kHILayoutBindNone = 0,
	kHILayoutBindMin = 1,
	kHILayoutBindMax = 2,
	kHILayoutBindLeft = kHILayoutBindMin,
	kHILayoutBindRight = kHILayoutBindMax,
	kHILayoutBindTop = kHILayoutBindMin,
	kHILayoutBindBottom = kHILayoutBindMax,
};

typedef struct HISideBinding {
	HIViewRef toView;
	HIBindingKind kind;
	float offset;
} HISideBinding;

typedef struct HIBinding {
	HISideBinding top, left, bottom, right;
} HIBinding;

typedef UInt16 HIScaleKind;
enum { kHILayoutScaleAbsolute = 0 };

typedef struct HIAxisScale {
	HIViewRef toView;
	HIScaleKind kind;
	float ratio;
} HIAxisScale;

typedef struct HIScaling {
	HIAxisScale x, y;
} HIScaling;

typedef UInt16 HIPositionKind;
enum {
	kHILayoutPositionNone = 0,
	kHILayoutPositionCenter = 1,
	kHILayoutPositionMin = 2,
	kHILayoutPositionMax = 3,
	kHILayoutPositionLeft = kHILayoutPositionMin,
	kHILayoutPositionRight = kHILayoutPositionMax,
	kHILayoutPositionTop = kHILayoutPositionMin,
	kHILayoutPositionBottom = kHILayoutPositionMax,
};

typedef struct HIAxisPosition {
	HIViewRef toView;
	HIPositionKind kind;
	float offset;
} HIAxisPosition;

typedef struct HIPositioning {
	HIAxisPosition x, y;
} HIPositioning;

typedef struct HILayoutInfo {
	UInt32 version;
	HIBinding binding;
	HIScaling scale;
	HIPositioning position;
} HILayoutInfo;
#pragma pack(pop)

enum { kHILayoutInfoVersionZero = 0 };

OSStatus HIViewGetLayoutInfo(HIViewRef inView, HILayoutInfo* outLayoutInfo);
OSStatus HIViewSetLayoutInfo(HIViewRef inView, const HILayoutInfo* inLayoutInfo);
OSStatus HIViewSuspendLayout(HIViewRef inView);
OSStatus HIViewResumeLayout(HIViewRef inView);
Boolean HIViewIsLayoutActive(HIViewRef inView);
Boolean HIViewIsLayoutLatentlyActive(HIViewRef inView);
OSStatus HIViewApplyLayout(HIViewRef inView);

typedef struct OpaqueHIViewTrackingAreaRef* HIViewTrackingAreaRef;
typedef UInt64 HIViewTrackingAreaID;
typedef UInt32 HIScrollViewAction;
typedef UInt32 HISegmentBehavior;
typedef ControlContentType HIViewImageContentType;
typedef ControlImageContentInfo HIViewImageContentInfo;
typedef SInt16 HIViewContentType;

enum {
	kHIViewContentTextOnly = 0,
	kHIViewContentNone = 0,
	kHIViewContentIconSuiteRef = 129,
	kHIViewContentIconRef = 132,
	kHIViewContentCGImageRef = 134
};

#pragma pack(push, 2)
typedef struct HIViewContentInfo {
	HIViewContentType contentType;
	union {
		IconSuiteRef iconSuite;
		IconRef iconRef;
		CGImageRef imageRef;
	} u;
} HIViewContentInfo;
#pragma pack(pop)

#define kHIGrowBoxViewClassID CFSTR("com.apple.higrowboxview")
#define kHIScrollViewClassID CFSTR("com.apple.HIScrollView")
#define kHIComboBoxClassID CFSTR("com.apple.HIComboBox")
#define kHISearchFieldClassID CFSTR("com.apple.HISearchField")
#define kHIMenuViewClassID CFSTR("com.apple.HIMenuView")
#define kHIStandardMenuViewClassID CFSTR("com.apple.HIStandardMenuView")
#define kHISegmentedViewClassID CFSTR("com.apple.HISegmentedView")

enum {
	kEventParamHIViewTrackingArea = 'ctra',
	typeHIViewTrackingAreaRef = 'ctra',
	kEventControlTrackingAreaEntered = 23,
	kEventControlTrackingAreaExited = 24,
	kHITransformNone = 0,
	kHITransformDisabled = 1,
	kHITransformSelected = 0x4000,
	kControlKindHIGrowBoxView = 'grow',
	kControlKindHIScrollView = 'scrl',
	kEventClassScrollable = 'scrl',
	kEventParamImageSize = 'imsz',
	kEventParamViewSize = 'vwsz',
	kEventParamLineSize = 'lnsz',
	kEventParamOrigin = 'orgn',
	kEventScrollableGetInfo = 1,
	kEventScrollableInfoChanged = 2,
	kEventScrollableScrollTo = 10,
	kHIScrollViewOptionsVertScroll = 1 << 0,
	kHIScrollViewOptionsHorizScroll = 1 << 1,
	kHIScrollViewOptionsAllowGrow = 1 << 2,
	kHIScrollViewValidOptions = 7,
	kHIScrollViewScrollToTop = 1 << 0,
	kHIScrollViewScrollToBottom = 1 << 1,
	kHIScrollViewScrollToLeft = 1 << 2,
	kHIScrollViewScrollToRight = 1 << 3,
	kHIScrollViewPageUp = 1 << 4,
	kHIScrollViewPageDown = 1 << 5,
	kHIScrollViewPageLeft = 1 << 6,
	kHIScrollViewPageRight = 1 << 7,
	kEventClassHIComboBox = 'hicb',
	kEventParamComboBoxListSelectedItemIndex = 'cbli',
	kEventComboBoxListItemSelected = 1,
	kHIComboBoxNoAttributes = 0,
	kHIComboBoxAutoCompletionAttribute = 1 << 0,
	kHIComboBoxAutoDisclosureAttribute = 1 << 1,
	kHIComboBoxAutoSortAttribute = 1 << 2,
	kHIComboBoxAutoSizeListAttribute = 1 << 3,
	kHIComboBoxStandardAttributes = 11,
	kControlKindHIComboBox = 'cbbx',
	kHIComboBoxEditTextPart = 5,
	kHIComboBoxDisclosurePart = 28,
	kHIComboBoxListTag = 'cbls',
	kHIComboBoxListPixelWidthTag = 'cblw',
	kHIComboBoxListPixelHeightTag = 'cblh',
	kHIComboBoxNumVisibleItemsTag = 'cbni',
	kControlKindHISearchField = 'srfd',
	kControlSearchFieldCancelPart = 30,
	kControlSearchFieldMenuPart = 31,
	kHISearchFieldNoAttributes = 0,
	kHISearchFieldAttributesCancel = 1 << 0,
	kHISearchFieldAttributesSearchIcon = 1 << 1,
	kEventClassSearchField = 'srfd',
	kEventSearchFieldCancelClicked = 1,
	kEventSearchFieldSearchClicked = 2,
	kEventClassTextField = 'txfd',
	kEventParamTextSelection = 'txsl',
	kEventParamCandidateText = 'tstx',
	kEventParamReplacementText = 'trtx',
	kEventParamUnconfirmedRange = 'tunr',
	kEventTextAccepted = 1,
	kEventTextShouldChangeInRange = 2,
	kEventTextDidChange = 3,
	kControlKindHIMenuView = 'menu',
	kControlKindHIStandardMenuView = 'smnu',
	kHISegmentedViewKind = 'sgmt',
	kHISegmentBehaviorMomentary = 1,
	kHISegmentBehaviorRadio = 2,
	kHISegmentBehaviorToggles = 3,
	kHISegmentBehaviorSticky = 4,
	kHISegmentNoAttributes = 0,
	kHISegmentSendCmdToUserFocus = 1,
};

OSStatus HIViewNewTrackingArea(HIViewRef inView, HIShapeRef inShape, HIViewTrackingAreaID inID,
	HIViewTrackingAreaRef* outRef);
OSStatus HIViewChangeTrackingArea(HIViewTrackingAreaRef inArea, HIShapeRef inShape);
OSStatus HIViewGetTrackingAreaID(HIViewTrackingAreaRef inArea, HIViewTrackingAreaID* outID);
OSStatus HIViewDisposeTrackingArea(HIViewTrackingAreaRef inArea);
OSStatus HIViewFlashDirtyArea(WindowRef inWindow);
OSStatus HICreateTransformedCGImage(CGImageRef inImage, OptionBits inTransform, CGImageRef* outImage);
OSStatus HIGrowBoxViewSetTransparent(HIViewRef inGrowBoxView, Boolean inTransparent);
Boolean HIGrowBoxViewIsTransparent(HIViewRef inGrowBoxView);
OSStatus HIScrollViewCreate(OptionBits inOptions, HIViewRef* outView);
OSStatus HIScrollViewSetScrollBarAutoHide(HIViewRef inView, Boolean inAutoHide);
Boolean HIScrollViewGetScrollBarAutoHide(HIViewRef inView);
OSStatus HIScrollViewNavigate(HIViewRef inView, HIScrollViewAction inAction);
Boolean HIScrollViewCanNavigate(HIViewRef inView, HIScrollViewAction inAction);
OSStatus HIComboBoxCreate(const HIRect* boundsRect, CFStringRef text, const ControlFontStyleRec* style,
	CFArrayRef list, OptionBits inAttributes, HIViewRef* outComboBox);
ItemCount HIComboBoxGetItemCount(HIViewRef inComboBox);
OSStatus HIComboBoxInsertTextItemAtIndex(HIViewRef inComboBox, CFIndex inIndex, CFStringRef inText);
OSStatus HIComboBoxAppendTextItem(HIViewRef inComboBox, CFStringRef inText, CFIndex* outIndex);
OSStatus HIComboBoxCopyTextItemAtIndex(HIViewRef inComboBox, CFIndex inIndex, CFStringRef* outString);
OSStatus HIComboBoxRemoveItemAtIndex(HIViewRef inComboBox, CFIndex inIndex);
OSStatus HIComboBoxChangeAttributes(HIViewRef inComboBox, OptionBits inAttributesToSet, OptionBits
	inAttributesToClear);
OSStatus HIComboBoxGetAttributes(HIViewRef inComboBox, OptionBits* outAttributes);
Boolean HIComboBoxIsListVisible(HIViewRef inComboBox);
OSStatus HIComboBoxSetListVisible(HIViewRef inComboBox, Boolean inVisible);
OSStatus HISearchFieldCreate(const HIRect* inBounds, OptionBits inAttributes, MenuRef inSearchMenu, CFStringRef
	inDescriptiveText, HIViewRef* outRef);
OSStatus HISearchFieldSetSearchMenu(HIViewRef inSearchField, MenuRef inSearchMenu);
OSStatus HISearchFieldGetSearchMenu(HIViewRef inSearchField, MenuRef* outSearchMenu);
OSStatus HISearchFieldChangeAttributes(HIViewRef inSearchField, OptionBits inAttributesToSet, OptionBits
	inAttributesToClear);
OSStatus HISearchFieldGetAttributes(HIViewRef inSearchField, OptionBits* outAttributes);
OSStatus HISearchFieldSetDescriptiveText(HIViewRef inSearchField, CFStringRef inDescription);
OSStatus HISearchFieldCopyDescriptiveText(HIViewRef inSearchField, CFStringRef* outDescription);
MenuRef HIMenuViewGetMenu(HIViewRef inView);
OSStatus HISegmentedViewCreate(const HIRect* inBounds, HIViewRef* outRef);
OSStatus HISegmentedViewSetSegmentCount(HIViewRef inSegmentedView, UInt32 inSegmentCount);
UInt32 HISegmentedViewGetSegmentCount(HIViewRef inSegmentedView);
OSStatus HISegmentedViewSetSegmentBehavior(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased,
	HISegmentBehavior inBehavior);
HISegmentBehavior HISegmentedViewGetSegmentBehavior(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased);
OSStatus HISegmentedViewChangeSegmentAttributes(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased,
	OptionBits inAttributesToSet, OptionBits inAttributesToClear);
OptionBits HISegmentedViewGetSegmentAttributes(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased);
OSStatus HISegmentedViewSetSegmentValue(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased, SInt32
	inValue);
SInt32 HISegmentedViewGetSegmentValue(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased);
OSStatus HISegmentedViewSetSegmentEnabled(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased, Boolean
	inEnabled);
Boolean HISegmentedViewIsSegmentEnabled(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased);
OSStatus HISegmentedViewSetSegmentCommand(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased, UInt32
	inCommand);
UInt32 HISegmentedViewGetSegmentCommand(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased);
OSStatus HISegmentedViewSetSegmentLabel(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased, CFStringRef
	inLabel);
OSStatus HISegmentedViewCopySegmentLabel(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased, CFStringRef*
	outLabel);
OSStatus HISegmentedViewSetSegmentContentWidth(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased, Boolean
	inAutoCalculateWidth, float inWidth);
float HISegmentedViewGetSegmentContentWidth(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased, Boolean*
	outAutoCalculated);
OSStatus HISegmentedViewSetSegmentImage(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased, const
	HIViewImageContentInfo* inImage);
HIViewImageContentType HISegmentedViewGetSegmentImageContentType(HIViewRef inSegmentedView, UInt32
	inSegmentIndexOneBased);
OSStatus HISegmentedViewCopySegmentImage(HIViewRef inSegmentedView, UInt32 inSegmentIndexOneBased,
	HIViewImageContentInfo* ioImage);

CFIndex HIViewCountSubviews(HIViewRef inView);
OSStatus HIViewGetIndexedSubview(HIViewRef inView, CFIndex inSubviewIndex, HIViewRef* outSubview);
Boolean HIViewIsLatentlyVisible(HIViewRef inView);
Boolean HIViewIsCompositingEnabled(HIViewRef inView);
OSStatus HIViewSetText(HIViewRef inView, CFStringRef inText);
CFStringRef HIViewCopyText(HIViewRef inView);
SInt32 HIViewGetViewSize(HIViewRef inView);
OSStatus HIViewSetViewSize(HIViewRef inView, SInt32 inViewSize);
Boolean HIViewIsValid(HIViewRef inView);
OSStatus HIViewSetID(HIViewRef inView, HIViewID inID);
OSStatus HIViewGetID(HIViewRef inView, HIViewID* outID);
OSStatus HIViewGetKind(HIViewRef inView, HIViewKind* outViewKind);
OSStatus HIViewPlaceInSuperviewAt(HIViewRef inView, float inX, float inY);
OSStatus HIViewGetPartHit(HIViewRef inView, const HIPoint* inPoint, HIViewPartCode* outPart);
OSStatus HIViewGetSizeConstraints(HIViewRef inView, HISize* outMinSize, HISize* outMaxSize);
OSStatus HIViewScrollRect(HIViewRef inView, const HIRect* inRect, float inDX, float inDY);
OSStatus HIViewReshapeStructure(HIViewRef inView);
OSStatus HIViewRegionChanged(HIViewRef inView, HIViewPartCode inRegionCode);
Boolean HIViewGetNeedsDisplay(HIViewRef inView);
OSStatus HIViewSetNeedsDisplayInShape(HIViewRef inView, HIShapeRef inArea, Boolean inNeedsDisplay);
OSStatus HIViewSetNeedsDisplayInRegion(HIViewRef inView, RgnHandle inRgn, Boolean inNeedsDisplay);
OSStatus HIViewGetOptimalBounds(HIViewRef inView, HIRect* outBounds, float* outBaseLineOffset);
OSStatus HIViewConvertRegion(RgnHandle ioRgn, HIViewRef inSourceView, HIViewRef inDestView);
OSStatus HIViewGetFocusPart(HIViewRef inView, HIViewPartCode* outFocusPart);
OSStatus HIViewAdvanceFocus(HIViewRef inRootForFocus, EventModifiers inModifiers);
OSStatus HIViewSetNextFocus(HIViewRef inView, HIViewRef inNextFocus);
OSStatus HIViewSetFirstSubViewFocus(HIViewRef inParent, HIViewRef inSubView);
Boolean HIViewSubtreeContainsFocus(HIViewRef inSubtreeStart);
enum {
	kHIViewAttributeSendCommandToUserFocus = 1 << 0,
	kHIViewAttributeIsFieldEditor = 1 << 1,
	kHIViewSendCommandToUserFocus = kHIViewAttributeSendCommandToUserFocus,
};

OSStatus HIViewGetAttributes(HIViewRef inView, OptionBits* outAttrs);
OSStatus HIViewChangeAttributes(HIViewRef inView, OptionBits inAttrsToSet, OptionBits inAttrsToClear);
OSStatus HIViewGetFeatures(HIViewRef inView, HIViewFeatures* outFeatures);
OSStatus HIViewChangeFeatures(HIViewRef inView, HIViewFeatures inFeaturesToSet, HIViewFeatures inFeaturesToClear);
EventTargetRef HIViewGetEventTarget(HIViewRef inView);
#define kHIImageViewClassID CFSTR("com.apple.HIImageView")
enum {
	kControlKindHIImageView = 'imag',
	kHIImageViewImageTag = 'imag',
};

OSStatus HIImageViewCreate(CGImageRef inImage, ControlRef* outControl);
OSStatus HIImageViewSetOpaque(HIViewRef inView, Boolean inOpaque);
Boolean HIImageViewIsOpaque(HIViewRef inView);
OSStatus HIImageViewSetAlpha(HIViewRef inView, float inAlpha);
float HIImageViewGetAlpha(HIViewRef inView);
OSStatus HIImageViewSetScaleToFit(HIViewRef inView, Boolean inScaleToFit);
Boolean HIImageViewGetScaleToFit(HIViewRef inView);
OSStatus HIImageViewSetImage(HIViewRef inView, CGImageRef inImage);
CGImageRef HIImageViewCopyImage(HIViewRef inView);

OSStatus HIViewCreateOffscreenImage(HIViewRef inView, OptionBits inOptions, HIRect* outFrame, CGImageRef* outImage);
OSStatus HIViewCopyShape(HIViewRef inView, HIViewPartCode inPart, HIShapeRef* outShape);
OSStatus HIViewDrawCGImage(CGContextRef inContext, const HIRect* inBounds, CGImageRef inImage);
#endif

extern const HIViewID kHIViewWindowContentID;

OSStatus HIViewFindByID(HIViewRef inStartView, HIViewID inID, HIViewRef* outControl);
HIViewRef HIViewGetRoot(WindowRef inWindow);
WindowRef HIViewGetWindow(HIViewRef inView);
HIViewRef HIViewGetSuperview(HIViewRef inView);
OSStatus HIViewAddSubview(HIViewRef inParent, HIViewRef inNewChild);
OSStatus HIViewRemoveFromSuperview(HIViewRef inView);
OSStatus HIViewGetBounds(HIViewRef inView, HIRect* outRect);
OSStatus HIViewGetFrame(HIViewRef inView, HIRect* outRect);
OSStatus HIViewSetFrame(HIViewRef inView, const HIRect* inRect);
OSStatus HIViewMoveBy(HIViewRef inView, CGFloat inDX, CGFloat inDY);
OSStatus HIViewSetVisible(HIViewRef inView, Boolean inVisible);
Boolean HIViewIsVisible(HIViewRef inView);
OSStatus HIViewSetNeedsDisplay(HIViewRef inView, Boolean inNeedsDisplay);
OSStatus HIViewSetNeedsDisplayInRect(HIViewRef inView, const HIRect* inRect, Boolean inNeedsDisplay);
OSStatus HIViewSetEnabled(HIViewRef inView, Boolean inEnabled);
Boolean HIViewIsEnabled(HIViewRef inView);
SInt32 HIViewGetValue(HIViewRef inView);
OSStatus HIViewSetValue(HIViewRef inView, SInt32 inValue);
SInt32 HIViewGetMinimum(HIViewRef inView);
OSStatus HIViewSetMinimum(HIViewRef inView, SInt32 inValue);
SInt32 HIViewGetMaximum(HIViewRef inView);
OSStatus HIViewSetMaximum(HIViewRef inView, SInt32 inValue);
OSStatus HIViewSetHilite(HIViewRef inView, HIViewPartCode inHilitePart);
OSStatus HIViewGetViewForMouseEvent(HIViewRef inView, EventRef inEvent, HIViewRef* outView);
OSStatus HIViewConvertPoint(HIPoint* ioPoint, HIViewRef inSourceView, HIViewRef inDestView);
OSStatus HIViewConvertRect(HIRect* ioRect, HIViewRef inSourceView, HIViewRef inDestView);
OSStatus HIViewSimulateClick(HIViewRef inView, HIViewPartCode inPartToClick, OptionBits inModifiers, ControlPartCode* outPartClicked);

OSStatus HIViewRender(HIViewRef inView);
HIViewRef HIViewGetFirstSubview(HIViewRef inView);
#ifndef __LP64__
HIViewRef HIViewGetLastSubview(HIViewRef inView);
#endif
HIViewRef HIViewGetNextView(HIViewRef inView);
#ifndef __LP64__
HIViewRef HIViewGetPreviousView(HIViewRef inView);
#endif
OSStatus HIViewSetZOrder(HIViewRef inView, HIViewZOrderOp inOp, HIViewRef inOther);
#ifndef __LP64__
OSStatus HIViewGetSubviewHit(HIViewRef inView, const HIPoint* inPoint, Boolean inDeep, HIViewRef* outView);
#endif
#ifndef __LP64__
OSStatus HIViewClick(HIViewRef inView, EventRef inEvent);
#endif
Boolean HIViewIsActive(HIViewRef inView, Boolean* outIsLatentActive);
OSStatus HIViewSetActivated(HIViewRef inView, Boolean inSetActivated);
OSStatus HIViewSetCommandID(HIViewRef inView, UInt32 inCommandID);
OSStatus HIViewGetCommandID(HIViewRef inView, UInt32* outCommandID);
OSStatus HIViewSetBoundsOrigin(HIViewRef inView, CGFloat inX, CGFloat inY);
OSStatus HIViewSetDrawingEnabled(HIViewRef inView, Boolean inEnabled);
Boolean HIViewIsDrawingEnabled(HIViewRef inView);

#ifdef __cplusplus
}
#endif

#endif
