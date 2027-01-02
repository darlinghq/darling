# ScreenContinuityServices

A private framework: Apple documents nothing of it. The names and types are those of the Swift symbols that
iPhone Mirroring imports; names that it does not import are not here. Its main program imports the type
`ContinuityLaunchRequest` and `type`. The other names are imported only by `ScreenContinuityUI.framework` inside the
application: Darling's dyld reported them missing in a start without Apple's cache. No Apple binary was disassembled or
listed, and no `.swiftinterface` or SDK header was read.

Nothing in Darling makes a launch request.

| Name | Status |
|---|---|
| `type` | the stored value |
| `appLaunchType`, `widgetLaunchType`, `notificationLaunchType`, `liveActivityLaunchType` | the texts are a guess |
| `init(decoding:)` | the format, a JSON object with the key `type`, is a guess; other keys are ignored. Anything else throws. Logs once that the format is a guess |
| `translateIfNeeded()` | stub: gives the request unchanged and logs once |
