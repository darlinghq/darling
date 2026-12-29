// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Images and colors that source code names or spells out.

@_spi(Darling) import DeveloperToolsSupport
import Foundation

extension UIImage {
    public convenience init(resource: ImageResource) {
        self.init(named: resource._darlingName, in: resource._darlingBundle, with: nil)!
    }
}

// What a color literal makes.
public typealias _ColorLiteralType = UIColor

extension UIColor: _ExpressibleByColorLiteral {
    @nonobjc public required convenience init(_colorLiteralRed red: Float, green: Float, blue: Float, alpha: Float) {
        self.init(red: CGFloat(red), green: CGFloat(green), blue: CGFloat(blue), alpha: CGFloat(alpha))
    }
}
