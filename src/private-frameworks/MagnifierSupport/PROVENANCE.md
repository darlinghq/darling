# MagnifierSupport.framework provenance

A private framework of macOS that the Magnifier application links. No public documentation is known, and apart from the import names below no Apple binary, SDK header or interface file was used.

## Known

The names that the application's main executable imports:
- `MyAppDelegate`: type descriptor, metadata accessor and its conformance to `ObservableObject`. It is the application delegate: the application imports the `ObservableObject` initialiser of `NSApplicationDelegateAdaptor`.
- `CompositionRoot` is an enum, and `mainScene` a static property of it with an opaque type. The application is a SwiftUI application, so the type is a `Scene`.
- The Objective-C class `MagnifierObjc`.

## Guesses

- The scene is one window that shows the picture of the default camera with a zoom slider from 1 to 8. It shows a text while it waits, when there is no camera and when access is not granted. The zoom crops the middle of the picture.
- `MyAppDelegate` needs no method of its own: SwiftUI already quits an application whose primary scene is a `Window` when that window closes.

## Stubs

- `MagnifierObjc` logs the messages it does not know and does nothing.

## Limits

A camera that is removed while it runs leaves its last picture in the window: AVFoundation keeps the list of cameras it first read and sends no disconnect notice for a camera.

Closing the window while the camera is still starting can wait for that start, for several seconds if the desktop's camera service does not answer.

A camera that is busy or does not answer is not noticed: AVFoundation reports the session as running all the same, so the window goes on waiting.

## Not verified

The camera picture and the zoom have not been run.
