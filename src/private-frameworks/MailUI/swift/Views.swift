// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import MailUIShims
import SwiftUI

public enum QuickReply {
    // GUESS: there is no quick reply, so nothing needs room for it.
    public static var additionalWebViewPadding: CGFloat { 0 }
}

/// The bar with the categories.
// GUESS: the requirements of these protocols are those that Mail uses. A guest probe of the sizes of their types found
// that they, and MUIOpenMailboxQuicklyItem, are bound to classes.
public protocol BucketsViewControllerProtocol: AnyObject {}

public protocol BucketsViewControllerDelegate: AnyObject {
    func bucketsViewController(_ controller: any BucketsViewControllerProtocol, didSelectBucket bucket: MUIBucket,
                               unseenPredicate: NSPredicate?)
    func bucketsViewController(_ controller: any BucketsViewControllerProtocol, didDeselectBucket bucket: MUIBucket)
    func bucketsViewController(_ controller: any BucketsViewControllerProtocol,
                               updatedPredicateForFocusedAccounts predicate: NSPredicate) -> NSPredicate
    func bucketsViewController(_ controller: any BucketsViewControllerProtocol,
                               performCategoryChangeAction action: EMMessageCategoryChangeAction)
}

public protocol MUIOpenMailboxQuicklyItem: AnyObject, Equatable, Identifiable {
    var icon: Image { get }
    var tintColor: Color { get }
}

/// The window to open a mailbox by typing its name. It is empty.
public struct MUIOpenMailboxQuicklyView<Item: MUIOpenMailboxQuicklyItem>: View {
    public init(delegate: any MUIOpenMailboxQuicklyDelegate) {}
    public var body: some View { EmptyView() }
}

/// The heading above a section of the search suggestions.
public final class SectionTitleSupplementaryView_macOS: NSView {
    public static var reuseIdentifierString: String { "SectionTitleSupplementaryView" }
    public static var reuseIdentifier: NSUserInterfaceItemIdentifier { .init(reuseIdentifierString) }

    private let label = NSTextField(labelWithString: "")

    public func updateWithTitle(title: String) {
        label.stringValue = title
        label.frame = bounds
        label.autoresizingMask = [.width, .height]
        if label.superview == nil { addSubview(label) }
    }
}

public enum SearchCollectionViewLayoutFactory_macOS {
    /// None, because there are no search suggestions to lay out.
    public static func layout(forSection kind: GroupedSearchItems.Section.Kind,
                              layoutEnvironment: any NSCollectionLayoutEnvironment) -> NSCollectionLayoutSection? {
        nil
    }
}

extension String {
    /// The height of the text in lines of the given width.
    public func height(width: CGFloat, font: NSFont) -> CGFloat {
        let size = NSSize(width: width, height: .greatestFiniteMagnitude)
        let attributes: [NSAttributedString.Key: Any] = [.font: font]
        let bounds = (self as NSString).boundingRect(with: size, options: [.usesLineFragmentOrigin],
                                                      attributes: attributes)
        return bounds.size.height.rounded(.up)
    }
}
