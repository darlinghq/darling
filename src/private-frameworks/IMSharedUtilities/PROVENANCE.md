# IMSharedUtilities.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52070756588](https://github.com/cristim/darling/actions/runs/52070756588),
[run 52071038759](https://github.com/cristim/darling/actions/runs/52071038759),
[run 52072179105](https://github.com/cristim/darling/actions/runs/52072179105).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52070756588](https://github.com/cristim/darling/actions/runs/52070756588) |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `IMBalloonPluginIdentifierDT`, `IMBalloonPluginIdentifierHandwriting`, `IMBalloonPluginIdentifierMessageExtension`, `IMClientSetupContextPinnedChatIdentifiers`, `IMServiceCapabilitySpamFilteringExtensions`, `IMServiceNameSMS`, `IMServiceNameiMessage` | guessed; macOS only told that the guesses are equal, [run 52070756588](https://github.com/cristim/darling/actions/runs/52070756588) |
| Text of `IMBalloonPluginIdentifierPhotos` | unknown, 33 characters. It is not equal to our guess, so here it is the name of the constant |
| `IMIsSupportedUTIType` | measured with 45 type names, [run 52070756588](https://github.com/cristim/darling/actions/runs/52070756588) and [run 52071038759](https://github.com/cristim/darling/actions/runs/52071038759). Types that were not asked count as not supported, a guess |
| `IMIsRunningInScreenshotTesting`, `IMSupportsUserNotifications` | NO and YES on the runner, [run 52070756588](https://github.com/cristim/darling/actions/runs/52070756588). Always so here |
| `IMLogHandleForCategory` | takes a C string, one log for each category, [run 52071038759](https://github.com/cristim/darling/actions/runs/52071038759). The subsystem and the default log for a missing category are guesses |
| `IMClientTelemetryLogHandle` | the same log at each call, [run 52070756588](https://github.com/cristim/darling/actions/runs/52070756588). Its category is a guess |
| `IMPrewarmXPCInterfaces`, `IMSetEmbeddedTempDirectory`, `IMSetImageSourceAllowableTypes` | not called on macOS. What they do, their arguments and their results are not known. Here they only write a log line and return NULL |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
