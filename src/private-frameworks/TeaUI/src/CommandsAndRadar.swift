// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Command dispatch, menu validation, keyboard input monitoring, and radar reporting types.
// GUESS throughout.

import CoreGraphics
import Foundation
import UIKit

public protocol CommandTracker {}

public struct CommandContextProvider {
	public init() {}
}

public enum CommandExecutionLocation {
	case contextMenu
	case view
}

public final class Command<Context> {
	public init() {}
}

public final class Commands {
	public static let reportRadar = Command<Radar>()
}

public protocol CommandHandlerType {
	associatedtype CommandContext
}

public final class CommandExecutionSource {
	private let location: CommandExecutionLocation
	private let tracker: CommandTracker
	private let sourceView: UIView?
	private let sourceRect: CGRect?
	private let sourceItem: UIPopoverPresentationControllerSourceItem?
	private let onExecute: ((Commands, CommandContextProvider) -> Void)?

	public init(
		location: CommandExecutionLocation,
		tracker: CommandTracker,
		sourceView: UIView?,
		sourceRect: CGRect?,
		sourceItem: UIPopoverPresentationControllerSourceItem?,
		onExecute: ((Commands, CommandContextProvider) -> Void)?
	) {
		self.location = location
		self.tracker = tracker
		self.sourceView = sourceView
		self.sourceRect = sourceRect
		self.sourceItem = sourceItem
		self.onExecute = onExecute
	}
}

public protocol CommandCenterType {
	func execute<Context>(command: Command<Context>, context: Context?, source: CommandExecutionSource?) throws
	func register<Context, Handler: CommandHandlerType>(handler: Handler, for command: Command<Context>) where Handler.CommandContext == Context
}

public protocol MenuManagerType {
	func handleAlternateMenuCommand(sender: Any)
	func handleMenuCommand(sender: Any)
	func validate(_ command: UICommand, with commandCenter: CommandCenterType, tracker: CommandTracker)
}

public protocol KeyboardInputMonitorType {
	func handle(_ event: UIEvent)
}

public struct RadarComponent {
	private let componentName: String
	private let componentIdentifier: String
	private let componentVersion: String

	public init(componentName: String, componentIdentifier: String, componentVersion: String) {
		self.componentName = componentName
		self.componentIdentifier = componentIdentifier
		self.componentVersion = componentVersion
	}
}

public enum RadarAttachment {
	// Backticks give the single-element tuple mangling imported by callers.
	case screenshot(`_`: UIWindow?)
	case data(Data, String, String)
}

public enum RadarDiagnostics {
	case sysdiagnose
	case unknown
}

public struct Radar {
	private let component: RadarComponent?
	private let title: String
	private let includeDevicePrefixInTitle: Bool
	private let description: String?
	private let attachments: [RadarAttachment]
	private let diagnostics: RadarDiagnostics

	public init(
		component: RadarComponent?,
		title: String,
		includeDevicePrefixInTitle: Bool,
		description: String?,
		attachments: [RadarAttachment],
		diagnostics: RadarDiagnostics
	) {
		self.component = component
		self.title = title
		self.includeDevicePrefixInTitle = includeDevicePrefixInTitle
		self.description = description
		self.attachments = attachments
		self.diagnostics = diagnostics
	}
}

public protocol RadarAttachmentResolverType {}

public final class RadarCommandHandler: CommandHandlerType {
	public typealias CommandContext = Radar

	private let component: RadarComponent
	private let attachmentResolver: RadarAttachmentResolverType
	private let sceneProvider: SceneProviderType

	public init(
		component: RadarComponent,
		attachmentResolver: RadarAttachmentResolverType,
		sceneProvider: SceneProviderType
	) {
		self.component = component
		self.attachmentResolver = attachmentResolver
		self.sceneProvider = sceneProvider
	}
}
