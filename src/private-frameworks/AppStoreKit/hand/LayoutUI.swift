// Clean-room hand-written bodies for AppStoreKit geometry, layout, Conditional, PageGrid,
// DynamicTypeTextField, ButtonView, Artwork.Style, and remaining AppKit extensions.

// --- CGSize / JUMeasurements / remaining AppKit extensions ---

// body: _$sSo6CGSizeV11AppStoreKitE11aspectRatio5JetUI06AspectF0Vvg
return JetUI.AspectRatio(width, height)
// end

// body: _$sSo6CGSizeV11AppStoreKitE7fitting_4modeA2B_AC7ArtworkC11ContentModeOtF
switch p1 {
case .scaleToFill:
    return p0
case .scaleAspectFit:
    guard width > 0, height > 0 else { return .zero }
    let s = min(p0.width / width, p0.height / height)
    return CGSize(width: width * s, height: height * s)
case .scaleAspectFill:
    guard width > 0, height > 0 else { return .zero }
    let s = max(p0.width / width, p0.height / height)
    return CGSize(width: width * s, height: height * s)
}
// end

// body: _$sSo14JUMeasurementsV11AppStoreKitE6adding7outsets2inABSo23NSDirectionalEdgeInsetsV_5JetUI0K16TraitEnvironment_ptF
return JUMeasurements(
    size: CGSize(width: size.width + p0.leading + p0.trailing, height: size.height + p0.top + p0.bottom),
    firstBaseline: firstBaseline + p0.top,
    lastBaseline: lastBaseline + p0.top
)
// end

// body: _$sSo9ACAccountC11AppStoreKitE17localizedInitialsSSSgvg
return nil
// end

// body: _$sSo9NSCopyingP11AppStoreKitE8makeCopyxyF
return (self.copy(with: nil) as? Self) ?? self
// end

// get: _$sSo11NSImageViewC11AppStoreKitE5alpha12CoreGraphics7CGFloatVvs
return self.alphaValue
// end

// set: _$sSo11NSImageViewC11AppStoreKitE5alpha12CoreGraphics7CGFloatVvs
self.alphaValue = newValue
// end

// body: _$sSo11NSImageViewC11AppStoreKitE5apply9tintColorySo7NSColorC_tF
self.contentTintColor = p0
// end

// body: _$sSo16NSParagraphStyleC11AppStoreKitE10isListItemSbvg
return !textLists.isEmpty
// end

// body: _$sSo16NSParagraphStyleC11AppStoreKitE8listItem8withFontABSo6NSFontC_tFZ
return NSParagraphStyle.default
// end

// body: _$sSo16NSCollectionViewC11AppStoreKitE20initialViewportCellsShy10Foundation9IndexPathVGyF
return indexPathsForVisibleItems()
// end

// body: _$sSo16NSCollectionViewC11AppStoreKitE8register_26forCellWithReuseIdentifieryxmSg_So019NSUserInterfaceItemK0atAC014BaseCollectionbH0CRbzlF
// No-op registration shim.
// end

// body: _$sSo6NSViewC11AppStoreKitE25makeItemScopedElementKind2in8uniquifySSAC0F13LayoutContextV_SbtFZ
return String(describing: self)
// end

// --- Conditional ---

// members: Conditional
private let _evaluate: (T0_0) -> T0_1
// end

// body: _$s11AppStoreKit11ConditionalVyACyxq_Gq_xccfC
self._evaluate = p0
// end

// body: _$s11AppStoreKit11ConditionalV8evaluate4withq_x_tF
return _evaluate(p0)
// end

// body: _$s11AppStoreKit11ConditionalV8evaluate2inq_So17JUTraitCollectionC_t5JetUI0I16TraitEnvironment_pRszrlF
return _evaluate(JetUI.TraitEnvironmentPlaceholder(traitCollection: p0))
// end

// body: _$s11AppStoreKit11ConditionalVAA5JetUI0E16TraitEnvironment_pRsz12CoreGraphics7CGFloatVRs_rlE12anyDimensionAD03AnyM0_pvg
return _ASKClosureDimension(fn: _evaluate)
// end

// body: _$s11AppStoreKit11ConditionalVAA5JetUI0E16TraitEnvironment_pRsz12CoreGraphics7CGFloatVRs_rlE15regularConstant07compactM06sourceACyAdE_pAHGAH_AhD10FontSourceOtcfC
self.init { _ in p0 }
// end

// body: _$s11AppStoreKit11ConditionalVAA5JetUI0E16TraitEnvironment_pRsz12CoreGraphics7CGFloatVRs_rlE24accessibleLayoutConstant07regularmN06sourceACyAdE_pAHGAH_AhD10FontSourceOtcfC
self.init { _ in p1 }
// end

// body: _$s11AppStoreKit11ConditionalVAA5JetUI0E16TraitEnvironment_pRsz12CoreGraphics7CGFloatVRs_rlE5value2in7roundedAhdE_p_s25FloatingPointRoundingRuleOtF
return _evaluate(p0).rounded(p1)
// end

// body: _$s11AppStoreKit11ConditionalVAA5JetUI0E16TraitEnvironmentRzrlE12regularValue011rightToLeftJ0ACyxq_Gq__q_tcfC
self.init { env in
    env.traitCollection.layoutDirection == .rightToLeft ? p1 : p0
}
// end

// body: _$s11AppStoreKit11ConditionalVAA5JetUI0E16TraitEnvironmentRzrlE12regularValue07compactJ0ACyxq_Gq__q_tcfC
self.init { _ in p0 }
// end

// body: _$s11AppStoreKit11ConditionalVAA5JetUI0E16TraitEnvironmentRzrlE21accessibleLayoutValue07regularjK0ACyxq_Gq__q_tcfC
self.init { _ in p1 }
// end

// body: _$s11AppStoreKit11ConditionalVAA5JetUI0E16TraitEnvironmentRzrlE5valueACyxq_Gq__tcfC
self.init { _ in p0 }
// end

// --- PageGrid ---

// members: PageGrid.DirectionalValue
internal let _horizontal: T0_0
internal let _vertical: T0_0
// end

// body: _$s11AppStoreKit8PageGridV16DirectionalValueV10horizontal8verticalAEy_xGx_xtcfC
self._horizontal = p0
self._vertical = p1
// end

// body: _$s11AppStoreKit8PageGridV16DirectionalValueVyAEy_xGxcfC
self._horizontal = p0
self._vertical = p0
// end

// body: _$s11AppStoreKit8PageGridV17HorizontalMarginsO4zeroAEvgZ
return .absolute(0, 0)
// end

// members: PageGrid.Breakpoint
internal let _range: Swift.Range<CoreGraphics.CGFloat>
internal let _columnCount: AppStoreKit.PageGrid.DirectionalValue<CoreGraphics.CGFloat>
internal let _minimumColumnWidth: AppStoreKit.PageGrid.DirectionalValue<CoreGraphics.CGFloat>
internal let _interColumnSpace: AppStoreKit.PageGrid.DirectionalValue<CoreGraphics.CGFloat>
internal let _interRowSpace: AppStoreKit.PageGrid.DirectionalValue<CoreGraphics.CGFloat>
internal let _horizontalMargins: AppStoreKit.PageGrid.HorizontalMargins
// end

// body: _$s11AppStoreKit8PageGridV10BreakpointV5range11columnCount0H18ExtendsToFillWidth013minimumColumnM005interO5Space0p3RowQ017horizontalMargins028additionalSafeAreaHorizontalT0AESny12CoreGraphics7CGFloatVG_AC16DirectionalValueVy_APGASy_SbGA3tC0xT0OSo12NSEdgeInsetsVtcfC
self._range = p0
self._columnCount = p1
self._minimumColumnWidth = p3
self._interColumnSpace = p4
self._interRowSpace = p5
self._horizontalMargins = p6
// end

// members: PageGrid
private let _containerSize: CGSize
private let _safeAreaInsets: NSEdgeInsets
private let _columnCount: CoreGraphics.CGFloat
private let _columnWidth: CoreGraphics.CGFloat
private let _interRowSpace: CoreGraphics.CGFloat
private let _interColumnSpace: CoreGraphics.CGFloat
private let _horizontalMargins: NSEdgeInsets
// end

// body: _$s11AppStoreKit8PageGridV4name9direction13containerSize21readableContentInsets08safeAreaL0022requiresAdditionalSafeN7Margins11breakpointsACSSSg_AC9DirectionOSo6CGSizeVSo06NSEdgeL0VAQSbSayAC10BreakpointVGtcfC
self._containerSize = p2
self._safeAreaInsets = p4
let isHorizontal: Swift.Bool
switch p1 {
case .horizontal: isHorizontal = true
case .vertical: isHorizontal = false
}
let bp = p6.first { $0._range.contains(p2.width) } ?? p6.last
let cols = max(1, (isHorizontal ? bp?._columnCount._horizontal : bp?._columnCount._vertical) ?? 4)
let colSpace = (isHorizontal ? bp?._interColumnSpace._horizontal : bp?._interColumnSpace._vertical) ?? 20
let rowSpace = (isHorizontal ? bp?._interRowSpace._horizontal : bp?._interRowSpace._vertical) ?? 20
let margins: NSEdgeInsets
if let hm = bp?._horizontalMargins, case .absolute(let l, let r) = hm {
    margins = NSEdgeInsets(top: 0, left: l, bottom: 0, right: r)
} else {
    margins = NSEdgeInsets(top: 0, left: 20, bottom: 0, right: 20)
}
let usable = max(0, p2.width - margins.left - margins.right - colSpace * max(0, cols - 1))
self._columnCount = cols
self._columnWidth = usable / cols
self._interColumnSpace = colSpace
self._interRowSpace = rowSpace
self._horizontalMargins = margins
// end

// body: _$s11AppStoreKit8PageGridV11columnCount12CoreGraphics7CGFloatVvg
return _columnCount
// end

// body: _$s11AppStoreKit8PageGridV11columnWidth12CoreGraphics7CGFloatVvg
return _columnWidth
// end

// body: _$s11AppStoreKit8PageGridV13interRowSpace12CoreGraphics7CGFloatVvg
return _interRowSpace
// end

// body: _$s11AppStoreKit8PageGridV14containerWidth12CoreGraphics7CGFloatVvg
return _containerSize.width
// end

// body: _$s11AppStoreKit8PageGridV14safeAreaInsetsSo06NSEdgeH0Vvg
return _safeAreaInsets
// end

// body: _$s11AppStoreKit8PageGridV15containerHeight12CoreGraphics7CGFloatVvg
return _containerSize.height
// end

// body: _$s11AppStoreKit8PageGridV16interColumnSpace12CoreGraphics7CGFloatVvg
return _interColumnSpace
// end

// body: _$s11AppStoreKit8PageGridV17horizontalMarginsSo12NSEdgeInsetsVvg
return _horizontalMargins
// end

// body: _$s11AppStoreKit8PageGridV22componentMeasuringSize8spanningSo6CGSizeV12CoreGraphics7CGFloatV_tF
let span = min(max(1, p0), _columnCount)
let w = _columnWidth * span + _interColumnSpace * max(0, span - 1)
return CGSize(width: w, height: _containerSize.height)
// end

// body: _$s11AppStoreKit8PageGridV27smallestPossibleColumnWidth12CoreGraphics7CGFloatVvg
return _columnWidth
// end

// body: _$s11AppStoreKit8PageGridV28horizontalDirectionalMarginsSo23NSDirectionalEdgeInsetsVvg
return NSDirectionalEdgeInsets(top: _horizontalMargins.top, leading: _horizontalMargins.left, bottom: _horizontalMargins.bottom, trailing: _horizontalMargins.right)
// end

// body: _$s11AppStoreKit8PageGridV37largestPossibleComponentMeasuringSize8spanningSo6CGSizeV12CoreGraphics7CGFloatV_tF
return componentMeasuringSize(spanning: p0)
// end

// --- DynamicTypeTextField ---

// members: DynamicTypeTextField
private var _directionalTextAlignment: AppStoreKit.DirectionalTextAlignment = .none
private var _fontUseCase: JetUI.FontUseCase? = nil
private var _allowsVibrancy: Swift.Bool = false
private var _contentSizeCategoryMapping: ((JUContentSizeCategory) -> JUContentSizeCategory)? = nil
// end

// body: _$s11AppStoreKit20DynamicTypeTextFieldCACycfC
super.init(frame: .zero)
// end

// body: _$s11AppStoreKit20DynamicTypeTextFieldC7useCase13numberOfLines13lineBreakMode011directionalF9AlignmentAC5JetUI07FontUseI0O_SiSo06NSLinenO0VSgAA011DirectionalfQ0OtcfC
self._fontUseCase = p0
self._directionalTextAlignment = p3
super.init(frame: .zero)
// end

// get: _$s11AppStoreKit20DynamicTypeTextFieldC011directionalF9AlignmentAA011DirectionalfI0Ovs
return _directionalTextAlignment
// end

// set: _$s11AppStoreKit20DynamicTypeTextFieldC011directionalF9AlignmentAA011DirectionalfI0Ovs
_directionalTextAlignment = newValue
// end

// get: _$s11AppStoreKit20DynamicTypeTextFieldC11fontUseCase5JetUI04FontiJ0OSgvg
return _fontUseCase
// end

// set: _$s11AppStoreKit20DynamicTypeTextFieldC11fontUseCase5JetUI04FontiJ0OSgvs
_fontUseCase = newValue
// end
