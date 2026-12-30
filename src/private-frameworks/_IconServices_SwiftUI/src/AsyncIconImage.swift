import CoreFoundation
import CoreGraphics
import Foundation
import IconServicesShims
import SwiftUI

/// Loading state of an `AsyncIconImage`.
public enum AsyncIconImagePhase {
    case empty
    case success(Image)
    case failure(any Error)

    public var image: Image? {
        if case .success(let image) = self { return image }
        return nil
    }

    public var error: (any Error)? {
        if case .failure(let error) = self { return error }
        return nil
    }
}

/// Renders an `ISIcon` for SwiftUI views.
public struct AsyncIconImage<Content: View>: View {
    private let icon: ISIcon
    private let descriptor: ISImageDescriptor?
    private let transaction: Transaction
    private let content: (AsyncIconImagePhase) -> Content

    public init(
        icon: ISIcon,
        descriptor: ISImageDescriptor? = nil,
        transaction: Transaction = Transaction(),
        @ViewBuilder content: @escaping (AsyncIconImagePhase) -> Content
    ) {
        self.icon = icon
        self.descriptor = descriptor
        self.transaction = transaction
        self.content = content
    }

    public init(icon: ISIcon, descriptor: ISImageDescriptor? = nil) where Content == Image {
        self.init(icon: icon, descriptor: descriptor, transaction: Transaction()) { phase in
            phase.image ?? Image(decorative: "", bundle: nil)
        }
    }

    public var body: some View {
        content(Self.resolvePhase(icon: icon, descriptor: descriptor))
    }

    private static func resolvePhase(icon: ISIcon, descriptor: ISImageDescriptor?) -> AsyncIconImagePhase {
        let activeDescriptor = descriptor ?? ISImageDescriptor()
        let sel = #selector(ISIcon.cgImage(forDescriptor:))
        guard icon.responds(to: sel),
              let cgImage = icon.cgImage(forDescriptor: activeDescriptor),
              CFGetTypeID(cgImage) == CGImageGetTypeID() else {
            return .empty
        }
        return .success(Image(decorative: cgImage, scale: 1.0, orientation: .up))
    }
}
