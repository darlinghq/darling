// Copyright (C) 2026 Darling developers
//
// Typecheck of SceneKit beside AppKit and Metal: their protocols must not be declared again by SceneKit,
// or Swift code that uses them fails with "has different definitions in different modules". Darling's SDK
// has no module map for ModelIO, so its protocols are seen through SceneKit's own imports of it.
// Build: swiftc -typecheck scenekit_protocols_import.swift -target x86_64-apple-macosx26.0 -sdk <SDK>

import AppKit
import Metal
import SceneKit

func metal(_ device: MTLDevice, _ buffer: MTLBuffer, _ texture: MTLTexture, _ resource: MTLResource) {}

func appKit(_ control: NSControlTextEditingDelegate, _ source: NSOutlineViewDataSource, _ delegate: NSOutlineViewDelegate) {}

func modelIO(_ component: MDLComponent, _ morph: MDLMorphDeformerComponent, _ skin: MDLSkinDeformerComponent) {}
