// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// The entry points of an application.

import Foundation

// The form with nonnull arguments, from before Swift 4.2.
@discardableResult
public func UIApplicationMain(_ argc: Int32, _ argv: UnsafeMutablePointer<UnsafeMutablePointer<Int8>>!,
                              _ principalClassName: String?, _ delegateClassName: String?) -> Int32 {
    let arguments = UnsafeMutableRawPointer(argv)?.assumingMemoryBound(to: UnsafeMutablePointer<Int8>?.self)
    return UIApplicationMain(argc, arguments ?? CommandLine.unsafeArgv, principalClassName, delegateClassName)
}

extension UIApplicationDelegate {
    public static func main() {
        _ = UIApplicationMain(CommandLine.argc, CommandLine.unsafeArgv, nil, NSStringFromClass(Self.self))
    }
}
