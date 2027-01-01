// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import TeaFoundation
import UIKit

// GUESS: the requirements are those whose method descriptors applications import.
public protocol ProxyContainerProvider {
	func createSceneContainer() -> Any
	func createCarPlaySceneContainer() -> Any
	var assemblies: [AssemblyType] { get }
	var bundleAssemblies: [BundleAssemblyType] { get }
}

// GUESS: what it holds and who makes it are not known. It plays nothing.
public struct AudioAppIntentHandler {
	public func handleAudioPlayback(for identifier: String) { _ = playbackLogged }

	public func pause() { _ = pauseLogged }
}

// The lines of the Objective-C stub classes, once each.
private func logStub(_ name: String) {
	NSLog("%@", "Stub called: \(name) in \(String(reflecting: AudioAppIntentHandler.self))")
}
private let playbackLogged: Void = logStub("handleAudioPlayback(for:)")
private let pauseLogged: Void = logStub("pause()")

private final class NewsFeedPlaceholderViewController: UIViewController {
	private let headingLabel = UILabel()
	private let messageLabel = UILabel()
	private var currentSection: String

	init(section: String) {
		self.currentSection = section
		super.init(nibName: nil, bundle: nil)
		self.title = section
	}

	@available(*, unavailable)
	required init?(coder: NSCoder) {
		fatalError("init(coder:) is not implemented")
	}

	override func viewDidLoad() {
		super.viewDidLoad()
		view.backgroundColor = .systemBackground

		headingLabel.text = currentSection
		headingLabel.font = UIFont.boldSystemFont(ofSize: 24)
		headingLabel.textColor = .label
		headingLabel.textAlignment = .center
		headingLabel.translatesAutoresizingMaskIntoConstraints = false

		messageLabel.text = "Apple News stories are unavailable in Darling."
		messageLabel.font = UIFont.systemFont(ofSize: 14)
		messageLabel.textColor = .secondaryLabel
		messageLabel.textAlignment = .center
		messageLabel.numberOfLines = 0
		messageLabel.translatesAutoresizingMaskIntoConstraints = false

		let stack = UIStackView(arrangedSubviews: [headingLabel, messageLabel])
		stack.axis = .vertical
		stack.alignment = .center
		stack.spacing = 8
		stack.translatesAutoresizingMaskIntoConstraints = false
		view.addSubview(stack)

		NSLayoutConstraint.activate([
			stack.centerXAnchor.constraint(equalTo: view.centerXAnchor),
			stack.centerYAnchor.constraint(equalTo: view.centerYAnchor),
			stack.leadingAnchor.constraint(greaterThanOrEqualTo: view.leadingAnchor, constant: 24),
			stack.trailingAnchor.constraint(lessThanOrEqualTo: view.trailingAnchor, constant: -24),
		])
	}

	func showSection(_ name: String) {
		currentSection = name
		title = name
		headingLabel.text = name
	}
}

private final class NewsSidebarViewController: UIViewController, UITableViewDataSource, UITableViewDelegate {
	private let sections = [
		(title: "Today", symbol: "text.page"),
		(title: "News+", symbol: "plus.square"),
		(title: "Following", symbol: "rectangle.stack"),
	]
	private let tableView = UITableView(frame: .zero, style: .plain)
	private let onSelect: (String) -> Void

	init(onSelect: @escaping (String) -> Void) {
		self.onSelect = onSelect
		super.init(nibName: nil, bundle: nil)
		self.title = "News"
	}

	@available(*, unavailable)
	required init?(coder: NSCoder) {
		fatalError("init(coder:) is not implemented")
	}

	override func viewDidLoad() {
		super.viewDidLoad()
		view.backgroundColor = .secondarySystemBackground
		tableView.frame = view.bounds
		tableView.autoresizingMask = [.flexibleWidth, .flexibleHeight]
		tableView.backgroundColor = .secondarySystemBackground
		tableView.dataSource = self
		tableView.delegate = self
		view.addSubview(tableView)
		tableView.reloadData()
		tableView.selectRow(at: IndexPath(row: 0, section: 0), animated: false, scrollPosition: .none)
	}

	func tableView(_ tableView: UITableView, numberOfRowsInSection section: Int) -> Int {
		sections.count
	}

	func tableView(_ tableView: UITableView, cellForRowAt indexPath: IndexPath) -> UITableViewCell {
		let cell = tableView.dequeueReusableCell(withIdentifier: "NewsSection")
			?? makeSectionCell()
		cell.textLabel?.text = sections[indexPath.row].title
		cell.textLabel?.textColor = .label
		cell.imageView?.image = UIImage(systemName: sections[indexPath.row].symbol)
		cell.backgroundColor = .clear
		return cell
	}

	private func makeSectionCell() -> UITableViewCell {
		let cell = UITableViewCell(style: .default, reuseIdentifier: "NewsSection")
		let selectedBackground = UIView()
		selectedBackground.backgroundColor = .systemFill
		cell.selectedBackgroundView = selectedBackground
		return cell
	}

	func tableView(_ tableView: UITableView, didSelectRowAt indexPath: IndexPath) {
		guard indexPath.section == 0, indexPath.row >= 0, indexPath.row < sections.count else { return }
		onSelect(sections[indexPath.row].title)
	}
}

// Scene delegate named in News.app's UIApplicationSceneManifest (UISceneDelegateClassName).
// GUESS: presents a clean-room startup split view because NewsUI2's feed UI is unimplemented.
open class SceneDelegate: UIResponder, UIWindowSceneDelegate {
	public var window: UIWindow?

	public override init() {
		super.init()
	}

	private func makeStartupRootViewController() -> UIViewController {
		let split = UISplitViewController(style: .doubleColumn)
		split.preferredPrimaryColumnWidth = 220
		let detail = NewsFeedPlaceholderViewController(section: "Today")
		let sidebar = NewsSidebarViewController { [weak detail] section in
			detail?.showSection(section)
		}
		split.setViewController(UINavigationController(rootViewController: sidebar), for: .primary)
		split.setViewController(UINavigationController(rootViewController: detail), for: .secondary)
		return split
	}

	public func scene(
		_ scene: UIScene,
		willConnectTo session: UISceneSession,
		options connectionOptions: UISceneConnectionOptions
	) {
		_ = (session, connectionOptions)
		guard let windowScene = scene as? UIWindowScene else { return }
		windowScene.title = "News"
		let window = UIWindow(windowScene: windowScene)
		window.rootViewController = makeStartupRootViewController()
		window.makeKeyAndVisible()
		self.window = window
	}
}
