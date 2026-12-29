# Screenshot XPC capture service

macOS 26 Screenshot.app sends an asynchronous request to
`com.apple.systemuiserver.screencapture` with this dictionary:

```
message: uint64 1
nowait: true
args: ["-uUpi"]
```

The service captures the main display with `CGDisplayCreateImage`, encodes it
as PNG with ImageIO (`CGImageDestination`) and saves it as
`~/Desktop/Screenshot-<date>-<n>.png`. It replies with an XPC dictionary
holding `status: 0` on success or a negative status:

| status | meaning |
|--------|---------|
| -1 | screen capture access refused (`CGPreflightScreenCaptureAccess` and `CGRequestScreenCaptureAccess` both false) |
| -2 | `CGDisplayCreateImage` returned NULL |
| -3 | PNG encoding failed |
| -4 | the service's user has no passwd entry with an absolute home directory |
| -5 | the file could not be created or written |

## Requirements

Capture goes through CoreGraphics and does not talk to X11. With the pinned
cocotron (`542b44ab`), `CGPreflightScreenCaptureAccess`,
`CGRequestScreenCaptureAccess` and `CGDisplayCreateImage` only succeed when
Darling is built with `-DENABLE_PIPEWIRE_CAPTURE=ON` (it defaults to OFF) and the host
runs an xdg-desktop-portal and PipeWire. **A default build returns status -1 for
every request.** The capture permission and the portal session are kept per
process and the portal is reached through the host session bus, so the consent
the user gives applies to every request that reaches this process.
`CGRequestScreenCaptureAccess` can block while the portal prompts.

## Identity

The service is a per-user LaunchAgent (installed in
`System/Library/LaunchAgents`), so it runs as the user whose Desktop it
writes. The file is created with `O_CREAT|O_EXCL|O_NOFOLLOW`; a name that
already exists, including a symlink, is skipped and the next counter value is
used. A failed write unlinks only the file this request created.

The `args` of the request are ignored, so `-i` (interactive selection) saves
the whole display. Selection, the toolbar, window capture and recording are not
implemented.

Repeated invocations need Darling launchd commit `8644815fb`
(`fix/bootstrap-repeated-lookup`). Without that fix, `bootstrap_look_up`
returns `BOOTSTRAP_NO_MEMORY` (1105) for the second client because launchd
cannot create its anonymous job from the guest PID.

## Tested

Only the file-writing and error logic has run: `main.c` compiled on a Linux host
against stub CoreFoundation, CoreGraphics, ImageIO and XPC headers with fake
implementations of those calls. Covered: status codes -1 to -3, Desktop
creation with mode 0700 owned by the caller, and that pre-planted symlinks at
the next counter names are skipped without touching their target. Not run: the
real CoreGraphics and ImageIO paths with `ENABLE_PIPEWIRE_CAPTURE=ON`, the consent
prompt, launchd loading the agent, and Screenshot.app against the service.
