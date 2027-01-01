// Copyright (C) 2026 Lubos Dolezel
//
// UIShape and hover styles in Swift: which shapes are equal, and what a style keeps. The expectations hold on macOS
// 26.7.3 (Mac Catalyst). The part that resolves shapes needs a context that programs cannot make, so it runs on Darling
// only. Needs a display.
//
// Build (guest binary, against a configured build tree): swiftc with -F <SDK>/System/iOSSupport/System/Library/Frameworks
// -I <build>/swift-overlay-modules/<arch> and -I <build>/swift-overlay-modules/iOSSupport/<arch> (UIKit), linked with
// -framework UIKit.

import Foundation
import UIKit

var failures = 0

func check(_ condition: Bool, _ what: String, _ line: Int = #line) {
    if !condition {
        print("FAIL line \(line): \(what)")
        failures += 1
    }
}

// The left half of the content.
struct Half: UIShapeProvider {
    let id: Int

    func resolve(in context: Context) -> Resolved {
        let half = context.contentShape.boundingRect.width / 2
        return context.contentShape.inset(by: UIEdgeInsets(top: 0, left: 0, bottom: 0, right: half))
    }
}

// Resolves another provider's shape and insets the result.
struct InsetHalf: UIShapeProvider {
    func resolve(in context: Context) -> Resolved { return UIShape(Half(id: 1)).resolve(in: context).inset(by: 5) }
}

struct CustomEffect: UIHoverEffect {
    let id: Int

    func _resolve(in context: _UIHoverEffectResolutionContext) -> _UIResolvedHoverEffect {
        return UIHoverLiftEffect()._resolve(in: context)
    }
    func _makeBridgedEffect() -> any __UIHoverEffect { return UIHoverLiftEffect()._makeBridgedEffect() }
}

let frame = CGRect(x: 10, y: 20, width: 100, height: 60)

func oval(_ rect: CGRect = frame) -> UIBezierPath { return UIBezierPath(ovalIn: rect) }

MainActor.assumeIsolated {
    // Two sets of the same shapes: each equals only its counterpart.
    func shapes() -> [UIShape] {
        return [.rect, .capsule, .circle, .rect(cornerRadius: 5), .rect(cornerRadius: 6),
                .rect(cornerRadius: 5, cornerCurve: .circular), .rect(cornerRadius: 5, maskedCorners: .topLeft),
                .fixedRect(frame), .fixedRect(frame.offsetBy(dx: 1, dy: 0)), .fixedRect(frame, cornerRadius: 7),
                .path(oval()), .path(oval(frame.insetBy(dx: 1, dy: 1))), UIShape.rect.inset(by: 3),
                UIShape.rect(cornerRadius: 5).inset(by: 3), UIShape.rect(cornerRadius: 5, cornerCurve: .circular).inset(by: 3),
                UIShape.rect(cornerRadius: 5, maskedCorners: .topLeft).inset(by: 3),
                UIShape.capsule.inset(by: 3), UIShape(Half(id: 1)), UIShape(Half(id: 2)), UIShape(UIShape.circle)]
    }
    let first = shapes(), second = shapes()
    for (i, a) in first.enumerated() {
        for (j, b) in second.enumerated() { check((a == b) == (i == j), "\(a) and \(b)") }
        check(UIHoverStyle(shape: a).hash == UIHoverStyle(shape: second[i]).hash, "hash of \(a)")
    }
    check(UIShape.rect.inset(by: 3) == UIShape.rect.inset(by: UIEdgeInsets(top: 3, left: 3, bottom: 3, right: 3)), "insets")
    check("\(UIShape.rect) \(UIShape.capsule) \(UIShape.circle)" == "UIShape.rect UIShape.capsule UIShape.circle", "descriptions")
    check([UICornerCurve.automatic, .circular, .continuous].map { "\($0)" } == ["automatic", "circular", "continuous"], "curves")

    let plain = UIHoverStyle()
    check(plain.effect is UIHoverAutomaticEffect && plain.shape == nil && plain.isEnabled, "default style")
    check(UIHoverStyle(effect: .highlight).effect is UIHoverHighlightEffect, "highlight")
    let style = UIHoverStyle(effect: .lift, shape: .circle)
    check(style.effect is UIHoverLiftEffect && style.shape == .circle, "lift")
    let custom = UIHoverStyle(effect: CustomEffect(id: 3), shape: .circle)
    check((custom.effect as? CustomEffect)?.id == 3, "custom effect")
    check(((custom.copy() as! UIHoverStyle).effect as? CustomEffect)?.id == 3, "copied custom effect")
    check(custom == style && style == custom, "styles are compared by the effect they resolve to")
    custom.setValue(UIHoverHighlightEffect()._makeBridgedEffect(), forKey: "effect")
    check(custom.effect is UIHoverHighlightEffect, "effect set from Objective-C")
    let copied = UIHoverLiftEffect()._makeBridgedEffect().copy(with: nil) as! NSObject
    check(copied.isEqual(UIHoverLiftEffect()._makeBridgedEffect()), "copied effect")
    let shaped = UIHoverStyle(shape: .capsule)
    check(shaped.shape == .capsule && shaped.effect is UIHoverAutomaticEffect, "shape only")
    check(style == UIHoverStyle(effect: .lift, shape: .circle) && plain == UIHoverStyle(), "equal styles")
    check(style != UIHoverStyle(effect: .lift, shape: .rect), "other shape")
    check(style != UIHoverStyle(effect: .highlight, shape: .circle), "other effect")
    let disabled = UIHoverStyle()
    disabled.isEnabled = false
    check(disabled != plain && disabled.copy() as? UIHoverStyle == disabled, "disabled style")
    let view = UIView()
    check(view.hoverStyle == nil, "no style")
    view.hoverStyle = style
    check(view.hoverStyle == style && view.hoverStyle !== style, "the view copies its style")
    style.shape = nil
    style.effect = .automatic
    check(style == plain && view.hoverStyle?.shape == .circle, "changed style")

    // On Darling only.
    let make = NSSelectorFromString("darlingContextWithContentShape:"), resolve = NSSelectorFromString("resolvedShapeInContext:")
    if let maker = NSClassFromString("UIShapeResolutionContext") as AnyObject?, maker.responds(to: make) {
        func resolved(_ shape: UIShape, _ context: AnyObject?) -> NSObject {
            let object = UIHoverStyle(shape: shape).value(forKey: "shape") as! NSObject
            return object.perform(resolve, with: context).takeUnretainedValue() as! NSObject
        }
        let context = maker.perform(make, with: resolved(.fixedRect(frame), nil)).takeUnretainedValue()
        func bounds(_ shape: UIShape) -> CGRect { return resolved(shape, context).value(forKey: "boundingRect") as! CGRect }
        check(bounds(.rect) == frame && bounds(.path(oval())) == frame, "resolved to the content")
        check(bounds(.circle) == CGRect(x: 30, y: 20, width: 60, height: 60), "resolved circle")
        check(bounds(UIShape.capsule.inset(by: 5)) == CGRect(x: 15, y: 25, width: 90, height: 50), "resolved insets")
        check(bounds(UIShape(Half(id: 1))) == CGRect(x: 10, y: 20, width: 50, height: 60), "resolved by a provider")
        check(bounds(UIShape(InsetHalf())) == CGRect(x: 15, y: 25, width: 40, height: 50), "resolved, then inset")
        check(bounds(UIShape(UIShape.circle)) == bounds(.circle), "resolved by a shape")
    }
}

print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
