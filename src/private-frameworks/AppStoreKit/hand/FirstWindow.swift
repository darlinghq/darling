// Bodies on the way to the first window whose behaviour follows from the name: values that are stored and given back.

// members: ObjectGraphPair
internal let _value: T0_0
internal let _objectGraph: T0_1
// end

// body: _$s11AppStoreKit15ObjectGraphPairV5valuexvg
return _value
// end

// body: _$s11AppStoreKit15ObjectGraphPairV06objectE0q_vg
return _objectGraph
// end

// body: _$s9JetEngine14ComponentModelP11AppStoreKitE10pairedWith11objectGraphAD06ObjectK4PairVyxqd__Gqd___tAA04BaselK0CRbd__lF
return AppStoreKit.ObjectGraphPair(_value: self, _objectGraph: p0)
// end

// members: Commerce
private weak var _rootViewController: NSViewController? = nil
// end

// get: _$s11AppStoreKit8CommerceC18rootViewControllerSo06NSViewG0CSgvsTj
return _rootViewController
// end

// set: _$s11AppStoreKit8CommerceC18rootViewControllerSo06NSViewG0CSgvsTj
_rootViewController = newValue
// end

// members: SheetEngagementManager
private weak var _presentationWindow: NSWindow? = nil
// end

// get: _$s11AppStoreKit22SheetEngagementManagerC18presentationWindowSo8NSWindowCSgvs
return _presentationWindow
// end

// set: _$s11AppStoreKit22SheetEngagementManagerC18presentationWindowSo8NSWindowCSgvs
_presentationWindow = newValue
// end

// body: _$s11AppStoreKit22SheetEngagementManagerC07requesta6LaunchD03bagyAA14ASKBagContractCSg_tF
// No sheet is shown.
// end

// members: ImageButtonView
private let _imageView = NSImageView()
// end

// body: _$s11AppStoreKit15ImageButtonViewC05imageF0So07NSImageF0Cvg
return _imageView
// end

// get: _$s11AppStoreKit15ImageButtonViewC5imageSo7NSImageCSgvsTj
return _imageView.image
// end

// set: _$s11AppStoreKit15ImageButtonViewC5imageSo7NSImageCSgvsTj
_imageView.image = newValue
_imageView.frame = bounds
_imageView.autoresizingMask = [.width, .height]
if _imageView.superview == nil {
    addSubview(_imageView)
}
// end

// members: BaseCollectionViewCell
private var _layoutMargins = NSEdgeInsets(top: 0, left: 0, bottom: 0, right: 0)
// end

// get: _$s11AppStoreKit22BaseCollectionViewCellC13layoutMarginsSo12NSEdgeInsetsVvsTj
return _layoutMargins
// end

// set: _$s11AppStoreKit22BaseCollectionViewCellC13layoutMarginsSo12NSEdgeInsetsVvsTj
_layoutMargins = newValue
// end

// body: _$s11AppStoreKit22BaseCollectionViewCellC11layoutFrameSo6CGRectVvgTj
return CGRect(x: bounds.origin.x + _layoutMargins.left, y: bounds.origin.y + _layoutMargins.bottom,
              width: max(0, bounds.width - _layoutMargins.left - _layoutMargins.right),
              height: max(0, bounds.height - _layoutMargins.top - _layoutMargins.bottom))
// end
