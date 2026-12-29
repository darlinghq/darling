// Copyright (C) 2026 Darling Developers
//
// Tests macOS ExtensionKit.framework exports (_Role, _EXHostViewController, EXHostViewController,
// Configuration, _configuration) and placeholder/delegate/XPC behavior. Runs on Darling.

import AppKit
import Darwin
import ExtensionFoundation
import ExtensionKit
import Foundation

setbuf(stdout, nil)

private final class DummyDelegate: NSObject, EXHostViewControllerDelegate {}

func runTests() -> Int {
    var failures = 0
    func check(_ condition: Bool, _ what: String) {
        print(condition ? "PASS" : "FAIL", what)
        if !condition { failures += 1 }
    }

    let symbols = [
        "OBJC_CLASS_$__EXHostViewController",
        "OBJC_CLASS_$_EXHostViewController",
        "$s12ExtensionKit5_RoleV13stringLiteralACSS_tcfC",
        "$s12ExtensionKit5_RoleVMa",
        "$sSo21_EXHostViewControllerC12ExtensionKitE13ConfigurationV03appD04roleAE0D10Foundation04_AppD8IdentityV_AC5_RoleVtcfC",
        "$sSo21_EXHostViewControllerC12ExtensionKitE13ConfigurationV23beginHostingImmediatelySbvs",
        "$sSo21_EXHostViewControllerC12ExtensionKitE13ConfigurationVMa",
        "$sSo21_EXHostViewControllerC12ExtensionKitE13ConfigurationVMn",
        "$sSo21_EXHostViewControllerC12ExtensionKitE14_configurationAbCE13ConfigurationVSgvs",
    ]
    for sym in symbols {
        check(dlsym(UnsafeMutableRawPointer(bitPattern: -2), sym) != nil, "export \(sym)")
    }

    // 1. _Role literal initialization, Equatable, Hashable
    let r1: _Role = "default"
    let r2 = _Role(stringLiteral: "default")
    let r3: _Role = "editor"
    check(r1 == r2 && r1.hashValue == r2.hashValue, "_Role equal literals match and hash equally")
    check(r1 != r3 && r1.rawValue == "default" && r3.rawValue == "editor", "_Role distinct literals differ")

    // 2. _EXHostViewController lifecycle, placeholderView, delegate, _configuration, XPC error
    let privHost = _EXHostViewController()
    check(!privHost.isViewLoaded, "_EXHostViewController view starts unloaded")
    check(privHost._configuration == nil, "_EXHostViewController._configuration starts nil")
    privHost._configuration = nil
    check(privHost._configuration == nil, "_EXHostViewController._configuration setter accepts nil")

    let placeholder = NSView(frame: NSRect(x: 0, y: 0, width: 10, height: 10))
    privHost.placeholderView = placeholder
    check(!privHost.isViewLoaded, "pre-load placeholderView does not eagerly load view")
    check(privHost.placeholderView === placeholder, "_EXHostViewController stores placeholderView")

    let rootView: NSView = privHost.view
    check(privHost.isViewLoaded, "_EXHostViewController view loads on access")
    check(placeholder.superview === rootView, "_EXHostViewController attaches placeholderView on view load")
    check(placeholder.frame == rootView.bounds, "_EXHostViewController sizes placeholderView to root bounds")
    check(placeholder.autoresizingMask == [.width, .height], "_EXHostViewController sets width+height autoresizingMask")

    // Idempotent re-assignment keeps placeholder attached
    privHost.placeholderView = placeholder
    check(placeholder.superview === rootView && rootView.subviews.count == 1, "re-assigning same placeholderView is idempotent")

    // Replacing placeholder on an already-loaded controller swaps subviews
    let placeholder2 = NSView(frame: .zero)
    privHost.placeholderView = placeholder2
    check(placeholder.superview == nil && placeholder2.superview === rootView, "_EXHostViewController replaces placeholderView cleanly")

    // Clearing placeholderView detaches it
    privHost.placeholderView = nil
    check(placeholder2.superview == nil && privHost.placeholderView == nil, "setting placeholderView to nil detaches it")

    // Reparented placeholder is not removed from its new superview
    let otherParent = NSView(frame: .zero)
    let movedPlaceholder = NSView(frame: .zero)
    privHost.placeholderView = movedPlaceholder
    otherParent.addSubview(movedPlaceholder)
    privHost.placeholderView = nil
    check(movedPlaceholder.superview === otherParent, "clearing placeholderView leaves reparented view in its new superview")

    // Weak delegate does not retain
    autoreleasepool {
        let d = DummyDelegate()
        privHost.delegate = d
        check(privHost.delegate === d, "_EXHostViewController stores delegate")
    }
    check(privHost.delegate == nil, "_EXHostViewController delegate is weak")

    do {
        _ = try privHost.makeXPCConnection()
        check(false, "_EXHostViewController.makeXPCConnection() unexpectedly succeeded")
    } catch let err as NSError {
        check(err.domain == NSCocoaErrorDomain && err.code == NSFeatureUnsupportedError, "_EXHostViewController.makeXPCConnection() throws featureUnsupported")
    }

    // 3. Public EXHostViewController lifecycle, weak delegate, XPC error
    let pubHost = EXHostViewController()
    check(pubHost.configuration == nil, "EXHostViewController.configuration starts nil")
    let pubPlaceholder = NSView(frame: .zero)
    pubHost.placeholderView = pubPlaceholder
    check(!pubHost.isViewLoaded, "EXHostViewController pre-load placeholderView stays lazy")
    let pubRootView: NSView = pubHost.view
    check(pubPlaceholder.superview === pubRootView, "EXHostViewController attaches placeholderView on view load")
    pubHost.placeholderView = nil
    check(pubPlaceholder.superview == nil, "EXHostViewController clears placeholderView")
    autoreleasepool {
        let d = DummyDelegate()
        pubHost.delegate = d
        check(pubHost.delegate === d, "EXHostViewController stores delegate")
    }
    check(pubHost.delegate == nil, "EXHostViewController delegate is weak")
    do {
        _ = try pubHost.makeXPCConnection()
        check(false, "EXHostViewController.makeXPCConnection() unexpectedly succeeded")
    } catch let err as NSError {
        check(err.domain == NSCocoaErrorDomain && err.code == NSFeatureUnsupportedError, "EXHostViewController.makeXPCConnection() throws featureUnsupported")
    }

    // 4. Configuration type metadata accessible
    let cfgType: Any.Type = _EXHostViewController.Configuration.self
    check(!String(describing: cfgType).isEmpty, "_EXHostViewController.Configuration metadata accessible")

    return failures
}

let failures = runTests()
print(failures == 0 ? "PASS all" : "FAIL \(failures)")
exit(failures == 0 ? 0 : 1)
