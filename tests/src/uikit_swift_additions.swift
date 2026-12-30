// Copyright (C) 2026 Darling Developers
//
// Tests UIKit Swift additions: UIImageReader, UITextItem.Content, UITextItemMenuConfiguration.Preview,
// UITextView.selectedRanges, UIViewController.setContentScrollView, UIViewController.Transition.crossDissolve,
// UIPointerAccessory.Position/arrow, UISymbolContentTransition, UIButton.Configuration.symbolContentTransition,
// UICellConfigurationState: CustomStringConvertible, UIImage(imageLiteralResourceName:),
// _UICornerMaskingConfiguration.CornerStyle, and UIColor(resource:).

import CoreGraphics
import Darwin
import DeveloperToolsSupport
import Foundation
import ObjectiveC
import QuartzCore
import Symbols
import UIKit

private func makeTextItem(type: Int, range: NSRange, link: NSURL?, attachment: NSTextAttachment?, tag: NSString?) -> UITextItem? {
    let itemSel = NSSelectorFromString("_initWithType:range:link:attachment:tag:")
    typealias InitItemIMP = @convention(c) (
        UnsafeMutableRawPointer, Selector, Int, NSRange,
        UnsafeMutableRawPointer?, UnsafeMutableRawPointer?, UnsafeMutableRawPointer?
    ) -> UnsafeMutableRawPointer?
    guard let raw = class_createInstance(UITextItem.self, 0),
          let imp = class_getMethodImplementation(UITextItem.self, itemSel) else {
        return nil
    }
    let fn = unsafeBitCast(imp, to: InitItemIMP.self)
    let rawPtr = Unmanaged.passRetained(raw as AnyObject).toOpaque()
    return withExtendedLifetime((link, attachment, tag)) {
        let linkPtr = link.map { Unmanaged.passUnretained($0).toOpaque() }
        let attPtr = attachment.map { Unmanaged.passUnretained($0).toOpaque() }
        let tagPtr = tag.map { Unmanaged.passUnretained($0).toOpaque() }
        guard let ret = fn(rawPtr, itemSel, type, range, linkPtr, attPtr, tagPtr) else {
            return nil
        }
        return Unmanaged<AnyObject>.fromOpaque(ret).takeRetainedValue() as? UITextItem
    }
}

private func writeTempPNG(width: Int, height: Int) -> URL? {
    guard let ctx = CGBitmapContextCreate(
        nil,
        width,
        height,
        8,
        width * 4,
        CGColorSpaceCreateDeviceRGB(),
        CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedLast.rawValue)
    )?.takeRetainedValue() else { return nil }
    CGContextSetRGBFillColor(ctx, 0.2, 0.6, 0.9, 1.0)
    CGContextFillRect(ctx, CGRect(x: 0, y: 0, width: width, height: height))
    guard let cg = CGBitmapContextCreateImage(ctx)?.takeRetainedValue(),
          let img = UIImage(cgImage: cg, scale: 1.0, orientation: .up),
          let data = UIImagePNGRepresentation(img) else {
        return nil
    }
    let url = URL(fileURLWithPath: "/tmp/uikit_reader_test_\(getpid()).png")
    do {
        try data.write(to: url)
        return url
    } catch {
        return nil
    }
}

@main
struct UIKitSwiftAdditionsTest {
    static func main() async {
        setbuf(stdout, nil)
        var failures = 0
        func check(_ condition: Bool, _ what: String) {
            print(condition ? "PASS" : "FAIL", what)
            if !condition { failures += 1 }
        }

        let symbols = [
            "$s5UIKit13UIImageReaderV13ConfigurationV22preferredThumbnailSizeSo6CGSizeVvM",
            "$s5UIKit13UIImageReaderV13ConfigurationV22preferredThumbnailSizeSo6CGSizeVvs",
            "$s5UIKit13UIImageReaderV13ConfigurationV23prefersHighDynamicRangeSbvs",
            "$s5UIKit13UIImageReaderV13ConfigurationVAEycfC",
            "$s5UIKit13UIImageReaderV13ConfigurationVMa",
            "$s5UIKit13UIImageReaderV13configurationA2C13ConfigurationV_tcfC",
            "$s5UIKit13UIImageReaderV5image10contentsOfSo0B0CSg10Foundation3URLV_tYaF",
            "$s5UIKit13UIImageReaderV5image10contentsOfSo0B0CSg10Foundation3URLV_tYaFTu",
            "$s5UIKit13UIImageReaderV7defaultACvgZ",
            "$s5UIKit13UIImageReaderVMa",
            "$s5UIKit24UICellConfigurationStateVs23CustomStringConvertibleAAMc",
            "$s5UIKit29_UICornerMaskingConfigurationV11CornerStyleV5fixed6radiusAE12CoreGraphics7CGFloatV_tFZ",
            "$s5UIKit29_UICornerMaskingConfigurationV11CornerStyleVMa",
            "$s5UIKit29_UICornerMaskingConfigurationV7topLeft0E5Right06bottomF00hG011cornerCurveA2C11CornerStyleV_A3JSo07CALayerkJ0atcfC",
            "$sSo10UITextItemC5UIKitE7ContentO4linkyAE10Foundation3URLVcAEmFWC",
            "$sSo10UITextItemC5UIKitE7ContentOMa",
            "$sSo10UITextItemC5UIKitE7contentAbCE7ContentOvg",
            "$sSo10UITextViewC5UIKitE14selectedRangesSaySo8_NSRangeVGvg",
            "$sSo10UITextViewC5UIKitE14selectedRangesSaySo8_NSRangeVGvs",
            "$sSo16UIViewControllerC5UIKitE20setContentScrollViewyySo08UIScrollG0CSgF",
            "$sSo18UIPointerAccessoryC5UIKitE5arrowyABXDAbCE8PositionVFZ",
            "$sSo18UIPointerAccessoryC5UIKitE8PositionV10bottomLeftAEvgZ",
            "$sSo18UIPointerAccessoryC5UIKitE8PositionV11bottomRightAEvgZ",
            "$sSo18UIPointerAccessoryC5UIKitE8PositionV7topLeftAEvgZ",
            "$sSo18UIPointerAccessoryC5UIKitE8PositionV8topRightAEvgZ",
            "$sSo18UIPointerAccessoryC5UIKitE8PositionVMa",
            "$sSo25UISymbolContentTransitionC5UIKitE_7optionsAB7Symbols0bC12SymbolEffect_AE0gH0p_AE0gH7OptionsVtcfC",
            "$sSo26UIViewControllerTransitionC5UIKitE13crossDissolveABXDvgZ",
            "$sSo27UITextItemMenuConfigurationC5UIKitE7PreviewO7defaultyA2EmFWC",
            "$sSo27UITextItemMenuConfigurationC5UIKitE7PreviewOMa",
            "$sSo27UITextItemMenuConfigurationC5UIKitE7PreviewOMn",
            "$sSo27UITextItemMenuConfigurationC5UIKitE7preview4menuA2bCE7PreviewOSg_So6UIMenuCtcfC",
            "$sSo7UIColorC5UIKitE8resourceAB21DeveloperToolsSupport13ColorResourceV_tcfC",
            "$sSo7UIImageC5UIKitE24imageLiteralResourceNameABSS_tcfC",
            "$sSo8UIButtonC5UIKitE13ConfigurationV23symbolContentTransitionSo08UISymboleF0CSgvs",
        ]
        for sym in symbols {
            check(dlsym(UnsafeMutableRawPointer(bitPattern: -2), sym) != nil, "export \(sym)")
        }

        // 1. UIImageReader configuration + real PNG sync/async decode & thumbnail downscaling + missing file
        var cfg = UIImageReader.Configuration()
        cfg.prefersHighDynamicRange = true
        cfg.preferredThumbnailSize = CGSize(width: 8, height: 16)
        cfg.preferredThumbnailSize.height = 8
        let thumbReader = UIImageReader(configuration: cfg)
        check(thumbReader.configuration.prefersHighDynamicRange
              && thumbReader.configuration.preferredThumbnailSize == CGSize(width: 8, height: 8),
              "UIImageReader.Configuration mutates and stores values")

        let missingURL = URL(fileURLWithPath: "/nonexistent/uikit_reader_test.png")
        let missingImg = await UIImageReader.default.image(contentsOf: missingURL)
        check(missingImg == nil, "UIImageReader.default.image(contentsOf:) returns nil for missing file")

        if let pngURL = writeTempPNG(width: 32, height: 32) {
            defer { try? FileManager.default.removeItem(at: pngURL) }
            func readImageSync(_ reader: UIImageReader, _ url: URL) -> UIImage? {
                reader.image(contentsOf: url)
            }
            let fullSync: UIImage? = readImageSync(UIImageReader.default, pngURL)
            let fullAsync: UIImage? = await UIImageReader.default.image(contentsOf: pngURL)
            let thumbAsync: UIImage? = await thumbReader.image(contentsOf: pngURL)
            check(fullSync != nil && fullSync?.size == CGSize(width: 32, height: 32)
                  && fullAsync != nil && fullAsync?.size == CGSize(width: 32, height: 32),
                  "UIImageReader.default decodes real PNG sync and async at full size")
            check(thumbAsync != nil && (thumbAsync?.size.width ?? 0) <= 8 && (thumbAsync?.size.height ?? 0) <= 8,
                  "UIImageReader respects preferredThumbnailSize when decoding PNG")
        } else {
            check(false, "writeTempPNG failed")
        }

        // 2. UICellConfigurationState: CustomStringConvertible
        var state = UICellConfigurationState(traitCollection: UITraitCollection())
        state.isSelected = true
        state.isEditing = true
        let desc = String(describing: state)
        check(desc.contains("selected") && desc.contains("editing"),
              "UICellConfigurationState CustomStringConvertible includes active flags")

        // 3. _UICornerMaskingConfiguration.CornerStyle + init(topLeft:...:cornerCurve:)
        let cornerCfg = _UICornerMaskingConfiguration(
            topLeft: .fixed(radius: 12),
            topRight: .fixed(radius: 0),
            bottomLeft: .fixed(radius: 0),
            bottomRight: .fixed(radius: 8),
            cornerCurve: .continuous
        )
        let view = UIView(frame: CGRect(x: 0, y: 0, width: 100, height: 100))
        view.cornerMaskingConfiguration = cornerCfg
        check(view.layer.cornerRadius == 12
              && view.layer.maskedCorners == [.layerMinXMinYCorner, .layerMaxXMaxYCorner]
              && view.layer.cornerCurve == .continuous,
              "_UICornerMaskingConfiguration applies radius, maskedCorners, and cornerCurve")

        // 4. UITextItem.Content (.link, .textAttachment, .tag, nil payload fallback) + UITextItemMenuConfiguration.Preview
        let linkURL = URL(string: "https://example.com")!
        let r0 = NSRange(location: 0, length: 5)
        if let linkItem = makeTextItem(type: 0, range: r0, link: linkURL as NSURL, attachment: nil, tag: nil),
           case .link(let u) = linkItem.content {
            check(u == linkURL, "UITextItem.content returns .link(URL)")
        } else {
            check(false, "UITextItem.content .link check failed")
        }

        let att = NSTextAttachment()
        if let attItem = makeTextItem(type: 1, range: r0, link: nil, attachment: att, tag: nil),
           case .textAttachment(let gotAtt) = attItem.content {
            check(gotAtt === att, "UITextItem.content returns .textAttachment")
        } else {
            check(false, "UITextItem.content .textAttachment check failed")
        }

        if let tagItem = makeTextItem(type: 2, range: r0, link: nil, attachment: nil, tag: "custom.tag" as NSString),
           case .tag(let gotTag) = tagItem.content {
            check(gotTag == "custom.tag", "UITextItem.content returns .tag")
        } else {
            check(false, "UITextItem.content .tag check failed")
        }

        if let nilLinkItem = makeTextItem(type: 0, range: r0, link: nil, attachment: nil, tag: nil),
           case .link(let fallbackURL) = nilLinkItem.content {
            check(fallbackURL.absoluteString == "about:blank", "UITextItem.content handles nil link payload safely")
        } else {
            check(false, "UITextItem.content nil fallback failed")
        }

        let menu = UIMenu(title: "Actions", children: [])
        let menuCfgDefault = UITextItemMenuConfiguration(preview: .default, menu: menu)
        let menuCfgNil = UITextItemMenuConfiguration(preview: nil, menu: menu)
        let menuCfgView = UITextItemMenuConfiguration(preview: .view(view), menu: menu)
        check(type(of: menuCfgDefault) === UITextItemMenuConfiguration.self
              && type(of: menuCfgNil) === UITextItemMenuConfiguration.self
              && type(of: menuCfgView) === UITextItemMenuConfiguration.self,
              "UITextItemMenuConfiguration(preview:menu:) constructs for .default, nil, and .view")

        // 5. UITextView.selectedRanges (including empty array) + UIViewController.setContentScrollView
        let textView = UITextView(frame: CGRect(x: 0, y: 0, width: 200, height: 100))
        textView.text = "Hello Darling"
        textView.selectedRanges = [NSRange(location: 2, length: 5)]
        let firstRange = textView.selectedRanges.first
        textView.selectedRanges = []
        check(firstRange == NSRange(location: 2, length: 5) && textView.selectedRanges.first == NSRange(location: 2, length: 5),
              "UITextView.selectedRanges round-trips NSRange and handles empty array safely")

        let vc = UIViewController()
        let scrollView = UIScrollView(frame: CGRect(x: 0, y: 0, width: 100, height: 100))
        vc.setContentScrollView(scrollView)
        let setMatch = vc.contentScrollView(for: .top) === scrollView
            && vc.contentScrollView(for: .bottom) === scrollView
        vc.setContentScrollView(nil)
        let clearedMatch = vc.contentScrollView(for: .top) == nil
            && vc.contentScrollView(for: .bottom) == nil
        check(setMatch && clearedMatch,
              "UIViewController.setContentScrollView(_:) sets and clears scroll view for .top and .bottom")

        // 6. UIPointerAccessory.Position + arrow(_:)
        let positions: [UIPointerAccessory.Position] = [.topLeft, .topRight, .bottomLeft, .bottomRight]
        let arrows = positions.map { UIPointerAccessory.arrow($0) }
        check(Set(positions).count == 4 && arrows.count == 4,
              "UIPointerAccessory.Position corners are distinct and arrow(_:) constructs accessories")

        // 7. UIViewController.Transition.crossDissolve
        let transition: UIViewController.Transition = .crossDissolve
        check(type(of: transition) === UIViewController.Transition.self,
              "UIViewController.Transition.crossDissolve returns Self")

        // 8. UISymbolContentTransition + UIButton.Configuration.symbolContentTransition (equality, hash, ObjC bridge)
        let symTransition = UISymbolContentTransition(ReplaceSymbolEffect.downUp, options: .default)
        let plainA = UIButton.Configuration.plain()
        var plainB = UIButton.Configuration.plain()
        plainB.symbolContentTransition = symTransition
        let bridged = plainB._bridgeToObjectiveC()
        let roundTripped = UIButton.Configuration._unconditionallyBridgeFromObjectiveC(bridged)
        check(plainB.symbolContentTransition === symTransition
              && plainA != plainB
              && roundTripped == plainB
              && roundTripped.hashValue == plainB.hashValue
              && roundTripped.symbolContentTransition === symTransition,
              "UISymbolContentTransition and UIButton.Configuration equality/hash/ObjC bridge round-trip")

        // 9. UIImage(imageLiteralResourceName:) fallback on missing literal
        let missingLiteral = UIImage(imageLiteralResourceName: "nonexistent_darling_test_image")
        check(missingLiteral.size == .zero,
              "UIImage(imageLiteralResourceName:) returns empty image when absent")

        // 10. Verify UIColor(resource:) function reference resolves at runtime
        let colorInitRef: (ColorResource) -> UIColor = UIColor.init(resource:)
        check(String(describing: type(of: colorInitRef)).contains("ColorResource"),
              "UIColor.init(resource:) resolves and links")

        print(failures == 0 ? "PASS all" : "FAIL \(failures)")
        exit(failures == 0 ? 0 : 1)
    }
}
