// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import AVFoundation
import AppKit
import Foundation
import PegasusAPI
import QuartzCore
import SwiftUI
import TipsCore

extension CGFloat {
	// GUESS: the value.
	public static var tipsWindowDefaultHeight: CGFloat { 600 }
}

public struct TipsLandingView: View {
	public init(currentTip: Binding<TPSTip?>, collectionIdentifier: String?, tipIdentifier: String?) {}

	public var body: some View { ContentMessageView.noContent }
}

public struct TipView: View {
	public init(collection: TPSCollection, tip: TPSTip, contentModel: TipsContentModel) {}

	public var body: some View { ContentMessageView.noContent }
}

// The result has no fields, so there is nothing of it to show.
public struct DeviceExpertClientView: View {
	public init(response: Binding<Apple_Parsec_DeviceExpert_V0alpha_ClientComponent_DeviceExpertResult?>) {}

	public var body: some View { ContentMessageView.noContent }
}

private struct AssetContentModeKey: EnvironmentKey {
	static let defaultValue = ContentMode.fit
}

extension EnvironmentValues {
	fileprivate var assetContentMode: ContentMode {
		get { self[AssetContentModeKey.self] }
		set { self[AssetContentModeKey.self] = newValue }
	}
}

// Loads only the URL that the caller gives.
public struct RemoteImageView<Placeholder: View>: View {
	let url: URL?
	let isLoaded: Binding<Bool>?
	let placeholder: Placeholder
	@Environment(\.assetContentMode) private var contentMode

	public init(identifier: String?, url: URL?, isLoaded: Binding<Bool>?, placeholder: () -> Placeholder) {
		self.url = url
		self.isLoaded = isLoaded
		self.placeholder = placeholder()
	}

	public var body: some View {
		AsyncImage(url: url) { phase in
			if let image = phase.image {
				image.resizable().aspectRatio(contentMode: contentMode)
					.onAppear { isLoaded?.wrappedValue = true }
			} else {
				placeholder
			}
		}
	}
}

extension RemoteImageView where Placeholder == Color {
	public init(identifier: String?, url: URL?, isLoaded: Binding<Bool>?) {
		// GUESS: an empty placeholder.
		self.init(identifier: identifier, url: url, isLoaded: isLoaded) { Color.clear }
	}
}

private final class PlayerLayerView: NSView {
	let playerLayer = AVPlayerLayer()

	init() {
		super.init(frame: .zero)
		layer = playerLayer
		wantsLayer = true
	}

	required init?(coder: NSCoder) { nil }
}

private struct PlayerView: NSViewRepresentable {
	let player: AVPlayer

	func makeNSView(context: Context) -> PlayerLayerView { PlayerLayerView() }

	func updateNSView(_ view: PlayerLayerView, context: Context) {
		view.playerLayer.player = player
	}
}

public struct RemoteVideoView: View {
	@ObservedObject var viewModel: DocumentAssetViewModel

	// GUESS: what the two bindings report is not known, so neither is written.
	public init(viewModel: DocumentAssetViewModel, showReplayButtonAtVideoEnd: Binding<Bool>, isImageLoaded: Binding<Bool>?) {
		self.viewModel = viewModel
	}

	public var body: some View {
		if let player = viewModel.player {
			PlayerView(player: player)
		} else {
			ContentMessageView.noContent
		}
	}
}

// Darling shows no tip, so neither handler has anything that would call it.
extension View {
	public func onTipActionURL(perform action: @escaping (URL) -> Void) -> some View { self }
	public func onAttributionAction(_ action: @escaping (URL?) -> Void) -> some View { self }

	public func assetContentMode(_ mode: ContentMode) -> some View {
		environment(\.assetContentMode, mode)
	}
}
