// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import Foundation
@_exported import RealityFoundation

@available(macOS 10.15, *)
open class ARView: NSView {
    public struct Environment {
        public struct Background: Equatable {
            private enum Storage: Equatable {
                case skybox
                case color(NSColor)
            }

            private let storage: Storage

            private init(storage: Storage) {
                self.storage = storage
            }

            public static var `default`: Background {
                Background(storage: .skybox)
            }

            public static func color(_ color: NSColor) -> Background {
                Background(storage: .color(color))
            }

            var colorValue: NSColor? {
                if case .color(let color) = storage {
                    return color
                }
                return nil
            }
        }

        public var background: Background

        public init(background: Background = .default) {
            self.background = background
        }
    }

    private let _scene: Scene = Scene()

    open var scene: Scene {
        _scene
    }

    open var environment: Environment = Environment() {
        didSet {
            layer?.backgroundColor = environment.background.colorValue?.cgColor
        }
    }

    public override init(frame frameRect: NSRect) {
        super.init(frame: frameRect)
    }

    public required init?(coder: NSCoder) {
        super.init(coder: coder)
    }

    // GUESS: nothing renders 3D RealityKit scenes here, so snapshot reports failure by passing nil.
    open func snapshot(saveToHDR: Bool, completion: @escaping (NSImage?) -> Void) {
        _ = saveToHDR
        completion(nil)
    }
}
