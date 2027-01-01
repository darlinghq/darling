# MagnifierSupport.framework provenance

A private framework of macOS that the Magnifier application links. No public documentation is known, and no Apple binary, SDK header or interface file was used.

## Known

The names that the application's main executable imports:
- `MyAppDelegate`: type descriptor, metadata accessor and its conformance to `ObservableObject`.
- `CompositionRoot.mainScene`: a static property of an opaque type. The application is a SwiftUI application, so the type is a `Scene`.
- The Objective-C class `MagnifierObjc`.

## Guesses

- The scene is one window that shows the picture of the default camera with a zoom slider from 1 to 8, or a text when there is no camera or no access to it. The zoom crops the middle of the picture.
- `MyAppDelegate` is also the application delegate, and quits the application when its last window closes.

## Stubs

- `MagnifierObjc` logs the messages it does not know and does nothing.

## Not verified

The window and the camera picture have not been run.
