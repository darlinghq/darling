# Where GameCenterUI's names and behaviour come from

Apple publishes nothing about this private framework. What was read: the names that the App Store's executable
imports, and the answers of the hosted Mac run cited below to questions about those names.

## Names
From the import table of the macOS App Store application: mangled Swift names and the Objective-C class
`GKDashboardRequest`. Types, signatures and argument labels are read from those names.

## Behaviour
Darling has no Game Center. The achievements, dashboard and profile view controllers show a view of our own that
says so; no player is signed in and nothing navigates. Navigation items, buttons, the card's frame, shadow and
model are plain AppKit code. JetUI's `FlankedHorizontalLayout` is made `Measurable` here: its parts are private to
JetUI, so measuring it places them and then puts back the frame of every view object it holds.

Stubs: the achievements presenter and the three view controllers. Each logs once that it is a stub when it is first made.

## Own values and words (no public source gives them)
The card metrics (240 by 80, corner radius 12, inset 12, line spacing 4), the shadow, the card colours, the size of
the view controllers' view and the text "Game Center is not available on this system."

## INFERRED (our choices, not measured)
- Superclasses: `NSObject` for the navigation item; `NSButton`, `NSTextField`, `NSView` for the button, text field
  and card; `NSViewController` for `BaseViewController`, which is the superclass of the three view controllers;
  none for the presenter and `ObjectGraph`.
- The fields of `Achievement` and `AchievementCardLayout.Metrics`.
- `vibrant` and `appStore` are the only cases declared of their enums.
- `GKDashboardRequest` has no methods of its own, so an application that calls an initialiser or a setter beyond
  those of `NSObject` gets an unrecognized selector exception. `GKGameRecord` is declared so that the signature can name it;
  GameCenterFoundation defines it and nothing here links against it.

## Measured on a hosted Mac, by asking the runtime about names we already held
- Run 52206187108: neither navigation proxy protocol is class-bound (40 bytes each).

## Test
`tests/gamecenterui.swift` checks the items, card and view controllers. On a Mac, compile `src/GameCenterUI.m`
and `swift/{Achievements,Dashboard,Navigation}.swift` as the module GameCenterUI
(`-enable-library-evolution`), then the test against it.
`tests/gamecenterui_jet.swift` needs JetUI and all of `swift/*.swift`.
