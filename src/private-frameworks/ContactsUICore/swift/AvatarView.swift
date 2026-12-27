// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import Contacts
import SwiftUI

/// Hears when the picture of a contact is there.
// GUESS: bound to classes, like a delegate. The symbols do not show it.
public protocol AvatarViewRenderingEventListener: AnyObject {
    func avatarViewDidFinishRendering()
}

/// The round picture of a contact: its photo, else its initials, else a drawing of a person or a building.
public struct AvatarView: View {
    private let picture: Picture
    private weak var listener: (any AvatarViewRenderingEventListener)?

    public init(contact: CNContact, listener: (any AvatarViewRenderingEventListener)?) {
        picture = Picture(contact)
        self.listener = listener
    }

    public var body: some View {
        GeometryReader { geometry in
            let side = min(geometry.size.width, geometry.size.height)
            ZStack {
                Circle().fill(Color.gray)
                switch picture {
                case .photo(let image):
                    Image(nsImage: image).resizable().scaledToFill().frame(width: side, height: side)
                case .initials(let text):
                    Text(verbatim: text).font(.system(size: side * 0.4)).foregroundColor(.white)
                case .person:
                    VStack(spacing: side * 0.05) {
                        Circle().fill(Color.white).frame(width: side * 0.3, height: side * 0.3)
                        Capsule().fill(Color.white).frame(width: side * 0.55, height: side * 0.25)
                    }
                case .organization:
                    Rectangle().fill(Color.white).frame(width: side * 0.35, height: side * 0.5)
                }
            }
            .frame(width: side, height: side)
            .clipShape(Circle())
            .frame(width: geometry.size.width, height: geometry.size.height)
        }
        .onAppear { [weak listener] in listener?.avatarViewDidFinishRendering() }
    }
}

/// What there is to show of a contact. Only fetched properties are read, because reading another one raises an exception.
enum Picture {
    case photo(NSImage)
    case initials(String)
    case person
    case organization

    init(_ contact: CNContact) {
        func initial(_ key: String, _ value: KeyPath<CNContact, String>) -> Character? {
            guard contact.isKeyAvailable(key) else { return nil }
            return contact[keyPath: value].first { !$0.isWhitespace }
        }
        func image(_ key: String, _ value: KeyPath<CNContact, Data?>) -> NSImage? {
            contact.isKeyAvailable(key) ? contact[keyPath: value].flatMap(NSImage.init(data:)) : nil
        }
        if let photo = image(CNContactThumbnailImageDataKey, \.thumbnailImageData)
            ?? image(CNContactImageDataKey, \.imageData) {
            self = .photo(photo)
            return
        }
        if contact.isKeyAvailable(CNContactTypeKey) && contact.contactType == .organization {
            self = .organization
            return
        }
        let initials = [initial(CNContactGivenNameKey, \.givenName), initial(CNContactFamilyNameKey, \.familyName)]
        let text = String(initials.compactMap { $0 }).uppercased()
        self = text.isEmpty ? .person : .initials(text)
    }
}
