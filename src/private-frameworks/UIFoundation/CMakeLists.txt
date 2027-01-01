project(UIFoundation)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "547.5.0")
set(FRAMEWORK_VERSION "A")

remove_sdk_framework(UIFoundation
    PRIVATE
)

generate_sdk_framework(UIFoundation
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/UIFoundation"
    PRIVATE
)

set(UIFoundation_sources
        src/UIFoundation.m
        src/UIFoundationGraphicsContext.m
        src/NSParagraphStyle.m
        src/NSMutableParagraphStyle.m
        src/NSTextTab.m
        src/NSTextList.m
        src/NSTextBlock.m
        src/NSTextTable.m
        src/NSTextTableBlock.m
        src/NSGlyphInfo.m
        src/NSTextAttributeKeys.m
        src/NSDataAsset.m
        src/UIFoundationAdditionalConstants.m
        src/UIRectScale.m
        src/NSShadow.m
        src/NSTextAttachment.m
        src/NSTextStorage.m
        src/NSTextStorage_concrete.m
        src/NSGlyphGenerator.m
        src/NSGlyphPacking.m
        src/NSRangeArray.m
        src/NSBidiHelper.m
        src/NSTypesetter.m
        src/NSTypesetter_concrete.m
        src/NSATSTypesetter.m
        src/NSTextContainer.m
        src/NSLayoutManager.m
        src/NSGlyphSequence.m
        src/NSTextKit2.m
        src/NSTextElement.m
        src/NSTextLayoutManagerFragments.m
        src/NSTextLayoutManagerSegments.m
        src/NSTextLayoutManagerSelection.m
        src/NSTextLayoutManagerRenderingAttributes.m
        src/NSTextViewportLayoutController.m
        src/NSFontAssetRequest.m
        src/NSCollectionViewData.m
        src/NSCoreTypesetter.m
        src/NSExtraLMData.m
        src/NSLayoutManagerTextBlockHelper.m
        src/NSLayoutManagerTextBlockRowArrayCache.m
        src/UINibCoderValue.m
        src/NSStorage.m
        src/NSStringDrawingContext.m
        src/_NSCachedAttributedString.m
        src/NSStringDrawingTextStorage.m
        src/NSStringDrawingTextStorageSettings.m
        src/NSZipTextReader.m
        src/_NSCollectionViewItemKey.m
        src/_UICollectionViewTrackedValueItem.m
        src/_UICollectionViewTrackedValue.m
        src/UICollectionViewAnimation.m
        src/NSTextAlternatives.m
        src/UICollectionViewLayoutAttributesAuxiliary.m
        src/NSCollectionViewUpdateItem.m
        src/_NSCollectionViewCore.m
        src/UIViewAnimationContext.m
        src/NSTextAttachmentViewProvider.m
        src/_UIPointVector.m
        src/UIPointFIFO.m
        src/UIBoxcarFilterPointFIFO.m
        src/UIQuadCurvePointFIFO.m
        src/NSCTFontDescriptor.m
        src/NSMutableFontDescriptor.m
        src/NSTextLineFragment.m
        src/UICollectionViewIndexMapper.m
        src/NSCollectionViewUpdate.m
        src/NSCollectionViewTransitionLayout.m
        src/NSConcreteNotifyingMutableAttributedString.m
        src/_NSTextStorageSideData.m
        src/NSConcreteTextStorage.m
        src/_NSFlowLayoutItem.m
        src/_NSFlowLayoutSection.m
        src/_NSFlowLayoutRow.m
        src/_NSFlowLayoutInfo.m
        src/NSTextBlockLayoutHelper.m
        src/NSRTFReaderTableState.m
        src/NSRTFReader.m
        src/NSRTFWriter.m
        src/NSSubstituteWebResource.m
        src/NSHTMLWebDelegate.m
        src/NSHTMLReader.m
        src/NSHTMLWriter.m
        src/NSMutableIndexPath.m
        src/NSTempAttributeDictionary.m
        src/NSAttributeDictionary.m
        src/NSAttributeDictionaryEnumerator.m
        src/UINibStringIDTable.m
        src/__NSFontTypefaceInfo.m
        src/__NSSharedFontInstanceInfo.m
        src/NSCTFont.m
        src/NSParagraphArbitrator.m
        src/UINibDecoder.m
        src/NSIdentityGlyphInfo.m
        src/NSGlyphNameGlyphInfo.m
        src/NSCIDGlyphInfo.m
        src/NSCTGlyphInfo.m
        src/NSParagraphStyleExtraData.m
        src/NSOpenDocumentReader.m
        src/NSOpenDocumentWriter.m
        src/_NSUIAnimator.m
        src/NSRunStorage.m
        src/NSIdRunStorage.m
        src/NSInsertionPointHelper.m
        src/NSDocFormatReader.m
        src/NSDocFormatWriter.m
        src/NSTextLayoutFragment.m
        src/_NSCollectionViewPrefetchingContext.m
        src/_UICollectionViewPrefetchItem.m
        src/NSCollectionViewFlowLayoutInvalidationContext.m
        src/UICollectionViewFlowLayoutAuxiliary.m
        src/_NSATSTypesetterGuts.m
        src/__NSATSStringSegment.m
        src/NSATSGlyphStorage.m
        src/NSATSLineFragment.m
        src/NSLineFragmentRenderingContext.m
        src/NSSingleLineTypesetter.m
        src/UINibEncoder.m
        src/NSConcreteGlyphGenerator.m
        src/NSWordMLReader.m
        src/NSWordMLWriter.m

        src/NSCollectionViewLayout.m
        src/NSCollectionViewFlowLayout.m
        src/NSCollectionViewLayoutAttributes.m
        src/NSCollectionViewLayoutInvalidationContext.m
        src/NSIndexPathCollectionViewAdditions.m
        src/NSTextEncapsulation.m
        src/NSTextGraphicsContextProvider.m
        src/UIFontTextStyles.m
        src/NSTextSelection.m
        src/NSTextSelectionNavigation.m
        src/NSTextListElement.m
        src/NSTextKit2Additions.m
        src/NSLayoutManagerAdditions.m
)

# The i386 objects of some classes here differ with the precompiled Foundation header.
set(DARLING_PCH_STUBS_ONLY ON)

add_framework(UIFoundation
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        ${UIFoundation_sources}

    DEPENDENCIES
        system
        objc
        Foundation
        CoreFoundation
        icucore
        CoreGraphics
        CoreText
        # NSDataAsset reads asset catalogs through CoreUI, which UIFoundation links on macOS
        CoreUI
        # as on macOS, where UIFoundation links it (so every AppKit process has its NSLocale
        # extensions, which WebKit uses)
        InternationalSupport
)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake). On Mac OS X 10.4 and 10.5 this API was AppKit's, whose ppc slice
# re-exports this one. TextKit 2 (macOS 12), whose API takes Blocks throughout, is left out, as is the API that takes
# a Block; InternationalSupport has no ppc slice.
if (DARLING_PPC)
	set(uif_ppc_mirror "${CMAKE_CURRENT_BINARY_DIR}/ppc-mirror/uifoundation")
	set(uif_appkit_ppc_mirror "${CMAKE_CURRENT_BINARY_DIR}/ppc-mirror/appkit-include")
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	set(o2_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/Onyx2D/ppc-mirror/onyx2d")
	set(cg_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/CoreGraphics/ppc-mirror/coregraphics")
	set(ct_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/CoreText/ppc-mirror/coretext")
	set(uifoundation_ppc_sources "")
	foreach (source IN LISTS UIFoundation_sources)
		if (source MATCHES "^src/(NSTextKit2|NSTextElement|NSTextLayoutManager[A-Za-z]*|NSTextViewportLayoutController|NSTextLayoutFragment|NSTextSelection|NSTextSelectionNavigation|NSTextListElement|NSTextKit2Additions|NSLayoutManagerAdditions)\\.m$")
			continue ()
		endif ()
		list(APPEND uifoundation_ppc_sources "${uif_ppc_mirror}/${source}")
	endforeach ()
	darling_ppc_mirror(uifoundation_ppc_mirror_target "${CMAKE_CURRENT_SOURCE_DIR}" "${uif_ppc_mirror}"
		BYPRODUCTS ${uifoundation_ppc_sources})
	darling_ppc_mirror(uifoundation_appkit_ppc_mirror_target "${CMAKE_SOURCE_DIR}/src/external/cocotron/AppKit/include"
		"${uif_appkit_ppc_mirror}")
	darling_ppc_library(UIFoundation
		SOURCES ${uifoundation_ppc_sources}
		COMPILE_DEPENDS "${uif_ppc_mirror}.stamp" "${uif_appkit_ppc_mirror}.stamp"
			"${cf_ppc_mirror_dir}/corefoundation.stamp" "${fnd_ppc_mirror}.stamp" "${o2_ppc_mirror}.stamp"
			"${cg_ppc_mirror}.stamp" "${ct_ppc_mirror}.stamp"
		DEFINITIONS -DDEPLOYMENT_TARGET_MACOSX=1 -D__CONSTANT_CFSTRINGS__=1 -D__CONSTANT_STRINGS__=1
			-DOBJC_OLD_DISPATCH_PROTOTYPES=1
		INCLUDE_DIRECTORIES
			"${uif_ppc_mirror}/include" "${uif_ppc_mirror}/src" "${uif_appkit_ppc_mirror}"
			"${ct_ppc_mirror}/include" "${cg_ppc_mirror}/include" "${o2_ppc_mirror}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
		COMPILE_OPTIONS
			-x objective-c -fnext-runtime -fobjc-exceptions -fconstant-cfstrings
		OUTPUT_NAME UIFoundation
		INSTALL_NAME /System/Library/PrivateFrameworks/UIFoundation.framework/Versions/A/UIFoundation
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system CoreFoundation objc Foundation CoreGraphics CoreText icucore
		STATIC_LIBGCC)
	add_dependencies(UIFoundation_ppc uifoundation_ppc_mirror_target uifoundation_appkit_ppc_mirror_target
		coretext_ppc_mirror_target coregraphics_ppc_mirror_target onyx2d_ppc_mirror_target cf_ppc_mirror
		foundation_ppc_mirror_target)
	darling_ppc_merge(UIFoundation UIFoundation)
endif ()
