// Clean-room hand-written bodies for AppStoreKit core AppKit view classes, RectCorner,
// LayoutMarginsAware, ViewControllerContainment, and OverlayViewController.

// members: RectCorner
public var rawValue: Swift.Int
public init(rawValue: Swift.Int) { self.rawValue = rawValue }
public init() { self.rawValue = 0 }
// end

// body: _$s11AppStoreKit10RectCornerV7topLeftACvgZ
// GUESS: the four bits are our own numbering; no imported name shows a raw value.
return AppStoreKit.RectCorner(rawValue: 1 << 0)
// end

// body: _$s11AppStoreKit10RectCornerV8topRightACvgZ
return AppStoreKit.RectCorner(rawValue: 1 << 1)
// end

// body: _$s11AppStoreKit10RectCornerV10bottomLeftACvgZ
return AppStoreKit.RectCorner(rawValue: 1 << 2)
// end

// body: _$s11AppStoreKit10RectCornerV11bottomRightACvgZ
return AppStoreKit.RectCorner(rawValue: 1 << 3)
// end

// body: _$s11AppStoreKit10RectCornerV10allCornersACvgZ
return AppStoreKit.RectCorner(rawValue: 0xF)
// end

// body: _$s11AppStoreKit10RectCornerV02caE4MaskSo08CACornerG0Vvg
var mask: CACornerMask = []
if contains(.topLeft) { mask.insert(.layerMinXMaxYCorner) }
if contains(.topRight) { mask.insert(.layerMaxXMaxYCorner) }
if contains(.bottomLeft) { mask.insert(.layerMinXMinYCorner) }
if contains(.bottomRight) { mask.insert(.layerMaxXMinYCorner) }
return mask
// end

// members: BackgroundView
private var _borderColor: NSColor? = nil
private var _borderWidth: CoreGraphics.CGFloat = 0
private var _layoutMargins: NSEdgeInsets = NSEdgeInsets(top: 0, left: 0, bottom: 0, right: 0)
private var _roundedCorners: AppStoreKit.RectCorner = .allCorners
private var _continuousCorners: Swift.Bool = false
private var _visualEffectMaterial: NSVisualEffectView.Material? = nil
// end

// body: _$s11AppStoreKit14BackgroundViewC5frame15backgroundColor12cornerRadiusACSo6CGRectV_So7NSColorC12CoreGraphics7CGFloatVtcfC
super.init(frame: p0)
self.wantsLayer = true
self.layer?.backgroundColor = p1.cgColor
self.layer?.cornerRadius = p2
// end

// get: _$s11AppStoreKit14BackgroundViewC11borderColorSo7NSColorCSgvsTj
return _borderColor
// end

// set: _$s11AppStoreKit14BackgroundViewC11borderColorSo7NSColorCSgvsTj
_borderColor = newValue
self.wantsLayer = true
self.layer?.borderColor = newValue?.cgColor
// end

// get: _$s11AppStoreKit14BackgroundViewC11borderWidth12CoreGraphics7CGFloatVvsTj
return _borderWidth
// end

// set: _$s11AppStoreKit14BackgroundViewC11borderWidth12CoreGraphics7CGFloatVvsTj
_borderWidth = newValue
self.wantsLayer = true
self.layer?.borderWidth = newValue
// end

// body: _$s11AppStoreKit14BackgroundViewC11layoutFrameSo6CGRectVvgTj
return CGRect(
    x: bounds.origin.x + _layoutMargins.left,
    y: bounds.origin.y + _layoutMargins.bottom,
    width: max(0, bounds.width - _layoutMargins.left - _layoutMargins.right),
    height: max(0, bounds.height - _layoutMargins.top - _layoutMargins.bottom)
)
// end

// get: _$s11AppStoreKit14BackgroundViewC13layoutMarginsSo12NSEdgeInsetsVvgTj
return _layoutMargins
// end

// set: _$s11AppStoreKit14BackgroundViewC13layoutMarginsSo12NSEdgeInsetsVvgTj
_layoutMargins = newValue
// end

// get: _$s11AppStoreKit14BackgroundViewC14roundedCornersAA10RectCornerVvsTj
return _roundedCorners
// end

// set: _$s11AppStoreKit14BackgroundViewC14roundedCornersAA10RectCornerVvsTj
logStub("BackgroundView.roundedCorners")
_roundedCorners = newValue
// end

// get: _$s11AppStoreKit14BackgroundViewC17continuousCornersSbvsTj
return _continuousCorners
// end

// set: _$s11AppStoreKit14BackgroundViewC17continuousCornersSbvsTj
logStub("BackgroundView.continuousCorners")
_continuousCorners = newValue
// end

// get: _$s11AppStoreKit14BackgroundViewC20visualEffectMaterialSo08NSVisualgH0VSgvsTj
return _visualEffectMaterial
// end

// set: _$s11AppStoreKit14BackgroundViewC20visualEffectMaterialSo08NSVisualgH0VSgvsTj
logStub("BackgroundView.visualEffectMaterial")
_visualEffectMaterial = newValue
// end

// members: BaseView
private var _borderColor: NSColor? = nil
private var _borderWidth: CoreGraphics.CGFloat = 0
private var _layoutMargins: NSEdgeInsets = NSEdgeInsets(top: 0, left: 0, bottom: 0, right: 0)
private var _roundedCorners: AppStoreKit.RectCorner = .allCorners
private var _backgroundStyle: AppStoreKit.ViewBackgroundStyle = .color(.clear)
private var _continuousCorners: Swift.Bool = false
// end

// get: _$s11AppStoreKit8BaseViewC11borderColorSo7NSColorCSgvgTj
return _borderColor
// end

// set: _$s11AppStoreKit8BaseViewC11borderColorSo7NSColorCSgvgTj
_borderColor = newValue
self.wantsLayer = true
self.layer?.borderColor = newValue?.cgColor
// end

// get: _$s11AppStoreKit8BaseViewC11borderWidth12CoreGraphics7CGFloatVvgTj
return _borderWidth
// end

// set: _$s11AppStoreKit8BaseViewC11borderWidth12CoreGraphics7CGFloatVvgTj
_borderWidth = newValue
self.wantsLayer = true
self.layer?.borderWidth = newValue
// end

// body: _$s11AppStoreKit8BaseViewC11layoutFrameSo6CGRectVvgTj
return CGRect(
    x: bounds.origin.x + _layoutMargins.left,
    y: bounds.origin.y + _layoutMargins.bottom,
    width: max(0, bounds.width - _layoutMargins.left - _layoutMargins.right),
    height: max(0, bounds.height - _layoutMargins.top - _layoutMargins.bottom)
)
// end

// get: _$s11AppStoreKit8BaseViewC13layoutMarginsSo12NSEdgeInsetsVvgTj
return _layoutMargins
// end

// set: _$s11AppStoreKit8BaseViewC13layoutMarginsSo12NSEdgeInsetsVvgTj
_layoutMargins = newValue
// end

// get: _$s11AppStoreKit8BaseViewC14roundedCornersAA10RectCornerVvgTj
return _roundedCorners
// end

// set: _$s11AppStoreKit8BaseViewC14roundedCornersAA10RectCornerVvgTj
logStub("BaseView.roundedCorners")
_roundedCorners = newValue
// end

// get: _$s11AppStoreKit8BaseViewC15backgroundStyleAA0e10BackgroundG0OvsTj
return _backgroundStyle
// end

// set: _$s11AppStoreKit8BaseViewC15backgroundStyleAA0e10BackgroundG0OvsTj
_backgroundStyle = newValue
if case .color(let color) = newValue {
    self.wantsLayer = true
    self.layer?.backgroundColor = color.cgColor
}
// end

// get: _$s11AppStoreKit8BaseViewC17continuousCornersSbvgTj
return _continuousCorners
// end

// set: _$s11AppStoreKit8BaseViewC17continuousCornersSbvgTj
logStub("BaseView.continuousCorners")
_continuousCorners = newValue
// end

// members: ClickableView
private var _clickHandler: (() -> ())? = nil
private var _isHighlighted: Swift.Bool = false
private var _isUserInteractionEnabled: Swift.Bool = true
private var _action: ObjectiveC.Selector? = nil
private weak var _target: Swift.AnyObject? = nil
private var _isEnabled: Swift.Bool = true

public override func mouseDown(with event: NSEvent) {
    guard _isEnabled, _isUserInteractionEnabled else {
        super.mouseDown(with: event)
        return
    }
    self.isHighlighted = true
}
public override func mouseDragged(with event: NSEvent) {
    guard _isEnabled, _isUserInteractionEnabled else { return }
    self.isHighlighted = trackingBounds.contains(convert(event.locationInWindow, from: nil))
}
public override func mouseUp(with event: NSEvent) {
    guard _isHighlighted else { return }
    self.isHighlighted = false
    if trackingBounds.contains(convert(event.locationInWindow, from: nil)) {
        performClick(self)
    }
}
// end

// get: _$s11AppStoreKit13ClickableViewC12clickHandleryycSgvgTj
return _clickHandler
// end

// set: _$s11AppStoreKit13ClickableViewC12clickHandleryycSgvgTj
_clickHandler = newValue
// end

// body: _$s11AppStoreKit13ClickableViewC12performClickyyypSgFTj
guard _isEnabled else { return }
if let handler = _clickHandler {
    handler()
} else if let action = _action {
    NSApp.sendAction(action, to: _target, from: p0 ?? self)
}
// end

// get: _$s11AppStoreKit13ClickableViewC13isHighlightedSbvgTj
return _isHighlighted
// end

// set: _$s11AppStoreKit13ClickableViewC13isHighlightedSbvgTj
_isHighlighted = newValue
didChangeState()
// end

// body: _$s11AppStoreKit13ClickableViewC14didChangeStateyyFTq
// Subclasses override to update visual appearance.
// end

// body: _$s11AppStoreKit13ClickableViewC14trackingBoundsSo6CGRectVvgTq
return bounds
// end

// body: _$s11AppStoreKit13ClickableViewC19cancelEventTrackingyyFTj
_isHighlighted = false
didChangeState()
// end

// get: _$s11AppStoreKit13ClickableViewC24isUserInteractionEnabledSbvsTj
return _isUserInteractionEnabled
// end

// set: _$s11AppStoreKit13ClickableViewC24isUserInteractionEnabledSbvsTj
_isUserInteractionEnabled = newValue
// end

// get: _$s11AppStoreKit13ClickableViewC6action10ObjectiveC8SelectorVSgvgTj
return _action
// end

// set: _$s11AppStoreKit13ClickableViewC6action10ObjectiveC8SelectorVSgvgTj
_action = newValue
// end

// get: _$s11AppStoreKit13ClickableViewC6targetyXlSgvgTj
return _target
// end

// set: _$s11AppStoreKit13ClickableViewC6targetyXlSgvgTj
_target = newValue
// end

// get: _$s11AppStoreKit13ClickableViewC9isEnabledSbvgTj
return _isEnabled
// end

// set: _$s11AppStoreKit13ClickableViewC9isEnabledSbvgTj
_isEnabled = newValue
didChangeState()
// end

// body: _$s11AppStoreKit18LayoutMarginsAwarePAASo6NSViewCRbzrlE11layoutFrameSo6CGRectVvg
return bounds
// end

// body: _$s11AppStoreKit25ViewControllerContainmentO3add_2to5frameySo06NSViewE0CSg_AHSo6CGRectVSgtFZ
guard let child = p0 else { return }
p1.addChild(child)
child.view.frame = p2 ?? p1.view.bounds
child.view.autoresizingMask = [.width, .height]
p1.view.addSubview(child.view)
// end

// body: _$s11AppStoreKit25ViewControllerContainmentO6removeyySo06NSViewE0CSgFZ
guard let child = p0 else { return }
child.view.removeFromSuperview()
child.removeFromParent()
// end

// members: OverlayViewController
private let _overlayView: NSView
// end

// body: _$s11AppStoreKit21OverlayViewControllerC07overlayE0ACSo6NSViewC_tcfc
self._overlayView = p0
super.init(nibName: nil, bundle: nil)
// end

// body: _$s11AppStoreKit21OverlayViewControllerC07overlayE0So6NSViewCvg
return _overlayView
// end
