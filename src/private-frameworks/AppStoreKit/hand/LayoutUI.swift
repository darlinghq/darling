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
let style = NSMutableParagraphStyle()
style.textLists = [NSTextList(markerFormat: NSTextListMarkerDisc, options: 0)]
style.headIndent = p0.pointSize * 1.5
return style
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
logStub("DynamicTypeTextField.directionalTextAlignment")
_directionalTextAlignment = newValue
// end

// get: _$s11AppStoreKit20DynamicTypeTextFieldC11fontUseCase5JetUI04FontiJ0OSgvg
return _fontUseCase
// end

// set: _$s11AppStoreKit20DynamicTypeTextFieldC11fontUseCase5JetUI04FontiJ0OSgvs
logStub("DynamicTypeTextField.fontUseCase")
_fontUseCase = newValue
// end

// get: _$s11AppStoreKit20DynamicTypeTextFieldC14allowsVibrancySbvs
return _allowsVibrancy
// end

// set: _$s11AppStoreKit20DynamicTypeTextFieldC14allowsVibrancySbvs
logStub("DynamicTypeTextField.allowsVibrancy")
_allowsVibrancy = newValue
// end

// get: _$s11AppStoreKit20DynamicTypeTextFieldC26contentSizeCategoryMappingSo09JUContentiJ0aAFcSgvs
return _contentSizeCategoryMapping
// end

// set: _$s11AppStoreKit20DynamicTypeTextFieldC26contentSizeCategoryMappingSo09JUContentiJ0aAFcSgvs
logStub("DynamicTypeTextField.contentSizeCategoryMapping")
_contentSizeCategoryMapping = newValue
// end

// body: _$s11AppStoreKit20DynamicTypeTextFieldC29setAutoDirectionalStringValueyySSF
self.stringValue = p0
// end

// get: _$s11AppStoreKit20DynamicTypeTextFieldC4fontSo6NSFontCSgvg
return super.font
// end

// set: _$s11AppStoreKit20DynamicTypeTextFieldC4fontSo6NSFontCSgvs
super.font = newValue
// end

// get: _$s11AppStoreKit20DynamicTypeTextFieldC9alignmentSo15NSTextAlignmentVvg
return super.alignment
// end

// set: _$s11AppStoreKit20DynamicTypeTextFieldC9alignmentSo15NSTextAlignmentVvs
super.alignment = newValue
// end

// --- ArtworkView ---

// members: ArtworkView
private var _contentMode: AppStoreKit.Artwork.ContentMode = .scaleAspectFit
private var _isHighlighted: Swift.Bool = false
private var _artworkTintColor: NSColor? = nil
private var _minificationFilter: CALayerContentsFilter = .linear
private var _frameUpdatesImageSize: Swift.Bool = false
private var _accessibilityDescription: Swift.String? = nil
private var _preferredSymbolConfiguration: NSImageSymbolConfiguration? = nil
private var _image: NSImage? = nil
private var _style: AppStoreKit.Artwork.Style = .unspecified
private var _imageSize: CGSize = .zero

public override func draw(_ dirtyRect: NSRect) {
    super.draw(dirtyRect)
    guard let picture = _image, picture.size.width > 0, picture.size.height > 0, bounds.width > 0, bounds.height > 0 else { return }
    var target = bounds
    if _contentMode != .scaleToFill {
        let x = bounds.width / picture.size.width, y = bounds.height / picture.size.height
        let scale = _contentMode == .scaleAspectFill ? max(x, y) : min(x, y)
        let size = NSSize(width: picture.size.width * scale, height: picture.size.height * scale)
        target = NSRect(x: bounds.midX - size.width / 2, y: bounds.midY - size.height / 2, width: size.width, height: size.height)
    }
    NSGraphicsContext.saveGraphicsState()
    NSBezierPath(rect: bounds).addClip()
    picture.draw(in: target, from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true, hints: nil)
    NSGraphicsContext.restoreGraphicsState()
}
// end

// body: _$s11AppStoreKit11ArtworkViewC04carddE0ACvgZ
return ArtworkView(frame: .zero)
// end

// body: _$s11AppStoreKit11ArtworkViewC04icondE0ACvgZ
return ArtworkView(frame: .zero)
// end

// body: _$s11AppStoreKit11ArtworkViewC07iapIcondE0ACvgZ
return ArtworkView(frame: .zero)
// end

// get: _$s11AppStoreKit11ArtworkViewC11contentModeAA0D0C07ContentG0Ovg
return _contentMode
// end

// set: _$s11AppStoreKit11ArtworkViewC11contentModeAA0D0C07ContentG0Ovs
_contentMode = newValue
needsDisplay = true
// end

// get: _$s11AppStoreKit11ArtworkViewC13isHighlightedSbvs
return _isHighlighted
// end

// set: _$s11AppStoreKit11ArtworkViewC13isHighlightedSbvs
logStub("ArtworkView.isHighlighted")
_isHighlighted = newValue
// end

// get: _$s11AppStoreKit11ArtworkViewC16artworkTintColorSo7NSColorCSgvg
return _artworkTintColor
// end

// set: _$s11AppStoreKit11ArtworkViewC16artworkTintColorSo7NSColorCSgvs
logStub("ArtworkView.artworkTintColor")
_artworkTintColor = newValue
// end

// get: _$s11AppStoreKit11ArtworkViewC18minificationFilterSo015CALayerContentsG0avs
return _minificationFilter
// end

// set: _$s11AppStoreKit11ArtworkViewC18minificationFilterSo015CALayerContentsG0avs
logStub("ArtworkView.minificationFilter")
_minificationFilter = newValue
// end

// get: _$s11AppStoreKit11ArtworkViewC21frameUpdatesImageSizeSbvs
return _frameUpdatesImageSize
// end

// set: _$s11AppStoreKit11ArtworkViewC21frameUpdatesImageSizeSbvs
logStub("ArtworkView.frameUpdatesImageSize")
_frameUpdatesImageSize = newValue
// end

// get: _$s11AppStoreKit11ArtworkViewC24accessibilityDescriptionSSSgvg
return _accessibilityDescription
// end

// set: _$s11AppStoreKit11ArtworkViewC24accessibilityDescriptionSSSgvs
_accessibilityDescription = newValue
// end

// get: _$s11AppStoreKit11ArtworkViewC28preferredSymbolConfigurationSo07NSImagegH0CSgvs
return _preferredSymbolConfiguration
// end

// set: _$s11AppStoreKit11ArtworkViewC28preferredSymbolConfigurationSo07NSImagegH0CSgvs
logStub("ArtworkView.preferredSymbolConfiguration")
_preferredSymbolConfiguration = newValue
// end

// body: _$s11AppStoreKit11ArtworkViewC4show5image20isAnimationPermittedySo7NSImageCSg_SbtF
// Shown at once: nothing is animated.
_image = p0
needsDisplay = true
// end

// get: _$s11AppStoreKit11ArtworkViewC5frameSo6CGRectVvg
return super.frame
// end

// set: _$s11AppStoreKit11ArtworkViewC5frameSo6CGRectVvs
super.frame = newValue
// end

// get: _$s11AppStoreKit11ArtworkViewC5imageSo7NSImageCSgvg
return _image
// end

// set: _$s11AppStoreKit11ArtworkViewC5imageSo7NSImageCSgvs
_image = newValue
needsDisplay = true
// end

// get: _$s11AppStoreKit11ArtworkViewC5styleAA0D0C5StyleOvg
return _style
// end

// set: _$s11AppStoreKit11ArtworkViewC5styleAA0D0C5StyleOvs
logStub("ArtworkView.style")
_style = newValue
// end

// get: _$s11AppStoreKit11ArtworkViewC9imageSizeSo6CGSizeVvg
return _imageSize
// end

// set: _$s11AppStoreKit11ArtworkViewC9imageSizeSo6CGSizeVvs
_imageSize = newValue
// end

// --- ButtonView ---

// members: ButtonView.Stateful
private let _normal: T0_0
private let _highlighted: T0_0?
private let _disabled: T0_0?
// end

// body: _$s11AppStoreKit10ButtonViewC8StatefulV6normal11highlighted8disabledAEy_xGx_xSgAJtcfC
self._normal = p0
self._highlighted = p1
self._disabled = p2
// end

// body: _$s11AppStoreKit10ButtonViewC8StatefulV6normalxvg
return _normal
// end

// body: _$s11AppStoreKit10ButtonViewC8StatefulV5value3forxAC5StateO_tF
return _normal
// end

// body: _$s11AppStoreKit10ButtonViewC8StatefulV12primaryTitleAEy_So7NSColorCGvgZ
return Stateful<NSColor>(normal: NSColor.white, highlighted: nil, disabled: nil)
// end

// body: _$s11AppStoreKit10ButtonViewC8StatefulV12roundedTitleAEy_So7NSColorCGvgZ
return Stateful<NSColor>(normal: NSColor.white, highlighted: nil, disabled: nil)
// end

// body: _$s11AppStoreKit10ButtonViewC8StatefulV15borderlessTitleAEy_So7NSColorCGvgZ
return Stateful<NSColor>(normal: NSColor.controlAccentColor, highlighted: nil, disabled: nil)
// end

// body: _$s11AppStoreKit10ButtonViewC8StatefulV17defaultBackgroundAEy_So7NSColorCGvgZ
return Stateful<NSColor>(normal: NSColor.controlAccentColor, highlighted: nil, disabled: nil)
// end

// members: ButtonView
private let _titleLabelView = AppStoreKit.DynamicTypeTextField()
private var _background = AppStoreKit.ButtonView.Stateful<NSColor>.defaultBackground
private var _titleColor = AppStoreKit.ButtonView.Stateful<NSColor>.primaryTitle
private var _actionBlock: ((AppStoreKit.ButtonView) -> ())? = nil
private var _minimumSize = CGSize(width: 44, height: 24)
private var _maximumSize = CGSize(width: CGFloat.greatestFiniteMagnitude, height: CGFloat.greatestFiniteMagnitude)
private var _wantsPillShape: Swift.Bool = false
private var _attributedTitle = NSAttributedString(string: "")
private var _titleFontUseCase: JetUI.FontUseCase? = nil
private var _includeLastBaselineMeasurement: Swift.Bool = false
private var _title: Swift.String = ""
private var _isPressed: Swift.Bool = false

private func _showTitle() {
    if _titleLabelView.superview == nil {
        _titleLabelView.isEditable = false
        _titleLabelView.isSelectable = false
        _titleLabelView.isBezeled = false
        _titleLabelView.isBordered = false
        _titleLabelView.drawsBackground = false
        _titleLabelView.alignment = .center
        addSubview(_titleLabelView)
    }
    _titleLabelView.textColor = _titleColor.normal
    _titleLabelView.stringValue = _title
    _placeTitle()
    needsDisplay = true
}
private func _placeTitle() {
    let height = min(bounds.height, 18)
    _titleLabelView.frame = NSRect(x: 0, y: (bounds.height - height) / 2, width: bounds.width, height: height)
}
public override func setFrameSize(_ newSize: NSSize) {
    super.setFrameSize(newSize)
    _placeTitle()
}
public override func draw(_ dirtyRect: NSRect) {
    let color = _background.normal
    (_isPressed ? color.withAlphaComponent(0.7) : color).setFill()
    let radius = _wantsPillShape ? bounds.height / 2 : 6
    NSBezierPath(roundedRect: bounds, xRadius: radius, yRadius: radius).fill()
}
// A click on the title is a click on the button.
public override func hitTest(_ point: NSPoint) -> NSView? {
    return super.hitTest(point) == nil ? nil : self
}
public override func mouseDown(with event: NSEvent) {
    _isPressed = true
    needsDisplay = true
}
public override func mouseUp(with event: NSEvent) {
    let inside = _isPressed && bounds.contains(convert(event.locationInWindow, from: nil))
    _isPressed = false
    needsDisplay = true
    if inside {
        if let action = _actionBlock {
            action(self)
        } else {
            logStub("ButtonView without an action")
        }
    }
}
// end

// body: _$s11AppStoreKit10ButtonViewC010titleLabelE0AA20DynamicTypeTextFieldCvg
return _titleLabelView
// end

// body: _$s11AppStoreKit10ButtonViewC011makeRoundedD0ACXDyFZ
return (self as NSObject.Type).init() as! Self
// end

// body: _$s11AppStoreKit10ButtonViewC014makeBorderlessD0ACXDyFZ
return (self as NSObject.Type).init() as! Self
// end

// body: _$s11AppStoreKit10ButtonViewC016updateTitleLabelE10AppearanceyyFTq
_showTitle()
// end

// get: _$s11AppStoreKit10ButtonViewC10backgroundAC8StatefulVy_So7NSColorCGvsTj
return _background
// end

// set: _$s11AppStoreKit10ButtonViewC10backgroundAC8StatefulVy_So7NSColorCGvsTj
_background = newValue
needsDisplay = true
// end

// get: _$s11AppStoreKit10ButtonViewC10titleColorAC8StatefulVy_So7NSColorCGvgTj
return _titleColor
// end

// set: _$s11AppStoreKit10ButtonViewC10titleColorAC8StatefulVy_So7NSColorCGvgTj
_titleColor = newValue
_titleLabelView.textColor = newValue.normal
// end

// get: _$s11AppStoreKit10ButtonViewC11actionBlockyACcSgvgTj
return _actionBlock
// end

// set: _$s11AppStoreKit10ButtonViewC11actionBlockyACcSgvgTj
_actionBlock = newValue
// end

// body: _$s11AppStoreKit10ButtonViewC11defaultFontSo6NSFontCvgZ
return NSFont.systemFont(ofSize: 13)
// end

// body: _$s11AppStoreKit10ButtonViewC11maximumSizeSo6CGSizeVvgTj
return _maximumSize
// end

// get: _$s11AppStoreKit10ButtonViewC11minimumSizeSo6CGSizeVvgTj
return _minimumSize
// end

// set: _$s11AppStoreKit10ButtonViewC11minimumSizeSo6CGSizeVvgTj
_minimumSize = newValue
// end

// body: _$s11AppStoreKit10ButtonViewC12sizeThatFitsySo6CGSizeVAFFTq
return CGSize(width: max(_minimumSize.width, min(_maximumSize.width, p0.width)), height: max(_minimumSize.height, 28))
// end

// body: _$s11AppStoreKit10ButtonViewC13estimatedSize7fitting5title4font13layoutMargins07minimumG007maximumG02inSo6CGSizeVAM_SSSo6NSFontCSo12NSEdgeInsetsVA2M5JetUI0T16TraitEnvironment_ptFZTj
let w = max(p4.width, min(p5.width, CGFloat(p1.count) * 8 + p3.left + p3.right))
let h = max(p4.height, min(p5.height, 24 + p3.top + p3.bottom))
return CGSize(width: w, height: h)
// end

// body: _$s11AppStoreKit10ButtonViewC14titleLabelSize7fittingSo6CGSizeVAG_tFTj
return CGSize(width: min(p0.width, max(44, CGFloat(_title.count) * 8)), height: min(p0.height, 20))
// end

// get: _$s11AppStoreKit10ButtonViewC14wantsPillShapeSbvsTj
return _wantsPillShape
// end

// set: _$s11AppStoreKit10ButtonViewC14wantsPillShapeSbvsTj
_wantsPillShape = newValue
needsDisplay = true
// end

// get: _$s11AppStoreKit10ButtonViewC15attributedTitleSo18NSAttributedStringCvsTj
return _attributedTitle
// end

// set: _$s11AppStoreKit10ButtonViewC15attributedTitleSo18NSAttributedStringCvsTj
// The text is shown; its attributes are not.
_attributedTitle = newValue
_title = newValue.string
_showTitle()
// end

// get: _$s11AppStoreKit10ButtonViewC16titleFontUseCase5JetUI0ghI0OSgvsTj
return _titleFontUseCase
// end

// set: _$s11AppStoreKit10ButtonViewC16titleFontUseCase5JetUI0ghI0OSgvsTj
logStub("ButtonView.titleFontUseCase")
_titleFontUseCase = newValue
// end

// body: _$s11AppStoreKit10ButtonViewC18defaultMaximumSizeSo6CGSizeVvgZ
return CGSize(width: CGFloat.greatestFiniteMagnitude, height: CGFloat.greatestFiniteMagnitude)
// end

// body: _$s11AppStoreKit10ButtonViewC18defaultMinimumSizeSo6CGSizeVvgZ
return CGSize(width: 44, height: 24)
// end

// body: _$s11AppStoreKit10ButtonViewC20defaultLayoutMarginsSo12NSEdgeInsetsVvgZ
return NSEdgeInsets(top: 4, left: 12, bottom: 4, right: 12)
// end

// get: _$s11AppStoreKit10ButtonViewC30includeLastBaselineMeasurementSbvsTj
return _includeLastBaselineMeasurement
// end

// set: _$s11AppStoreKit10ButtonViewC30includeLastBaselineMeasurementSbvsTj
_includeLastBaselineMeasurement = newValue
// end

// get: _$s11AppStoreKit10ButtonViewC5titleSSvgTj
return _title
// end

// set: _$s11AppStoreKit10ButtonViewC5titleSSvgTj
_title = newValue
_attributedTitle = NSAttributedString(string: newValue)
_showTitle()
// end

// body: _$s11AppStoreKit10ButtonViewC7useCaseAC5JetUI07FontUseG0O_tcfC
self._titleFontUseCase = p0
super.init(frame: .zero)
// end

// body: _$s11AppStoreKit10ButtonViewC9sizeToFityyFTj
let s = sizeThatFits(_maximumSize)
self.frame = CGRect(origin: self.frame.origin, size: s)
// end

// --- Artwork.Style & URLTemplate ---

// body: _$s11AppStoreKit7ArtworkC5StyleO10iconHeight9fromWidth12CoreGraphics7CGFloatVAJ_tF
return p0
// end

// body: _$s11AppStoreKit7ArtworkC5StyleO9iconWidth10fromHeight12CoreGraphics7CGFloatVAJ_tF
return p0
// end

// body: _$s11AppStoreKit7ArtworkC5StyleO13isPrerenderedSbvg
return false
// end

// body: _$s11AppStoreKit7ArtworkC5StyleO15orIfUnspecifiedyA2EF
if case .unspecified = self { return p0 }
return self
// end

// body: _$s11AppStoreKit7ArtworkC5StyleO16iconCornerRadius3for13isPlaceholder12CoreGraphics7CGFloatVSo6CGSizeV_SbtF
switch self {
case .roundedRect: return min(p0.width, p0.height) * 0.225
case .unspecified, .unadorned: return 0
}
// end

// body: _$s11AppStoreKit7ArtworkC11URLTemplateV14resourceSchemeSSvgZ
// Our own name; the scheme that macOS uses is not known.
return "darling-resource"
// end

// body: _$s11AppStoreKit7ArtworkC11URLTemplateV17systemImageSchemeSSvgZ
// Our own name; the scheme that macOS uses is not known.
return "darling-system-image"
// end

// body: _$s11AppStoreKit8PageGridV16DirectionalValueVAA12CoreGraphics7CGFloatVRszrlE4zeroAEy_AHGvgZ
return .init(0)
// end
