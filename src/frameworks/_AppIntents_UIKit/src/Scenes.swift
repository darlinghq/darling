//
// This file is part of Darling.
//
// Copyright (C) 2026 Darling Developers
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.

@_spi(Darling) import AppIntents
import UIKit

// Intents that show their result in a scene. Darling has no Shortcuts app and no Siri, so nothing runs an intent: no
// scene is connected for one, and none of the methods below is called by the system.
// The versions for macOS are not Apple's: Darling builds its Mac Catalyst modules for macOS.

/// An intent that is sent to a scene of a UIKit application.
@available(iOS 26.0, macCatalyst 26.0, tvOS 26.0, macOS 26.0, *)
public protocol UISceneAppIntent: TargetContentProvidingIntent {
    /// Called before the scene comes to the front, if its delegate does not take intents itself.
    func performNavigation(forScene scene: UIScene)
}

@available(iOS 26.0, macCatalyst 26.0, tvOS 26.0, macOS 26.0, *)
extension UISceneAppIntent {
    /// The scene that handles the intent. Always nil here, which is documented for an intent without a scene.
    public var uiScene: UIScene? { nil }

    /// The name of the intent's type.
    public var contentIdentifier: String { String(describing: Self.self) }

    /// Does nothing.
    public func performNavigation(forScene scene: UIScene) {}
}

/// A scene delegate that takes intents.
@available(iOS 26.0, macCatalyst 26.0, tvOS 26.0, macOS 26.0, *)
public protocol AppIntentSceneDelegate: UISceneDelegate {
    /// Called before the intent is performed.
    func scene(_ scene: UIScene, willPerformAppIntent appIntent: any UISceneAppIntent)
}

@available(iOS 26.0, macCatalyst 26.0, tvOS 26.0, macOS 26.0, *)
extension UISceneConnectionOptions {
    /// The intent for which the scene is connected. Always nil here.
    @MainActor @preconcurrency
    public var appIntent: (any UISceneAppIntent)? { nil }
}

// The rest is not public API. The names and types are known from the symbols applications import; the versions, the
// texts and everything marked GUESS are not.

/// Where an intent is to be shown.
@available(iOS 16.0, macCatalyst 16.0, tvOS 16.0, macOS 13.0, *)
public enum IntentSceneConfiguration {
    /// In a scene that is made for it.
    case newScene
    /// In the given scene.
    case existingScene(UIScene)
}

/// Chooses the scene for an intent and prepares it.
@available(iOS 16.0, macCatalyst 16.0, tvOS 16.0, macOS 13.0, *)
public protocol IntentSceneConfigurator {
    /// Chooses the scene.
    func application(_ application: UIApplication, sceneFor intent: any AppIntent) async throws -> IntentSceneConfiguration

    /// Shows the views for the intent in the scene.
    func scene(_ scene: UIScene, navigateToViewsFor intent: any AppIntent) async throws
}

// The configurator until the application sets one.
private struct NewSceneConfigurator: IntentSceneConfigurator {
    func application(_ application: UIApplication, sceneFor intent: any AppIntent) async throws -> IntentSceneConfiguration {
        .newScene
    }

    func scene(_ scene: UIScene, navigateToViewsFor intent: any AppIntent) async throws {}
}

private var currentConfigurator: any IntentSceneConfigurator = NewSceneConfigurator()

@available(iOS 16.0, macCatalyst 16.0, tvOS 16.0, macOS 13.0, *)
extension AppManager {
    /// The application's configurator. It is kept, and never asked.
    // GUESS: only the setter is known. The value before the first one is set is ours.
    public static var sceneConfigurator: any IntentSceneConfigurator {
        get { currentConfigurator }
        set { currentConfigurator = newValue }
    }
}

/// Lets the user run an intent from the view that has the interaction.
// GUESS: that the class is an interaction, which its name says, and that a view can have it. How the user would start
// the intent is not known, so nothing starts it.
@available(iOS 16.0, macCatalyst 16.0, tvOS 16.0, macOS 13.0, *)
public final class UIAppIntentInteraction: NSObject, UIInteraction {
    /// The view that has the interaction.
    public private(set) weak var view: UIView?

    /// Makes an interaction for the intents of a type. The closure takes the place of the intent's own method.
    public init<Intent>(intent: Intent.Type, perform: ((Intent) async throws -> any IntentResult)? = nil)
        where Intent: AppIntent {
        super.init()
    }

    public func willMove(to view: UIView?) {
        if view == nil { self.view = nil }
    }

    public func didMove(to view: UIView?) {
        self.view = view
    }
}

/// Runs an intent of a type once its parameters are known.
// Applications import only the call. Nothing here hands out a value of this type.
@available(iOS 16.0, macCatalyst 16.0, tvOS 16.0, macOS 13.0, *)
public struct _AppIntentExecution {
    init() {}

    /// Gives the handler a stand-in for the intent.
    // GUESS: that the handler is called at once.
    public func callAsFunction<Intent>(for intent: Intent.Type, handler: (_AppIntentProjection<Intent>) -> Void)
        where Intent: AppIntent {
        handler(_AppIntentProjection())
    }
}
